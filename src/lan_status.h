#ifndef LAN_STATUS_H
#define LAN_STATUS_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// 局域网设备发现 + 指定服务器状态（纯 C 接口，供 ui_lan.c 调用；
// 实现是 C++，在 src/lan_status.cpp）
//
// 线程模型：扫描/探测都在 core1 的 lan_task 里做（ping 和 TCP connect 都会
// 阻塞，绝不能放 LVGL 任务）；UI（core0）只读下面的共享状态。

#define LAN_MAX_HOSTS      32
#define LAN_SERVER_IP      "192.168.71.24"   // 你的 Debian 服务器
#define LAN_SERVER_SSH     22
#define LAN_SERVER_HTTP    80
#define LAN_SERVER_HTTPS   443

typedef struct {
    uint8_t  ip[4];
    uint16_t rtt_ms;      // 往返毫秒
} LanHost_t;

// ---- 网段扫描 ----
extern volatile uint8_t  g_lan_scan_state;    // 0=idle 1=scanning
extern volatile uint16_t g_lan_scan_done;     // 已探测数（0..254）
extern volatile uint8_t  g_lan_host_cnt;      // 在线设备数（<= LAN_MAX_HOSTS）
extern          LanHost_t g_lan_hosts[LAN_MAX_HOSTS];

// ---- 服务器状态（192.168.71.24）----
typedef struct {
    uint16_t ping_rtt;    // ms；0 = 不通
    uint8_t  ssh_open;    // TCP 22
    uint8_t  http_open;   // TCP 80
    uint8_t  https_open;  // TCP 443
    char     ssh_banner[40];   // "SSH-2.0-OpenSSH_9.2p2 ..."，没读到则空
    uint8_t  state;       // 0=idle 1=checking（检查中）
    uint8_t  seq;         // 每完成一次 +1，UI 据此判断要不要重绘
} LanServer_t;
extern LanServer_t g_lan_server;

// 建后台任务（setup() 里调一次；任务常驻等事件）
void lan_begin(void);

// 触发 /24 扫描（已在扫则忽略）
void lan_scan_start(void);

// 触发服务器状态检查（检查中则忽略）
void lan_server_check_start(void);

// ---- 服务器系统指标（HTTP 拉 http://192.168.71.24:8080/status）----
// 服务端脚本见 tools/status_server.py，需部署到 Debian 上运行。
typedef struct {
    float    cpu_pct;       // -1 = 无数据
    float    mem_pct;
    uint32_t mem_used_mb;
    uint32_t mem_total_mb;
    float    load1, load5, load15;
    uint32_t uptime_s;
    float    disk_pct;
    uint32_t procs;
    uint8_t  state;         // 0=idle 1=fetching
    uint8_t  ok;            // 1=上次拉取成功
    uint8_t  seq;           // 每次完成 +1，UI 据此重绘
} LanSys_t;
extern LanSys_t g_lan_sys;

// 触发一次指标拉取（拉取中则忽略）
void lan_sys_start(void);

#ifdef __cplusplus
}
#endif

#endif
