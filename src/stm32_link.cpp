/*
 * stm32_link.cpp - 与 STM32F103C8T6 的级联串口（Arduino / PlatformIO 版）
 *
 * 设计：
 *   - 用 Serial1（UART1）映射到 GPIO3(RX) / GPIO40(TX)，115200 8N1
 *   - 单线程轮询式收行，不加额外任务，避免和 LVGL 抢栈
 *   - 所有 Serial1 访问用互斥量保护（loop 任务 + LVGL 任务都会碰）
 *   - 主动上报的 KEY 行在 stm32_link_poll() 里解析并回调
 */

#include "stm32_link.h"

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

static SemaphoreHandle_t s_mux;
static String s_last_reply;
static uint8_t s_key_mask;
static void (*s_key_cb)(uint8_t, bool) = nullptr;
static char s_line[96];
static uint8_t s_line_len;

static void lock(void)
{
    if (s_mux) xSemaphoreTake(s_mux, portMAX_DELAY);
}

static void unlock(void)
{
    if (s_mux) xSemaphoreGive(s_mux);
}

/* 处理一行完整回复 */
static void handle_line(const char * line)
{
    if (strncmp(line, "KEY ", 4) == 0) {
        int idx = -1, val = 0;
        if (sscanf(line + 4, "%d %d", &idx, &val) == 2 && idx >= 0 && idx < 8) {
            uint8_t bit = (uint8_t)(1u << idx);
            if (val) s_key_mask |= bit; else s_key_mask &= (uint8_t)~bit;
            if (s_key_cb) s_key_cb((uint8_t)idx, val != 0);
        }
        return;
    }

    if (strncmp(line, "READY", 5) == 0) {
        Serial.printf("[stm32] %s\n", line);
        return;
    }

    if (strncmp(line, "KEYS ", 5) == 0) {
        unsigned int mask = 0;
        if (sscanf(line + 5, "%x", &mask) == 1) s_key_mask = (uint8_t)mask;
    }

    s_last_reply = line;     // 交给等待中的命令
}

/* 内部：读空 Serial1 的可用字节并拼行 */
static void drain_serial1(void)
{
    while (Serial1.available() > 0) {
        char c = (char)Serial1.read();

        if (c == '\n' || c == '\r') {
            if (s_line_len > 0) {
                s_line[s_line_len] = 0;
                handle_line(s_line);
                s_line_len = 0;
            }
            continue;
        }
        if (s_line_len < sizeof(s_line) - 1) s_line[s_line_len++] = c;
    }
}

void stm32_link_begin(void)
{
    if (s_mux == nullptr) s_mux = xSemaphoreCreateMutex();

    Serial1.begin(STM32_LINK_BAUD, SERIAL_8N1, STM32_LINK_RX_PIN, STM32_LINK_TX_PIN);
    Serial1.setTimeout(50);

    s_line_len = 0;
    s_key_mask = 0;
    s_last_reply = "";

    Serial.printf("[stm32] link on Serial1 RX=%d TX=%d @%d\n",
                  STM32_LINK_RX_PIN, STM32_LINK_TX_PIN, STM32_LINK_BAUD);
}

void stm32_link_poll(void)
{
    lock();
    drain_serial1();
    unlock();
}

bool stm32_ready(void)
{
    return true;    // 串口本身总是可用；是否接板子由 ping 判断
}

uint8_t stm32_key_mask(void)
{
    return s_key_mask;
}

void stm32_set_key_handler(void (*cb)(uint8_t idx, bool pressed))
{
    s_key_cb = cb;
}

/* 发命令并等回复；成功返回 true，reply 带回整行 */
static bool command(const char * cmd, String * reply, uint32_t timeout_ms = 200)
{
    lock();

    s_last_reply = "";
    Serial1.print(cmd);
    Serial1.print('\n');
    Serial1.flush();

    uint32_t t0 = millis();
    while (millis() - t0 < timeout_ms) {
        drain_serial1();
        if (s_last_reply.length() > 0) break;
        delay(2);
    }

    bool ok = s_last_reply.length() > 0;
    if (reply) *reply = s_last_reply;

    unlock();
    return ok;
}

bool stm32_ping(char * out, size_t out_len)
{
    String r;
    bool ok = command("PING", &r, 300);
    if (out && out_len > 0) { strncpy(out, r.c_str(), out_len - 1); out[out_len - 1] = 0; }
    return ok && r.startsWith("PONG");
}

bool stm32_gpio_out(int pin, int value)
{
    char cmd[32];
    snprintf(cmd, sizeof(cmd), "OUT %d %d", pin, value ? 1 : 0);

    String r;
    return command(cmd, &r) && r.startsWith("OK");
}

bool stm32_gpio_in(int pin, int * value)
{
    char cmd[24];
    snprintf(cmd, sizeof(cmd), "IN %d", pin);

    String r;
    if (!command(cmd, &r) || !r.startsWith("VAL")) return false;

    int p = r.lastIndexOf(' ');
    if (p < 0 || value == nullptr) return false;
    *value = (r.charAt(p + 1) == '1');
    return true;
}

bool stm32_key_report(bool on)
{
    String r;
    return command(on ? "KEYSCAN 1" : "KEYSCAN 0", &r) && r.startsWith("OK");
}

int stm32_key_poll(void)
{
    String r;
    if (!command("KEYS", &r) || !r.startsWith("KEYS")) return -1;
    return (int)s_key_mask;
}

/* ---------------- "sio ..." 串口命令 ---------------- */

bool stm32_handle_command_c(const char * cmd_c)
{
    return stm32_handle_command(String(cmd_c));
}

bool stm32_handle_command(const String & cmd)
{
    if (!cmd.startsWith("sio")) return false;

    String rest = cmd.substring(3);
    rest.trim();

    if (rest.length() == 0 || rest == "help") {
        Serial.println("sio ping | out <pin> <0|1> | in <pin> | keys | keyscan <0|1> | raw <text>");
        return true;
    }

    if (rest == "ping") {
        char rbuf[64] = {0};
        bool ok = stm32_ping(rbuf, sizeof(rbuf));
        Serial.printf("[sio] %s\n", ok ? rbuf : "no reply (check wiring / BOOT0=0)");
        return true;
    }

    if (rest == "keys") {
        String r;
        if (command("KEYS", &r)) Serial.printf("[sio] %s (mask 0x%02X)\n", r.c_str(), s_key_mask);
        else Serial.println("[sio] no reply");
        return true;
    }

    if (rest.startsWith("out ")) {
        int pin = 0, val = 0;
        if (sscanf(rest.c_str() + 4, "%d %d", &pin, &val) != 2) {
            Serial.println("[sio] usage: sio out <pin> <0|1>");
            return true;
        }
        bool ok = stm32_gpio_out(pin, val);
        Serial.printf("[sio] OUT %d %d -> %s\n", pin, val, ok ? "ok" : "no reply");
        return true;
    }

    if (rest.startsWith("in ")) {
        int pin = 0, val = 0;
        if (sscanf(rest.c_str() + 3, "%d", &pin) != 1) {
            Serial.println("[sio] usage: sio in <pin>");
            return true;
        }
        if (stm32_gpio_in(pin, &val)) Serial.printf("[sio] pin %d = %d\n", pin, val);
        else Serial.println("[sio] no reply");
        return true;
    }

    if (rest.startsWith("keyscan ")) {
        int on = 0;
        if (sscanf(rest.c_str() + 8, "%d", &on) != 1) on = 1;
        bool ok = stm32_key_report(on != 0);
        Serial.printf("[sio] keyscan %d -> %s\n", on, ok ? "ok" : "no reply");
        return true;
    }

    if (rest.startsWith("raw ")) {
        String payload = rest.substring(4);
        lock();
        Serial1.print(payload);
        Serial1.print('\n');
        unlock();
        Serial.printf("[sio] sent: %s\n", payload.c_str());
        return true;
    }

    Serial.println("[sio] unknown subcommand");
    return true;
}
