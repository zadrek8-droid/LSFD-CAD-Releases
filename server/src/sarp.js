const baseUrl = "https://api.gta-rol.com/api";
const object = (value) => value !== null && typeof value === "object" && !Array.isArray(value);
const characterId = (id) => Number.isSafeInteger(id) && id > 0;

function retryDelay(header, now) {
  if (!header) return 0;
  if (/^\d+$/.test(header)) return Math.min(Number(header) * 1000, Number.MAX_SAFE_INTEGER / 2);
  const time = Date.parse(header);
  return Number.isFinite(time) ? Math.min(Math.max(0, time - now), Number.MAX_SAFE_INTEGER / 2) : 0;
}

async function readJson(response) {
  if (!/^application\/(?:json|[-\w.+]+\+json)(?:\s*;|$)/i.test(
    response.headers.get("content-type") || ""
  )) {
    await response.body?.cancel();
    return { error: "unexpected-content-type" };
  }
  if (!response.body) return { error: "empty-response" };
  const reader = response.body.getReader();
  const chunks = [];
  let size = 0;
  try {
    while (true) {
      const {done, value} = await reader.read();
      if (done) break;
      size += value.byteLength;
      if (size > 4 * 1024 * 1024) {
        await reader.cancel();
        return {error: "response-too-large"};
      }
      chunks.push(value);
    }
  } finally {
    reader.releaseLock();
  }
  try {
    const text = new TextDecoder("utf-8", {fatal: true}).decode(Buffer.concat(chunks));
    return {value: JSON.parse(text)};
  } catch {
    return {error: "invalid-json"};
  }
}

function createSarp(env, {fetcher = fetch, now = Date.now,
    sleep = (ms) => new Promise(resolve => setTimeout(resolve, ms))} = {}) {
  const token = env.SARP_API_TOKEN || "";
  const faction = env.LSFD_FACTION_ID || "";
  const target = (env.SARP_API_BASE_URL || baseUrl).replace(/\/$/, "");
  const interval = Number(env.SARP_PROBE_CACHE_MS || 300000);
  const configuration = !token ? "disabled" :
    target !== baseUrl || !/^[\x21-\x7e]{1,512}$/.test(token) ||
    (faction && !/^[1-9]\d{0,14}$/.test(faction)) ||
    !Number.isSafeInteger(interval) || interval < 30000 || interval > 1800000
      ? "invalid-configuration" : "configured";
  const routes = [
    {name: "factions", path: "/factions/", valid: Array.isArray},
    {name: "presence", path: "/public/global-metrics/online",
      valid: (data) => Array.isArray(data) && data.every(row => object(row) && characterId(row.character_id))},
  ];
  if (faction) routes.push(
    {name: "faction", path: "/factions/" + faction, valid: object},
    {name: "roster", path: "/my-faction/faction/" + faction, valid: object},
    {name: "ranks", path: "/my-faction/ranks/" + faction, valid: Array.isArray},
    {name: "divisions", path: "/my-faction/divisions/" + faction, valid: Array.isArray},
    {name: "slots", path: "/my-faction/slots/" + faction, valid: Array.isArray},
    {name: "motd", path: "/my-faction/faction/motd/" + faction,
      valid: (data) => object(data) && typeof data.motd === "string"},
  );
  const results = new Map();
  let requests = 0;
  let errors = 0;
  let failureStreak = 0;
  let lastValidAt = 0;
  let lastStart;
  let nextAllowedAt = 0;
  let inflight;

  function status() {
    const timestamp = now();
    return {
      configuration, factionConfigured: !!faction, requests, errors, lastValidAt, nextAllowedAt,
      checks: routes.map(({name}) => {
        const entry = results.get(name);
        return {
          name, http: entry?.http || 0, error: entry?.error || "",
          checkedAt: entry?.checkedAt || 0, validAt: entry?.validAt || 0,
          stale: !entry?.validAt || timestamp - entry.validAt >= interval,
        };
      }),
    };
  }

  async function check(route) {
    const prior = results.get(route.name);
    if (prior && now() - prior.checkedAt < interval) return;
    if (lastStart !== undefined) {
      const spacing = lastStart + 1100 - now();
      if (spacing > 0) await sleep(spacing);
    }
    lastStart = now();
    requests++;
    let http = 0;
    let error = "";
    let delay = 0;
    try {
      const response = await fetcher(target + route.path, {
        method: "GET", headers: {Authorization: "Bearer " + token, Accept: "application/json"},
        redirect: "manual", signal: AbortSignal.timeout(6000),
      });
      http = response.status;
      if (response.ok) {
        const parsed = await readJson(response);
        error = parsed.error || (route.valid(parsed.value) ? "" : "unexpected-shape");
      } else {
        error = ({401: "unauthorized", 403: "forbidden", 429: "rate-limited"})[http] || "http-error";
        if (http === 429 || http === 503)
          delay = retryDelay(response.headers.get("retry-after"), now());
        await response.body?.cancel();
      }
    } catch {
      error = "transport-error";
    }
    const checkedAt = now();
    let validAt = prior?.validAt || 0;
    if (error) errors++;
    else lastValidAt = validAt = checkedAt;
    results.set(route.name, {http, error, checkedAt, validAt});
    if (http === 429 || http >= 500 || error === "transport-error") {
      failureStreak = Math.min(failureStreak + 1, 6);
      nextAllowedAt = checkedAt + Math.max(delay, 10000 * 2 ** (failureStreak - 1));
    } else if (http === 401 || (http === 403 && route.name === "factions")) {
      // A rejection on the publicly documented list may come from the edge.
      nextAllowedAt = checkedAt + interval;
    } else {
      failureStreak = 0;
    }
  }

  async function run() {
    for (const route of routes) {
      if (now() < nextAllowedAt) break;
      await check(route);
    }
    return status();
  }

  function refresh() {
    if (configuration !== "configured") return Promise.resolve(status());
    inflight ??= run().finally(() => { inflight = undefined; });
    return inflight;
  }

  return {status, refresh};
}

module.exports = {createSarp};
