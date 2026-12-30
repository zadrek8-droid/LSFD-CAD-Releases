const {test} = require("node:test");
const assert = require("node:assert/strict");
const {service} = require("../src/apparatus-sync");

test("visual drive relay supports handoff and late observers without a mechanism lease", () => {
  let now = 1000;
  const a = {publicObserver:true,sid:"a"}, b = {publicObserver:true,sid:"b"};
  const c = {publicObserver:true,sid:"c"};
  const events = [];
  const api = service((client,event,p)=>events.push({client,event,p}),()=>now);
  const call = (client,op,data={}) => {
    api.handle(client,{v:1,profile:"tiller-544-v131",vehicle:32,op,...data},"fixture");
  };
  const watch = (client,epoch) => call(client,"watch",{epoch,position:[0,0,0]});
  const last = client => events.findLast(item=>item.client === client);
  for (const client of [a,b,c]) call(client,"join",{scope:"fixture.invalid:7777"});
  watch(a);
  const {epoch} = last(a).p;
  assert.deepEqual(last(a).p.drive,{mode:false,angle:0,revision:0});
  watch(b);
  watch(a,epoch);
  watch(b);
  call(a,"drive",{epoch,mode:true,angle:.2});
  assert.equal(last(b).event,"apparatus.drive");
  assert.deepEqual(last(b).p.drive,{mode:true,angle:.2,revision:1});
  api.disconnect(a);
  call(b,"drive",{epoch,mode:true,angle:.35});
  assert.equal(last(b).p.drive.revision,2);
  watch(c);
  watch(b,epoch);
  watch(c);
  assert.equal(last(c).p.drive.angle,.35);
  assert.equal(last(c).p.state.supports,0);
  assert.equal(last(c).p.busy,false);
  call(b,"drive",{epoch,mode:true,angle:.8});
  assert.equal(last(b).p.code,"range");
  call(b,"drive",{epoch,mode:true,angle:.4});
  call(b,"drive",{epoch,mode:true,angle:.45});
  call(b,"drive",{epoch,mode:true,angle:.5});
  assert.equal(last(b).p.code,"rate");
  now += 100;
  call(b,"drive",{epoch,mode:false,angle:0});
  assert.deepEqual(last(c).p.drive,{mode:false,angle:0,revision:5});
  now += 100;
  call(b,"drive",{epoch,mode:true,angle:.25});
  api.disconnect(b);
  api.disconnect(c);
  call(a,"join",{scope:"fixture.invalid:7777"});
  watch(a);
  const replacement = last(a).p;
  assert.notEqual(replacement.epoch,epoch);
  assert.equal(replacement.drive.angle,.25);
  call(a,"drive",{epoch,mode:true,angle:.1});
  assert.equal(last(a).p.code,"instance");
});

test("Tiller lease expiration, rate and unobserved network ID reuse", () => {
  let now = 1000;
  const a = {publicObserver:true,sid:"a"}, b = {publicObserver:true,sid:"b"}, outsider = {};
  const events = [];
  const api = service((c,event,p)=>events.push({c,event,p}),()=>now);
  const call = (c,op,data={}) => {
    api.handle(c,{v:1,profile:"tiller-544-v131",vehicle:32,op,...data},"fixture");
    return events.at(-1);
  };
  assert.equal(call(outsider,"join",{scope:"fixture.invalid:7777"}).p.code,"unsupported");
  call(a,"join",{scope:"fixture.invalid:7777"});
  call(b,"join",{scope:"other.invalid:7777"});
  const position = [0,0,0], first = call(a,"watch",{position}).p;
  assert.notEqual(call(b,"watch",{position}).p.epoch,first.epoch);
  const {epoch,lease,state} = call(a,"acquire",{epoch:first.epoch}).p;
  const update = seq => call(a,"update",{epoch,lease,seq,stationary:true,
    state:{...state,supports:Math.min(.9,seq/100),motion:true}});
  for (let i=1; i<=30; ++i) {
    now += 67;
    if (i%10===0) call(a,"watch",{position,epoch});
    assert.equal(update(i).event,"apparatus.updated");
  }
  for (let i=31; i<=34; ++i)
    assert.equal(update(i).event,"apparatus.updated");
  assert.equal(update(35).p.code,"rate");
  now += 2410;
  call(a,"watch",{position,epoch});
  api.tick();
  assert.equal(update(36).p.code,"lease");
  call(a,"unwatch",{epoch});
  const replacement = call(a,"watch",{position}).p;
  assert.notEqual(replacement.epoch,epoch);
  assert.equal(replacement.state.supports,0);
  assert.equal(update(37).p.code,"instance");
});
