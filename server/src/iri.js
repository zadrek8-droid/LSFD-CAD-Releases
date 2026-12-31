const { z } = require("zod");
const catalog = require("../../shared/radio/iri_catalog.json");
const { channels } = require("../../shared/radio/radio_channels.json");
const aliases = require("../../shared/radio/radio_units.json");
const { randomInt } = require("node:crypto");
const { createCloud } = require("./iri-cloud");

const input = z.strictObject({
  channel: z.number().int().refine(id => channels.some(c => c.id === id)),
  slot: z.number().int().min(1).max(7),
  character: z.string().trim().min(1).max(60).regex(/^[\p{L}\p{N}_ .'-]+$/u),
  text: z.string().trim().min(1).max(256).regex(/^[^\x00-\x1f]*$/),
});
const canonical = text => text.normalize("NFD").replace(/\p{M}/gu, "").toLowerCase();
const assertions = ["confirmed", "requested", "ordered", "question", "negated", "hypothetical"];
const unitIds = Object.keys(catalog.identifiers);
const unitAliases = Object.entries(aliases).map(([id, patterns]) =>
  [id, new RegExp("\\b(?:" + patterns.join("|") + ")\\b", "i")]);
const result = z.strictObject({
  sender:z.enum(["", ...unitIds]), recipient:z.enum(["", ...unitIds]),
  ambiguous:z.boolean(), partial:z.boolean(), intents:z.array(z.strictObject({
    id:z.enum(Object.keys(catalog.intents)), assertion:z.enum(assertions),
    evidence:z.string().min(1).max(256),
  })).max(8),
});

function compose(raw, report) {
  const value = result.parse(raw);
  const message = canonical(report.text);
  const named = new Set(unitAliases.filter(([, pattern]) => pattern.test(message)).map(([id]) => id));
  if (value.ambiguous || !named.has(value.sender) ||
      (value.recipient && (!named.has(value.recipient) || value.recipient === value.sender)))
    return {clips:[], intents:[], partial:true};
  const getClip = (key, voice) => catalog.clips[key]?.[voice];
  const voices = report.channel >= 5 ? ["am_eric","am_liam"] : ["am_onyx"];
  const candidates = voices.flatMap(voice => {
    const units = [value.recipient, value.sender].filter(Boolean).map(id => "Fragments/id_" + id);
    if (units.some(key => !getClip(key, voice))) return [];
    let last = -1;
    const selected = new Set();
    for (const item of value.intents) {
      const intent = catalog.intents[item.id];
      const evidence = canonical(item.evidence);
      const index = message.indexOf(evidence);
      if (index < 0 || index < last || !intent.channels.includes(report.channel) ||
          !getClip(intent.clip, voice) || intent.assertion !== item.assertion) continue;
      last = index;
      selected.add(item.id);
    }
    const intents = [...selected];
    return [{voice, intents, keys:[...units, ...intents.map(id => catalog.intents[id].clip)]}];
  });
  const max = Math.max(0, ...candidates.map(candidate => candidate.intents.length));
  const best = candidates.filter(candidate => candidate.intents.length === max);
  if (!max) return {clips:[], intents:[], partial:true};
  const {voice, intents, keys} = best[randomInt(best.length)];
  return {voice, intents, clips:keys.map(key => voice + "/" + key),
    partial:value.partial || intents.length < value.intents.length};
}

function createIri(env, fetcher) {
  return createCloud(env, input, compose, fetcher);
}

module.exports = {createIri, compose};
