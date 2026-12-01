// Builds the Yandex Games upload from dist/: index.html at the root, forward-slash paths only,
// no spaces or Cyrillic in names (rule 1.22), at most 100 MB unpacked (rule 1.21).
// Usage: npm run build && node tools/package-yandex.mjs [out.zip]
import fs from 'node:fs';
import path from 'node:path';
import zlib from 'node:zlib';
import { fileURLToPath } from 'node:url';
const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const dist = path.join(root, 'dist'), out = path.resolve(process.argv[2] ?? path.join(root, 'SCP087_Yandex.zip'));
const files = [];
(function walk(dir) { for (const e of fs.readdirSync(dir, { withFileTypes: true })) { const p = path.join(dir, e.name); if (e.isDirectory()) walk(p); else files.push(p); } })(dist);
const names = files.map(f => path.relative(dist, f).split(path.sep).join('/')).sort();
const bad = names.filter(n => /[\sЀ-ӿ\\]/.test(n));
if (bad.length) throw Error('Invalid file names for Yandex Games: ' + bad.join(', '));
if (!names.includes('index.html')) throw Error('index.html must be at the archive root');
const total = files.reduce((s, f) => s + fs.statSync(f).size, 0);
if (total > 100 * 1000 * 1000) throw Error(`Build is ${(total / 1e6).toFixed(1)} MB; the limit is 100 MB`);
const table = new Uint32Array(256).map((_, n) => { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; return c >>> 0; });
const crc32 = b => { let c = 0xffffffff; for (const x of b) c = table[(c ^ x) & 255] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; };
const parts = [], central = [];let offset = 0;
for (const name of names) {
  const data = fs.readFileSync(path.join(dist, name)), packed = zlib.deflateRawSync(data, { level: 9 });
  const store = packed.length >= data.length, body = store ? data : packed, crc = crc32(data), fname = Buffer.from(name, 'utf8');
  const local = Buffer.alloc(30); local.writeUInt32LE(0x04034b50, 0); local.writeUInt16LE(20, 4); local.writeUInt16LE(0x0800, 6); local.writeUInt16LE(store ? 0 : 8, 8);
  local.writeUInt16LE(0, 10); local.writeUInt16LE(0x21, 12); local.writeUInt32LE(crc, 14); local.writeUInt32LE(body.length, 18); local.writeUInt32LE(data.length, 22); local.writeUInt16LE(fname.length, 26);
  const entry = Buffer.alloc(46); entry.writeUInt32LE(0x02014b50, 0); entry.writeUInt16LE(0x031e, 4); entry.writeUInt16LE(20, 6); entry.writeUInt16LE(0x0800, 8); entry.writeUInt16LE(store ? 0 : 8, 10);
  entry.writeUInt16LE(0, 12); entry.writeUInt16LE(0x21, 14); entry.writeUInt32LE(crc, 16); entry.writeUInt32LE(body.length, 20); entry.writeUInt32LE(data.length, 24); entry.writeUInt16LE(fname.length, 28);
  entry.writeUInt32LE((0o100644 << 16) >>> 0, 38); entry.writeUInt32LE(offset, 42);
  parts.push(local, fname, body); central.push(entry, fname); offset += 30 + fname.length + body.length;
}
const dir = Buffer.concat(central), end = Buffer.alloc(22);
end.writeUInt32LE(0x06054b50, 0); end.writeUInt16LE(names.length, 8); end.writeUInt16LE(names.length, 10); end.writeUInt32LE(dir.length, 12); end.writeUInt32LE(offset, 16);
fs.writeFileSync(out, Buffer.concat([...parts, dir, end]));
console.log(`${path.relative(process.cwd(), out)}: ${names.length} files, ${(total / 1e6).toFixed(1)} MB unpacked, ${(fs.statSync(out).size / 1e6).toFixed(1)} MB zipped`);
