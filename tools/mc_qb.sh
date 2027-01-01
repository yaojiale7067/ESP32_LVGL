#!/bin/sh
echo "=== 当前状态 ==="
systemctl is-active mc
echo "=== 13:55 首崩 description ==="
head -12 /opt/mc26/crash-reports/crash-2027-01-01_13.55.20-server.txt 2>/dev/null
echo "=== quickbackupmulti 相关文件 ==="
find /opt/mc26 -maxdepth 3 -iname '*quickbak*' -o -iname '*qbmulti*' 2>/dev/null | grep -v mods/ | head -10
ls -la /opt/mc26/config/ 2>/dev/null | grep -i quick
echo "=== 最新日志尾 ==="
tail -6 /opt/mc26/logs/latest.log 2>/dev/null
