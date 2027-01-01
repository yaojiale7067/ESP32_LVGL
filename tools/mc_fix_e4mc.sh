#!/bin/sh
# 移除 e4mc（客户端 mod，服务端必崩），重启并等待
rm -f /opt/mc26/mods/e4mc-*.jar
echo "removed: $(ls /opt/mc26/mods/ | grep -i e4mc || echo 'e4mc 已清除')"

# 备份一份崩溃报告计数，重启后对比
BEFORE=$(ls /opt/mc26/crash-reports/ 2>/dev/null | wc -l)

systemctl restart mc
sleep 5

for i in $(seq 1 70); do
  if grep -q 'Done (' /opt/mc26/logs/latest.log 2>/dev/null; then
    echo "=== STARTED after $((i*5))s ==="
    grep 'Done (' /opt/mc26/logs/latest.log | tail -1
    break
  fi
  if ! systemctl is-active --quiet mc; then
    echo "=== DEAD during startup ==="
    tail -30 /opt/mc26/logs/latest.log 2>/dev/null
    exit 1
  fi
  sleep 5
done

# 再观察 60 秒看会不会又崩
sleep 60
AFTER=$(ls /opt/mc26/crash-reports/ 2>/dev/null | wc -l)
echo "crash-reports: $BEFORE -> $AFTER"
echo "state: $(systemctl is-active mc)"
if [ "$AFTER" != "$BEFORE" ]; then
  echo "=== 又崩了，最新报告 ==="
  CR=$(ls -t /opt/mc26/crash-reports/*.txt | head -1)
  head -25 "$CR"
else
  echo "60s 观察期无新崩溃"
  grep -E 'Done \(|joined|left' /opt/mc26/logs/latest.log | tail -3
fi
