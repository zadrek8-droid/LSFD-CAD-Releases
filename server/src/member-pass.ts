import { createPublicKey, verify, type KeyObject } from "node:crypto";

const audience = "https://mfc-api-sarp.donath.us/";

export function memberPassInput(payload: string) {
  return Buffer.from("LSFD CAD member pass v1\n" + audience + "\n" + payload);
}

export function loadMemberPublicKey(encoded: string) {
  const key = createPublicKey({key: Buffer.from(encoded, "base64"), format: "der", type: "spki"});
  if (key.asymmetricKeyType !== "ed25519") throw Error("Invalid member pass public key");
  return key;
}

export function acceptsMemberPass(
  token: string, key: KeyObject, revoked: Set<string>, now = Math.floor(Date.now() / 1000)
) {
  const match = /^mfc1\.([0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12})\.(\d{10})\.([A-Za-z0-9_-]{86})$/.exec(token);
  if (!match) return false;
  const [, id, expiration, encodedSignature] = match;
  if (Number(expiration) <= now || revoked.has(id)) return false;
  const signature = Buffer.from(encodedSignature, "base64url");
  return signature.toString("base64url") === encodedSignature &&
    verify(null, memberPassInput(id + "." + expiration), key, signature);
}
