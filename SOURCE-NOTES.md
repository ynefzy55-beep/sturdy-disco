# Source notes

- The firmware, the payload format and the observed uplink come from the project document and the working sketch of the project.
- The firmware in this repository is that sketch with only two changes: the DevEUI and the AppKey are replaced by zero placeholders, and a header comment was added.
- An earlier revision of this repository contained a sketch with a real DevEUI and AppKey. The earlier notes described the key as zero-filled, which was not correct. That key is compromised and must be regenerated in ChirpStack.
- The decoder `chirpstack/codec/decodeUplink.js` implements the 8-byte payload described in the project report and adds FPort and length checks.
- The Node-RED function `axis-x-example.js` is the snippet from the project document. `extract-uplink-example.js` is an example written for the ChirpStack v4 MQTT uplink event and is not an export of the running flow.
- `raspberry-pi/deployment-commands.md` is a reference procedure; the original deployment may differ (the report mentions Docker-managed services).
- No Node-RED flow export, wiring diagram or accuracy test result is included, and none has been invented.
