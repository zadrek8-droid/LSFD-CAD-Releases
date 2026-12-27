"use strict";
const {randomUUID} = require("node:crypto");
const {z} = require("zod");
const clamp = (n,max=1,min=0)=>Math.min(max,Math.max(min,n));
const dt=.05;
const command=z.strictObject({
  vehicle:z.int().min(1).max(1999).optional(), kind:z.enum(["pump","aerial"]).optional(), v:z.literal(1), unit:z.string().min(1).max(32),
  op:z.enum(["bind","unbind","watch","leave","claim","renew","release","input","practice","practiceInput","practiceEnd"]),
  generation:z.uuid().optional(), lease:z.uuid().optional(),
  seq:z.int().nonnegative().optional(), key:z.string().max(32).optional(),
  value:z.number().min(-1).max(1).optional()
});

// Fictional values in litres, seconds, rpm and psi.
function pump({capacity,foamCapacity=50,supply,outlets}) {
  const controls={engage:0,tank:1,foam:1,inlet:0,throttle:0,governor:0,target:0,
    light:0,panelLight:0,workLight:0,backlight:0,shoreline:0,fill:0,reel:0,primer:0,auxL:0,auxR:0,
    capMainL:0,capMainR:0,capAuxL:0,capAuxR:0,capOne:0,capTwo:0,capThree:0,capFour:0,
    alarmMute:0,airShutoff:0,airOutlet:0,testIntake:0,testDischarge:0,testTransmission:0,
    idle:0,preset:0,increase:0,decrease:0};
  const coolers=[63,67,68,72,146,148,150,153,155].map(n=>"cooler"+n);
  for(const key of [...coolers,...Object.keys(outlets)]) controls[key]=0;
  const caps={out111:"capOne",out80:"capTwo",out86:"capThree",out83:"capFour"};
  const s={controls,foam:foamCapacity,foamCapacity,capacity,water:capacity,rpm:0,pressure:0,flow:0,flows:{},
    temperature:20,intake:0,external:0,consumption:0,recirculation:0,voltage:12.4,battery:.78,oil:0,
    low:false,empty:false,hot:false,dry:false,high:false,primed:false,air:0};
  function input(key,value) {
    if(!Object.hasOwn(controls,key)||value===undefined||value<0) throw Error("Invalid control");
    const c=controls;
    const setting=c.governor>=.5?"target":"throttle";
    if(value>=.5){
      if(key==="idle") c[setting]=0;
      if(key==="preset") c[setting]=.55;
      if(key==="increase") c[setting]=clamp(c[setting]+.05);
      if(key==="decrease") c[setting]=clamp(c[setting]-.05);
    }
    c[key]=value;
  }
  return {s,input,stop(){
    for(const key of ["idle","preset","increase","decrease","testTransmission","testIntake","testDischarge"])
      controls[key]=0;
  },step(){
    const c=controls, on=c.engage>=.5;
    const source=supply*clamp(c.inlet+.6*(c.capMainL+c.capMainR)+
      .35*(c.capAuxL*c.auxL+c.capAuxR*c.auxR));
    const available=source+s.water*c.tank/dt;
    s.primed=available>0 || (c.primer>.45 && (c.capMainL+c.capMainR+c.capAuxL+c.capAuxR)>0);
    const demand=c.governor>=.5 ? Math.sqrt(c.target)+(.01*(200*c.target-s.pressure)) : c.throttle;
    s.rpm+=((on?600+1800*clamp(demand):0)-s.rpm)*.1;
    s.intake=source>0?40*source/supply:available>0?3:c.primer>0?-8*c.primer:0;
    const head=on && available>0?200*(s.rpm/2400)**2/(1+(s.flow+s.recirculation)/100):0;
    s.pressure+=(head-s.pressure)*.15;
    const delivery = Math.sqrt(clamp(s.pressure/200));
    let sum=0;
    for(const [key,limit] of Object.entries(outlets)){
      const valve=c[key];
      const open=caps[key] ? c[caps[key]] : 1;
      sum+=s.flows[key]=on?limit*valve*open*delivery:0;
      if(/^out\d+$/.test(key)) s["psi"+key.slice(3)]=s.pressure*valve*(1-.22*open*delivery);
    }
    sum+=s.flows.reel=on?4*c.reel*delivery:0;
    s.flow=Math.min(sum,available);
    if(sum) for(const key in s.flows) s.flows[key]*=s.flow/sum;
    const foamFlow=((s.flows.out30||0)+(s.flows.out93||0)+(s.flows.out101||0))*c.foam*.03;
    s.foam=Math.max(0,s.foam-foamFlow*dt);
    s.recirculation=on ? Math.min(available-s.flow,9*c.fill*delivery) : 0;
    const refilling=Math.min(Math.max(0,source-s.flow),12*c.fill,(capacity-s.water)/dt);
    s.external=Math.min(source,s.flow)+refilling;
    s.consumption=s.flow-Math.min(s.flow,source);
    s.water=clamp(s.water+(refilling-s.consumption)*dt,capacity);
    const cooler=coolers.reduce((total,key)=>total+c[key],0)/coolers.length;
    s.temperature+=dt*((on?1-(s.flow+s.recirculation)/(10+s.flow+s.recirculation):0)
      -(.01+.15*cooler)*(s.temperature-20));
    const draw=Math.max(c.light,c.panelLight)+.8*c.workLight+.35*c.backlight;
    const charge=c.shoreline>=.5?.017:s.rpm>200?.009:0;
    s.battery=clamp(s.battery+dt*(charge-.003*draw));
    s.voltage=11.4+1.2*s.battery+(charge>0?1.3:0)-.18*draw;
    s.oil=s.rpm/36;
    s.air+=dt*((on?28:0)*(1-s.air/120)-24*(1-c.airShutoff)*c.airOutlet*s.air/120);
    s.hot=s.temperature>(s.hot?80:90);
    s.high=s.pressure>(s.high?170:185);
    s.low=s.water<capacity*(s.low?.25:.2);
    s.empty=s.water===0;
    s.dry=on && !available;
  }};
}

function aerial({axes,supports}){
  const controls={light:0,speaker:0},position={},speed={};
  for(const k in axes) controls[k]=position[k]=speed[k]=0;
  const stop=()=>{for(const k in axes) controls[k]=speed[k]=0;};
  return {s:{controls,position,speed},stop,step(){
    const ready=supports.every(k=>position[k]===axes[k].max);
    const parked=Object.keys(axes).every(k=>supports.includes(k)||position[k]===0);
    const deploying=supports.some(k=>controls[k]||speed[k]);
    for(const [k,a] of Object.entries(axes)){
      let allowed=supports.includes(k)?parked:ready&&!deploying;
      if(k.startsWith("foot") && controls[k]>0) allowed=allowed&&position["arm"+k.slice(-1)]>=.95;
      if(k.startsWith("arm") && controls[k]<0) allowed=allowed&&!position["foot"+k.slice(-1)];
      if(k==="turn"||k==="extend") allowed=allowed && position.lift>=.23;
      if(k==="lift"&&(position.turn||position.extend)&&position.lift<.25&&controls.lift<0) controls.lift=0;
      const target=allowed?controls[k]*a.rate:0;
      speed[k]=allowed?speed[k]+clamp(target-speed[k],a.rate*.15,-a.rate*.15):0;
      const next=position[k]+dt*speed[k];
      const lower=k==="lift" && (position.turn||position.extend) ? .23 : a.min;
      position[k]=clamp(next,a.max,lower);
      if(k==="turn" && !controls[k] && Math.abs(position[k])<.025) position[k]=speed[k]=0;
      if(next!==position[k]) speed[k]=0;
    }
  }};
}

function service(send){
  const fleet=new Map();
  // One ephemeral binding per DL vehicle in this MFC server.
  // Vehicle IDs are a routing hint only. They never confer authority.
  const profiles={
    pump:{kind:"pump",capacity:1800,foamCapacity:50,supply:35,outlets:Object.fromEntries(
      [30,74,76,80,83,86,93,101,104,111,123].map(i=>["out"+i,8]))},
    aerial:{kind:"aerial",supports:["armL","armR","footL","footR"],axes:{
      armL:{min:0,max:.96,rate:.32},armR:{min:0,max:.96,rate:.32},
      footL:{min:0,max:.19,rate:.08},footR:{min:0,max:.19,rate:.08},
      turn:{min:-1.4,max:1.4,rate:.22},lift:{min:0,max:1.1,rate:.18},
      extend:{min:0,max:5,rate:.85}}}
  };
  function retire(unit,v){
    for(const c of v.watchers) send(c,"apparatus.removed",{v:1,unit,generation:v.generation});
    register(unit,null);
  }
  function release(v){
    v.model.stop();
    v.owner=null;
    v.lease=null;
  }
  function disconnect(c){
    for(const [unit,v] of fleet){
      if(v.streams){v.streams.delete(c);if(!v.streams.size){retire(unit,v);continue;}}
      v.watchers.delete(c);
      v.practice.delete(c);
      if(v.owner===c) release(v);
    }
  }
  function register(unit,profile){
    const old=fleet.get(unit);
    if(old) release(old);
    if(!profile) return fleet.delete(unit);
    const model=profile.kind==="pump"?pump(profile):aerial(profile);
    fleet.set(unit,{model,generation:randomUUID(),deadlines:new Map(),watchers:new Set(),practice:new Map(),seq:0,previous:{},profile});
  }
  function handle(c,assigned,raw,id,now=performance.now()){
    const p=command.parse(raw);
    let v=fleet.get(p.unit);
    if(p.op==="bind"){
      if(!p.vehicle || !p.kind || p.unit!=="dl:"+p.vehicle)
        throw Error("Invalid vehicle scope");
      if(!v){
        if(fleet.size>=256) throw Error("Fleet limit");
        register(p.unit,profiles[p.kind]);v=fleet.get(p.unit);
        v.vehicle=p.vehicle;v.streams=new Map();
      }
      if(v.vehicle!==p.vehicle||v.profile.kind!==p.kind) throw Error("Profile mismatch");
      v.streams.set(c,now+12000);
      p.op="watch";
    }
    if(v?.streams && (v.vehicle!==p.vehicle||p.kind!==v.profile.kind||!(v.streams.get(c)>now))) throw Error("Binding mismatch");

    if(!v) throw Error("Unknown apparatus");
    const base={v:1,unit:p.unit,vehicle:v.vehicle,kind:v.profile.kind,generation:v.generation};
    if(p.op==="watch"){
      v.watchers.add(c);
      return send(c,"apparatus.snapshot",{...base,seq:v.seq,state:v.model.s},id);
    }
    if(!v.watchers.has(c)||p.generation!==v.generation) throw Error("Resync required");
    if(p.op==="leave"||p.op==="unbind"){
      v.streams?.delete(c);
      if(v.streams && !v.streams.size) return retire(p.unit,v);
      if(v.owner===c) release(v);
      v.practice.delete(c);
      return v.watchers.delete(c);
    }
    if(!v.streams && assigned!==p.unit) throw Error("Assignment required");
    if(p.op==="practice"){
      if(v.profile.kind!=="pump") throw Error("Pump practice required");
      if(v.owner===c) release(v);
      const model=pump(v.profile);
      v.practice.set(c,model);
      return send(c,"apparatus.practice",{...base,state:model.s},id);
    }
    if(p.op==="practiceEnd") return v.practice.delete(c);
    if(p.op==="practiceInput"){
      const model=v.practice.get(c);
      if(!model) throw Error("Practice not active");
      model.input(p.key,p.value);
      return send(c,"apparatus.practice",{...base,state:model.s,
        action:{key:p.key,value:p.value}},id);
    }
    if(v.owner && now>=v.until) release(v);
    if(p.op==="claim"){
      if(v.owner) throw Error("Busy");
      v.owner=c; v.until=now+4000; v.last=-1; v.lease=randomUUID();
      return send(c,"apparatus.granted",{...base,lease:v.lease,ttl:4000},id);
    }
    if(c!==v.owner||p.lease!==v.lease||!(p.seq>v.last)) throw Error("Expired or stale");
    if(p.op==="release") return release(v);
    if(p.op==="input" && v.profile.kind==="pump") v.model.input(p.key,p.value);
    if(p.op==="input" && v.profile.kind==="aerial"){
      const {key,value}=p;
      if(!Object.hasOwn(v.model.s.controls,key)||value===undefined||
        (value<0&&!Object.hasOwn(v.profile.axes||{},key))) throw Error("Invalid control");
      v.model.s.controls[key]=value;
      if(Object.hasOwn(v.profile.axes||{},key)) v.deadlines.set(key,now+450);
    }
    v.last=p.seq; v.until=now+4000;
    if(p.op==="renew") send(c,"apparatus.renewed",base,id);
  }
  function tick(now=performance.now()){
    for(const [unit,v] of fleet){
      if(v.streams){
        for(const [c,expiry] of v.streams) if(expiry<=now){
          if(v.owner===c)release(v);
          v.streams.delete(c);v.watchers.delete(c);v.practice.delete(c);
        }
        if(!v.streams.size){retire(unit,v);continue;}
      }
      if(v.owner && now>=v.until) release(v);
      for(const [key,deadline] of v.deadlines) if(now>=deadline){
        v.model.s.controls[key]=0; v.deadlines.delete(key);
      }
      v.model.step();
      for(const [c,model] of v.practice){
        model.step();
        if(((v.frame||0)+1)%4===0) send(c,"apparatus.practice",
          {v:1,unit,generation:v.generation,state:model.s});
      }
      if(!(v.frame=((v.frame||0)+1)%4) && v.watchers.size){
        const delta={};
        for(const [k,x] of Object.entries(v.model.s)){
          const encoded=JSON.stringify(x);
          if(v.previous[k]!==encoded) delta[k]=x;
          v.previous[k]=encoded;
        }
        if(!Object.keys(delta).length) continue;
        v.seq++;
        for(const c of v.watchers) send(c,"apparatus.delta",{v:1,unit,generation:v.generation,seq:v.seq,delta});
      }
    }
  }
  return {register,handle,disconnect,tick};
}
module.exports={service,pump,aerial};
