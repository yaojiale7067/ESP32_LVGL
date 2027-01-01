#!/bin/sh
# 等 MC 服务端启动完成（Done）或失败，最多 240 秒
for i in $(seq 1 48); do
  LOG=/opt/mc26/logs/latest.log
  if [ -f "$LOG" ]; then
    if grep -q 'Done (' "$LOG"; then
      echo "=== STARTED (t=${i}x5s) ==="
      grep -E 'Done \(|Loading [0-9]+ mods|Preparing spawn|ERROR|FATAL|Exception|missing|Failed' "$LOG" | head -40
      exit 0
    fi
    if grep -qE 'Failed to start|FATAL|Incompatible|missing dependencies|Could not' "$LOG"; then
      echo "=== FAILED (t=${i}x5s) ==="
      tail -60 "$LOG"
      exit 1
    fi
  fi
  # 服务进程死了也直接报
  if ! systemctl is-active --quiet mc; then
    echo "=== SERVICE DEAD (t=${i}x5s) ==="
    systemctl status mc --no-pager | head -15
    tail -40 "$LOG" 2>/dev/null
    exit 2
  fi
  sleep 5
done
echo "=== TIMEOUT 240s, 最新日志 ==="
tail -60 /opt/mc26/logs/latest.log 2>/dev/null
exit 3
