#!/bin/sh
echo "state: $(systemctl is-active mc)"
LOG=/opt/mc26/logs/latest.log
echo "=== 真正的错误行 ==="
grep -nE '\[ERROR\]|FATAL|Failed to start|missing dependenc|Incompatible|Exception in thread' "$LOG" 2>/dev/null | head -20
echo "=== 最后 25 行 ==="
tail -25 "$LOG" 2>/dev/null
