const assert = require("node:assert/strict");
const { WebSocketServer } = require("../server/node_modules/ws");
const server = new WebSocketServer({host: "127.0.0.1", port: 0, path: "/"});
let attempt = 0;
server.on("listening", () => console.log(server.address().port));
server.on("connection", (socket) => {
  const revision = ++attempt;
  const send = (event, payload) => socket.send(JSON.stringify({
    protocolVersion: 1, event, payload, revision, timestamp: Date.now(), requestId: "",
  }));
  send("session", {role: "Normal", name: "Observer"});
  send("snapshot", {calls: {}, units: {}});
  socket.once("message", (bytes) => {
    const message = JSON.parse(bytes);
    assert.equal(message.event, "hello");
    assert.equal(message.payload.name, "Fixture observer");
    socket.ping();
    socket.once("pong", () => {
      setTimeout(() => {
        if (revision === 1) socket.send("{malformed");
        else socket.close(1000,"unshareable close message");
      }, 300);
    });
  });
});
