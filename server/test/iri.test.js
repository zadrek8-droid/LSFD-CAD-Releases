const assert = require("node:assert/strict");
const test = require("node:test");
const { createIri, compose } = require("../src/iri");
const report = {channel:2, slot:7, character:"Synthetic Character",
  text:"Metro de Rescue 811, llegamos, tenemos heridos de bala, necesito policía"};
const reply = {
  sender:"RA811", recipient:"METRO", ambiguous:false, partial:false,
  intents:[
    {id:"on_scene", assertion:"confirmed", evidence:"llegamos"},
    {id:"request_police", assertion:"requested", evidence:"necesito policía"},
  ],
};
const endpoint = {IRI_URL:"http://iri-inference:8080"};
const ok = content => Response.json({choices:[{message:{content:JSON.stringify(content)}}]});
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
test("correlates relays across slots and preserves repeated transmissions", async () => {
  let runs = 0;
  const iri = createIri(endpoint, async url => {
    if (url.pathname === "/health") return Response.json({status:"ok"});
    runs++;
    return ok(reply);
  });
  const submit = (payload, socket) => new Promise(resolve => iri.submit(payload,socket,resolve));
  const [a,b,c,d] = await Promise.all([submit(report,"A"),submit({...report,slot:1},"B"),
    submit(report,"A"),submit(report,"B")]);
  assert.equal(runs,2);
  assert.equal(a.eventId,b.eventId);
  assert.equal(c.eventId,d.eventId);
  assert.notEqual(a.eventId,c.eventId);
  assert.equal(c.health,"AI ONLINE");
});
test("loading, malformed results and sensitive input select fallback", async () => {
  let requests = 0;
  const iri = createIri(endpoint, async url => {
    if (url.pathname === "/health") return Response.json({status:"ok"});
    requests++;
    return ok({unexpected:true});
  });
  const result = await new Promise(resolve => iri.submit(report,"A",resolve));
  assert.equal(result.fallback,true);
  assert.equal(result.errors,1);
  const blocked = await new Promise(resolve => iri.submit({...report,text:"mi contraseña es secreta"},"A",resolve));
  assert.equal(blocked.fallback,true);
  assert.equal(requests,1);
  const loading = createIri(endpoint, async () =>
    Response.json({error:{message:"Loading model"}},{status:503}));
  const retry = await new Promise(resolve => loading.submit(report,"A",resolve));
  assert.equal(retry.health,"MODEL LOADING");
  assert.equal(retry.fallback,true);
});
