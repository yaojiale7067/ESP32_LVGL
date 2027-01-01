#!/bin/sh
CR=$(ls -t /opt/mc26/crash-reports/*.txt | head -1)
echo "=== 最新报告: $CR ==="
head -30 "$CR"
echo "=== QuickBackupMulti.json ==="
cat /opt/mc26/config/QuickBackupMulti.json 2>/dev/null
echo "=== 找 qb 数据库文件 ==="
find /opt/mc26 -maxdepth 4 \( -name '*.mv.db' -o -name '*.trace.db' -o -iname '*file_hash*' \) 2>/dev/null | head -8
ls -la /opt/mc26/ | grep -iE 'quick|qb|backup'
