// ChirpStack v4 - payload codec (JavaScript functions)
// FPort 1, 8 bytes: [0] BPM | [1-2] X mg | [3-4] Y mg | [5-6] Z mg | [7] movement
function decodeUplink(input) {
  if (input.fPort !== 1) {
    return { errors: ["Unexpected FPort: " + input.fPort + " (expected 1)"] };
  }
  if (input.bytes.length !== 8) {
    return { errors: ["Unexpected payload length: " + input.bytes.length + " (expected 8)"] };
  }
  var b = input.bytes;
  function s16(high, low) {
    var v = (high << 8) | low;
    return v > 32767 ? v - 65536 : v;
  }
  return {
    data: {
      bpm: b[0],
      x_mg: s16(b[1], b[2]),
      y_mg: s16(b[3], b[4]),
      z_mg: s16(b[5], b[6]),
      movement: b[7] === 1
    }
  };
}
