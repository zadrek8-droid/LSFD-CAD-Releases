"use strict";
const test = require("node:test");
const assert = require("node:assert/strict");
const path = require("node:path");
const {service} = require("../src/apparatus");
const data = path.resolve(__dirname, "../../client/resources/Apparatus/Guide");
const modules = require(path.join(data,"training.json"));
const manual = require(path.join(data,"manual.json"));
const diagrams = require(path.join(data,"diagrams.json"));

test("every training step resolves and reaches its expected state in isolated MFC practice", () => {
  const events = [];
  const api = service((client,type,payload) => events.push({client,type,payload:structuredClone(payload)}));
  const context = {v:1,unit:"dl:407",vehicle:407,kind:"pump"};
  const call = (client,op,fields={}) => api.handle(client,"", {...context,op,...fields},"test",0);
  call("student","bind");
  const generation = events.at(-1).payload.generation;
  const send = (op,fields) => call("student",op,{generation,...fields});
  assert.equal(modules.length,13);
  for (const module of modules) {
    assert.ok(diagrams.some(diagram=>diagram.id===module.diagram));
    send("practice");
    const initial = events.at(-1).payload.state;
    let practice = initial;
    for (const step of module.steps) {
      assert.ok(manual.cards.some(card=>card.key===step.key), step.key);
      if (step.value!==null)
        send("practiceInput",{key:step.key,value:step.value});
      const matches = state => step.checks.every(check => {
        const threshold=check.initial?initial[check.field]:check.value;
        return check.op===">" ? state[check.field]>threshold : state[check.field]<threshold;
      });
      for (let n=0;n<1200;n++) {
        api.tick(50);
        const event=events.findLast(e=>e.client==="student" && e.type==="apparatus.practice");
        practice=event.payload.state;
        if (matches(practice) && n>=8) break;
      }
      assert.ok(matches(practice), module.title+" ? "+step.key);
      if (step.value!==null)
        assert.equal(practice.controls[step.key],step.value);
    }
    send("practiceEnd");
  }
  call("observer","bind");
  const live=events.at(-1).payload.state;
  assert.equal(live.controls.engage,0);
  assert.equal(live.water,live.capacity);
});
