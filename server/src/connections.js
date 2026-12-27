// Local connection metadata only. Never serialize request payloads, URL parameters or headers.
const fs = require("node:fs");
const path = require("node:path");
const { randomUUID } = require("node:crypto");
const instance = randomUUID().slice(0, 8);
const file = path.resolve("logs", "conexiones.log");
let bytes = 0, pending = 0, lost = 0, chain = Promise.resolve();
try {
  fs.mkdirSync(path.dirname(file), { recursive: true });
  if (fs.existsSync(file)) bytes = fs.statSync(file).size;
} catch (err) {
  console.error("LOG no disponible", err.code);
}
const safe = value => String(value).replace(/[\x00-\x1f\x7f-\x9f\u2028\u2029\u202a-\u202e\u2066-\u2069]/g, "").slice(0, 100);
function log(event, fields = {}) {
  if (pending >= 2048) { lost++; return; }
  const now = new Date();
  const stamp = new Date(now.getTime()-now.getTimezoneOffset()*60000).toISOString().slice(0,-1).replace("T"," ");
  const parts = [stamp, instance, event];
  if (lost) { parts.push("omitidos="+lost); lost=0; }
  for (const [k,v] of Object.entries(fields)) {
    if (v !== undefined) parts.push(k+"="+JSON.stringify(safe(v)));
  }
  const line = parts.join(" ");
  console.log(line);
  pending++;
  chain = chain.then(async () => {
    if (bytes >= 5*1024*1024) {
      await fs.promises.copyFile(file,file+".1");
      await fs.promises.truncate(file);
      bytes=0;
    }
    await fs.promises.appendFile(file,line+"\r\n");
    bytes+=Buffer.byteLength(line)+2;
  }).catch(err => console.error("LOG escritura fallida",err.code)).finally(()=>{pending--;});
}
function endpoint(socket) {
  return {
    ip: socket.remoteAddress, puerto: socket.remotePort, destino: socket.localAddress, puertoDestino:socket.localPort,
    origen: socket.remoteAddress===socket.localAddress ? "MISMO_PC":"REMOTO",
  };
}
function client(c) {
  return { ...c.addressInfo, sesion:c.sid.slice(0,8), usuario:c.name,
    desde:c.started, segundos:Math.floor((Date.now()-c.started)/1000), rol:c.admin?"Dispatcher":"Normal" };
}
let timer;
function refresh(wss,revision) {
  if(timer) return;
  timer=setTimeout(()=>{
    timer=null;
    const body=JSON.stringify({instance,pid:process.pid,updated:Date.now(),revision:revision(),
      clients:[...wss.clients].filter(c=>c.readyState===1&&c.sid).map(client)});
    const tmp=path.join(path.dirname(file),"activos."+process.pid+".tmp");
    chain=chain.then(async()=>{
      await fs.promises.writeFile(tmp,body);
      await fs.promises.rename(tmp,path.join(path.dirname(file),"activos.json"));
    }).catch(err=>console.error("Lista de conexiones",err.code));
  },150);
  timer.unref();
}
module.exports = {instance,log,endpoint,client,refresh,flush:()=>chain};
