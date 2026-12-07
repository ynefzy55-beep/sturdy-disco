# Hardware and wiring (as configured in the firmware)

| Function | T3-S3 pin |
|---|---|
| LoRa SX1262: SCK / MISO / MOSI | 5 / 3 / 6 |
| LoRa SX1262: CS / RST / DIO1 / BUSY | 7 / 8 / 33 / 34 |
| OLED SSD1306 (I2C, address 0x3C): SDA / SCL | 18 / 17 |
| MPU6050 (second I2C bus, address 0x68): SDA / SCL | 40 / 41 |
| AD8232 analogue output | GPIO 1 (ADC) |

Notes:
- Power the AD8232 and the MPU6050 from 3.3 V. Every GPIO of the ESP32-S3 accepts 3.3 V maximum.
- The 868 MHz antenna must be attached before any transmission.
- ECG signal quality depends on electrode placement and skin contact.
- A wiring diagram is not included yet.
