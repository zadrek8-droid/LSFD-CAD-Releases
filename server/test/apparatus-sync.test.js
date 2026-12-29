const {test} = require("node:test");
const assert = require("node:assert/strict");
const {service} = require("../src/apparatus-sync");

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
