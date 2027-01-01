#!/bin/sh
echo "=== journal (13:50-14:05) ==="
journalctl -u mc --since "13:50" --until "14:05" --no-pager 2>/dev/null | grep -vE '^\s*$' | tail -40
echo "=== hs_err / crash-reports ==="
ls -lt /opt/mc26/hs_err*.log /opt/mc26/crash-reports/ 2>/dev/null | head -8
CR=$(ls -t /opt/mc26/crash-reports/*.txt 2>/dev/null | head -1)
if [ -n "$CR" ]; then
  echo "=== 最新 crash report: $CR ==="
  head -40 "$CR"
fi
