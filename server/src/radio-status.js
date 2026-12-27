const { z } = require("zod");
const { statusReport } = require("../../shared/radio/radio_recognition.json");
const units = require("../../shared/radio/radio_units.json");
const { channels } = require("../../shared/radio/radio_channels.json");

const schema = z.strictObject({
  channel: z.number().int().refine(id => channels.some(channel => channel.id === id)),
  slot: z.number().int().min(1).max(7),
  character: z.string().trim().min(1).max(60).regex(/^[\p{L}\p{N}_ .'-]+$/u),
  text: z.string().trim().min(1).max(256).regex(/^[^\x00-\x1f]*$/),
});
const ambiguous = new RegExp(statusReport.ambiguous);
const negated = new RegExp(statusReport.negated);
const patterns = Object.entries(statusReport.patterns)
  .map(([code, pattern]) => [code, new RegExp(pattern)]);
const names = Object.entries(units).flatMap(([id, aliases]) =>
  aliases.map(alias => [id, new RegExp("\\b(?:" + alias + ")\\b", "g")]));

function normalize(text) {
  return text.replace(/\{[a-f0-9]{6}(?:[a-f0-9]{2})?\}/gi, "")
    .normalize("NFD").replace(/\p{M}/gu, "").toLowerCase()
    .replace(/[^a-z0-9]+/g, " ").trim();
}

function statusReportFrom(input, catalog) {
  const report = schema.parse(input);
  const line = normalize(report.text);
  if (/[??]/u.test(report.text) || ambiguous.test(line))
    return;
  let unit, statement;
  for (const [id, pattern] of names) {
    if (id === "METRO") continue;
    for (const match of line.matchAll(pattern)) {
      if (unit && id !== unit) return;
      if (!unit || match.index === 0) {
        unit = id;
        statement = normalize(line.slice(0, match.index) + " " +
                              line.slice(match.index + match[0].length));
      }
    }
  }
  if (!unit || !Object.hasOwn(catalog.units, unit)) return;
  const matches = patterns.filter(([code, pattern]) =>
    Object.hasOwn(catalog.statuses, code) &&
    (!negated.test(statement) || code === "OOS") && pattern.test(statement));
  if (matches.length !== 1) return;
  return {
    payload: { id: unit, status: matches[0][0] },
    identity: JSON.stringify([report.channel, normalize(report.character), line]),
  };
}

module.exports = { statusReportFrom };
