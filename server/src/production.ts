import { randomBytes, scryptSync, timingSafeEqual } from "node:crypto";
import { isIPv4 } from "node:net";
import { acceptsMemberPass, loadMemberPublicKey } from "./member-pass";
import { memberPublicKey } from "./member-public";

export function production(env: NodeJS.ProcessEnv, port: number) {
  const address = env.HOST ?? "0.0.0.0";
  const token = env.CAD_ACCESS_TOKEN ?? "";
  const digits = env.DISPATCHER_PIN ?? "";
  if (!isIPv4(address)) throw Error("HOST requires IPv4");
  if (!/^[a-f0-9]{64}$/i.test(token)) throw Error("Invalid CAD_ACCESS_TOKEN");
  if (!/^[0-9]{8,16}$/.test(digits)) throw Error("Invalid DISPATCHER_PIN");
  const expected = Buffer.from("Bearer " + token);
  const memberKey = env.CAD_MEMBER_PASSES_ENABLED === "false" ? undefined :
    loadMemberPublicKey(env.CAD_MEMBER_PUBLIC_KEY || memberPublicKey);
  const revoked = new Set((env.CAD_REVOKED_MEMBER_PASSES || "").split(",").map(id => id.trim()));
  // Administrator-managed pass UUID to unit mapping. Empty by default.
  const assignments = new Map<string, string>();
  for (const entry of (env.CAD_MDT_ASSIGNMENTS ?? "").split(",").filter(x => x.trim())) {
    const match = /^([0-9a-f]{8}(?:-[0-9a-f]{4}){3}-[0-9a-f]{12})=(E11|E211|T11|FR11|RA11|RA211|RA811|BC2)$/.exec(entry.trim());
    if (!match || assignments.has(match[1])) throw Error("Invalid CAD_MDT_ASSIGNMENTS");
    assignments.set(match[1], match[2]);
  }
  const salt = randomBytes(16).toString("hex");
  return {
    mode: "production", port,
    bindings: [{address, allows: () => true}],
    pin: {salt, hash: scryptSync(digits, salt, 64).toString("hex")},
    mdtUnit(header = "") {
      if (!memberKey || !header.startsWith("Bearer ") || header.length > 256) return "";
      const pass = header.slice(7);
      if (!acceptsMemberPass(pass, memberKey, revoked)) return "";
      return assignments.get(pass.split(".")[1]) ?? "";
    },
    authorize(header = "") {
      if (!header.startsWith("Bearer ") || header.length > 256) return false;
      const value = Buffer.from(header);
      if (value.length === expected.length && timingSafeEqual(value, expected)) return true;
      return !!memberKey && acceptsMemberPass(header.slice(7), memberKey, revoked);
    }
  };
}
