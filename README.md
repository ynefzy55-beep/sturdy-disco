# IoT-Based ECG and Motion Monitoring System Using LoRaWAN

Educational IoT prototype: ECG-based heart-rate estimation and motion detection on a LILYGO T3-S3 board, sent over LoRaWAN (EU868, OTAA) to ChirpStack, forwarded by MQTT and shown in a Node-RED dashboard.

**Primary contact:** Yassine Nefzi  
**Contributors named in the original project document:** Yassine Nefzi, Souhayl Massoudi, Raed Nouioui

> Educational prototype. Not a medical device: do not use it for diagnosis, treatment decisions or emergency monitoring.

## 1. Architecture

```text
AD8232 (ECG) ──┐
               ├─> LILYGO T3-S3 (ESP32-S3 + SX1262) ── LoRaWAN OTAA, EU868 ──> SX1302 gateway
MPU6050 ───────┘                                                                    │
                                                                      packet forwarder (UDP)
                                                                                    │
                                                                      ChirpStack (decoder) ── MQTT ──> Node-RED dashboard
```

## 2. Hardware

- LILYGO T3-S3 (ESP32-S3, SX1262)
- AD8232 ECG module and electrodes
- MPU6050 accelerometer/gyroscope
- SSD1306 OLED 128x64 (I2C)
- SX1302-based LoRaWAN gateway (868 MHz antenna) with a Raspberry Pi

Pin assignment: see [docs/hardware-and-wiring.md](docs/hardware-and-wiring.md).

## 3. Software

- Arduino IDE, board **ESP32S3 Dev Module**, *USB CDC On Boot* = Enabled
- Libraries: Adafruit GFX, Adafruit SSD1306 (with Adafruit BusIO), **RadioLib 7.7.x** (select the 7.x version in the Library Manager; RadioLib 8.x uses a different API)
- ChirpStack v4, LoRaWAN 1.0.4, OTAA, EU868
- Mosquitto (MQTT), Node-RED with FlowFuse Dashboard 2.0

## 4. Repository structure

```text
├── firmware/esp32_ecg_mpu_lorawan/esp32_ecg_mpu_lorawan.ino   ESP32 firmware
├── chirpstack/
│   ├── codec/decodeUplink.js                                   payload decoder
│   └── README.md                                               device profile / application / device
├── node-red/
│   ├── README.md
│   └── functions/                                              Function-node examples
├── raspberry-pi/deployment-commands.md                         gateway + ChirpStack setup notes
├── docs/                                                       payload, wiring, test observation
├── examples/decoded-uplink-example.json
├── Project-Report.pdf
└── LICENSE
```

## 5. Quick start

1. Create the device in ChirpStack ([chirpstack/README.md](chirpstack/README.md)) and paste the codec from `chirpstack/codec/decodeUplink.js` into its device profile.
2. In the firmware, set `devEUI` and `appKey` to the values of that device (the repository contains zero placeholders only).
3. Install the libraries, select the board, upload, and open the Serial Monitor at 115200 baud.
4. With the antenna attached and the gateway online, the Serial Monitor shows `JOIN / SESSION LoRaWAN OK`, then `UP #n ...` lines. The decoded values appear in the ChirpStack device *Events* tab and on MQTT.

## 6. Firmware behaviour

- Samples the AD8232 output at 250 Hz in a dedicated task (core 0), averages by 4 and shows the waveform on the OLED.
- Estimates BPM from the ECG peaks (threshold on the displayed waveform, 40 to 200 BPM accepted).
- Reads the MPU6050 at 20 Hz and flags movement when the summed change of the three axes exceeds a threshold; the flag is held for 600 ms.
- Joins the network with OTAA (retry every 30 s) and keeps the nonces in flash (`Preferences`).
- Sends an 8-byte uplink on FPort 1 every 15 s, plus a movement-triggered uplink with a minimum 5 s spacing.
- Fixed data rate DR5 (SF7 / 125 kHz), ADR off.

LoRaWAN carries compact telemetry only. The ECG waveform is shown locally on the OLED, not streamed.

## 7. Uplink payload (FPort 1, 8 bytes)

| Byte | Field | Encoding |
|---|---|---|
| 0 | BPM | uint8 |
| 1-2 | X acceleration | int16, big-endian, mg |
| 3-4 | Y acceleration | int16, big-endian, mg |
| 5-6 | Z acceleration | int16, big-endian, mg |
| 7 | Movement | 0 = no, 1 = yes |

Decoded fields: `bpm`, `x_mg`, `y_mg`, `z_mg`, `movement`. The decoder rejects an FPort other than 1 and a length other than 8. Details: [docs/payload-and-status.md](docs/payload-and-status.md).

## 8. Documented status

The project report ([Project-Report.pdf](Project-Report.pdf)) documents a successful OTAA join, uplinks received and decoded in ChirpStack, MQTT forwarding, and a Node-RED dashboard with BPM and X/Y/Z gauges. One captured uplink is described in [docs/test-observation.md](docs/test-observation.md).

Not included in this repository: a complete Node-RED flow export, a wiring diagram, and validated heart-rate accuracy results. The BPM value in the captured example is 0.

## 9. Limitations and future work

- BPM estimation depends on electrode placement, motion and noise; it is not validated against a reference device.
- The movement flag is a simple threshold (accelerometer range +-2 g); it does not distinguish a fall from a gesture.
- Add device connectivity monitoring (offline detection) and historical views to the dashboard.
- Export and add the Node-RED flow of the running installation.

## 10. Security

- The repository contains **no real key**. Set `devEUI` and `appKey` locally and never commit them.
- A previous AppKey was published in an earlier revision of this repository and in a chat. It must be considered compromised: regenerate the key in ChirpStack and do not reuse the old one.
- Change the default ChirpStack `admin` password.

## 11. License

MIT, see [LICENSE](LICENSE). Contributor attribution and licensing should be confirmed by all contributors.
