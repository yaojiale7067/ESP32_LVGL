#!/bin/sh
echo "=== loader/26.2/0.19.3 ==="
curl -s --connect-timeout 10 "https://meta.fabricmc.net/v2/versions/loader/26.2/0.19.3" | head -c 500
echo
echo "=== game versions with 26 ==="
curl -s "https://meta.fabricmc.net/v2/versions/game" | python3 -c "
import json,sys
d=json.load(sys.stdin)
print([v['version'] for v in d if v['version'].startswith('26')][:10])
"
echo "=== loader versions ==="
curl -s "https://meta.fabricmc.net/v2/versions/loader" | python3 -c "
import json,sys
d=json.load(sys.stdin)
print([v['version'] for v in d][:8])
"
