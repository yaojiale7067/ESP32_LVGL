#!/bin/sh
echo "state: $(systemctl is-active mc)"
echo "since: $(systemctl show mc -p ActiveEnterTimestamp --value)"
echo "crashes: $(ls /opt/mc26/crash-reports/ | wc -l)"
echo "--- 最近事件 ---"
grep -E 'Done \(|joined the game|left the game' /opt/mc26/logs/latest.log | tail -8
echo "--- 内存 ---"
free -m | sed -n '2p'
