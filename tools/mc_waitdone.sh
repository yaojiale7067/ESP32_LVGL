#!/bin/sh
# 轮询直到 Done（最多 300s）
for i in $(seq 1 60); do
  if grep -q 'Done (' /opt/mc26/logs/latest.log 2>/dev/null; then
    echo "=== STARTED after $((i*5))s ==="
    grep -E 'Done \(|Loading [0-9]+ mods' /opt/mc26/logs/latest.log | tail -3
    echo "--- listening ---"
    ss -tlnp 2>/dev/null | grep -E '25565|24454' || netstat -tlnp 2>/dev/null | grep 25565
    exit 0
  fi
  if ! systemctl is-active --quiet mc; then
    echo "=== SERVICE DEAD after $((i*5))s ==="
    tail -40 /opt/mc26/logs/latest.log 2>/dev/null
    exit 1
  fi
  sleep 5
done
echo "=== TIMEOUT 300s ==="
tail -20 /opt/mc26/logs/latest.log 2>/dev/null
exit 2
