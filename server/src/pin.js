const fs = require("node:fs"),
  crypto = require("node:crypto");
const pin = fs.readFileSync(0, "utf8").trim();
if (!/^\d{6,16}$/.test(pin)) throw Error("Use 6 to 16 digits");
const salt = crypto.randomBytes(16).toString("hex");
fs.writeFileSync(
  "database/pin.json",
  JSON.stringify({
    salt,
    hash: crypto.scryptSync(pin, salt, 64).toString("hex"),
  }),
  { mode: 0o600 },
);
console.log("PIN saved. Restart server.");
