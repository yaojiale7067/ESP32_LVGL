#!/bin/sh
# 部署到 192.168.71.24 的一次性脚本
chmod +x /root/status_server.py
pkill -f 'status_serve[r].py' 2>/dev/null
sleep 1
nohup python3 /root/status_server.py >/var/log/esp-status.log 2>&1 &
sleep 3
echo '--- curl ---'
curl -s http://127.0.0.1:8080/status
echo '--- log ---'
cat /var/log/esp-status.log
