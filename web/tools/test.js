const fs = require('fs'), path = require('path'), { SevenZipOpen } = require('/tmp/sz/sevenzip.js');
let fail = 0;
for (const m of ['lzma2', 'lzma', 'copy', 'mixed', 'lzma2-enc', 'lc0lp2']) {
  const fd = fs.openSync(`/tmp/sz/t/${m}.7z`, 'r'), size = fs.fstatSync(fd).size;
  const readAt = (o, l) => { const b = Buffer.alloc(l); fs.readSync(fd, b, 0, l, o); return new Uint8Array(b.buffer, b.byteOffset, l); };
  const t0 = Date.now();
  const arc = SevenZipOpen(readAt, size);
  const cache = new Map(); let bytes = 0, ok = 0, bad = [];
  for (const f of arc.files) {
    let data;
    if (f.folder < 0) data = new Uint8Array(0);
    else { if (!cache.has(f.folder)) cache.set(f.folder, arc.decodeFolder(f.folder)); data = cache.get(f.folder).subarray(f.offset, f.offset + f.size); }
    const src = path.join('/tmp/sz/t/in', f.name);
    const exp = fs.existsSync(src) ? fs.readFileSync(src) : (f.name === 'empty.txt' ? Buffer.alloc(0) : null);
    if (exp && Buffer.compare(Buffer.from(data), exp) === 0) ok++; else bad.push(f.name);
    bytes += data.length;
  }
  const ms = Date.now() - t0;
  console.log(`${m.padEnd(10)} files ${arc.files.length} ok ${ok} bad ${bad.length ? bad.join(',') : 0}  ${(bytes / 1048576).toFixed(1)} MB in ${ms} ms (${(bytes / 1048576 / (ms / 1000)).toFixed(1)} MB/s) warnings ${arc.warnings.length}`);
  if (bad.length) fail++;
}
process.exit(fail ? 1 : 0);
