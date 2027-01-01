#!/bin/sh
echo "=== archive 列表 ==="
ls -lt /opt/mc26/logs/archive/ 2>/dev/null | head -5
LAST=$(ls -t /opt/mc26/logs/archive/*.log.gz 2>/dev/null | head -1)
[ -z "$LAST" ] && LAST=$(ls -t /opt/mc26/logs/archive/*.log 2>/dev/null | head -1)
echo "=== 上次崩溃日志: $LAST ==="
if [ -n "$LAST" ]; then
  case "$LAST" in
    *.gz) zcat "$LAST" ;;
    *) cat "$LAST" ;;
  esac | grep -nE '\[ERROR\]|FATAL|Exception|Caused by|Crash|crash|OutOfMemory|getsockopt|Shutting|Stopping' | head -30
  echo "--- 尾部 20 行 ---"
  case "$LAST" in
    *.gz) zcat "$LAST" ;;
    *) cat "$LAST" ;;
  esac | tail -20
fi
echo "=== 内存 ==="
free -m | head -2
