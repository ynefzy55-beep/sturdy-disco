# Payload and status

## Uplink (FPort 1, 8 bytes)

| Byte | Field | Encoding | Source in firmware |
|---|---|---|---|
| 0 | BPM | uint8, 0 when no beat detected | `bpm`, rounded and limited to 0-255 |
| 1-2 | X | int16 big-endian, mg | `AcX * 1000 / 16384` |
| 3-4 | Y | int16 big-endian, mg | `AcY * 1000 / 16384` |
| 5-6 | Z | int16 big-endian, mg | `AcZ * 1000 / 16384` |
| 7 | Movement | 1 when movement is flagged, else 0 | threshold 2500 raw (about 0.15 g), hold 600 ms |

## Timing

- Periodic uplink every 15 s (`TX_PERIOD_MS`).
- Movement-triggered uplink at the start of a movement, minimum 5 s after the previous uplink (`TX_ALERT_MIN_MS`).
- Join retry every 30 s (`JOIN_RETRY_MS`); fixed DR5 (SF7 / 125 kHz).

## Example

Payload `00 FC 31 FF D1 FE FF 00` decodes to BPM 0, X -975 mg, Y -47 mg, Z -257 mg, movement false (see [../examples/decoded-uplink-example.json](../examples/decoded-uplink-example.json)).

## Status values on the OLED

`LR?` radio/network not ready, antenna icon when joined (waves right after a transmission), `STILL` / `MOVE!` movement state, `MPU?` accelerometer not detected.
