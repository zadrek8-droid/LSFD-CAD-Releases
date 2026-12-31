const assert = require("node:assert/strict");
const test = require("node:test");
const { createIri, compose } = require("../src/iri");
const { selectIntents } = require("../src/iri-decisions");
const report = {channel:2, slot:7, character:"Synthetic Character",
  text:"Metro de Rescue 811, llegamos, tenemos heridos de bala, necesito policía"};
const reply = {
  sender:"RA811", recipient:"METRO", ambiguous:false, partial:false,
  intents:[
    {id:"on_scene", assertion:"confirmed", evidence:"llegamos"},
    {id:"request_police", assertion:"requested", evidence:"necesito policía"},
  ],
};
const endpoint = {GEMINI_API_KEY:"fixture-only", IRI_CLOUD_ENABLED:"true",
  IRI_CLOUD_FREE_PROJECT_CONFIRMED:"true", IRI_CLOUD_FICTIONAL_TRAFFIC:"true"};
const resultFor = options => {
  const {questions} = JSON.parse(options.body);
  const answers = Object.fromEntries(Object.keys(questions).map(id => {
    const score = ["on_scene","request_police"].includes(id) ? .999 : .01;
    return [id,{type:"noul",noul:score,confidence:score}];
  }));
  return Response.json({answers,usage:{total_input_tokens:3000,total_output_tokens:0}});
};
test("dispatch composition keeps one voice and one caller header", () => {
  const sequence = compose(reply, report);
  assert.deepEqual(sequence.clips, ["am_onyx/Fragments/id_METRO","am_onyx/Fragments/id_RA811",
    "am_onyx/Fragments/on_scene","am_onyx/Fragments/request_police"]);
});
test("unknown clips, hallucinated evidence and unauthorized voice combinations", () => {
  assert.throws(() => compose({...reply,intents:[{id:"../../etc/passwd",assertion:"confirmed",evidence:"llegamos"}]}, report));
  assert.deepEqual(compose({...reply,intents:[
    {id:"on_scene",assertion:"negated",evidence:"llegamos"},
    {id:"request_police",assertion:"requested",evidence:"no existe"},
  ]}, report).clips, []);
  const tac = compose({...reply,recipient:"",intents:[
    {id:"ventilation",assertion:"confirmed",evidence:"ventilación"},
  ]}, {...report,channel:5,text:"Rescue 811 iniciando ventilación"});
  assert.ok(tac.clips.length && tac.clips.every(clip => /^am_(eric|liam)\//.test(clip)));
});
test("correlates global relays, preserves repeat events and caches results", async () => {
  let runs = 0;
  const iri = createIri(endpoint, async (url, options) => {
    assert.equal(url, "https://generativelanguage.googleapis.com/v1beta/decisions");
    assert.equal(options.headers["x-goog-api-key"], "fixture-only");
    assert.equal(JSON.parse(JSON.parse(options.body).input).radio_quote,
      "llegamos, tenemos heridos de bala, necesito policia");
    runs++;
    return resultFor(options);
  });
  const submit = (payload, socket) => new Promise(resolve => iri.submit(payload,socket,resolve));
  const [a,b] = await Promise.all([submit(report,"A"),submit({...report,slot:1},"B")]);
  const [c,d] = await Promise.all([submit(report,"A"),submit(report,"B")]);
  assert.equal(runs,1);
  assert.equal(a.eventId,b.eventId);
  assert.equal(c.eventId,d.eventId);
  assert.notEqual(a.eventId,c.eventId);
  assert.equal(c.cacheHits,1);
  assert.equal(c.health,"AI ONLINE");
  assert.equal(c.fallback,false);
  assert.deepEqual(c.intents,["on_scene","request_police"]);
});
test("privacy guard and free-tier gate avoid external requests", async () => {
  let requests = 0;
  const fetcher = async (_, options) => { requests++; return resultFor(options); };
  const iri = createIri(endpoint, fetcher);
  for (const message of ["RA811 para Metro, mi contrase?a es secreta",
    "Metro de RA811, mi tel?fono es 5551231234", "Metro de RA811, el paciente es Jorge",
    "RA999 para Metro, llegamos", "Metro de RA811, calle falsa numero 17"]) {
    const response = await new Promise(resolve => iri.submit({...report,text:message},"A",resolve));
    assert.equal(response.fallback,true);
  }
  const disabled = createIri({...endpoint, IRI_CLOUD_FREE_PROJECT_CONFIRMED:"false"}, fetcher);
  const response = await new Promise(resolve => disabled.submit(report,"A",resolve,true));
  assert.equal(response.fallback,true);
  const synthetic = createIri({...endpoint, IRI_CLOUD_FICTIONAL_TRAFFIC:"false"}, fetcher);
  assert.equal((await new Promise(resolve => synthetic.submit(report,"A",resolve))).fallback,true);
  assert.equal(requests,0);
  assert.equal((await new Promise(resolve => synthetic.submit(report,"A",resolve,true))).fallback,false);
  assert.equal(requests,1);
});
test("429 is isolated to the model and invalid answers fail closed", async () => {
  const attempts = [];
  const iri = createIri(endpoint, async (_,options) => {
    const {model} = JSON.parse(options.body);
    attempts.push(model);
    return model === "gemini-decision-2" ? Response.json({}, {status:429}) :
      Response.json({answers:{}});
  });
  const output = await new Promise(resolve => iri.submit(report,"A",resolve));
  assert.equal(output.fallback,true);
  assert.equal(output.errors,2);
  assert.equal(output.dailyUsed,2);
  await new Promise(resolve => iri.submit(report,"A",resolve));
  assert.deepEqual(attempts,["gemini-decision-2","gemini-decision-1","gemini-decision-1"]);
});
test("expired responses cannot replay a transmission", async () => {
  let calls = 0, done;
  const pending = new Promise(resolve => done = resolve);
  const iri = createIri({...endpoint, IRI_CLOUD_TIMEOUT_MS:"250", IRI_CLOUD_MODEL:"gemini-decision-1"},
    async (_,options) => { await pending; return resultFor(options); });
  const output = await new Promise(resolve => iri.submit(report,"A", value => {calls++; resolve(value);}));
  assert.equal(output.fallback,true);
  done();
  await new Promise(resolve => setImmediate(resolve));
  assert.equal(calls,1);
});
test("questions, negations, orders and hypothetical reports cannot yield a state clip", () => {
  const reported = {on_scene:.999};
  for (const text of ["¿ya están en el lugar?", "no estamos en el lugar", "lleguen al lugar",
    "si llegamos, no hagan nada"]) {
    assert.deepEqual(selectIntents(reported,text,.94),[]);
  }
  assert.deepEqual(selectIntents(reported,"ya estamos acá",.94),["on_scene"]);
});
