#!/bin/sh
# Minecraft 26.2 Fabric server bootstrap (192.168.71.24)
MC=/opt/mc26
mkdir -p "$MC/mods"
cd "$MC" || exit 1

# 1. Java 25（客户端 json 要求 majorVersion 25）
export DEBIAN_FRONTEND=noninteractive
if ! command -v java >/dev/null 2>&1; then
  apt-get install -y openjdk-25-jre-headless >/tmp/mc-jdk.log 2>&1
  echo "jdk_install_exit=$?"
fi
java -version 2>&1 | head -1

# 2. Fabric server launcher（loader 0.19.3 与客户端一致）
if [ ! -s server.jar ]; then
  INST=$(curl -s --connect-timeout 10 "https://meta.fabricmc.net/v2/versions/loader/26.2/0.19.3" \
    | python3 -c "import json,sys;print(json.load(sys.stdin)[0]['installer']['version'])")
  echo "installer=$INST"
  curl -sL --connect-timeout 15 -o server.jar \
    "https://meta.fabricmc.net/v2/versions/loader/26.2/0.19.3/$INST/server/jar"
fi
echo "server.jar: $(du -h server.jar 2>/dev/null | cut -f1)"

# 3. mods（zip 已 scp 到 /root/mcmods.zip，按 mod id 命名去重过）
python3 - <<'PYEOF'
import zipfile
z = zipfile.ZipFile('/root/mcmods.zip')
z.extractall('/opt/mc26/mods')
print('mods extracted:', len(z.namelist()))
PYEOF

# 4. eula + 基础配置（存档全新生成，不复制客户端世界）
echo 'eula=true' > eula.txt
if [ ! -f server.properties ]; then
  printf 'online-mode=false\nmotd=Redstone Server\nmax-players=10\nenable-command-block=true\nview-distance=10\nsimulation-distance=10\n' > server.properties
fi

# 5. systemd 常驻 + 开机自启
cat > /etc/systemd/system/mc.service <<'EOF'
[Unit]
Description=Minecraft 26.2 Fabric Server
After=network.target

[Service]
WorkingDirectory=/opt/mc26
ExecStart=/usr/bin/java -Xmx2G -Xms1G -jar server.jar nogui
Restart=always
RestartSec=15

[Install]
WantedBy=multi-user.target
EOF
systemctl daemon-reload
systemctl enable --now mc >/dev/null 2>&1
sleep 25
echo "state: $(systemctl is-active mc)"
echo '--- log tail ---'
tail -40 /opt/mc26/logs/latest.log 2>/dev/null || echo '(no log yet)'
