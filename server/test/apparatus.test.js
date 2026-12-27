const test=require("node:test"),assert=require("node:assert/strict");
const {pump,service,aerial}=require("../src/apparatus");
const profile={kind:"pump",capacity:100,supply:8,outlets:{left:12,right:9}};
test("fixed-step volume balance and isolated valves",()=>{
 const m=pump(profile),s=m.s;
 Object.assign(s.controls,{engage:1,throttle:1,left:1});
 for(let i=0;i<20000;i++){
   if(i===1000) Object.assign(s.controls,{inlet:1,fill:1});
   if(i===2000) s.controls.left=0;
   const before=s.water;
   m.step();
   assert.ok(Math.abs(before+.05*(s.external-s.flow)-s.water)<1e-9);
   assert.equal(s.flows.right,0);
   assert.ok(s.water>=0 && s.water<=100 && Number.isFinite(s.pressure));
   if(i===999) assert.ok(s.empty);
 }
 assert.equal(s.water,100);
});
test("independent supports, interlock, neutral",()=>{
 const axis={min:0,max:1,rate:1};
 const m=aerial({axes:{L:axis,R:axis,lift:axis},supports:["L","R"]});
 const run=()=>{for(let i=0;i<30;i++) m.step()};
 Object.assign(m.s.controls,{L:1,lift:1});run();
 assert.deepEqual(m.s.position,{L:1,R:0,lift:0});
 m.stop();m.s.controls.R=1;run();m.stop();m.s.controls.lift=.5;run();
 const h=m.s.position.lift;
 m.stop();run();assert.ok(h>0&&h<1);assert.equal(m.s.position.lift,h);
});
test("observer, exclusion, expiry, sequence, disconnect and reuse",()=>{
 const events=[],api=service((c,e,p)=>events.push(structuredClone({c,e,p})));
 api.register("A",profile);api.register("B",profile);
 const call=(c,op,p={},now=0)=>api.handle(c,"A",{v:1,unit:"A",op,...p},"id",now);
 call(1,"watch");call(2,"watch");
 const {generation}=events[0].p;
 call(1,"claim",{generation});
 const lease=events.at(-1).p.lease;
 const input={generation,lease,key:"engage",value:1,seq:2};
 call(1,"input",input);
 assert.throws(()=>call(1,"input",input));
 assert.throws(()=>call(2,"claim",{generation}));
 for(let i=0;i<4;i++)api.tick(100);
 assert.deepEqual(events.at(-1).p,events.at(-2).p);
 call(2,"watch",{unit:"B"});assert.equal(events.at(-1).p.state.controls.engage,0);
 api.tick(4100);call(2,"claim",{generation},4100);api.disconnect(2);
 call(1,"claim",{generation},4200);
 api.register("A",profile);call(1,"watch");
 assert.throws(()=>call(1,"input",{...input,seq:3}));
});

test("407 panel handoff keeps a single hydraulic state on the DL vehicle", () => {
  const events = [];
  const api = service((client, event, payload) => events.push({
    client, event, payload: structuredClone(payload),
  }));
  const vehicle = { v: 1, unit: "dl:407", vehicle: 407, kind: "pump" };
  const send = (client, op, fields = {}, now = 10) =>
    api.handle(client, null, { ...vehicle, ...fields, op }, op, now);
  send("left", "bind");
  send("right", "bind");
  const { generation } = events.at(-1).payload;
  assert.equal(events[0].payload.generation, generation);
  send("left", "claim", { generation });
  const leftLease = events.at(-1).payload.lease;
  send("left", "input", { generation, lease: leftLease, seq: 1, key: "engage", value: 1 });
  send("left", "input", { generation, lease: leftLease, seq: 2, key: "throttle", value: .6 });
  send("left", "input", { generation, lease: leftLease, seq: 3, key: "out30", value: .8 });
  for (let tick = 1; tick <= 30; ++tick) api.tick(tick * 50);
  assert.throws(() => send("right", "claim", { generation }, 1600), /Busy/);
  send("left", "release", { generation, lease: leftLease, seq: 4 }, 1600);
  send("right", "claim", { generation }, 1650);
  const rightLease = events.at(-1).payload.lease;
  assert.notEqual(rightLease, leftLease);
  send("right", "watch", {}, 1700);
  const snapshot = events.at(-1).payload.state;
  assert.ok(snapshot.rpm > 1000 && snapshot.flow > 0 && snapshot.water < snapshot.capacity);
  assert.equal(snapshot.controls.throttle, .6);
  send("right", "input", { generation, lease: rightLease, seq: 1, key: "inlet", value: 1 }, 1750);
  send("left", "watch", {}, 1800);
  assert.equal(events.at(-1).payload.state.controls.inlet, 1);
});

test("private practice runs the pump without taking the live operator slot", () => {
  const events = [];
  const api = service((client, event, payload) => events.push({
    client, event, payload: structuredClone(payload),
  }));
  const vessel = {v:1,unit:"dl:407",vehicle:407,kind:"pump"};
  const send = (client, op, fields={}) => api.handle(
    client,null,{...vessel,op,...fields},"request",0);
  send("student","bind");
  send("operator","bind");
  const {generation} = events.at(-1).payload;
  send("student","practice",{generation});
  send("operator","claim",{generation});
  send("student","practiceInput",{generation,key:"engage",value:1});
  send("student","practiceInput",{generation,key:"preset",value:1});
  send("student","practiceInput",{generation,key:"out93",value:.8});
  for(let i=1;i<=30;i++) api.tick(i*50);
  const sample = events.filter(event=>event.event==="apparatus.practice").at(-1);
  assert.equal(sample.client,"student");
  assert.ok(sample.payload.state.psi93>0 && sample.payload.state.flow>0);
  assert.equal(sample.payload.state.psi83,0);
  assert.ok(sample.payload.state.foam<50);
  send("operator","watch");
  assert.equal(events.at(-1).payload.state.rpm,0);
  send("student","practiceEnd",{generation});
  assert.throws(()=>send("student","practiceInput",{generation,key:"engage",value:1}));
});
