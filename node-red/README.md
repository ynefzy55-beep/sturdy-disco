# Node-RED dashboard

Node-RED with FlowFuse Dashboard 2.0 (`@flowfuse/node-red-dashboard`).

## Data source

An MQTT-in node subscribed to `application/+/device/+/event/up` (broker `localhost:1883`, output: parsed JSON). The decoded values are in `msg.payload.object`: `bpm`, `x_mg`, `y_mg`, `z_mg`, `movement`. Radio quality is in `msg.payload.rxInfo[0]` (`rssi`, `snr`).

## Dashboard elements documented in the project report

- BPM gauge and BPM history
- X, Y and Z acceleration gauges

## Files

- `functions/axis-x-example.js`: the original snippet from the project document.
- `functions/extract-uplink-example.js`: example Function node producing BPM, X, Y, Z, movement text and RSSI for the ChirpStack v4 event.

## Missing

The export of the running flow (Menu > Export > all flows) is not part of this repository yet. Add it as `node-red/flows.json` after removing credentials.
