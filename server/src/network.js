const { networkInterfaces } = require("node:os");
const { isIPv4 } = require("node:net");
const fs = require("node:fs");
const { parseEnv } = require("node:util");
const loop = "127.0.0.1";
const fail = (message) => {
  throw Error(message);
};
function readEnv() {
  const file = fs.existsSync(".env")
    ? parseEnv(fs.readFileSync(".env", "utf8").replace(/^\uFEFF/, ""))
    : {};
  return { ...file, ...process.env };
}
function privateIP(ip) {
  if (!isIPv4(ip)) return false;
  const [a, b] = ip.split(".").map(Number);
  return (
    a === 10 || (a === 172 && b >= 16 && b <= 31) || (a === 192 && b === 168)
  );
}
function sameSubnet(a, b, mask) {
  if (![a, b, mask].every(isIPv4)) return false;
  const peer = b.split("."),
    bits = mask.split(".");
  return a
    .split(".")
    .every((part, i) => (part & bits[i]) === (peer[i] & bits[i]));
}
function configure(env, adapters = networkInterfaces()) {
  const mode = (env.NETWORK_MODE || "local").toLowerCase();
  const raw = env.PORT ?? "3000";
  if (!/^[0-9]{1,5}$/.test(raw) || +raw < 1 || +raw > 65535)
    fail("PORT debe ser un entero entre 1 y 65535.");
  const port = +raw;
  if (env.NODE_ENV === "production") return require("./production").production(env, port);
  if ((env.NODE_ENV && env.NODE_ENV !== "development") || env.CAD_ACCESS_TOKEN || env.DISPATCHER_PIN)
    fail("Check NODE_ENV before using production credentials.");
  const host = env.HOST === "localhost" ? loop : (env.HOST ?? loop);
  const local = { address: loop, allows: (ip) => ip === loop };
  if (mode === "local") {
    if (host !== loop)
      fail(
        "Modo local: configura HOST=127.0.0.1 o activa NETWORK_MODE=radmin o lan.",
      );
    return { mode, port, bindings: [local] };
  }
  if (!["radmin", "lan"].includes(mode))
    fail("NETWORK_MODE debe ser local, lan o radmin.");
  const vpn = mode === "radmin";
  const adapter = vpn ? "Radmin VPN" : env.LAN_INTERFACE;
  const range = (ip) =>
    vpn ? isIPv4(ip) && ip.startsWith("26.") : privateIP(ip);
  if (!vpn && host === "0.0.0.0" && !adapter)
    fail(
      "Especifica LAN_INTERFACE o usa la IPv4 privada de tu tarjeta en HOST.",
    );
  // A wildcard requests automatic selection, never an INADDR_ANY listener.
  const candidates = Object.entries(adapters).flatMap(([name, rows]) =>
    rows.filter(
      (r) =>
        r.family === "IPv4" &&
        !r.internal &&
        (!adapter || name === adapter) &&
        range(r.address) &&
        (host === "0.0.0.0" || r.address === host),
    ),
  );
  if (candidates.length !== 1)
    fail(
      vpn
        ? "Radmin VPN no disponible o HOST incorrecto. Comprueba la IPv4 de Radmin VPN."
        : "HOST debe identificar una sola interfaz LAN IPv4 privada local.",
    );
  const { address, netmask } = candidates[0];
  const peers = (env.ALLOWED_PEERS || "")
    .split(",")
    .map((x) => x.trim())
    .filter(Boolean);
  const trusted = (ip) => range(ip) && sameSubnet(address, ip, netmask);
  if (!peers.every(trusted))
    fail(
      "ALLOWED_PEERS contiene una direccion fuera de la subred seleccionada.",
    );
  return {
    mode,
    port,
    bindings: [
      local,
      {
        address,
        allows: (ip) =>
          trusted(ip) &&
          (!peers.length || ip === address || peers.includes(ip)),
      },
    ],
  };
}
module.exports = { configure, readEnv };
