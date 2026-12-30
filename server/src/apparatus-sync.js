const { randomUUID } = require("node:crypto");

const profile = "tiller-544-v131";
const zero = () => ({ extension: 0, rotation: 0, elevation: 0, supports: 0,
  retracting: false, stop: false, speed: 1, returning: 0, motion: false });
const numeric = (x, lo, hi) => typeof x === "number" && Number.isFinite(x) && x >= lo && x <= hi;
const valid = s => s && Object.keys(s).length === 9 &&
  numeric(s.extension,0,1) && numeric(s.rotation,-85,70) && numeric(s.elevation,0,68) &&
  numeric(s.supports,0,1) && Number.isInteger(s.speed) && numeric(s.speed,0,2) &&
  Number.isInteger(s.returning) && numeric(s.returning,0,7) &&
  [s.retracting,s.stop,s.motion].every(x => typeof x === "boolean");
const near = (a,b) => Math.hypot(...a.map((x,i) => x-b[i])) <= 10;
const witnessMs = 2600;
const leaseMs = 2400;
const panelStopped = s => ({ ...s, motion:false, returning:0 });
const standard = () => ({mode:false,angle:0,revision:0});
const sameAerial = (a,b) => a.extension === b.extension &&
  a.rotation === b.rotation && a.elevation === b.elevation;

function service(send, clock = () => performance.now(), log = () => {}) {
  const rooms = new Map(), clients = new Map(), parked = new Map();
  const parkedKey = (client,id) => `${client.scope}/${id}`;
  const emit = (c,event,p,rid) => send(c,"apparatus."+event,{...p,profile},rid);
  const body = entry => ({ vehicle:entry.id, epoch:entry.epoch, rev:entry.rev,
    busy:!!entry.owner, state:entry.state, drive:entry.drive });
  const broadcast = (e,event="state") => {
    for (const c of e.watchers.keys()) emit(c,event,body(e));
  };
  function release(e, reason) {
    if (!e.owner) return;
    log("APPARATUS_RELEASED",{vehicle:e.id,reason});
    e.owner = null;
    e.state = panelStopped(e.state);
    ++e.rev;
    broadcast(e);
  }
  function unwatch(c,client,id) {
    const e = client.entries.get(id);
    if (!e) return;
    const lastPosition = e.watchers.get(c)?.position;
    e.watchers.delete(c);
    client.entries.delete(id);
    if (e.owner?.sid === c.sid) release(e,"unwatch");
    if (!e.watchers.size) {
      if (lastPosition && (e.drive.mode || e.drive.angle !== 0)) {
        if (parked.size >= 256) parked.delete(parked.keys().next().value);
        parked.set(parkedKey(client,id),{drive:e.drive,position:lastPosition,until:clock()+60000});
      }
      e.state = zero();
      broadcast(e,"reset");
      for (const watcher of e.watchers.keys()) clients.get(watcher).entries.delete(id);
      client.room.delete(id);
    }
  }
  function disconnect(c) {
    const client = clients.get(c);
    if (!client) return;
    for (const id of client.entries.keys()) unwatch(c,client,id);
    clients.delete(c);
    if (!client.room.size && ![...clients.values()].some(other => other.room === client.room))
      rooms.delete(client.scope);
  }
  function expire(e, now) {
    for (const [watcher,witness] of e.watchers)
      if (now-witness.at > witnessMs) unwatch(watcher,clients.get(watcher),e.id);
    if (e.owner && now >= e.owner.until) release(e,"expired");
  }
  function handle(c,p,rid) {
    const vehicle = Number.isInteger(p.vehicle) && numeric(p.vehicle,0,1999) ? p.vehicle : undefined;
    const acquire = p.op === "acquire";
    if (acquire) log("APPARATUS_ACQUIRE",{vehicle});
    const fail = code => {
      if (acquire) log("APPARATUS_REJECTED",{vehicle,code});
      emit(c,"error",{vehicle,code},rid);
    };
    if (!c.sid || (!c.cadAuthenticated && !c.publicObserver) || p.v !== 1)
      return fail("unsupported");
    const now = clock();
    if (p.op === "leave") { disconnect(c); return; }
    if (p.op === "join") {
      if (typeof p.scope !== "string" || !/^[a-z0-9][a-z0-9.:-]{2,126}:\d{1,5}$/.test(p.scope))
        return fail("scope");
      disconnect(c);
      if (!rooms.has(p.scope)) rooms.set(p.scope,new Map());
      clients.set(c,{scope:p.scope,room:rooms.get(p.scope),entries:new Map(),pending:new Map(),
        driveAt:now,driveTokens:3});
      emit(c,"snapshot",{scope:p.scope},rid);
      return;
    }
    const client = clients.get(c), id = p.vehicle;
    if (!client || !Number.isInteger(id) || !numeric(id,0,1999) || p.profile !== profile)
      return fail("identity");
    let e = client.room.get(id);
    if (e) expire(e,now);
    e = client.room.get(id);
    if (p.op === "watch") {
      if (!Array.isArray(p.position) || p.position.length !== 3 || !p.position.every(x=>numeric(x,-20000,20000)))
        return fail("position");
      if (!e) {
        if (client.room.size >= 256 || client.entries.size >= 64) return fail("capacity");
        const key = parkedKey(client,id), previous = parked.get(key);
        parked.delete(key);
        const drive = previous && previous.until > now && near(previous.position,p.position)
          ? previous.drive : standard();
        e = {id,epoch:randomUUID(),rev:0,state:zero(),drive,
          watchers:new Map(),owner:null,heartbeat:0};
        client.room.set(id,e);
      } else if (!e.watchers.has(c)) {
        if (client.entries.size >= 64) return fail("capacity");
        let pending = client.pending.get(id);
        if (!pending || pending.epoch !== e.epoch) {
          if (client.pending.size >= 64) client.pending.clear();
          pending = {epoch:e.epoch,after:e.heartbeat};
          client.pending.set(id,pending);
        }
        if (![...e.watchers].some(([,w])=>w.heartbeat > pending.after && near(w.position,p.position)))
          return fail("unverified");
        client.pending.delete(id);
      }
      const first = !e.watchers.has(c);
      e.watchers.set(c,{position:p.position,at:now,heartbeat:++e.heartbeat});
      client.entries.set(id,e);
      if (first || p.epoch !== e.epoch) emit(c,"snapshot",body(e),rid);
      return;
    }
    if (p.op === "unwatch" && !e?.watchers.has(c)) {
      client.pending.delete(id);
      return;
    }
    if (p.op === "drive") {
      if (!e || e.epoch !== p.epoch) return fail("instance");
      if (typeof p.mode !== "boolean" || !numeric(p.angle,-.55,.55) || (!p.mode && p.angle !== 0))
        return fail("range");
      const tokens = Math.min(3,client.driveTokens+(now-client.driveAt)*.012);
      if (tokens < 1) return fail("rate");
      client.driveTokens = tokens-1;
      client.driveAt = now;
      if (p.mode === e.drive.mode && p.angle === e.drive.angle) return;
      e.drive = {mode:p.mode,angle:p.angle,revision:e.drive.revision+1};
      for (const watcher of e.watchers.keys())
        emit(watcher,"drive",{vehicle:id,epoch:e.epoch,drive:e.drive});
      return;
    }
    if (!e || !e.watchers.has(c) || e.epoch !== p.epoch) return fail("instance");
    if (p.op === "unwatch") { unwatch(c,client,id); return; }
    if (p.op === "reset") {
      if (e.owner && e.owner.sid !== c.sid) return fail("busy");
      if (c.publicObserver && (!e.owner || e.owner.token !== p.lease)) return fail("lease");
      release(e,"reset");
      e.epoch = randomUUID();
      e.state = zero();
      e.drive = standard();
      e.rev = 0;
      broadcast(e,"reset");
      for (const watcher of e.watchers.keys()) clients.get(watcher).entries.delete(id);
      client.room.delete(id);
      return;
    }
    if (p.op === "acquire") {
      if (e.owner && e.owner.sid !== c.sid) return fail("busy");
      if (!e.owner) {
        e.owner = {sid:c.sid,token:randomUUID(),seq:0,until:now+leaseMs,at:now,tokens:5};
        ++e.rev;
        broadcast(e);
      }
      log("APPARATUS_ACQUIRED",{vehicle:id});
      emit(c,"acquired",{...body(e),lease:e.owner.token},rid);
      return;
    }
    const owner = e.owner;
    if (owner?.sid !== c.sid || owner.token !== p.lease) return fail("lease");
    if (p.op === "release") {
      release(e,"operator");
      emit(c,"released",{vehicle:id,epoch:e.epoch},rid);
      return;
    }
    if (p.op === "renew") {
      owner.until = now+leaseMs;
      emit(c,"renewed",{vehicle:e.id,epoch:e.epoch},rid);
      return;
    }
    if (p.op !== "update") return fail("operation");
    if (!Number.isSafeInteger(p.seq) || p.seq <= owner.seq) return fail("sequence");
    if (!valid(p.state) || typeof p.stationary !== "boolean") return fail("range");
    const s = p.state, old = e.state;
    const aerialMoved = !sameAerial(s,old);
    if ((s.supports !== 1 && (!sameAerial(s,zero()) || s.returning)) ||
        (s.stop && s.returning) ||
        (aerialMoved && (old.supports !== 1 || (old.stop && s.stop))) ||
        (s.supports > old.supports && !p.stationary) ||
        (s.supports !== old.supports && s.retracting !== (s.supports < old.supports)) ||
        (s.supports !== old.supports && aerialMoved))
      return fail("interlock");
    const tokens = Math.min(5,owner.tokens+Math.max(0,now-owner.at)*.020);
    if (tokens < 1) return fail("rate");
    owner.at = now;
    owner.tokens = tokens-1;
    owner.seq = p.seq;
    owner.until = now+leaseMs;
    e.state = s;
    ++e.rev;
    broadcast(e);
    emit(c,"updated",{vehicle:id,epoch:e.epoch,rev:e.rev},rid);
  }
  function tick() {
    const now = clock();
    for (const [key,value] of parked)
      if (now >= value.until) parked.delete(key);
    for (const room of rooms.values())
      for (const e of room.values()) expire(e,now);
  }
  return {handle,disconnect,tick};
}
module.exports = {service};
