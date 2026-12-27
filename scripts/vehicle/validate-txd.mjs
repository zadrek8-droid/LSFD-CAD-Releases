import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import {pathToFileURL} from "node:url";

const [readerPath, originalPath, stagedPath] = process.argv.slice(2);
const {TXDReader} = await import(pathToFileURL(path.resolve(readerPath)));
function inspect(file) {
  const buffer = fs.readFileSync(file);
  const result = new TXDReader().parse(buffer.buffer.slice(buffer.byteOffset, buffer.byteOffset + buffer.byteLength));
  return result.textures;
}
const original = inspect(originalPath);
const staged = inspect(stagedPath);
assert.equal(staged.length, original.length + 2);
for (let i=0; i<original.length; ++i) {
  assert.equal(staged[i].name, original[i].name);
  assert.deepEqual(staged[i].imageData, original[i].imageData);
}
for (const name of ["lsfd_mdt_body", "lsfd_mdt_screen"]) {
  const matched = staged.filter(row => row.name === name);
  assert.equal(matched.length, 1);
  assert.ok(matched[0].imageData && matched[0].width && matched[0].height);
  console.log(name, matched[0].width, matched[0].height);
}
console.log("Validated", original.length, "original textures with GTA Scout");
