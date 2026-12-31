const {createHash, randomUUID} = require("node:crypto");
const {performance} = require("node:perf_hooks");
const catalog = require("../../shared/radio/iri_catalog.json");
const aliases = require("../../shared/radio/radio_units.json");
const {models, requestBody, decide, selectIntents} = require("./iri-decisions");

const normalize = text => text.normalize("NFD").replace(/\p{M}/gu, "").toLowerCase();
const callsigns = Object.entries(aliases).flatMap(([id, patterns]) =>
  patterns.map(pattern => [id, new RegExp(`^(?:${pattern})$`, "i")]));
const identify = text => {
  const hits = new Set(callsigns.filter(([, pattern]) => pattern.test(text)).map(([id]) => id));
  return hits.size === 1 ? [...hits][0] : "";
};

// Only this vocabulary can leave MFC. Unknown tokens are never forwarded or guessed.
const words = new Set(normalize(`
  a al algo alta adicional ahi apoyo aqui aca ambos ambu ambulancia ambulancias andas
  area arma arrancamos arribado arribamos arresto ataque aun autorizacion aviso baleado
  baleados bala baja bajo bomba bomberos busqueda cabe cambio camino cancele cancela canal
  cardiaco cardiopulmonar caso casi cerca cierto cierre claro colision comando
  comenzamos comenzo como completa completo confirma confirmamos confirme confirmo
  con contacto control controlado controlamos copia copiado copias corto cpr cuartel
  cuando cuatro de del demora densidad denso desde detengan dirigirse dirijanse
  disparo disparos disponible disponibles dolor dos donde el ella empecemos emergencia
  en encargado encontramos engine envia envien equipo es escena espacioso espeso
  esa ese estacion estamos estar esta estan este esto evacuacion evacuando evacuamos
  extincion extinguido extintor fuera fuego fuga gas grande grave grua ha habido hace
  hacemos haciendo hay hemos herida heridas herido heridos hidrante horizontal hospi
  hospital hoy humo incidente inconsciente iniciamos iniciar interior la las le les lugar
  libre libres ligera ligero llegada llegado llegan llegamos llegamoz lleguen llegar
  lo los lspd luz maquina manda mandame mandanos manden mantenimiento mas mayday me
  medico medical menos metro mi mismo motobomba mucho multiple multiples nada nece
  necesita necesitamos necesito negativa negativo ni no nos nueva nueva otra otro
  ocupamos operativa operativo operativos orden paciente pacientes para paro partida
  pase pecho peligro pero personal piso poca policia policial por porque podria
  porfa posicion preparando presion presenta primaria principal primero prioridad
  problema pronto px queda quedamos quedaron quiere recibido recibe reciben recibes
  recibimos recepcion recursos responde respondiendo reten retiramos retirada retorno
  retornando rcp refuerzo refuerzos relevo repita reporta reportamos repuesto rescatado
  rescate rescue resucitacion respiracion respiratoria respondemos ruta rumbo salida
  salimos se segunda segundo secundarias seguimos segun seguro servicio si sin sitio
  sobre solicita solicitamos solicito somos soporte standby sube suministro tactica
  tactico tambien te tenemos termino tira tiroteo todavia todos toracico trabajando
  trafic trafico transmision transporta transportamos transportando transporte traslado
  trasladando trasladar tres truck tu un una unidad unidades urgente usar va vamos
  vamoz van ventilacion ventilamos ventilando vertical vez va vuelta ya y yo zona pa
`).trim().split(/\s+/));

function prepare(text) {
  const normalized = normalize(text);
  const header = normalized.match(/^([^,]{1,50}),\s*(.+)$/u);
  if (!header) return;
  let sender = identify(header[1]), recipient = "";
  if (!sender) {
    const candidates = [...header[1].matchAll(/\s+(de|para)\s+/g)].flatMap(match => {
      const left = identify(header[1].slice(0, match.index));
      const right = identify(header[1].slice(match.index + match[0].length));
      if (!left || !right || left === right) return [];
      return [match[1] === "de" ? [right,left] : [left,right]];
    });
    if (candidates.length !== 1) return;
    [[sender, recipient]] = candidates;
  }
  const clause = header[2];
  if (!/[a-z]/.test(clause) || !/^[a-z\s.,?!¿¡]+$/u.test(clause) ||
      (clause.match(/[a-z]+/g) ?? []).some(word => !words.has(word))) return;
  return {sender, recipient, clause};
}

function configuredNumber(value, fallback, min, max) {
  if (!/^\d+$/.test(value ?? "")) return fallback;
  return Math.min(max, Math.max(min, Number(value)));
}

const digest = parts => createHash("sha256").update(JSON.stringify(parts)).digest("hex");
const pacific = new Intl.DateTimeFormat("en-CA", {timeZone:"America/Los_Angeles", dateStyle:"short"});

function createCloud(env, input, compose, fetcher = fetch) {
  const key = env.GEMINI_API_KEY?.trim();
  const enabled = env.IRI_CLOUD_ENABLED === "true" && Boolean(key) &&
    env.IRI_CLOUD_FREE_PROJECT_CONFIRMED === "true";
  const live = enabled && env.IRI_CLOUD_FICTIONAL_TRAFFIC === "true";
  const model = models.includes(env.IRI_CLOUD_MODEL) ? env.IRI_CLOUD_MODEL : models[0];
  const timeout = configuredNumber(env.IRI_CLOUD_TIMEOUT_MS, 1600, 250, 4000);
  const rpm = configuredNumber(env.IRI_CLOUD_RPM, 200, 1, 200);
  const tpm = configuredNumber(env.IRI_CLOUD_TPM, 50000, 1, 50000);
  const rpd = configuredNumber(env.IRI_CLOUD_RPD, 10000, 1, 10000);
  const recent = [];
  const cache = new Map();
  const minute = [];
  const circuits = new Map(models.map(id => [id,{until:0, failures:0}]));
  let day = "", daily = 0, usedTokens = 0, queries = 0, errors = 0, latency = 0;
  let cacheHits = 0, fallbacks = 0, modelFallbacks = 0, processed = 0, active = 0;
  let health = enabled ? "AI READY" : "AI OFFLINE", activeModel = model;

  function rollQuota(now) {
    while (minute.length && now - minute[0].time >= 60000) minute.shift();
    const today = pacific.format(now);
    if (day !== today) { day = today; daily = 0; }
  }

  function diagnostics() {
    rollQuota(Date.now());
    return {health, provider:"Google Gemini", model:activeModel, enabled, live, processed,
      errors, queries, dailyUsed:daily, dailyLimit:rpd, tokens:usedTokens, cacheHits, fallbacks,
      modelFallbacks, latencyMs:queries ? Math.round(latency / queries) : 0, queued:active};
  }

  function reserve(request) {
    const now = Date.now();
    rollQuota(now);
    // UTF-8 byte length overestimates the normal token count. Reconcile after the response.
    const tokens = Buffer.byteLength(JSON.stringify(request));
    if (daily >= rpd || minute.length >= rpm ||
        minute.reduce((sum, entry) => sum + entry.tokens, tokens) > tpm) return;
    const entry = {time:now, tokens};
    minute.push(entry);
    daily++;
    queries++;
    return entry;
  }

  function backoff(circuit, response) {
    circuit.failures++;
    if (response?.http === 429) {
      const retry = response.retryAfter;
      const ms = /^\d+$/.test(retry ?? "") ? Number(retry) * 1000 : Date.parse(retry) - Date.now();
      circuit.until = Date.now() + Math.max(60000, Number.isFinite(ms) ? ms : 0);
    } else if (circuit.failures >= 3 || [401,403,404].includes(response?.http)) {
      circuit.until = Date.now() + 30000;
    }
  }

  async function classify(report, prepared, deadline) {
    for (const id of model === models[0] ? models : [model]) {
      const circuit = circuits.get(id);
      const remaining = Math.floor(deadline - performance.now());
      if (remaining < 100 || circuit.until > Date.now()) continue;
      const request = requestBody(id, report.channel, prepared.clause);
      const reservation = reserve(request);
      if (!reservation) return;
      const start = performance.now();
      let response;
      try {
        if (id !== model) modelFallbacks++;
        const budget = id === models[0] && remaining > 450 ? Math.floor(remaining * .65) : remaining;
        response = await decide(key, request, AbortSignal.timeout(budget), fetcher);
        if (!response.scores) throw Error("Decision HTTP error");
        reservation.tokens = response.tokens;
        usedTokens += response.tokens;
      } catch {
        errors++;
        health = "AI DEGRADED";
        backoff(circuit, response);
        continue;
      } finally {
        latency += performance.now() - start;
      }
      circuit.failures = 0;
      health = "AI ONLINE";
      activeModel = id;
      const selected = selectIntents(response.scores, prepared.clause, id === models[0] ? .94 : .96);
      if (!selected.length || selected.length > 8 || performance.now() >= deadline) continue;
      const intents = selected.map(intent => ({
        id:intent, assertion:catalog.intents[intent].assertion, evidence:report.text,
      }));
      const result = compose({ambiguous:false, partial:false, intents,
        sender:prepared.sender, recipient:prepared.recipient}, report);
      if (result.clips.length) return {...result, sender:prepared.sender, recipient:prepared.recipient};
    }
  }

  function submit(payload, peer, reply, synthetic = false) {
    const report = input.parse(payload);
    const prepared = enabled && (synthetic || live) && prepare(report.text);
    const fallback = () => { fallbacks++; reply({...diagnostics(), fallback:true}); };
    if (!prepared) return fallback();
    const now = performance.now();
    while (recent.length && now - recent[0].time > 850) recent.shift();
    const identity = digest([synthetic, report.channel, normalize(report.character), normalize(report.text)]);
    const match = recent.find(item => item.identity === identity && !item.peers.has(peer));
    if (match) {
      match.peers.add(peer);
      if (match.output) reply(match.output);
      else match.listeners.push(reply);
      return;
    }
    if (recent.length >= 128) return fallback();
    const event = {identity, time:now, id:randomUUID(), peers:new Set([peer]), listeners:[reply]};
    recent.push(event);
    const cacheKey = digest([report.channel, prepared.sender, prepared.recipient, prepared.clause]);
    function finish(result) {
      if (event.output) return;
      clearTimeout(timer);
      if (result) processed++;
      else fallbacks++;
      event.output = {...result, ...diagnostics(), fallback:!result, eventId:event.id, channel:report.channel,
        last:{latencyMs:Math.round(performance.now() - now), intents:result?.intents ?? []}};
      for (const listener of event.listeners.splice(0)) listener(event.output);
    }
    const timer = setTimeout(() => finish(), timeout);
    const cached = cache.get(cacheKey);
    if (cached?.until > now) {
      cacheHits++;
      return finish(cached.result);
    }
    if (active >= 4) return finish();
    active++;
    void classify(report, prepared, now + timeout).then(result => {
      if (event.output) return;
      if (result) {
        if (cache.size >= 128) cache.delete(cache.keys().next().value);
        cache.set(cacheKey, {until:performance.now()+30000, result});
      }
      finish(result);
    }).catch(() => finish()).finally(() => active--);
  }

  return {submit, diagnostics};
}

module.exports = {createCloud, prepare};
