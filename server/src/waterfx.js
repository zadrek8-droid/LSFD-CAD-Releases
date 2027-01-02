const { randomUUID } = require("node:crypto");
const { z } = require("zod");

const scope = z.string().max(263).regex(/^[a-z0-9.:-]+:[0-9]{1,5}$/)
  .refine(value => {
    const port = Number(value.slice(value.lastIndexOf(":") + 1));
    return port > 0 && port <= 65535;
  });
const number = (min, max) => z.number().min(min).max(max);
const vector = (min, max) => z.array(number(min, max)).length(3);
const request = z.discriminatedUnion("action", [
  z.strictObject({ action: z.literal("join"), scope, player: z.int().min(0).max(1003) }),
  z.strictObject({ action: z.literal("leave") }),
  z.strictObject({ action: z.literal("pulse") }),
  z.strictObject({
    action: z.literal("state"), sequence: z.int().positive().max(0xffffffff),
    equipped: z.boolean(), mode: z.enum(["manual", "gamemode"]),
    flow: z.boolean(), continuous: z.boolean(),
    yaw: number(-55, 55), pitch: number(-40, 40), spread: number(2, 82), speed: number(6, 48),
    mount: z.strictObject({ position: vector(-2, 2), rotation: vector(-180, 180), scale: number(.05, 4) }),
  }),
]);

function service(send, clock = () => performance.now()) {
  const rooms = new Map();
  const members = new Map();
  const limits = new WeakMap();
  const sendGroup = (room, event, payload, owner) => {
    for (const member of room.values()) {
      if (member.socket !== owner) send(member.socket, event, payload);
    }
  };
  function disconnect(socket) {
    const member = members.get(socket);
    if (!member) return;
    const room = rooms.get(member.scope);
    members.delete(socket);
    room.delete(member.player);
    if (room.size === 0) rooms.delete(member.scope);
    if (member.sequence) {
      sendGroup(room, "waterfx.remove", { player: member.player, session: member.session }, socket);
    }
  }
  function handle(socket, payload, rid, bytes) {
    const error = code => send(socket, "waterfx.error", { code }, rid);
    const now = clock();
    const rate = limits.get(socket) || { time: now, tokens: 30 };
    rate.tokens = Math.min(30, rate.tokens + (now - rate.time) * .020);
    rate.time = now;
    limits.set(socket, rate);
    if (rate.tokens < 1) return;
    --rate.tokens;
    const result = request.safeParse(payload);
    if (bytes > 1024 || !result.success) return error("invalid");
    const { action, ...data } = result.data;
    let member = members.get(socket);
    if (action === "leave") return disconnect(socket);
    if (action === "join") {
      if (!member || member.scope !== data.scope || member.player !== data.player) {
        const destination = rooms.get(data.scope);
        if (destination?.has(data.player)) return error("slot_busy");
        const movingWithinRoom = member?.scope === data.scope;
        if ((destination?.size || 0) - Number(movingWithinRoom) >= 128) return error("room_full");
        disconnect(socket);
        const room = rooms.get(data.scope) || new Map();
        member = { ...data, socket, session: randomUUID(), sequence: 0, expires: now + 12000 };
        room.set(data.player, member);
        rooms.set(data.scope, room);
        members.set(socket, member);
      }
      member.expires = now + 12000;
      const states = [...rooms.get(member.scope).values()]
        .filter(peer => peer !== member && peer.state)
        .map(peer => peer.state);
      return send(socket, "waterfx.snapshot", { scope: member.scope, session: member.session, states }, rid);
    }
    if (!member) return error("join_required");
    if (action === "pulse") {
      member.expires = now + 12000;
      return;
    }
    if (data.sequence <= member.sequence) return;
    if ((!data.equipped && data.flow) || (!data.flow && data.continuous)) return error("invalid");
    member.expires = now + 12000;
    member.sequence = data.sequence;
    const state = { ...data, session: member.session, player: member.player };
    member.state = data.equipped ? state : undefined;
    sendGroup(rooms.get(member.scope), "waterfx.state", state, socket);
  }
  function tick() {
    const now = clock();
    for (const [socket, member] of members) {
      if (member.expires <= now) {
        disconnect(socket);
        send(socket, "waterfx.error", { code: "expired" });
      }
    }
  }
  return { handle, disconnect, tick };
}
module.exports = { service };
