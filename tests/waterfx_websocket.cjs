const assert = require("node:assert/strict");
const { execFileSync } = require("node:child_process");
const { randomUUID } = require("node:crypto");

function client(url) {
  const ws = new WebSocket(url), queue = [];
  let sequence = 0;
  ws.onmessage = ({data}) => queue.push(JSON.parse(data));
  return {
    close: () => ws.close(),
    send(payload) {
      const requestId = String(++sequence);
      ws.send(JSON.stringify({protocolVersion: 1, event: "waterfx.sync", requestId, revision: 0, payload}));
      return requestId;
    },
    async read(event, requestId) {
      const deadline = Date.now() + 4500;
      while (Date.now() < deadline) {
        const index = queue.findIndex(m => m.event === event && (!requestId || m.requestId === requestId));
        if (index >= 0) return queue.splice(index, 1)[0].payload;
        const failed = queue.find(m => m.event === "waterfx.error" || m.event === "error");
        assert(!failed, failed?.payload?.code || "MFC rejected a fixture message");
        if (ws.readyState === WebSocket.CLOSED) break;
        await new Promise(resolve => setTimeout(resolve, 20));
      }
      throw new Error("No " + event + " received");
    },
  };
}

async function verify(url, fixture, mode) {
  const frames = JSON.parse(execFileSync(fixture, [mode], {encoding: "utf8"}));
  const scope = `waterfx-fixture-${randomUUID()}.invalid:7777`;
  const join = frames.find(frame => frame.action === "join");
  const [equipped, flowing, stopped, off] = frames.filter(frame => frame.action === "state");
  const publisher = client(url);
  let receiver = client(url);
  async function ready(c, player) {
    const session = await c.read("session");
    assert.equal(session.apparatusSyncVersion, 1);
    await c.read("snapshot");
    const rid = c.send({...join, scope, player});
    return c.read("waterfx.snapshot", rid);
  }
  async function exchange(state) {
    publisher.send(state);
    const received = await receiver.read("waterfx.state");
    const {action, ...expected} = state;
    const {player, session, ...actual} = received;
    assert.equal(player, 61);
    assert.deepEqual(actual, expected);
    return session;
  }
  try {
    await ready(publisher, 61);
    assert.deepEqual((await ready(receiver, 62)).states, []);
    const session = await exchange(equipped);
    await exchange(flowing);
    receiver.close();
    receiver = client(url);
    const {states} = await ready(receiver, 63);
    assert.equal(states.length, 1);
    assert.equal(states[0].session, session);
    assert.equal(states[0].flow, true);
    assert.deepEqual(states[0].mount, flowing.mount);
    await exchange(stopped);
    await exchange(off);
    publisher.close();
    const removed = await receiver.read("waterfx.remove");
    assert.equal(removed.session, session);
    console.log(mode + ": equip, flow, late snapshot, close, unequip and disconnect delivered");
  } finally {
    publisher.close();
    receiver.close();
  }
}

async function main() {
  const [url, fixture] = process.argv.slice(2);
  assert(url && fixture, "Usage: node waterfx_websocket.cjs <WebSocket URL> <x86 fixture>");
  await verify(url, fixture, "manguera");
  await verify(url, fixture, "waterfx");
}
main().catch(error => {
  console.error(error.message);
  process.exitCode = 1;
});
