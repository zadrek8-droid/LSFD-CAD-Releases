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
function chunk(kind, payload) {
  const header = Buffer.alloc(12);
  header.writeUInt32LE(kind);
  header.writeUInt32LE(payload.length, 4);
  header.writeUInt32LE(version, 8);
  return Buffer.concat([header, payload]);
}
const existing = read(bytes);
const body = existing.find(texture => texture.name === "lsfd_mdt_body");
assert.equal(body.width, 512);
assert.equal(body.height, 512);
const variants = [
  ["lsfd_mdt_body_on", false, true],
  ["lsfd_mdt_body_night", true, false],
  ["lsfd_mdt_body_night_on", true, true],
];
const expected = new Map();
const additions = variants.map(([name, night, powered]) => {
  const png = new PNG({ width: body.width, height: body.height });
  png.data = Buffer.from(body.imageData);
  for (let y = 2; y < 78; ++y)
    for (let x = 2; x < 510; ++x) {
      const i = (y * 512 + x) * 4;
      const level = Math.min(...png.data.subarray(i, i + 3));
      if (night && level > 102) {
        const mix = Math.min(.9, (level - 102) / 130);
        [221, 218, 188].forEach((value, channel) => {
          png.data[i + channel] = Math.round(png.data[i + channel] * (1 - mix) + value * mix);
        });
      }
    }
  if (powered) {
    for (let y = 145; y < 162; ++y)
      for (let x = 307; x < 394; ++x) {
        const i = (y * 512 + x) * 4;
        const position = y < 153 ? .92 : .62;
        [119, 207, 118].forEach((value, channel) => {
          png.data[i + channel] = Math.round(value * position);
        });
      }
  }
  expected.set(name, png.data);
  const raster = Buffer.alloc(92 + png.data.length);
  raster.writeUInt32LE(9, 0);
  raster.writeUInt32LE(0x1102, 4);
  raster.write(name, 8, "ascii");
  raster.writeUInt32LE(0x0600, 72);
  raster.writeUInt32LE(22, 76);
  raster.writeUInt16LE(512, 80);
  raster.writeUInt16LE(512, 82);
  raster.set([32, 1, 4, 0], 84);
  raster.writeUInt32LE(png.data.length, 88);
  for (let i = 0; i < png.data.length; i += 4)
    raster.set([png.data[i + 2], png.data[i + 1], png.data[i], png.data[i + 3]], 92 + i);
  return chunk(21, Buffer.concat([chunk(1, raster), chunk(3, Buffer.alloc(0))]));
});
assert.equal(bytes.readUInt32LE(0), 22);
assert.equal(bytes.readUInt32LE(12), 1);
assert.equal(bytes.readUInt32LE(16), 4);
const count = bytes.readUInt16LE(24);
let end = 28;
for (let i = 0; i < count; ++i) {
  assert.equal(bytes.readUInt32LE(end), 21);
  end += 12 + bytes.readUInt32LE(end + 4);
}
const header = Buffer.from(bytes.subarray(12, 28));
header.writeUInt16LE(count + additions.length, 12);
const result = chunk(22, Buffer.concat([header, bytes.subarray(28, end), ...additions, bytes.subarray(end)]));
const verified = read(result);
assert.deepEqual(verified.slice(0, count), existing);
assert.equal(verified.length, count + additions.length);
for (const texture of verified.slice(count))
  assert.deepEqual(Buffer.from(texture.imageData), expected.get(texture.name));
fs.writeFileSync(output, result);
console.log(`GTA Scout validated ${count} unchanged rasters and ${additions.length} MDT variants.`);
