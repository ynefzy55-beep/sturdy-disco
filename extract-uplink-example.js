// EXAMPLE Function node (6 outputs) for the ChirpStack v4 MQTT uplink event
// topic: application/<application_id>/device/<dev_eui>/event/up  (MQTT node, JSON output)
// "object" holds the values returned by chirpstack/codec/decodeUplink.js.
// Adapt it to your own flow: this is not an export of the running installation.
const up = msg.payload;
const m = up.object;
if (!m) { return null; }          // uplink without decoded data (decoder error)
const rx = (up.rxInfo && up.rxInfo[0]) || {};
return [
  { payload: m.bpm },
  { payload: m.x_mg },
  { payload: m.y_mg },
  { payload: m.z_mg },
  { payload: m.movement ? "MOUVEMENT" : "STABLE" },
  { payload: rx.rssi }
];
