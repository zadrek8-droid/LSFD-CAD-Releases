import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { createRequire } from "node:module";
import { pathToFileURL } from "node:url";

const [scout, source, output] = process.argv.slice(2).map(value => path.resolve(value));
const { TXDReader } = await import(pathToFileURL(path.join(scout, "shared/TXDReader.js")));
const { PNG } = createRequire(path.join(scout, "package.json"))("pngjs");
const original = fs.readFileSync(source);
const version = original.readUInt32LE(8);
const decode = bytes => new TXDReader().parse(
  bytes.buffer.slice(bytes.byteOffset, bytes.byteOffset + bytes.byteLength)).textures;

function chunk(type, data) {
  const header = Buffer.alloc(12);
  header.writeUInt32LE(type, 0);
  header.writeUInt32LE(data.length, 4);
  header.writeUInt32LE(version, 8);
  return Buffer.concat([header, data]);
}

fs.mkdirSync(output, { recursive: true });
const existing = decode(original);
for (const texture of existing) {
  if (!texture.imageData || !/^[\w .-]+$/.test(texture.name)) continue;
  const png = new PNG({ width: texture.width, height: texture.height });
  png.data = Buffer.from(texture.imageData);
  fs.writeFileSync(path.join(output, texture.name.toLowerCase() + ".png"), PNG.sync.write(png));
}

const natives = [];
for (const red of [false, true]) {
  for (const on of [false, true]) {
    const name = "cab_led_" + (red ? "red" : "white") + (on ? "_on" : "");
    assert(!existing.some(texture => texture.name.toLowerCase() === name));
    const png = new PNG({ width: 128, height: 64 });
    const levels = red ? (on ? [225, 32, 24] : [100, 26, 22])
                       : (on ? [250, 242, 214] : [158, 155, 146]);
    for (let y = 0; y < png.height; y++) {
      for (let x = 0; x < png.width; x++) {
        const edge = Math.min(x, y, png.width - 1 - x, png.height - 1 - y);
        const rib = .9 + .1 * Math.cos(x * Math.PI / 3);
        const core = .91 + .09 * Math.sin(y * Math.PI / (png.height - 1));
        const gain = Math.min(1, .70 + edge * .075) * rib * core;
        const i = (y * png.width + x) * 4;
        levels.forEach((level, ch) => { png.data[i + ch] = Math.round(level * gain); });
        png.data[i + 3] = 255;
      }
    }
    fs.writeFileSync(path.join(output, name + ".png"), PNG.sync.write(png));
    // PC RenderWare D3D9 native raster with opaque 32-bit BGRA pixels.
    const raster = Buffer.alloc(92 + png.data.length);
    raster.writeUInt32LE(9, 0);
    raster.writeUInt32LE(0x1102, 4);
    raster.write(name, 8, "ascii");
    raster.writeUInt32LE(0x0600, 72);
    raster.writeUInt32LE(22, 76);
    raster.writeUInt16LE(png.width, 80);
    raster.writeUInt16LE(png.height, 82);
    raster.set([32, 1, 4, 0], 84);
    raster.writeUInt32LE(png.data.length, 88);
    for (let i = 0; i < png.data.length; i += 4) {
      raster.set([png.data[i + 2], png.data[i + 1], png.data[i], 255], 92 + i);
    }
    natives.push(chunk(21, Buffer.concat([chunk(1, raster), chunk(3, Buffer.alloc(0))])));
  }
}
assert.equal(original.readUInt32LE(0), 22);
assert.equal(original.readUInt32LE(12), 1);
assert.equal(original.readUInt32LE(16), 4);
const count = original.readUInt16LE(24);
let end = 28;
for (let i = 0; i < count; i++) {
  assert.equal(original.readUInt32LE(end), 21);
  end += 12 + original.readUInt32LE(end + 4);
}
const info = Buffer.from(original.subarray(12, 28));
info.writeUInt16LE(count + natives.length, 12);
const result = chunk(22, Buffer.concat([info, original.subarray(28, end), ...natives, original.subarray(end)]));
const verified = decode(result);
assert.deepEqual(verified.slice(0, count), existing);
assert.equal(verified.length, count + 4);
for (const texture of verified.slice(count)) {
  const expected = PNG.sync.read(fs.readFileSync(path.join(output, texture.name + ".png")));
  assert.equal(texture.width, expected.width);
  assert.equal(texture.height, expected.height);
  assert.deepEqual(Buffer.from(texture.imageData), expected.data);
}
fs.writeFileSync(path.join(output, "firetruk.txd"), result);
console.log(`GTA Scout decoded ${count} preserved rasters and four new rasters byte for byte`);
