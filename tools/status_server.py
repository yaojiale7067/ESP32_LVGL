#!/usr/bin/env python3
"""status_server.py — 给 ESP32 LAN/Server 屏用的系统状态 HTTP 端点。

零依赖（只用 python3 标准库），数据来自 /proc。

部署（Debian, 192.168.71.24）:
    scp tools/status_server.py root@192.168.71.24:~/
    ssh root@192.168.71.24
    chmod +x ~/status_server.py
    nohup python3 ~/status_server.py >/dev/null 2>&1 &

常驻（可选, systemd）— /etc/systemd/system/esp-status.service:
    [Unit]
    Description=ESP32 status endpoint
    After=network.target
    [Service]
    ExecStart=/usr/bin/python3 /root/status_server.py
    Restart=always
    [Install]
    WantedBy=multi-user.target
    然后: systemctl daemon-reload && systemctl enable --now esp-status

防火墙放行 8080: ufw allow 8080/tcp   （如果 ufw 开着）

访问: curl http://192.168.71.24:8080/status
"""

import json
import os
import shutil
import threading
import time
from http.server import BaseHTTPRequestHandler, HTTPServer

PORT = 8080

# ---------------------------------------------------------------------------
# 采样：后台线程每 1s 刷新缓存，GET 请求零延迟返回
# ---------------------------------------------------------------------------
_cache = {}
_lock = threading.Lock()

_cpu_prev = None          # (idle, total)


def _read_cpu():
    """读 /proc/stat，两次采样差值算占用率。"""
    global _cpu_prev
    with open("/proc/stat") as f:
        parts = f.readline().split()
    vals = [int(x) for x in parts[1:]]
    idle = vals[3] + (vals[4] if len(vals) > 4 else 0)   # idle + iowait
    total = sum(vals)
    pct = None
    if _cpu_prev is not None:
        d_idle = idle - _cpu_prev[0]
        d_total = total - _cpu_prev[1]
        if d_total > 0:
            pct = max(0.0, min(100.0, 100.0 * (1.0 - d_idle / d_total)))
    _cpu_prev = (idle, total)
    return pct


def _read_mem():
    info = {}
    with open("/proc/meminfo") as f:
        for line in f:
            k, v = line.split(":")
            info[k] = int(v.split()[0])          # kB
    total = info["MemTotal"]
    avail = info.get("MemAvailable", info.get("MemFree", 0))
    used = total - avail
    return used, total, (100.0 * used / total if total else 0.0)


def _refresh():
    # CPU 需要两次采样间隔：先记一次，1s 后的下一轮才有值
    cpu = _read_cpu()
    used, total, mem_pct = _read_mem()
    with open("/proc/loadavg") as f:
        load = f.readline().split()
    with open("/proc/uptime") as f:
        uptime = int(float(f.readline().split()[0]))
    disk = shutil.disk_usage("/")
    disk_pct = 100.0 * disk.used / disk.total
    procs = sum(1 for d in os.listdir("/proc") if d.isdigit())

    data = {
        "cpu": cpu,                      # None 时下面转 -1
        "mem_pct": round(mem_pct, 1),
        "mem_used": used // 1024,        # MB
        "mem_total": total // 1024,
        "load1": float(load[0]),
        "load5": float(load[1]),
        "load15": float(load[2]),
        "uptime": uptime,
        "disk_pct": round(disk_pct, 1),
        "procs": procs,
    }
    with _lock:
        _cache.clear()
        _cache.update(data)


def _sample_loop():
    while True:
        try:
            _refresh()
        except Exception:
            pass                        # 单次失败，下轮重试
        time.sleep(1.0)


# ---------------------------------------------------------------------------
def _body():
    with _lock:
        d = dict(_cache)
    if not d:
        return None
    lines = []
    for k in ("cpu", "mem_pct", "load1", "load5", "load15", "disk_pct"):
        v = d.get(k)
        lines.append("%s=%s" % (k, "-1" if v is None else v))
    for k in ("mem_used", "mem_total", "uptime", "procs"):
        lines.append("%s=%d" % (k, d.get(k, 0)))
    return ("\n".join(lines) + "\n").encode()


class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path.split("?")[0] != "/status":
            self.send_response(404)
            self.end_headers()
            return
        body = _body()
        if body is None:
            self.send_response(503)
            self.end_headers()
            return
        self.send_response(200)
        self.send_header("Content-Type", "text/plain; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *args):        # 静默访问日志
        pass


def main():
    threading.Thread(target=_sample_loop, daemon=True).start()
    # 预热：等第一轮 CPU 采样有差值
    time.sleep(1.1)
    print("esp-status listening on :%d" % PORT, flush=True)
    HTTPServer(("0.0.0.0", PORT), Handler).serve_forever()


if __name__ == "__main__":
    main()
