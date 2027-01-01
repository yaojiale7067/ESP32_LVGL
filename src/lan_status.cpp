// ============================================================================
//  lan_status.cpp - 局域网发现 + 服务器状态（后台任务，core1）
//
//  · ICMP echo 自己实现（lwip raw socket）：Arduino-ESP32 2.x 没有 Ping 类，
//    IDF 的 apps/ping 是异步回调不好阻塞等待；这里 60 行搞定，无外部依赖。
//  · TCP 端口探测用 WiFiClient::connect(ip, port, timeout_ms)。
//  · SSH banner：连上 22 读第一行 "SSH-2.0-OpenSSH_x"，不登录、不握手，
//    就够证明 SSH 服务活着（ESP32 做 SSH 客户端要引 libssh2，不值）。
//
//  所有会阻塞的操作都在 lan_task（core1, 优先级1）里；UI 只读共享状态。
// ============================================================================

#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <lwip/sockets.h>
#include <lwip/netdb.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/event_groups.h>

#include "lan_status.h"

volatile uint8_t  g_lan_scan_state = 0;
volatile uint16_t g_lan_scan_done = 0;
volatile uint8_t  g_lan_host_cnt = 0;
LanHost_t         g_lan_hosts[LAN_MAX_HOSTS];

LanServer_t g_lan_server = {};
LanSys_t    g_lan_sys = { -1, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };

static EventGroupHandle_t s_lan_ev;
#define LAN_EV_SCAN   BIT0
#define LAN_EV_SERVER BIT1
#define LAN_EV_SYS    BIT2

static uint16_t s_ping_seq = 0;

// ---------------------------------------------------------------------------
// ICMP echo：发一个包，等匹配的 reply，返回 RTT（毫秒）。失败返回 -1。
// ---------------------------------------------------------------------------
static int icmp_ping(IPAddress addr, uint32_t timeout_ms, uint16_t* rtt_out)
{
    int s = socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);
    if (s < 0) return -1;

    struct timeval tv;
    tv.tv_sec  = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

    // echo request：type=8 code=0 + id + seq + 发送时刻（算 RTT）
    struct __attribute__((packed)) {
        uint8_t  type, code;
        uint16_t cksum, id, seq;
        int64_t  t_us;
    } req;
    memset(&req, 0, sizeof(req));
    req.type  = 8;
    req.id    = htons(0x5353);                // 固定 id，配 seq 过滤
    req.seq   = htons(++s_ping_seq);          // ★ 必须网络字节序：回包原样回显，
                                              //   不转的话比对永远失败 → 全 down
    req.t_us  = esp_timer_get_time();

    // ICMP checksum：16 位反码和
    uint32_t sum = 0;
    const uint16_t* w = (const uint16_t*)&req;
    for (size_t i = 0; i < sizeof(req) / 2; i++) sum += ntohs(w[i]);
    while (sum >> 16) sum = (sum & 0xFFFF) + (sum >> 16);
    req.cksum = htons((uint16_t)(~sum));

    struct sockaddr_in to;
    memset(&to, 0, sizeof(to));
    to.sin_family      = AF_INET;
    to.sin_addr.s_addr = (uint32_t)addr;      // IPAddress -> in_addr

    if (sendto(s, &req, sizeof(req), 0, (struct sockaddr*)&to, sizeof(to)) < 0) {
        close(s);
        return -1;
    }

    // 收 reply：lwip 的 IPv4 raw socket 收到的包带 IP 头
    uint8_t buf[128];
    int result = -1;
    for (;;) {
        struct sockaddr_in from;
        socklen_t from_len = sizeof(from);
        int n = recvfrom(s, buf, sizeof(buf), 0, (struct sockaddr*)&from, &from_len);
        if (n < 0) break;                     // 超时
        if (from.sin_addr.s_addr != (uint32_t)addr) continue;   // 别人的包

        int ihl = (buf[0] & 0x0F) * 4;
        if (n < ihl + 8) continue;
        const uint8_t* icmp = buf + ihl;
        if (icmp[0] != 0) continue;           // 只要 echo reply (0)

        uint16_t id, seq;
        memcpy(&id,  icmp + 4, 2);
        memcpy(&seq, icmp + 6, 2);
        if (ntohs(id) != 0x5353 || ntohs(seq) != s_ping_seq) continue;

        int64_t rtt = (esp_timer_get_time() - req.t_us) / 1000;
        *rtt_out = (uint16_t)(rtt > 65535 ? 65535 : rtt);
        result = 0;
        break;
    }

    close(s);
    return result;
}

// ---------------------------------------------------------------------------
// TCP 端口探测：连得上就是开着。timeout_ms 单次上限。
// ---------------------------------------------------------------------------
static bool tcp_probe(IPAddress addr, uint16_t port, uint32_t timeout_ms)
{
    WiFiClient c;
    if (!c.connect(addr, port, (int32_t)timeout_ms)) return false;
    c.stop();
    return true;
}

// SSH banner：连 22 读第一行（SSH 服务上电就吐这行，无需认证）
static void ssh_banner(IPAddress addr, char* out, size_t out_len)
{
    out[0] = '\0';
    WiFiClient c;
    if (!c.connect(addr, LAN_SERVER_SSH, 1500)) return;
    c.setTimeout(1500);
    String line = c.readStringUntil('\n');
    c.stop();
    line.trim();
    if (line.startsWith("SSH-")) {
        strncpy(out, line.c_str(), out_len - 1);
        out[out_len - 1] = '\0';
    }
}

// ---------------------------------------------------------------------------
// 网段扫描：本机 /24（不写死 71 网段），逐个 ping。
// 不通的等 timeout（400ms），通的几 ms 返回 → 最坏 ~100s，可接受。
// ---------------------------------------------------------------------------
static void run_scan(void)
{
    IPAddress self = WiFi.localIP();
    if (self[0] == 0) {                       // 没连 WiFi
        g_lan_scan_state = 0;
        return;
    }

    g_lan_scan_state = 1;
    g_lan_scan_done = 0;
    g_lan_host_cnt = 0;

    for (int host = 1; host <= 254; host++) {
        if (self[0] == 0) break;              // 中途断网就停
        if (host == self[3]) {                // 跳过自己
            g_lan_scan_done++;
            continue;
        }

        IPAddress addr(self[0], self[1], self[2], (uint8_t)host);
        uint16_t rtt = 0;
        if (icmp_ping(addr, 400, &rtt) == 0 && g_lan_host_cnt < LAN_MAX_HOSTS) {
            LanHost_t* h = &g_lan_hosts[g_lan_host_cnt];
            h->ip[0] = addr[0]; h->ip[1] = addr[1];
            h->ip[2] = addr[2]; h->ip[3] = addr[3];
            h->rtt_ms = rtt;
            g_lan_host_cnt = (uint8_t)(g_lan_host_cnt + 1);
        }
        g_lan_scan_done++;
        vTaskDelay(1);                        // 让出 CPU，UI 不卡
    }

    g_lan_scan_state = 0;
}

// 服务器检查：ping + 22(banner)/80/443。完成后 seq++ 让 UI 重绘。
static void run_server_check(void)
{
    IPAddress addr;
    if (!addr.fromString(LAN_SERVER_IP)) {
        g_lan_server.state = 0;
        return;
    }

    g_lan_server.state = 1;

    uint16_t rtt = 0;
    g_lan_server.ping_rtt = (icmp_ping(addr, 1200, &rtt) == 0) ? rtt : 0;

    g_lan_server.ssh_open   = tcp_probe(addr, LAN_SERVER_SSH,   1200) ? 1 : 0;
    g_lan_server.https_open = tcp_probe(addr, LAN_SERVER_HTTPS, 800)  ? 1 : 0;
    g_lan_server.http_open  = tcp_probe(addr, LAN_SERVER_HTTP,  800)  ? 1 : 0;

    if (g_lan_server.ssh_open) {
        ssh_banner(addr, g_lan_server.ssh_banner, sizeof(g_lan_server.ssh_banner));
    } else {
        g_lan_server.ssh_banner[0] = '\0';
    }

    g_lan_server.state = 0;
    g_lan_server.seq = (uint8_t)(g_lan_server.seq + 1);
}

// ---------------------------------------------------------------------------
// 系统指标：GET http://192.168.71.24:8080/status，行式 key=value 解析。
// 服务端见 tools/status_server.py（python3 标准库，零依赖）。
// ---------------------------------------------------------------------------
static float parse_kv(const String& body, const char* key, float fallback)
{
    String k = String(key) + "=";
    int i = body.indexOf(k);
    if (i < 0) return fallback;
    i += k.length();
    int j = body.indexOf('\n', i);
    if (j < 0) j = body.length();
    String v = body.substring(i, j);
    v.trim();
    if (v.length() == 0) return fallback;
    return v.toFloat();
}

static uint32_t parse_kvu(const String& body, const char* key, uint32_t fallback)
{
    float f = parse_kv(body, key, (float)fallback);
    return (uint32_t)(f < 0 ? fallback : f + 0.5f);
}

static void run_sys_fetch(void)
{
    g_lan_sys.state = 1;

    HTTPClient http;
    http.setConnectTimeout(2000);
    http.setTimeout(2500);
    bool done = false;

    if (http.begin("http://" LAN_SERVER_IP ":8080/status")) {
        int code = http.GET();
        if (code == HTTP_CODE_OK) {
            String body = http.getString();
            g_lan_sys.cpu_pct      = parse_kv(body, "cpu", -1);
            g_lan_sys.mem_pct      = parse_kv(body, "mem_pct", -1);
            g_lan_sys.mem_used_mb  = parse_kvu(body, "mem_used", 0);
            g_lan_sys.mem_total_mb = parse_kvu(body, "mem_total", 0);
            g_lan_sys.load1        = parse_kv(body, "load1", -1);
            g_lan_sys.load5        = parse_kv(body, "load5", -1);
            g_lan_sys.load15       = parse_kv(body, "load15", -1);
            g_lan_sys.uptime_s     = parse_kvu(body, "uptime", 0);
            g_lan_sys.disk_pct     = parse_kv(body, "disk_pct", -1);
            g_lan_sys.procs        = parse_kvu(body, "procs", 0);
            g_lan_sys.ok = 1;
            done = true;
        }
        http.end();
    }

    if (!done) g_lan_sys.ok = 0;   // 拉取失败保留旧值，只把 ok 置 0
    g_lan_sys.state = 0;
    g_lan_sys.seq = (uint8_t)(g_lan_sys.seq + 1);
}

// ---------------------------------------------------------------------------
static void lan_task(void* arg)
{
    (void)arg;
    for (;;) {
        EventBits_t bits = xEventGroupWaitBits(s_lan_ev,
                                               LAN_EV_SCAN | LAN_EV_SERVER | LAN_EV_SYS,
                                               pdTRUE, pdFALSE, portMAX_DELAY);
        if (bits & LAN_EV_SCAN)   run_scan();
        if (bits & LAN_EV_SERVER) run_server_check();
        if (bits & LAN_EV_SYS)    run_sys_fetch();
    }
}

void lan_begin(void)
{
    if (s_lan_ev == nullptr) {
        s_lan_ev = xEventGroupCreate();
        xTaskCreatePinnedToCore(lan_task, "lan_status", 4096, NULL, 1, NULL, 1);
        Serial.println("[lan] task started (scan + " LAN_SERVER_IP " check)");
    }
}

void lan_scan_start(void)
{
    if (s_lan_ev == nullptr || g_lan_scan_state) return;
    xEventGroupSetBits(s_lan_ev, LAN_EV_SCAN);
}

void lan_server_check_start(void)
{
    if (s_lan_ev == nullptr || g_lan_server.state) return;
    xEventGroupSetBits(s_lan_ev, LAN_EV_SERVER);
}

void lan_sys_start(void)
{
    if (s_lan_ev == nullptr || g_lan_sys.state) return;
    xEventGroupSetBits(s_lan_ev, LAN_EV_SYS);
}
