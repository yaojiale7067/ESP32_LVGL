#!/bin/sh
# 删 QuickBackupMulti 数据目录（全新世界没有要保的备份），重建库
echo "=== 删除前 ==="
ls -la /opt/mc26/QuickBackupMulti/ 2>/dev/null || echo "(目录不存在)"
systemctl stop mc 2>/dev/null
rm -rf /opt/mc26/QuickBackupMulti
echo "removed QuickBackupMulti/"

BEFORE=$(ls /opt/mc26/crash-reports/ | wc -l)
systemctl start mc

for i in $(seq 1 70); do
  if grep -q 'Done (' /opt/mc26/logs/latest.log 2>/dev/null; then
    echo "=== STARTED after $((i*5))s ==="
    grep 'Done (' /opt/mc26/logs/latest.log | tail -1
    break
  fi
  if ! systemctl is-active --quiet mc; then
    echo "=== DEAD (迁移还是失败) ==="
    CR=$(ls -t /opt/mc26/crash-reports/*.txt | head -1)
    grep -m1 -A3 'Description' "$CR"
    grep -m1 'ExposedSQLException\|JdbcSQL\|Exception in server' "$CR"
    exit 1
  fi
  sleep 5
done

# 观察 90 秒
sleep 90
AFTER=$(ls /opt/mc26/crash-reports/ | wc -l)
echo "crash-reports: $BEFORE -> $AFTER"
echo "state: $(systemctl is-active mc)"
[ "$AFTER" != "$BEFORE" ] && { echo "=== 观察期又崩 ==="; CR=$(ls -t /opt/mc26/crash-reports/*.txt | head -1); head -14 "$CR"; exit 2; }
echo "90s 无新崩溃"
