# IoT-Based ECG and Motion Monitoring System Using LoRaWAN

**Project:** ECG and Motion Monitoring over LoRaWAN  
**Primary project contact:** Yassine Nefzi  
**Contributors named in the original project document:** Yassine Nefzi, Souhayl Massoudi, Raed Nouioui

## 1. Overview

This project implements an IoT monitoring system that combines ECG signal acquisition and motion sensing with long-range LoRaWAN communication. The embedded platform is a LILYGO T3-S3 board with an SX1262 radio module. An AD8232 module is used for ECG signal acquisition, while an MPU6050 measures acceleration on three axes.

The device sends compact sensor uplinks to a ChirpStack LoRaWAN network server. The payload is decoded into structured values and made available through MQTT for processing and visualization in Node-RED.

## 2. System architecture

```text
AD8232 ECG sensor ─┐
                   ├─> LILYGO T3-S3 / ESP32 + SX1262
MPU6050 motion ────┘                 |
                                    | LoRaWAN OTAA (EU868)
                                    v
                              LoRaWAN Gateway
                                    |
                                    v
                                ChirpStack
                                    |
                             JavaScript decoder
                                    |
                                   MQTT
                                    |
                                    v
                              Node-RED
                                    |
                             Monitoring dashboard
```

The original project notes identify a Raspberry Pi environment for the gateway/server services and also mention Node-RED. Confirm the actual deployment host before publishing network addresses or deployment-specific settings.

## 3. Hardware

- LILYGO T3-S3 with ESP32-S3 and SX1262 LoRa transceiver
- AD8232 ECG sensor module
- MPU6050 accelerometer and gyroscope module
- OLED display (SSD1306, 128 × 64)
- ECG electrodes and connecting leads
- LoRaWAN gateway based on an SX1302 concentrator (as described in the project notes)

## 4. Software and technologies

- C++ / Arduino framework
- Arduino IDE
- RadioLib 7.7.x
- Adafruit GFX Library
- Adafruit SSD1306 Library
- ChirpStack
- LoRaWAN 1.0.4, OTAA, EU868
- MQTT
- Node-RED
- FlowFuse Dashboard 2.0
- Raspberry Pi and Docker-based services (deployment notes)

## 5. Firmware behaviour

The ESP32 firmware:
- Acquires the ECG analogue signal on the configured ADC input.
- Displays the ECG waveform locally on the OLED.
- Reads MPU6050 acceleration data.
- Detects movement using a configurable threshold and hold time.
- Joins the LoRaWAN network using OTAA.
- Sends an 8-byte uplink approximately every 15 seconds.
- Applies a minimum 5-second interval between movement-triggered alerts.

LoRaWAN is used for compact telemetry, not continuous ECG waveform streaming. The ECG waveform is displayed locally on the OLED; the remote dashboard is intended for BPM and motion-related telemetry.

## 6. Uplink payload format

**FPort:** 1  
**Payload length:** 8 bytes

| Byte offset | Field | Encoding |
|---|---|---|
| 0 | BPM | Unsigned 8-bit integer |
| 1–2 | X acceleration | Signed 16-bit, big-endian, mg |
| 3–4 | Y acceleration | Signed 16-bit, big-endian, mg |
| 5–6 | Z acceleration | Signed 16-bit, big-endian, mg |
| 7 | Movement flag | 0 = false, 1 = true |

The ChirpStack decoder validates the FPort and payload length before decoding the values.

## 7. ChirpStack and MQTT

The JavaScript decoder is provided at `chirpstack/codec/decodeUplink.js`. It converts the binary uplink into the following fields:

- `bpm`
- `x_mg`
- `y_mg`
- `z_mg`
- `movement`

The decoded data can then be forwarded through MQTT to Node-RED.

## 8. Node-RED dashboard

The original project document identifies FlowFuse Dashboard 2.0 and confirms dashboard elements for:
- BPM gauge and BPM history
- X, Y and Z acceleration gauges

The source document contains only a short Function-node code example, not a complete Node-RED flow export. The supplied snippet is preserved in `node-red/functions/axis-x-example.js`. Add an exported Node-RED flow JSON from the actual running installation if you want the complete dashboard flow to be reproducible.

## 9. Development status documented in the source

The source document reports successful OTAA joining, uplink reception in ChirpStack, payload decoding, MQTT integration, and Node-RED dashboard visualization of the BPM and X/Y/Z values.

It also records further development opportunities around ECG/BPM signal quality and dashboard presentation of movement and device connectivity.

## 10. Further improvements

- Improve ECG signal quality and the robustness of heart-rate estimation.
- Enhance the presentation of motion events and movement status.
- Improve device connectivity visibility and monitoring.
- Refine dashboard usability and historical data visualization.

## 11. Repository structure

```text
IoT-ECG-LoRaWAN/
├── firmware/
│   └── esp32/
│       └── esp32_ecg_mpu_lorawan.ino
├── chirpstack/
│   ├── codec/
│   │   └── decodeUplink.js
│   └── README.md
├── node-red/
│   ├── README.md
│   └── functions/
│       └── axis-x-example.js
├── raspberry-pi/
│   └── deployment-commands.md
├── docs/
│   ├── payload-and-status.md
│   ├── hardware-and-wiring.md
│   └── test-observation.md
├── examples/
│   └── decoded-uplink-example.json
├── .gitignore
└── README.md
```

## 12. Safety and configuration notes

- Replace the placeholder JoinEUI, DevEUI and AppKey with the values configured in your own ChirpStack device.
- Never commit real AppKeys, API tokens, passwords, private keys, or credential exports.
- The ECG hardware and software are presented as an educational engineering prototype, not as a certified medical device or diagnostic system.
- Review local radio regulations and the applicable LoRaWAN regional parameters before deployment.

---

**Project documentation prepared from the supplied source material.**
