#!/bin/sh
# 修复 server.jar 下载（上次取 installer 版本的解析写错了）
MC=/opt/mc26
cd "$MC" || exit 1

# 清掉上次的 4K 错误页
if [ "$(stat -c%s server.jar 2>/dev/null || echo 0)" -lt 10000 ]; then
  rm -f server.jar
fi

# 1. 取最新稳定 installer 版本
INST=$(curl -s --connect-timeout 10 "https://meta.fabricmc.net/v2/versions/installer" | python3 -c "
import json,sys
d=json.load(sys.stdin)
st=[v['version'] for v in d if v.get('stable')]
print(st[0] if st else d[0]['version'])
")
echo "installer=$INST"

# 2. 优先直链 server launcher jar
if [ ! -s server.jar ]; then
  curl -sL --connect-timeout 15 -o server.jar \
    "https://meta.fabricmc.net/v2/versions/loader/26.2/0.19.3/$INST/server/jar"
fi

# 3. 校验是真 zip；不行就走 fabric-installer 标准流程
if python3 -c "import zipfile;zipfile.ZipFile('server.jar')" 2>/dev/null; then
  echo "server.jar OK: $(du -h server.jar | cut -f1)"
else
  echo "直链无效，改用 fabric-installer..."
  rm -f server.jar
  curl -sL --connect-timeout 15 -o fabric-installer.jar \
    "https://meta.fabricmc.net/v2/versions/installer/$INST/download/fabric-installer-$INST.jar"
  echo "installer jar: $(du -h fabric-installer.jar 2>/dev/null | cut -f1)"
  java -jar fabric-installer.jar server -mcversion 26.2 -loader 0.19.3 -downloadMinecraft
  echo "installer exit=$?"
  ls -la *.jar
fi

# 4. 确定启动 jar，必要时改 systemd ExecStart
if [ -s server.jar ]; then
  LAUNCH=server.jar
elif ls fabric-server-launcher-*.jar >/dev/null 2>&1; then
  LAUNCH=$(ls fabric-server-launcher-*.jar | head -1)
else
  echo "FATAL: 没有可用的启动 jar"
  ls -la
  exit 1
fi
echo "launch jar = $LAUNCH"

if ! grep -q -- "-jar $LAUNCH" /etc/systemd/system/mc.service; then
  sed -i "s|-jar [a-z0-9._-]*jar|-jar $LAUNCH|" /etc/systemd/system/mc.service
  systemctl daemon-reload
fi

# 5. 重启并看日志
systemctl restart mc
sleep 30
echo "state: $(systemctl is-active mc)"
echo '--- log tail ---'
tail -50 /opt/mc26/logs/latest.log 2>/dev/null || echo '(no log yet)'
