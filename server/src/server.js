const { DatabaseSync } = require("node:sqlite"),
  { WebSocketServer } = require("ws"),
  { z } = require("zod"),
  fs = require("node:fs"),
  crypto = require("node:crypto");
const { apply, check } = require("./domain");
const { statusReportFrom } = require("./radio-status");
const { configure, readEnv } = require("./network");
const { createIri } = require("./iri");
const { createSarp } = require("./sarp");
const {version} = require("../package.json");
const {instance,log,endpoint,client,refresh,flush}=require("./connections");
let env, network;
try {
  env = readEnv();
  network = configure(env);
} catch (e) {
  console.error("LSFD CAD - .env: " + e.message);
  log("ERROR_CONFIGURACION",{motivo:"Revisar .env y adaptador de red"});
  flush().finally(()=>process.exit(1));
  return;
}
const { port, mode, bindings } = network;
const publicSnapshot = {
  calls: {}, units: {}, people: {}, groups: {}, statuses: {},
  types: {}, cards: {}, templates: {}, locations: {streets: [], areas: []},
};
const publicEvents = new Set(["session","snapshot","clock","ack","error",
  "apparatus.snapshot","apparatus.state","apparatus.reset","apparatus.error",
  "waterfx.snapshot","waterfx.state","waterfx.remove","waterfx.error",
  "apparatus.acquired","apparatus.renewed","apparatus.updated","apparatus.released","apparatus.drive"]);
const maxObservers = 128;
let observers = 0, upgradeTokens = 32, lastUpgrade = performance.now();
const sarp = createSarp(env);
const iri = createIri({...env, GEMINI_API_KEY:process.env.GEMINI_API_KEY});
const iriEnabledForStatus = Boolean(env.IRI_URL) || iri.diagnostics().live;
const iriProbes = [
  {channel:2, text:"Metro de Rescue 811, estamos aca, hay dos heridos de bala, mandame otra ambulancia y policia"},
  {channel:2, text:"RA811 para Metro, no estamos en el lugar"},
  {channel:5, text:"E11 para T11, estamos ventilando"},
];
const read = (f) => JSON.parse(fs.readFileSync(f)),
  pin = network.pin ?? read("database/pin.json");
const database = env.DATABASE_PATH || (mode === "production" ? "/data/lsfd.sqlite" : "database/lsfd.sqlite");
fs.mkdirSync(require("node:path").dirname(database), {recursive:true});
const db = new DatabaseSync(database);
if (db.prepare("PRAGMA user_version").get().user_version > 3)
  throw Error("Database newer than this server");
db.exec("PRAGMA foreign_keys=ON; PRAGMA journal_mode=WAL;");
function tx(fn) {
  db.exec("BEGIN IMMEDIATE");
  try {
    fn();
    db.exec("COMMIT");
  } catch (e) {
    db.exec("ROLLBACK");
    throw e;
  }
}
if (!db.prepare("PRAGMA user_version").get().user_version)
  tx(() => db.exec(fs.readFileSync("migrations/001.sql", "utf8")));
let cfg = (k) => read("config/" + k + ".json");
let row = db.prepare("SELECT * FROM state").get();
let state = row
  ? JSON.parse(row.body)
  : {
      ...cfg("settings"),
      units: cfg("apparatus"),
      types: cfg("incident_types"),
      templates: cfg("dispatch_templates"),
      cards: cfg("run_cards"),
      statuses: cfg("statuses"),
      locations: cfg("locations"),
      people: {},
      calls: {},
    };
function allocate(id, manual) {
  const n = manual ? Number(manual) : db.prepare("SELECT high FROM incident_counter").get().high + 1;
  check(n <= 999999, "Incident range exhausted");
  check(!db.prepare("SELECT 1 FROM incident_numbers WHERE n=?").get(n), "Duplicate incident number");
  db.prepare("INSERT INTO incident_numbers VALUES(?,?)").run(id,n);
  return "INC#" + String(n).padStart(6,"0");
}
if(db.prepare("PRAGMA user_version").get().user_version===1) tx(()=>{
  db.exec(fs.readFileSync("migrations/002.sql","utf8"));
  for(const [id,call] of Object.entries(state.calls)){
    check(/^LS-\d{6}$/.test(id),"Legacy ID requires manual migration");
    call.display=allocate(id,id.slice(3));
  }
  if(row) db.prepare("UPDATE state SET body=? WHERE id=1").run(JSON.stringify(state));
});
if(db.prepare("PRAGMA user_version").get().user_version===2) tx(()=>{
  state.types.GSW ??= cfg("incident_types").GSW;
  state.cards.GSW ??= cfg("run_cards").GSW;
  const locations = cfg("locations");
  state.locations.areas = [...new Set([...state.locations.areas, ...locations.areas])];
  for (const unit of Object.values(state.units)) {
    const call = state.calls[unit.incident];
    if (!call?.end) continue;
    const run = call.runs.findLast(entry => entry.unit === unit.id && !entry.clear);
    if (run) run.clear = call.end;
    call.units = call.units.filter(id => id !== unit.id);
    unit.incident = "";
  }
  db.exec(fs.readFileSync("migrations/003.sql","utf8"));
  if(row) db.prepare("UPDATE state SET body=? WHERE id=1").run(JSON.stringify(state));
});
if (!row) tx(() => db.prepare("INSERT INTO state VALUES(1,?,?)").run(0, JSON.stringify(state)));
const diagnosticCodes = ["audio_init", "audio_resource", "audio_play",
  "recognition_config", "audio_queue", "connection", "sync", "client_internal"];
const diagnosticBatch = z.strictObject({
  version: z.string().regex(/^\d{1,3}\.\d{1,3}(\.\d{1,3})?$/),
  events: z.array(z.strictObject({
    code: z.enum(diagnosticCodes),
    severity: z.enum(["warning", "error"]),
    occurrences: z.number().int().min(1).max(999)
  })).min(1).max(diagnosticCodes.length)
});
const pruneDiagnostics = () => db.prepare(
  "DELETE FROM client_diagnostics WHERE time < ? OR id <= (SELECT MAX(id)-10000 FROM client_diagnostics)"
).run(Date.now() - 7 * 86400000);
const insertDiagnostic = db.prepare("INSERT INTO client_diagnostics (time,version,code,severity,occurrences) VALUES (?,?,?,?,?)");
let diagnosticWindow = 0, diagnosticBatches = 0;
pruneDiagnostics();
setInterval(pruneDiagnostics, 3600000).unref();
let rev = row?.revision || 0;
function health(req, res) {
  if (req.url != "/health") {
    res.writeHead(404);
    return res.end();
  }
  res.setHeader("Content-Type", "application/json");
  if (mode === "production") {
    res.setHeader("Cache-Control", "no-store");
    return res.end(JSON.stringify({ok:true,protocolVersion:1,version,publicObserver:true}));
  }
  res.end(
    JSON.stringify({
      version,
      instance,
      revision: rev,
      clients: wss.clients.size,
    }),
  );
}
const wss = new WebSocketServer({
  noServer: true,
  maxPayload: 16384,
  verifyClient: (info) => {
    if(info.origin) log("WS_RECHAZADO",{...endpoint(info.req.socket),motivo:"Origin presente",http:401});
    return !info.origin;
  },
});
function audit(c, operation, entity = "", changes = []) {
  db.prepare(
    "INSERT INTO audit(time,session,actor,operation,entity,changes) VALUES(?,?,?,?,?,?)",
  ).run(Date.now(), c.sid, c.name, operation, entity, JSON.stringify(changes));
}
function send(c, event, payload = {}, requestId = "") {
  if (c.readyState !== 1 || (c.publicObserver && !publicEvents.has(event))) return;
  let msg = JSON.stringify({
    protocolVersion: 1,
    event,
    payload,
    revision: c.publicObserver ? 0 : rev,
    timestamp: Date.now(),
    requestId,
  });
  if (c.bufferedAmount > 8e6 || msg.length > 8e6) {
    log("LIMITE_WS",client(c));return c.close(1009);
  }
  if(event==="snapshot") {
    const revision=rev;
    c.send(msg,err=>log(err?"ERROR_SNAPSHOT":"SNAPSHOT_ENVIADO",{...client(c),revision,error:err?.code}));
  } else c.send(msg);
}
let attempts = [];
// SA-MP chat entries have no sender-independent transmission ID. Match the
// channel, character and normalized message for the duration of a relay burst.
const recentRadio = new Map();
const radioDedupMs = 30000;
// Only trusted server lifecycle code may register a verified instance.
const apparatus = require("./apparatus").service(send);
const apparatusSync = require("./apparatus-sync").service(send,undefined,log);
const waterfx = require("./waterfx").service(send);
let nextPhysics = performance.now()+50;
setInterval(()=>{
  const now=performance.now();
  apparatusSync.tick();
  waterfx.tick();
  nextPhysics=Math.max(nextPhysics,now-200);
  while(nextPhysics<=now){ apparatus.tick(now); nextPhysics+=50; }
},50).unref();
const schema = z.strictObject({
  protocolVersion: z.literal(1),
  event: z.string().max(32),
  revision: z.int().nonnegative(),
  requestId: z.string().min(1).max(80),
  payload: z.record(z.string(), z.unknown()),
});
wss.on("wsClientError",(err,socket,req)=>{
  const method=req.method!=="GET";
  const status=method?"405 Method Not Allowed":"400 Bad Request";
  const reason=err.message.includes("Sec-WebSocket-Version")?"version WS":
    err.message.includes("Sec-WebSocket-Key")?"clave WS ausente o invalida":
    method?"metodo HTTP":"cabeceras WS incorrectas";
  log("WS_RECHAZADO",{...endpoint(socket),http:method?405:400,motivo:reason});
  if(socket.writable)socket.end("HTTP/1.1 "+status+"\r\nConnection: close\r\n"+
    (method?"Allow: GET\r\n":"")+"Content-Length: 0\r\n\r\n");
  else socket.destroy();
});
wss.on("connection", (c,req,publicObserver) => {
  c.addressInfo=endpoint(req.socket);
  c.publicObserver = publicObserver;
  c.cadAuthenticated = !!network.authorize && !publicObserver;
  const started=c.started=Date.now();
  c.sid = crypto.randomUUID();
  c.name = "Observer";
  c.live = true;
  refresh(wss,()=>rev);
  log("WS_CONECTADO",{...client(c),clientes:wss.clients.size,revision:rev});
  let user = crypto.randomUUID(),
    seen = new Set(),
    count = 0, syncTokens = 64, syncTime = performance.now();
  if (!publicObserver) {
    db.prepare("INSERT INTO users(id,name) VALUES(?,?)").run(user, c.name);
    db.prepare("INSERT INTO sessions VALUES(?,?,?)").run(c.sid, user, Date.now());
  }
  const mdtUnit = () => c.cadAuthenticated && network.mdtUnit?.(req.headers.authorization) || "";
  const role = () =>
    send(c, "session", {
      waterfxVersion: 1,
      apparatusVersion: c.cadAuthenticated ? 1 : 0,
      apparatusSyncVersion: c.cadAuthenticated || publicObserver ? 1 : 0,
      apparatusDriveVersion: c.cadAuthenticated || publicObserver ? 1 : 0,
      ...(publicObserver ? {instance:"public"} : {instance, sessionId:c.sid.slice(0,8)}),
      role: publicObserver ? "Observer" : c.admin ? "Dispatcher" : "Normal",
      version,
      sarpDiagnostics: !publicObserver,
      clientTelemetry: c.cadAuthenticated,
      radioStatus: c.cadAuthenticated,
      iri: c.cadAuthenticated,
      mdtUnit: mdtUnit(),
      name: c.name,
    });
  const snapshot = () => send(c, "snapshot", publicObserver ? publicSnapshot : state);
  role();
  snapshot();
  c.on("pong", () => (c.live = true));
  c.on("error", e => {log("ERROR_WS",{...client(c),error:e.code||"WS"});c.terminate();});
  c.on("close", code => {
    refresh(wss,()=>rev);
    log("DESCONECTADO",{...client(c),codigo:code,segundos:Math.floor((Date.now()-started)/1000),clientes:wss.clients.size});
    if (publicObserver) --observers;
    if (c.admin) audit(c, "logout");
  });
  c.once("close",()=>{ apparatus.disconnect(c); apparatusSync.disconnect(c); waterfx.disconnect(c); });
  c.on("message", (raw, binary) => {
    let rid = "",stage="protocolo";
    try {
      if (publicObserver) {
        if (raw.length > 1024 || binary) return c.close(1008);
        const now = performance.now();
        syncTokens = Math.min(64,syncTokens+(now-syncTime)*.032);
        syncTime = now;
        if (syncTokens < 1) return c.close(1008);
        --syncTokens;
        const {payload, event, requestId} = schema.parse(JSON.parse(raw));
        rid = requestId;
        if (event === "waterfx.sync") {
          ++syncTokens;
          return waterfx.handle(c,payload,rid,raw.length);
        }
        if (event === "resync") return snapshot();
        if (event === "apparatus.sync") return apparatusSync.handle(c,payload,rid);
        if (event === "hello") return send(c,"ack",{},rid);
        return send(c,"error",{message:"Observer access is read only"},rid);
      }
      check(!binary, "Invalid frame");
      count = Math.min(count+1,181);
      const parsed = JSON.parse(raw);
      if (parsed?.event === "waterfx.sync") {
        const { payload, requestId } = schema.parse(parsed);
        --count;
        return waterfx.handle(c,payload,requestId,raw.length);
      }
      if (parsed?.event === "apparatus.sync" && c.cadAuthenticated && raw.length<=1024) {
        --count;
        const now = performance.now();
        syncTokens = Math.min(64,syncTokens+(now-syncTime)*.064);
        syncTime = now;
        check(syncTokens >= 1, "Apparatus sync rate exceeded");
        --syncTokens;
      } else check(count <= 180, "Invalid frame or rate exceeded");
      let m = schema.parse(parsed),
        { payload: p, event: op } = m;
      rid = m.requestId;
      stage=["hello","login","logout","resync"].includes(op)?op:"operacion";
      check(!seen.has(rid), "Duplicate request");
      seen.add(rid);
      if (seen.size > 2048) seen.delete(seen.values().next().value);
      if (op === "resync") {log("RESINCRONIZACION",client(c));snapshot();}
      else if (op === "apparatus.sync") {
        check(c.cadAuthenticated && raw.length<=1024, "Authenticated apparatus sync required");
        apparatusSync.handle(c,p,rid);
        return;
      }
      else if (op === "apparatus") {
        check(c.cadAuthenticated && raw.length<=1024, "Authenticated apparatus request required");
        apparatus.handle(c,mdtUnit(),p,rid);
        return;
      }
      else if (op === "iriStatus" || op === "iriRadio" || op === "iriTest") {
        check(c.cadAuthenticated, "Authenticated CAD access required");
        if (op === "iriStatus") {
          check(Object.keys(p).length === 0, "Unexpected diagnostic parameters");
          send(c, "iriStatus", iri.diagnostics(), rid);
        } else if (op === "iriTest") {
          check(Object.keys(p).length === 1 && Number.isInteger(p.sample) && iriProbes[p.sample],
            "Unknown synthetic radio sample");
          const time = Date.now();
          check(!c.lastIriTest || time - c.lastIriTest >= 3000, "Wait before testing again");
          c.lastIriTest = time;
          iri.submit({...iriProbes[p.sample], slot:7, character:"Synthetic IRI Test"},
            c.sid, output => send(c, "iriTest", output, rid), true);
        } else {
          iri.submit(p, c.sid, output => send(c, "iriResult", output, rid));
        }
        return;
      }
      else if (op === "telemetry") {
        check(network.authorize && c.cadAuthenticated, "Authenticated CAD access required");
        const time = Date.now();
        if (time - (c.lastDiagnosticBatch || 0) < 29000) return send(c, "ack", {}, rid);
        c.lastDiagnosticBatch = time;
        if (time - diagnosticWindow >= 60000) {
          diagnosticWindow = time;
          diagnosticBatches = 0;
        }
        if (++diagnosticBatches > 60) return send(c, "ack", {}, rid);
        const batch = diagnosticBatch.parse(p);
        tx(() => {
          for (const event of batch.events)
            insertDiagnostic.run(time, batch.version, event.code, event.severity, event.occurrences);
          pruneDiagnostics();
        });
      }
      else if (op === "hello") {
        check(!c.admin, "Logout before identity change");
        c.name = z
          .string()
          .trim()
          .min(1)
          .max(40)
          .regex(/^[^\x00-\x1f]+$/)
          .parse(p.name);
        db.prepare("UPDATE users SET name=? WHERE id=?").run(c.name, user);
        log("IDENTIDAD",client(c));
        refresh(wss,()=>rev);
        role();
      } else if (op === "login") {
        attempts = attempts.filter((t) => Date.now() - t < 60000);
        check(attempts.length < 5, "Too many attempts. Wait one minute.");
        attempts.push(Date.now());
        check(
          typeof p.pin === "string" &&
            /^\d{6,16}$/.test(p.pin) &&
            crypto.timingSafeEqual(
              crypto.scryptSync(p.pin, pin.salt, 64),
              Buffer.from(pin.hash, "hex"),
            ),
          "Invalid PIN",
        );
        attempts.pop();
        audit(c, op);
        c.admin = true;
        log("ACCESO",client(c));
        refresh(wss,()=>rev);
        role();
      } else if (op === "logout") {
        audit(c, op);
        c.admin = false;
        log("SALIDA_DESPACHO",client(c));
        refresh(wss,()=>rev);
        role();
      } else {
        const radio = op === "radioStatus";
        const mdt = op === "mdtStatus";
        const mdtAck = op === "mdtAck";
        if (mdtAck) {
          check(mdtUnit() && mdtUnit() === p.unit, "MDT unit not authorized");
        } else if (mdt) {
          const unit = mdtUnit();
          check(unit && unit === p.id && Object.hasOwn(state.units, unit), "MDT unit not authorized");
          check(p.status !== "DSP" || !!state.units[unit].incident, "Dispatch requires an assigned incident");
        } else {
          check(radio ? c.cadAuthenticated : c.admin,
                radio ? "Authenticated CAD access required" : "Dispatcher required");
        }
        if (op === "sarpStatus") {
          check(Object.keys(p).length === 0, "Unexpected diagnostic parameters");
          check(!c.sarpPending, "Diagnostic already running");
          c.sarpPending = true;
          sarp.refresh().then(status => {
            if (c.admin && c.readyState === 1) send(c, "sarpStatus", status, rid);
          }).catch(() => {
            if (c.admin && c.readyState === 1)
              send(c, "error", {message:"SARP diagnostic failed"}, rid);
          }).finally(() => { c.sarpPending = false; });
        } else if (op === "audit")
          send(
            c,
            "audit",
            db
              .prepare(
                "SELECT id,time,actor,operation,entity FROM audit ORDER BY id DESC LIMIT 150",
              )
              .all(),
          );
        else {
          let report;
          const time = Date.now();
          if (radio) {
            report = statusReportFrom(p, state);
            if (!report) return send(c, "ack", {}, rid);
            if (iriEnabledForStatus && mdtUnit() !== report.payload.id)
              return send(c, "ack", {}, rid);
            for (const [identity, expires] of recentRadio) {
              if (expires > time) break;
              recentRadio.delete(identity);
            }
            if (recentRadio.has(report.identity)) return send(c, "ack", {}, rid);
            if (state.units[report.payload.id].status === report.payload.status) {
              recentRadio.set(report.identity, time + radioDedupMs);
              return send(c, "ack", {}, rid);
            }
          } else {
            check(m.revision === rev, "Revision conflict. Review and retry.");
          }
          let next = structuredClone(state), notice, delta=[];
          tx(() => {
          notice = apply(next, radio || mdt ? "status" : op, report?.payload ?? p,
                         c.name, time, rev + 1, allocate);
          for (let table of Object.keys(next)) {
            if (typeof next[table] !== "object") {
              if (next[table] !== state[table])
                delta.push([table, null, state[table], next[table]]);
              continue;
            }
            for (let key of Object.keys(next[table]))
              if (
                JSON.stringify(state[table][key]) !==
                JSON.stringify(next[table][key])
              )
                delta.push([table, key, state[table][key], next[table][key]]);
          }
            audit(c, op, notice.id, delta);
            db.prepare(
              "INSERT INTO state VALUES(1,?,?) ON CONFLICT(id) DO UPDATE SET revision=excluded.revision,body=excluded.body WHERE revision=?",
            ).run(rev + 1, JSON.stringify(next), rev);
            check(
              db.prepare("SELECT changes() n").get().n === 1,
              "Database conflict",
            );
          });
          if (report) recentRadio.set(report.identity, time + radioDedupMs);
          state = next;
          rev++;
          refresh(wss,()=>rev);
          log("CAMBIO_CONFIRMADO",{...client(c),revision:rev,clientes:wss.clients.size});
          for (let peer of wss.clients)
            send(peer, "delta", {
              notice,
              changes: delta.map(([a, b, , d]) => [a, b, d]),
            });
        }
      }
      send(c, "ack", {}, rid);
    } catch (e) {
      if (publicObserver) return c.close(1008);
      const reason=e instanceof SyntaxError||e instanceof z.ZodError?"Formato invalido":e.code?"Almacenamiento":stage==="login"?(e.message.startsWith("Too many")?"Limite de intentos":"Autenticacion rechazada"):e.message.startsWith("Revision conflict")?"Conflicto de revision":e.message==="Dispatcher required"?"Sin permisos":"Solicitud rechazada";
      log("RECHAZADO",{...client(c),etapa:stage,motivo:reason});
      send(
        c,
        "error",
        {
          message:
            e instanceof SyntaxError || e instanceof z.ZodError
              ? "Invalid message"
              : e.code
                ? "Storage error"
                : e.message,
        },
        rid,
      );
    }
  });
  c.on("tick", () => (count = 0));
});
setInterval(() => {
  for (let c of wss.clients) {
    if (!c.live) {
      log("SIN_PONG",client(c));
      c.terminate();
      continue;
    }
    c.live = false;
    c.emit("tick");
    c.ping();
    send(c, "clock");
  }
}, 15000).unref();
setInterval(()=>{
  refresh(wss,()=>rev);
  log("ESTADO",{clientes:wss.clients.size,revision:rev});
  for(const c of wss.clients)log("EN_LINEA",client(c));
},30000).unref();
const listeners = [];
let stopping = false;
let ready = 0;
for (const { address, allows } of bindings) {
  const server = require("node:http").createServer((req, res) => {
    if (!allows(req.socket.remoteAddress)) {
      log("HTTP_RECHAZADO",{...endpoint(req.socket),motivo:"IP no permitida"});
      res.writeHead(403);
      res.end();
      return;
    }
    log(req.url==="/health"?"HTTP_HEALTH":"HTTP_404",{...endpoint(req.socket),clientes:wss.clients.size});
    health(req, res);
  });
  listeners.push(server);
  server.on("clientError",(err,socket)=>{
    const http=err.code==="HPE_HEADER_OVERFLOW"?431:err.code==="ERR_HTTP_REQUEST_TIMEOUT"?408:400;
    log("ERROR_HTTP",{...endpoint(socket),error:err.code,http});
    if(socket.writable&&!socket.destroyed&&err.code!=="ECONNRESET")
      socket.end("HTTP/1.1 "+http+" "+require("node:http").STATUS_CODES[http]+"\r\nConnection: close\r\nContent-Length: 0\r\n\r\n");
    else socket.destroy();
  });
  server.on("connection",socket=>{
    const addr=endpoint(socket);
    const start=Date.now();
    log("TCP_ABIERTO",addr);
    socket.on("timeout",()=>log("TCP_TIMEOUT",addr));
    socket.on("error",e=>log("ERROR_TCP",{...addr,error:e.code}));
    socket.on("close",failed=>log("TCP_CERRADO",{...addr,ms:Date.now()-start,error:!!failed}));
  });
  server.on("upgrade", (req, socket, head) => {
    const publicObserver = !!network.authorize && req.headers.authorization === undefined;
    if (stopping || (network.authorize && !publicObserver && !network.authorize(req.headers.authorization))) {
      log("WS_RECHAZADO", {http:401});
      socket.end("HTTP/1.1 401 Unauthorized\r\nConnection: close\r\nContent-Length: 0\r\n\r\n");
      return;
    }
    log("WS_INTENTO",endpoint(socket));
    if (!allows(socket.remoteAddress) || req.url !== "/") {
      log("WS_RECHAZADO",{...endpoint(socket),motivo:allows(socket.remoteAddress)?"Ruta incorrecta":"IP no permitida",http:403});
      socket.end("HTTP/1.1 403 Forbidden\r\nConnection: close\r\n\r\n");
      return;
    }
    if (publicObserver) {
      const now = performance.now();
      upgradeTokens = Math.min(32,upgradeTokens+(now-lastUpgrade)*.016);
      lastUpgrade = now;
      if (observers >= maxObservers || upgradeTokens < 1) {
        socket.end("HTTP/1.1 429 Too Many Requests\r\nConnection: close\r\nContent-Length: 0\r\n\r\n");
        return;
      }
      --upgradeTokens;
    }
    let connected=false;
    const addr=endpoint(socket);
    socket.once("close",()=>{if(!connected)log("WS_NO_COMPLETADO",addr);});
    wss.handleUpgrade(req, socket, head, (ws) => {
      connected=true;
      if (publicObserver) ++observers;
      wss.emit("connection",ws,req,publicObserver);
    });
  });
  server.on("error", (e) => {
    const cause =
      e.code === "EADDRINUSE"
        ? "Puerto ocupado (EADDRINUSE). Cierra la otra instancia de LSFD CAD o cambia PORT en .env y ServerURL en ambos clientes."
        : e.code === "EADDRNOTAVAIL"
          ? "Interfaz no disponible. Revisa la VPN y HOST en .env."
          : e.message;
    console.error("LSFD CAD " + address + ":" + port + " - " + cause);
    log("ERROR_ESCUCHA",{ip:address,puerto:port,error:e.code});
    flush().finally(()=>process.exit(1));
  });
  server.listen({ host: address, port, exclusive: true }, () => {
    if (++ready === bindings.length) {
      console.log(
        "LSFD Dispatch Server [" +
          mode +
          "] " +
          bindings.map((b) => "ws://" + b.address + ":" + port).join(" | "),
      );
      refresh(wss,()=>rev);
      log("INICIO",{modo:mode,puerto:port,pid:process.pid,revision:rev,interfaces:bindings.map(b=>b.address).join(",")});
    }
  });
}

async function shutdown() {
  if (stopping) return;
  stopping = true;
  const drained = listeners.map(server => new Promise(resolve => server.close(resolve)));
  drained.push(new Promise(resolve => wss.close(resolve)));
  for (const c of wss.clients) c.close(1001, "Restart");
  const deadline = setTimeout(() => {
    for (const c of wss.clients) c.terminate();
    for (const server of listeners) server.closeAllConnections();
  }, 4000);
  await Promise.all(drained);
  clearTimeout(deadline);
  db.close();
  log("CIERRE", {revision:rev});
  await flush();
}
process.once("SIGTERM", shutdown);
process.once("SIGINT", shutdown);
