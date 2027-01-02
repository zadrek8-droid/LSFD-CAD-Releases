const assert = require("node:assert/strict");
const {spawn} = require("node:child_process");
const {generateKeyPairSync, randomBytes, randomUUID, sign} = require("node:crypto");
const {memberPassInput} = require("../dist/member-pass");
const {once} = require("node:events");
const fs = require("node:fs");
const net = require("node:net");
const os = require("node:os");
const path = require("node:path");
const {test} = require("node:test");
const {DatabaseSync} = require("node:sqlite");
const WebSocket = require("ws");

const wait = (ms) => new Promise(resolve => setTimeout(resolve, ms));
async function freePort() {
  const server = net.createServer().listen(0, "127.0.0.1");
  await once(server, "listening");
  const port = server.address().port;
  await new Promise(resolve => server.close(resolve));
  return port;
}

function client(url, headers, t) {
  const ws = new WebSocket(url, {headers, handshakeTimeout: 3000});
  t.after(() => ws.terminate());
  const messages = [];
  let http = 0;
  ws.on("upgrade", response => { http = response.statusCode; });
  let revision = 0;
  let sequence = 0;
  let error;
  ws.on("message", message => messages.push(JSON.parse(message)));
  ws.on("error", value => { error = value; });
  async function next(event, id) {
    const until = Date.now() + 4000;
    do {
      if (error) throw error;
      const index = messages.findIndex(message => message.event === event && (!id || message.requestId === id));
      if (index >= 0) {
        const [message] = messages.splice(index, 1);
        assert.equal(message.protocolVersion, 1);
        revision = Math.max(revision, message.revision);
        return message;
      }
      await wait(10);
    } while (Date.now() < until);
    assert.fail("Missing event " + event);
  }
  function fire(event, payload) {
    const requestId = String(++sequence);
    ws.send(JSON.stringify({event, payload, revision, requestId, protocolVersion: 1}));
    return requestId;
  }
  function send(event, payload, response = "ack") {
    return next(response,fire(event,payload));
  }
  return {next, send, fire, http: () => http, has: event => messages.some(m => m.event === event), close: () => ws.terminate()};
}

test("production auth, one Dispatcher, two observers, resync and persistence", {timeout: 20000}, async t => {
  const server = path.join(__dirname, "..");
  const work = fs.mkdtempSync(path.join(os.tmpdir(), "lsfd-sync-"));
  const database = path.join(work, "fixture.sqlite");
  const token = randomBytes(32).toString("hex");
  const pin = String(randomBytes(4).readUInt32BE()).padStart(8,"0");
  const port = await freePort();
  const keys = generateKeyPairSync("ed25519");
  const passId = randomUUID();
  const timestamp = Math.floor(Date.now() / 1000);
  const makePass = (id, expiration) => {
    const payload = id + "." + expiration;
    return "mfc1." + payload + "." +
      sign(null, memberPassInput(payload), keys.privateKey).toString("base64url");
  };
  const memberId = randomUUID();
  const memberPass = makePass(memberId, timestamp + 600);
  const newMemberPass = makePass(randomUUID(), timestamp + 600);
  const expiredPass = makePass(randomUUID(), timestamp - 60);
  const revoked = makePass(passId, timestamp + 600);
  const altered = memberPass.replace(/[0-9]{10}\./, (field) => (Number(field.slice(0, -1)) + 1) + ".");
  for (const folder of ["config", "migrations"])
    fs.cpSync(path.join(server, folder), path.join(work, folder), {recursive: true});
  const base = new DatabaseSync(database);
  for (const file of ["001.sql", "002.sql"])
    base.exec(fs.readFileSync(path.join(work, "migrations", file), "utf8"));
  const config = key => JSON.parse(fs.readFileSync(path.join(work, "config", key + ".json")));
  const legacy = {...config("settings"), units:config("apparatus"), types:config("incident_types"),
    templates:config("dispatch_templates"), cards:config("run_cards"), statuses:config("statuses"),
    locations:config("locations"), people:{}, calls:{}};
  delete legacy.types.GSW;
  delete legacy.cards.GSW;
  legacy.locations.areas = ["Ganton", "Custom fixture area"];
  base.prepare("INSERT INTO state VALUES(1,?,?)").run(0, JSON.stringify(legacy));
  base.close();
  const processEnv = {
    ...process.env, HOST: "127.0.0.1", PORT: String(port), NODE_ENV: "production",
    DATABASE_PATH: database, CAD_ACCESS_TOKEN: token, DISPATCHER_PIN: pin, SARP_API_TOKEN: "",
    CAD_MDT_ASSIGNMENTS: memberId + "=E11",
    CAD_MEMBER_PASSES_ENABLED: "true", CAD_REVOKED_MEMBER_PASSES: passId,
    CAD_MEMBER_PUBLIC_KEY: keys.publicKey.export({type:"spki", format:"der"}).toString("base64"),
  };
  const processServer = spawn(process.execPath, [path.join(server, "dist/server.js")],
    {cwd: work, env: processEnv, stdio: ["ignore","pipe","pipe"]});
  t.after(async () => {
    if (processServer.exitCode === null && processServer.signalCode === null) {
      const stopped = once(processServer, "exit");
      processServer.kill();
      await stopped;
    }
    fs.rmSync(work, {recursive: true, force: true});
  });
  await Promise.race([
    once(processServer.stdout, "data"),
    once(processServer, "exit").then(() => assert.fail("Server fixture exited")),
  ]);

  const url = "ws://127.0.0.1:" + port + "/";
  const healthResponse = await fetch("http://127.0.0.1:" + port + "/health");
  const health = await healthResponse.json();
  assert.equal(health.protocolVersion, 1);
  assert.equal(health.version, require("../package.json").version);
  for (const headers of ["invalid", expiredPass, revoked, altered].map(
    pass => ({Authorization: "Bearer " + pass})
  )) {
    const ws = new WebSocket(url, {headers});
    const [error] = await once(ws, "error");
    assert.match(error.message, /401/);
  }
  const headers = {Authorization: "Bearer " + token};
  const dispatcher = client(url, headers, t);
  const memberHeaders = {Authorization: "Bearer " + memberPass};
  const first = client(url, memberHeaders, t);
  const second = client(url, {Authorization: "Bearer " + newMemberPass}, t);
  const members = [dispatcher, first, second];
  const snapshots = await Promise.all(members.map(peer => peer.next("snapshot")));
  assert.deepEqual(snapshots[0].payload, snapshots[1].payload);
  assert.deepEqual(snapshots[1].payload, snapshots[2].payload);
  const memberSession = (await first.next("session")).payload;
  assert.equal(memberSession.role, "Normal");
  assert.equal(memberSession.mdtUnit, "E11");
  assert.equal(memberSession.apparatusSyncVersion,1);
  const newMemberSession = (await second.next("session")).payload;
  assert.equal(newMemberSession.role, "Normal");
  assert.equal(newMemberSession.mdtUnit, "");
  const observer = client(url, {}, t);
  const publicSession = await observer.next("session");
  assert.equal(observer.http(),101);
  assert.equal(publicSession.payload.role,"Observer");
  assert.equal(publicSession.payload.apparatusSyncVersion,1);
  assert.equal(publicSession.payload.apparatusDriveVersion,1);
  assert.equal(publicSession.payload.sarpDiagnostics,false);
  assert.equal(publicSession.payload.clientTelemetry,false);
  assert.equal(publicSession.revision,0);
  const observerSnapshot = (await observer.next("snapshot")).payload;
  for (const key of ["calls","units","people","groups","templates","types","cards"])
    assert.deepEqual(observerSnapshot[key],{});
  for (const [op,payload] of [["login",{pin}],["sarpStatus",{}],["audit",{}],
     ["status",{}],["mdtAck",{}],["iriRadio",{}],["radioStatus",{}],["apparatus",{}]]) {
    assert.equal((await observer.send(op,payload,"error")).payload.message,"Observer access is read only");
  }
  const hoseA = client(url, {}, t);
  const hoseB = client(url, {}, t);
  const lateHose = client(url, {}, t);
  for (const hose of [hoseA, hoseB, lateHose]) {
    assert.equal((await hose.next("session")).payload.waterfxVersion, 1);
    assert.equal(hose.http(), 101);
    await hose.next("snapshot");
  }
  const water = (peer, action, data, event) =>
    peer.send("waterfx.sync", {action, ...data}, "waterfx." + event);
  const waterJoin = (peer, player, scope = "waterfx-fixture.example:7777") =>
    water(peer, "join", {scope, player}, "snapshot");
  const a = (await waterJoin(hoseA, 21)).payload;
  const b = (await waterJoin(hoseB, 22)).payload;
  assert.notEqual(a.session, b.session);
  assert.deepEqual(a.states, []);
  const waterState = (peer, sequence, patch = {}) => peer.fire("waterfx.sync", {
    action: "state", sequence, equipped: true, mode: "manual", flow: false,
    continuous: false, yaw: 0, pitch: 0, spread: 2, speed: 23,
    mount: {position:[0, .1, -.06], rotation:[0, -11, -30], scale:1.3},
    ...patch,
  });
  waterState(hoseA, 1);
  waterState(hoseB, 1, {mode:"gamemode"});
  assert.equal((await hoseB.next("waterfx.state")).payload.session, a.session);
  assert.equal((await hoseA.next("waterfx.state")).payload.session, b.session);
  waterState(hoseA, 2, {flow:true, continuous:true, yaw:20, pitch:-12, spread:41, speed:28});
  const aimed = (await hoseB.next("waterfx.state")).payload;
  assert.deepEqual([aimed.flow, aimed.continuous, aimed.yaw, aimed.pitch, aimed.spread, aimed.speed],
    [true, true, 20, -12, 41, 28]);
  waterState(hoseB, 2, {mode:"gamemode", flow:true});
  assert.equal((await hoseA.next("waterfx.state")).payload.flow, true);
  waterState(hoseA, 1);
  const lateStates = (await waterJoin(lateHose, 23)).payload.states;
  assert.equal(lateStates.length, 2);
  assert.equal(lateStates.find(state => state.player === 21).sequence, 2);
  assert.equal(lateStates.find(state => state.player === 22).flow, true);
  waterState(hoseA, 3);
  assert.equal((await hoseB.next("waterfx.state")).payload.sequence, 3);
  assert.equal((await lateHose.next("waterfx.state")).payload.flow, false);
  waterState(hoseB, 3, {mode:"gamemode", equipped:false});
  assert.equal((await hoseA.next("waterfx.state")).payload.equipped, false);
  const busy = await water(lateHose, "join", {scope:"waterfx-fixture.example:7777", player:21}, "error");
  assert.equal(busy.payload.code, "slot_busy");
  const invalid = waterState(hoseA, 4, {yaw:90});
  assert.equal((await hoseA.next("waterfx.error",invalid)).payload.code, "invalid");
  hoseA.close();
  assert.equal((await hoseB.next("waterfx.remove")).payload.session, a.session);
  const replacement = (await waterJoin(lateHose, 21)).payload;
  assert.notEqual(replacement.session, a.session);
  assert.deepEqual(replacement.states, []);
  waterState(lateHose, 1, {flow:true});
  assert.equal((await hoseB.next("waterfx.state")).payload.session, replacement.session);
  assert.deepEqual((await waterJoin(lateHose, 21, "other-fixture.example:7777")).payload.states, []);
  assert.equal((await hoseB.next("waterfx.remove")).payload.session, replacement.session);
  assert.equal(observer.has("waterfx.state"), false);
  hoseB.close();
  lateHose.close();

  const sync = (peer,op,event,data={}) =>
    peer.send("apparatus.sync",{v:1,profile:"tiller-544-v131",vehicle:87,op,...data},"apparatus."+event);
  const scope = "fixture.example:7777";
  const watch = (peer,event="snapshot",extra={}) =>
    sync(peer,"watch",event,{position:[8,4,2],...extra});
  const join = peer => sync(peer,"join","snapshot",{scope});
  const publicPeer = client(url, {}, t);
  assert.equal((await publicPeer.next("session")).payload.role,"Observer");
  assert.equal(publicPeer.http(),101);
  await publicPeer.next("snapshot");
  await join(observer);
  await join(publicPeer);
  const initial = (await watch(observer)).payload;
  const epoch = initial.epoch;
  assert.equal((await watch(publicPeer,"error")).payload.code,"unverified");
  await watch(observer);
  assert.equal((await watch(publicPeer)).payload.epoch,epoch);
  observer.fire("apparatus.sync",{v:1,profile:"tiller-544-v131",vehicle:87,
    op:"drive",epoch,mode:true,angle:.24});
  assert.deepEqual((await publicPeer.next("apparatus.drive")).payload.drive,
    {mode:true,angle:.24,revision:1});

  const owner = (await sync(observer,"acquire","acquired",{epoch})).payload;
  assert.equal((await sync(publicPeer,"acquire","error",{epoch,playerId:42})).payload.code,"busy");
  for (const op of ["reset","update","release","renew"])
    assert.equal((await sync(publicPeer,op,"error",{epoch,lease:owner.lease})).payload.code,
      op === "reset" ? "busy" : "lease");
  await sync(observer,"renew","renewed",{epoch,lease:owner.lease});
  const update = (peer,seq,state,result="updated",extra={}) =>
    sync(peer,"update",result,{epoch,lease:owner.lease,seq,stationary:true,state,...extra});
  const supports = {...initial.state,supports:1,motion:true};
  assert.equal((await update(observer,1,{...supports,rotation:5},"error")).payload.code,"interlock");
  assert.equal((await update(observer,1,supports,"error",{stationary:false})).payload.code,"interlock");
  await update(observer,1,supports);
  let observed;
  do { observed = (await publicPeer.next("apparatus.state")).payload; }
  while (observed.state.supports !== 1);
  assert.equal(observed.state.rotation,0);
  const deployed = {...supports,rotation:7,returning:2};
  await update(observer,2,deployed);
  assert.equal((await update(observer,1,supports,"error")).payload.code,"sequence");
  assert.equal((await update(observer,3,{...deployed,elevation:80},"error")).payload.code,"range");
  do { observed = (await publicPeer.next("apparatus.state")).payload; }
  while (observed.state.rotation !== 7);
  assert.equal(observed.state.supports,1);
  assert.equal(observed.state.returning,2);
  assert.equal(observed.lease,undefined);

  await sync(observer,"release","released",{epoch,lease:owner.lease});
  const successor = (await sync(publicPeer,"acquire","acquired",{epoch})).payload;
  assert.notEqual(successor.lease,owner.lease);
  assert.equal(successor.state.rotation,7);
  assert.equal((await update(observer,3,supports,"error")).payload.code,"lease");
  await update(publicPeer,1,{...supports,rotation:8},"updated",{lease:successor.lease});
  await update(publicPeer,2,{...supports,rotation:7},"updated",{lease:successor.lease});
  await sync(publicPeer,"release","released",{epoch,lease:successor.lease});

  await join(dispatcher);
  await join(first);
  assert.equal((await watch(dispatcher,"error")).payload.code,"unverified");
  await watch(observer);
  assert.equal((await watch(dispatcher)).payload.epoch,epoch);
  assert.equal((await watch(first,"error")).payload.code,"unverified");
  await watch(dispatcher);
  assert.equal((await watch(first)).payload.epoch,epoch);
  const other = (await watch(first,"snapshot",{vehicle:88})).payload;
  assert.notEqual(other.epoch,epoch);
  const otherOwner = (await sync(first,"acquire","acquired",{vehicle:88,epoch:other.epoch})).payload;
  assert.equal(otherOwner.state.supports,0);
  assert.equal((await watch(first,"snapshot",{vehicle:88})).payload.state.supports,0);

  const late = client(url,memberHeaders,t);
  await late.next("session");
  await late.next("snapshot");
  await join(late);
  await watch(late,"error");
  await watch(dispatcher);
  assert.equal((await watch(late)).payload.state.rotation,7);
  const transient = client(url,memberHeaders,t);
  await transient.next("session");
  await transient.next("snapshot");
  await join(transient);
  await watch(transient,"error");
  await watch(first);
  await watch(transient);
  transient.close();

  const temporary = (await sync(late,"acquire","acquired",{vehicle:89,epoch:
    (await watch(late,"snapshot",{vehicle:89})).payload.epoch})).payload;
  await watch(first,"error",{vehicle:89});
  await watch(late,"snapshot",{vehicle:89});
  await watch(first,"snapshot",{vehicle:89});
  late.close();
  let releasedLease;
  do { releasedLease = (await first.next("apparatus.state")).payload; }
  while (releasedLease.vehicle !== 89 || releasedLease.busy);
  assert.equal(releasedLease.epoch,temporary.epoch);
  assert.ok((await sync(first,"acquire","acquired",{vehicle:89,epoch:temporary.epoch})).payload.lease);

  const reconnect = client(url,memberHeaders,t);
  await reconnect.next("session");
  await reconnect.next("snapshot");
  await join(reconnect);
  await watch(reconnect,"error");
  await watch(first);
  assert.equal((await watch(reconnect)).payload.state.rotation,7);
  reconnect.close();
  dispatcher.fire("apparatus.sync",{v:1,profile:"tiller-544-v131",vehicle:87,op:"reset",epoch});
  const reset = (await first.next("apparatus.reset")).payload;
  assert.equal(reset.state.supports,0);
  assert.notEqual(reset.epoch,epoch);
  assert.equal((await update(dispatcher,3,deployed,"error")).payload.code,"instance");
  assert.equal((await watch(first)).payload.state.rotation,0);
  // Ordinary CAD credential, no MDT assignment or additional PIN.
  const packet = {v:1,vehicle:407,unit:"dl:407",kind:"pump"};
  const run = (connection,op,event,data={}) =>
    connection.send("apparatus",{...packet,op,...data},"apparatus."+event);
  const initialPump=(await run(dispatcher,"bind","snapshot")).payload;
  const generation=initialPump.generation;
  assert.equal((await run(first,"bind","snapshot")).payload.generation,generation);
  const lease=(await run(dispatcher,"claim","granted",{generation})).payload.lease;
  await first.send("apparatus",{...packet,op:"claim",generation},"error");
  await dispatcher.send("apparatus",{...packet,op:"input",generation,lease,seq:1,key:"engage",value:42},"error");
  await run(dispatcher,"renew","renewed",{generation,lease,seq:2});
  assert.equal((await run(first,"watch","snapshot",{generation})).payload.state.water,1800);
  const another=await run(second,"bind","snapshot",{vehicle:408,unit:"dl:408"});
  assert.notEqual(another.payload.generation,generation);
  assert.match((await first.send("mdtStatus", {id:"RA11", status:"RAD"}, "error")).payload.message, /not authorized/);
  assert.match((await first.send("mdtStatus", {id:"E11", status:"DSP"}, "error")).payload.message, /assigned incident/);
  assert.match((await dispatcher.send("mdtStatus", {id:"E11", status:"RAD"}, "error")).payload.message, /not authorized/);
  const confirmed = await first.send("mdtStatus", {id:"E11", status:"AVI"});
  const mdtDeltas = await Promise.all(members.map(peer => peer.next("delta")));
  assert.ok(mdtDeltas.every(delta => delta.revision === confirmed.revision));
  const status = mdtDeltas[0].payload.changes.find(([table,id]) => table==="units" && id==="E11");
  assert.equal(status[2].status, "AVI");
  assert.match((await first.send("sarpStatus", {}, "error")).payload.message, /Dispatcher/);
  assert.equal(snapshots[0].payload.types.GSW.cat, "EMS");
  assert.ok(snapshots[0].payload.locations.areas.includes("Whetstone"));
  assert.ok(snapshots[0].payload.locations.areas.includes("Custom fixture area"));
  const batch = {version:"0.8", events:[{code:"audio_play", severity:"error", occurrences:3}]};
  await first.send("telemetry", batch);
  await first.send("telemetry", batch); // batch rate limit, same socket
  assert.match((await second.send("telemetry", {
    ...batch, events:[{...batch.events[0], text:"unexpected text"}]
  }, "error")).payload.message, /Invalid|Unrecognized/i);
  const payload = {type:"GSW", priority:1, address:"Fixture Avenue y Pershing Square", units:["RA11","E11"]};
  assert.match((await second.send("create", payload, "error")).payload.message, /Dispatcher/);
  await dispatcher.send("login", {pin});
  await dispatcher.send("sarpStatus", {});
  assert.equal((await dispatcher.next("sarpStatus")).payload.configuration, "disabled");
  await dispatcher.send("create", payload);
  const deltas = await Promise.all(members.map(peer => peer.next("delta")));
  observer.fire("resync",{});
  assert.deepEqual((await observer.next("snapshot")).payload,observerSnapshot);
  assert.equal(observer.has("delta"),false);
  assert.deepEqual(deltas[0].payload, deltas[1].payload);
  assert.deepEqual(deltas[1].payload, deltas[2].payload);
  const [change] = deltas[0].payload.changes.filter(entry => entry[0] === "calls");
  assert.ok(change);
  second.close();
  const reopened = client(url, memberHeaders, t);
  const restored = await reopened.next("snapshot");
  assert.equal(restored.revision, deltas[0].revision);
  assert.equal(restored.payload.calls[change[1]].address, payload.address);
  await reopened.send("resync", {});
  assert.deepEqual((await reopened.next("snapshot")).payload, restored.payload);
  assert.equal(restored.payload.calls[change[1]].area, "Los Santos");
  assert.equal(restored.payload.calls[change[1]].notes, "");
  assert.equal(restored.payload.calls[change[1]].point, null);
  const peers = [dispatcher, first, reopened];
  assert.match((await dispatcher.send("mdtAck", {id:change[1],unit:"E11"}, "error")).payload.message, /not authorized/);
  const ack = await first.send("mdtAck", {id:change[1],unit:"E11"});
  const receipt = await Promise.all(peers.map(peer => peer.next("delta")));
  assert.ok(receipt.every(delta => delta.revision === ack.revision));
  const [, , acknowledgedCall] = receipt[0].payload.changes.find(([table]) => table === "calls");
  assert.ok(acknowledgedCall.runs.find(run => run.unit === "E11").acknowledged > 0);
  assert.match((await first.send("mdtAck", {id:change[1],unit:"E11"}, "error")).payload.message, /already acknowledged/);
  const radio = {channel: 2, slot: 2, character: "Pat Smith"};
  const report = text => ({...radio, text});
  assert.equal((await reopened.next("session")).payload.radioStatus, true);
  await first.send("status", {id:"RA11", status:"TRN"}, "error");
  for (const text of ["RA11 esta disponible?", "RA11 dirijase al hospital",
                     "RA11 no en hospital", "RA11 y E11 en escena",
                     "RA11 regresando a estacion", "RA11 arribando al hospital"]) {
    const ignored = await first.send("radioStatus", report(text));
    assert.equal(ignored.revision, ack.revision);
  }
  await first.send("radioStatus", {...report("RA11 disponible"), status:"ONS"}, "error");
  const liveReport = report("Rescue 11 trasladando al hospital");
  const acknowledgements = await Promise.all([
    first.send("radioStatus", liveReport),
    reopened.send("radioStatus", {...liveReport, slot: 4}),
  ]);
  assert.ok(acknowledgements.every(response => response.revision === ack.revision + 1));
  const transport = await Promise.all(peers.map(peer => peer.next("delta")));
  assert.deepEqual(transport[0].payload, transport[2].payload);
  const updated = transport[0].payload.changes.find(([table]) => table === "units")[2];
  assert.equal(updated.status, "TRN");
  assert.ok(updated.time > restored.payload.units.RA11.time);
  await dispatcher.send("close", {id:change[1], notes:"", release:{E11:"AVI"}});
  const closure = await Promise.all([dispatcher, first, reopened].map(peer => peer.next("delta")));
  assert.deepEqual(closure[0].payload, closure[2].payload);
  const unit = closure[0].payload.changes.find(([table, key]) => table === "units" && key === "RA11")[2];
  assert.equal(unit.status, "TRN");
  assert.equal(unit.incident, "");
  const closed = closure[0].payload.changes.find(([table]) => table === "calls")[2];
  assert.deepEqual(closed.units, []);
  assert.equal(closed.runs[0].clear, closed.end);
  const hospital = await first.send("radioStatus", report("RA11 ya en hospital"));
  await Promise.all(peers.map(peer => peer.next("delta")));
  const replay = await reopened.send("radioStatus", liveReport);
  assert.equal(replay.revision, hospital.revision);
  await reopened.send("resync", {});
  const radioSnapshot = await reopened.next("snapshot");
  assert.equal(radioSnapshot.payload.units.RA11.status, "HSP");
  assert.equal(radioSnapshot.payload.units.RA11.incident, "");
  await dispatcher.send("audit", {});
  assert.ok((await dispatcher.next("audit")).payload.some(row => row.operation === "create"));
  await dispatcher.send("create", {...payload, address:"125 Fixture Avenue", units: ["E11"]});
  const created = await Promise.all(peers.map(peer => peer.next("delta")));
  const cancelId = created[0].payload.changes.find(([table]) => table === "calls")[1];
  await dispatcher.send("cancel", {id: cancelId, notes: ""});
  const canceled = await Promise.all(peers.map(peer => peer.next("delta")));
  const released = canceled[0].payload.changes.find(([table]) => table === "units")[2];
  assert.equal(released.status, "DSP");
  assert.equal(released.incident, "");
  const stored = new DatabaseSync(database, {readOnly:true});
  try {
    const diagnostics = stored.prepare("SELECT version,code,severity,occurrences FROM client_diagnostics").all();
    assert.equal(diagnostics.length, 1);
    assert.deepEqual({...diagnostics[0]}, {...batch.events[0], version:batch.version});
    assert.equal(stored.prepare("PRAGMA user_version").get().user_version, 3);
    const persisted = JSON.parse(stored.prepare("SELECT body FROM state").get().body);
    assert.equal(persisted.calls[change[1]].address, payload.address);
    assert.equal(persisted.units.RA11.status, "HSP");
    assert.equal(persisted.units.RA11.time, radioSnapshot.payload.units.RA11.time);
    assert.equal(stored.prepare("SELECT count(*) n FROM audit WHERE operation='radioStatus'").get().n, 2);
  } finally { stored.close(); }
});
