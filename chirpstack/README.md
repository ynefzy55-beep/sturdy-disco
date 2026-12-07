# ChirpStack configuration (v4)

## 1. Device profile (`noeud-sante` or any name)

- Region: **EU868**
- MAC version: **LoRaWAN 1.0.4**
- OTAA enabled, class A
- Codec tab: *JavaScript functions*, paste [codec/decodeUplink.js](codec/decodeUplink.js)

## 2. Application and device

1. Create an application.
2. Add a device: Device EUI (any 16 hex characters, or generate one), Join EUI `0000000000000000`, the device profile above.
3. OTAA keys tab: generate or enter the *Application key*. If the interface also shows a *Network key* field, use the same value.
4. Copy the Device EUI, the Join EUI and the Application key into the firmware (`devEUI`, `joinEUI`, `appKey`). They must match exactly.

The firmware passes the Application key as both `nwkKey` and `appKey` to RadioLib, which is the way a LoRaWAN 1.0.x device is configured with RadioLib 7.x.

## 3. Gateway

The SX1302 packet forwarder sends to the ChirpStack Gateway Bridge (UDP 1700 by default). Declare the gateway in ChirpStack with its Gateway EUI. The Gateway Bridge topic prefix must equal the region `topic_prefix` of ChirpStack (for example `eu868`), otherwise the gateway stays "never seen". See [../raspberry-pi/deployment-commands.md](../raspberry-pi/deployment-commands.md).

## 4. Checks

- The device *Events* tab shows a *join* and then *up* events with `bpm`, `x_mg`, `y_mg`, `z_mg`, `movement`.
- On the broker: `mosquitto_sub -h localhost -t "application/+/device/+/event/up" -v`
- If the join fails with "DevNonce has already been used", delete and recreate the device (a new Device EUI works), because the node keeps its DevNonce in flash and ChirpStack rejects a reused value.
