import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { createRequire } from "node:module";
import { pathToFileURL } from "node:url";

const [scout, source, output] = process.argv.slice(2).map(value => path.resolve(value));
const { TXDReader } = await import(pathToFileURL(path.join(scout, "shared/TXDReader.js")));
const { PNG } = createRequire(path.join(scout, "package.json"))("pngjs");
const bytes = fs.readFileSync(source);
const version = bytes.readUInt32LE(8);
const read = buffer => new TXDReader().parse(
  buffer.buffer.slice(buffer.byteOffset, buffer.byteOffset + buffer.byteLength)).textures;
console.log(read(bytes).map(t=>t.name).join(","))
for(const t of read(bytes))if(["pumppanel_d","panels_d","vehiclelights128","207metal"].includes(t.name))fs.writeFileSync(t.name+".png",PNG.sync.write({width:t.width,height:t.height,data:Buffer.from(t.imageData)}))
for(const t of read(bytes))if(/^(cad_[a-z0-9_]+|dinghyblack)$/.test(t.name))fs.writeFileSync(t.name+".png",PNG.sync.write({width:t.width,height:t.height,data:Buffer.from(t.imageData)}))

const gauges=read(bytes).find(t=>t.name==="cad_gauges");
if(gauges){
 assert.equal(gauges.width,1024);assert.equal(gauges.height,1024);
 const b=Buffer.from(gauges.imageData);
 for(let i=0;i<b.length;i+=4){const r=b[i];b[i]=b[i+2];b[i+2]=r;}
 fs.writeFileSync("gauges.bgra",b);
}
