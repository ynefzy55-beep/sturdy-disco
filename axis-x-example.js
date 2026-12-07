// Function node preserved from the original project document (X-axis path).
// It expects msg.payload to be an object that already contains the field "x".
msg.payload = msg.payload.x;
return msg;
