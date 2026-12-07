# Gateway and server setup on the Raspberry Pi (reference procedure)

Reference steps for a Raspberry Pi 400 with a Waveshare SX1302 LoRaWAN Gateway HAT, Raspberry Pi OS (Debian trixie, 64-bit). The original deployment described in the project report uses Docker-managed services and may differ. Replace `<PI_IP>` and use your own user and passwords; do not publish them.

## 1. Gateway

Mount the 868 MHz antenna before powering the HAT.

```bash
sudo raspi-config                      # Interface Options: enable SPI and I2C, then reboot
ls /dev/spidev*                        # expect /dev/spidev0.0
sudo apt update && sudo apt install -y git build-essential
git clone https://github.com/Lora-net/sx1302_hal.git ~/sx1302_hal
cd ~/sx1302_hal && make
```

On recent Raspberry Pi OS the sysfs GPIO used by `tools/reset_lgw.sh` no longer works (errors "cannot create /sys/class/gpio/..."). Replace the script by a `pinctrl` version (pins reset 23, power-enable 18, SX1261 reset 22, ADC reset 13), then copy it next to `chip_id` and `lora_pkt_fwd`:

```bash
cd ~/sx1302_hal/tools
cat > reset_lgw.sh << 'EOS'
#!/bin/sh
SX1302_RESET_PIN=23
SX1302_POWER_EN_PIN=18
SX1261_RESET_PIN=22
AD5338R_RESET_PIN=13
case "$1" in
start)
    pinctrl set $SX1302_POWER_EN_PIN op dh; sleep 0.1
    pinctrl set $SX1302_RESET_PIN op dh; sleep 0.1
    pinctrl set $SX1302_RESET_PIN op dl; sleep 0.1
    pinctrl set $SX1261_RESET_PIN op dl; sleep 0.1
    pinctrl set $SX1261_RESET_PIN op dh; sleep 0.1
    pinctrl set $AD5338R_RESET_PIN op dh; sleep 0.1
    pinctrl set $AD5338R_RESET_PIN op dl; sleep 0.1
    ;;
stop)
    pinctrl set $SX1302_RESET_PIN op dh; sleep 0.1
    pinctrl set $SX1302_RESET_PIN op dl; sleep 0.1
    pinctrl set $SX1302_POWER_EN_PIN op dl; sleep 0.1
    ;;
esac
exit 0
EOS
chmod +x reset_lgw.sh
cp reset_lgw.sh ../util_chip_id/ && cp reset_lgw.sh ../packet_forwarder/
cd ~/sx1302_hal/util_chip_id && sudo ./chip_id    # prints "concentrator EUI: 0x..." = Gateway EUI
```

Configure the EU868 packet forwarder:

```bash
cd ~/sx1302_hal/packet_forwarder
cp global_conf.json.sx1250.EU868 global_conf.json
sed -i 's/"server_address": *"[^"]*"/"server_address": "127.0.0.1"/' global_conf.json
sed -i 's/"serv_port_up": *[0-9]*/"serv_port_up": 1700/' global_conf.json
sed -i 's/"serv_port_down": *[0-9]*/"serv_port_down": 1700/' global_conf.json
sed -i 's/"gateway_ID": *"[^"]*"/"gateway_ID": "<GATEWAY_EUI_UPPERCASE>"/' global_conf.json
```

Run it as a service so it survives a closed SSH session:

```bash
sudo tee /etc/systemd/system/lora-pkt-fwd.service > /dev/null << 'EOS'
[Unit]
Description=SX1302 packet forwarder
After=network-online.target chirpstack-gateway-bridge.service
Wants=network-online.target

[Service]
Type=simple
WorkingDirectory=/home/<USER>/sx1302_hal/packet_forwarder
ExecStart=/usr/bin/stdbuf -oL /home/<USER>/sx1302_hal/packet_forwarder/lora_pkt_fwd -c global_conf.json
Restart=always
RestartSec=5

[Install]
WantedBy=multi-user.target
EOS
sudo systemctl daemon-reload && sudo systemctl enable --now lora-pkt-fwd
sudo journalctl -u lora-pkt-fwd -n 20 --no-pager   # look for "concentrator started"
```

## 2. ChirpStack v4, Mosquitto, Redis, PostgreSQL

```bash
sudo apt install -y apt-transport-https dirmngr gpg curl mosquitto mosquitto-clients redis-server redis-tools postgresql
sudo -u postgres psql -c "CREATE ROLE chirpstack WITH LOGIN PASSWORD '<DB_PASSWORD>';"
sudo -u postgres psql -c "CREATE DATABASE chirpstack WITH OWNER chirpstack;"
sudo -u postgres psql -d chirpstack -c "CREATE EXTENSION pg_trgm;"
curl -fsSL "https://keyserver.ubuntu.com/pks/lookup?op=get&search=0x1CE2AFD36DBCCA00" | sudo gpg --dearmor -o /usr/share/keyrings/chirpstack.gpg
echo "deb [signed-by=/usr/share/keyrings/chirpstack.gpg] https://artifacts.chirpstack.io/packages/4.x/deb stable main" | sudo tee /etc/apt/sources.list.d/chirpstack.list
sudo apt update && sudo apt install -y chirpstack chirpstack-gateway-bridge
```

The package default database settings use user `chirpstack` and database `chirpstack`. If you choose another password, edit `/etc/chirpstack/chirpstack.toml` accordingly.

The Gateway Bridge topics must carry the same prefix as the ChirpStack region (`topic_prefix = "eu868"`). In `/etc/chirpstack-gateway-bridge/chirpstack-gateway-bridge.toml`, the `event_topic_template` and `command_topic_template` (and `state_topic_template` if present) must start with `eu868/gateway/`:

```bash
sudo sed -i '/topic_template/ s|"gateway/|"eu868/gateway/|' /etc/chirpstack-gateway-bridge/chirpstack-gateway-bridge.toml
sudo systemctl enable --now chirpstack-gateway-bridge chirpstack
```

Web interface: `http://<PI_IP>:8080` (default login `admin` / `admin`: change it immediately).

## 3. Node-RED

```bash
bash <(curl -sL https://raw.githubusercontent.com/node-red/linux-installers/master/deb/update-nodejs-and-nodered)
sudo systemctl enable --now nodered
```
Then install the palette `@flowfuse/node-red-dashboard`. Editor: `http://<PI_IP>:1880`, dashboard: `http://<PI_IP>:1880/dashboard`.
