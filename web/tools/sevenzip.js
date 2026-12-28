function SevenZipOpen(readAt, fileSize) {
  "use strict";
  const SIG = [0x37, 0x7A, 0xBC, 0xAF, 0x27, 0x1C];

  function LzmaDecoder(out) {
    this.out = out; this.pos = 0;
    this.inBuf = null; this.inPos = 0;
    this.range = 0; this.code = 0;
  }
  LzmaDecoder.prototype.setProps = function (d) {
    if (d >= 225) throw new Error("bad LZMA properties");
    this.lc = d % 9; d = (d / 9) | 0; this.lp = d % 5; this.pb = (d / 5) | 0;
    this.litProbs = new Uint16Array(0x300 << (this.lc + this.lp));
  };
  LzmaDecoder.prototype.resetState = function () {
    const all = [this.isMatch = new Uint16Array(192), this.isRep = new Uint16Array(12), this.isRepG0 = new Uint16Array(12),
      this.isRepG1 = new Uint16Array(12), this.isRepG2 = new Uint16Array(12), this.isRep0Long = new Uint16Array(192),
      this.posSlot = new Uint16Array(256), this.posDec = new Uint16Array(115), this.align = new Uint16Array(16),
      this.lenProbs = new Uint16Array(514), this.repLenProbs = new Uint16Array(514), this.litProbs];
    for (const a of all) a.fill(1024);
    this.state = 0; this.rep0 = this.rep1 = this.rep2 = this.rep3 = 0;
  };
  LzmaDecoder.prototype.rcInit = function (buf, pos) {
    this.inBuf = buf; this.inPos = pos;
    if (buf[this.inPos++] !== 0) throw new Error("corrupt LZMA stream");
    this.code = 0; this.range = 0xFFFFFFFF;
    for (let i = 0; i < 4; i++) this.code = ((this.code << 8) | buf[this.inPos++]) >>> 0;
  };
  LzmaDecoder.prototype.bit = function (probs, i) {
    const p = probs[i], bound = (this.range >>> 11) * p >>> 0;
    let b;
    if (this.code < bound) { this.range = bound; probs[i] = p + ((2048 - p) >>> 5); b = 0; }
    else { this.range = (this.range - bound) >>> 0; this.code = (this.code - bound) >>> 0; probs[i] = p - (p >>> 5); b = 1; }
    if (this.range < 0x1000000) { this.range = (this.range << 8) >>> 0; this.code = ((this.code << 8) | this.inBuf[this.inPos++]) >>> 0; }
    return b;
  };
  LzmaDecoder.prototype.direct = function (n) {
    let r = 0;
    while (n--) {
      this.range >>>= 1;
      let b = 0;
      if (this.code >= this.range) { this.code = (this.code - this.range) >>> 0; b = 1; }
      r = ((r << 1) | b) >>> 0;
      if (this.range < 0x1000000) { this.range = (this.range << 8) >>> 0; this.code = ((this.code << 8) | this.inBuf[this.inPos++]) >>> 0; }
    }
    return r;
  };
  LzmaDecoder.prototype.tree = function (probs, base, bits) {
    let m = 1;
    for (let i = 0; i < bits; i++) m = (m << 1) | this.bit(probs, base + m);
    return m - (1 << bits);
  };
  LzmaDecoder.prototype.revTree = function (probs, base, bits) {
    let m = 1, r = 0;
    for (let i = 0; i < bits; i++) { const b = this.bit(probs, base + m); m = (m << 1) | b; r |= b << i; }
    return r;
  };
  LzmaDecoder.prototype.len = function (probs, posState) {
    if (!this.bit(probs, 0)) return this.tree(probs, 2 + posState * 8, 3);
    if (!this.bit(probs, 1)) return 8 + this.tree(probs, 130 + posState * 8, 3);
    return 16 + this.tree(probs, 258, 8);
  };
  LzmaDecoder.prototype.decode = function (end, minPos) {
    const out = this.out, pbMask = (1 << this.pb) - 1, lpMask = (1 << this.lp) - 1, lc = this.lc;
    let pos = this.pos;
    while (pos < end) {
      const posState = pos & pbMask, st = this.state;
      if (!this.bit(this.isMatch, (st << 4) + posState)) {
        const prev = pos > minPos ? out[pos - 1] : 0;
        const base = 0x300 * (((pos & lpMask) << lc) + (prev >>> (8 - lc)));
        let sym = 1;
        if (st >= 7) {
          let mb = out[pos - this.rep0 - 1];
          do {
            const mbit = (mb >>> 7) & 1; mb <<= 1;
            const b = this.bit(this.litProbs, base + ((1 + mbit) << 8) + sym);
            sym = (sym << 1) | b;
            if (mbit !== b) break;
          } while (sym < 0x100);
        }
        while (sym < 0x100) sym = (sym << 1) | this.bit(this.litProbs, base + sym);
        out[pos++] = sym & 0xFF;
        this.state = st < 4 ? 0 : st < 10 ? st - 3 : st - 6;
        continue;
      }
      let len;
      if (this.bit(this.isRep, st)) {
        if (pos <= minPos) throw new Error("corrupt LZMA data");
        if (!this.bit(this.isRepG0, st)) {
          if (!this.bit(this.isRep0Long, (st << 4) + posState)) {
            this.state = st < 7 ? 9 : 11;
            out[pos] = out[pos - this.rep0 - 1]; pos++;
            continue;
          }
        } else {
          let d;
          if (!this.bit(this.isRepG1, st)) d = this.rep1;
          else {
            if (!this.bit(this.isRepG2, st)) d = this.rep2;
            else { d = this.rep3; this.rep3 = this.rep2; }
            this.rep2 = this.rep1;
          }
          this.rep1 = this.rep0; this.rep0 = d;
        }
        len = this.len(this.repLenProbs, posState);
        this.state = st < 7 ? 8 : 11;
      } else {
        this.rep3 = this.rep2; this.rep2 = this.rep1; this.rep1 = this.rep0;
        len = this.len(this.lenProbs, posState);
        this.state = st < 7 ? 7 : 10;
        const lenState = len < 3 ? len : 3;
        const slot = this.tree(this.posSlot, lenState << 6, 6);
        let dist;
        if (slot < 4) dist = slot;
        else {
          const nd = (slot >>> 1) - 1;
          dist = ((2 | (slot & 1)) << nd) >>> 0;
          if (slot < 14) dist = (dist + this.revTree(this.posDec, dist - slot, nd)) >>> 0;
          else dist = (dist + (this.direct(nd - 4) << 4 >>> 0) + this.revTree(this.align, 0, 4)) >>> 0;
          if (dist === 0xFFFFFFFF) break;
        }
        this.rep0 = dist;
      }
      len += 2;
      const src0 = pos - this.rep0 - 1;
      if (src0 < minPos) throw new Error("corrupt LZMA data (distance)");
      if (pos + len > end) len = end - pos;
      for (let i = 0; i < len; i++) out[pos + i] = out[src0 + i];
      pos += len;
    }
    this.pos = pos;
  };

  function decodeLzma(packed, props, out, outStart, outEnd) {
    const d = new LzmaDecoder(out);
    d.setProps(props[0]); d.resetState(); d.rcInit(packed, 0);
    d.pos = outStart; d.decode(outEnd, outStart);
    if (d.pos !== outEnd) throw new Error("LZMA stream ended early");
  }
  function decodeLzma2(packed, out, outStart, outEnd) {
    const d = new LzmaDecoder(out);
    let ip = 0, pos = outStart, needProps = true, needDict = true;
    while (ip < packed.length) {
      const c = packed[ip++];
      if (c === 0) break;
      if (c === 1 || c === 2) {
        if (c === 1) needDict = false; else if (needDict) throw new Error("corrupt LZMA2 stream");
        const n = ((packed[ip] << 8) | packed[ip + 1]) + 1; ip += 2;
        out.set(packed.subarray(ip, ip + n), pos); ip += n; pos += n;
        continue;
      }
      if (c < 0x80) throw new Error("corrupt LZMA2 control byte");
      const unp = (((c & 0x1F) << 16) | (packed[ip] << 8) | packed[ip + 1]) + 1;
      const pk = ((packed[ip + 2] << 8) | packed[ip + 3]) + 1; ip += 4;
      const mode = (c >>> 5) & 3;
      if (mode >= 2) { d.setProps(packed[ip++]); needProps = false; }
      else if (needProps) throw new Error("corrupt LZMA2 stream (no properties)");
      if (mode === 3) needDict = false; else if (needDict) throw new Error("corrupt LZMA2 stream (no dictionary reset)");
      if (mode >= 1) d.resetState();
      d.rcInit(packed, ip);
      d.pos = pos; d.decode(pos + unp, outStart);
      if (d.pos !== pos + unp) throw new Error("LZMA2 chunk ended early");
      pos += unp; ip += pk;
    }
    if (pos !== outEnd) throw new Error("LZMA2 stream size mismatch");
  }

  function Reader(buf) { this.b = buf; this.p = 0; }
  Reader.prototype.byte = function () { if (this.p >= this.b.length) throw new Error("7z header truncated"); return this.b[this.p++]; };
  Reader.prototype.num = function () {
    const first = this.byte(); let mask = 0x80, value = 0;
    for (let i = 0; i < 8; i++) {
      if ((first & mask) === 0) return value + (first & (mask - 1)) * Math.pow(2, 8 * i);
      value += this.byte() * Math.pow(2, 8 * i); mask >>>= 1;
    }
    return value;
  };
  Reader.prototype.u32 = function () { const b = this.b, p = this.p; this.p += 4; return (b[p] | (b[p + 1] << 8) | (b[p + 2] << 16) | (b[p + 3] << 24)) >>> 0; };
  Reader.prototype.bits = function (n) {
    const v = []; let mask = 0, cur = 0;
    for (let i = 0; i < n; i++) { if (!mask) { cur = this.byte(); mask = 0x80; } v.push(!!(cur & mask)); mask >>>= 1; }
    return v;
  };
  Reader.prototype.defBits = function (n) { const all = this.byte(); return all ? new Array(n).fill(true) : this.bits(n); };
  Reader.prototype.skipDigests = function (n) { const d = this.defBits(n); for (const x of d) if (x) this.p += 4; };

  function readStreamsInfo(r) {
    const si = { packPos: 0, packSizes: [], folders: [], subCounts: null, subSizes: null };
    for (;;) {
      const id = r.byte();
      if (id === 0) break;
      if (id === 6) {
        si.packPos = r.num(); const n = r.num();
        for (;;) { const t = r.byte(); if (t === 0) break; if (t === 9) for (let i = 0; i < n; i++) si.packSizes.push(r.num()); else if (t === 10) r.skipDigests(n); else throw new Error("7z: bad PackInfo"); }
      } else if (id === 7) {
        if (r.byte() !== 11) throw new Error("7z: bad UnpackInfo");
        const nf = r.num(); if (r.byte() !== 0) throw new Error("7z: external folders not supported");
        for (let f = 0; f < nf; f++) {
          const nc = r.num(), coders = []; let totalIn = 0, totalOut = 0;
          for (let c = 0; c < nc; c++) {
            const flag = r.byte(), idSize = flag & 0x0F;
            let method = ""; for (let k = 0; k < idSize; k++) method += r.byte().toString(16).padStart(2, "0");
            let nIn = 1, nOut = 1; if (flag & 0x10) { nIn = r.num(); nOut = r.num(); }
            let props = new Uint8Array(0); if (flag & 0x20) { const ps = r.num(); props = r.b.slice(r.p, r.p + ps); r.p += ps; }
            coders.push({ method, nIn, nOut, props, inBase: totalIn, outBase: totalOut }); totalIn += nIn; totalOut += nOut;
          }
          const binds = []; for (let k = 0; k < totalOut - 1; k++) binds.push({ inIdx: r.num(), outIdx: r.num() });
          const nPacked = totalIn - binds.length, packedIn = [];
          if (nPacked === 1) { for (let k = 0; k < totalIn; k++) if (!binds.some(b => b.inIdx === k)) { packedIn.push(k); break; } }
          else for (let k = 0; k < nPacked; k++) packedIn.push(r.num());
          si.folders.push({ coders, binds, packedIn, totalOut, unpackSizes: [] });
        }
        for (;;) {
          const t = r.byte(); if (t === 0) break;
          if (t === 12) { for (const f of si.folders) for (let k = 0; k < f.totalOut; k++) f.unpackSizes.push(r.num()); }
          else if (t === 10) { const d = r.defBits(si.folders.length); si.folders.forEach((f, i) => { f.crcDefined = d[i]; if (d[i]) r.p += 4; }); }
          else throw new Error("7z: bad UnpackInfo property");
        }
        for (const f of si.folders) {
          let main = 0; for (let k = 0; k < f.totalOut; k++) if (!f.binds.some(b => b.outIdx === k)) { main = k; break; }
          f.mainOut = main; f.size = f.unpackSizes[main];
        }
      } else if (id === 8) {
        si.subCounts = si.folders.map(() => 1);
        let t = r.byte();
        if (t === 13) { si.subCounts = si.folders.map(() => r.num()); t = r.byte(); }
        si.subSizes = si.folders.map(() => []);
        if (t === 9) {
          si.folders.forEach((f, i) => { let sum = 0; for (let k = 0; k < si.subCounts[i] - 1; k++) { const s = r.num(); si.subSizes[i].push(s); sum += s; } if (si.subCounts[i]) si.subSizes[i].push(f.size - sum); });
          t = r.byte();
        } else si.folders.forEach((f, i) => { if (si.subCounts[i] === 1) si.subSizes[i].push(f.size); });
        while (t !== 0) {
          if (t === 10) { let n = 0; si.folders.forEach((f, i) => { n += (si.subCounts[i] === 1 && f.crcDefined) ? 0 : si.subCounts[i]; }); r.skipDigests(n); }
          else throw new Error("7z: bad SubStreamsInfo");
          t = r.byte();
        }
      } else throw new Error("7z: unexpected property " + id);
    }
    if (!si.subCounts) { si.subCounts = si.folders.map(() => 1); si.subSizes = si.folders.map(f => [f.size]); }
    let off = 32 + si.packPos, pi = 0;
    for (const f of si.folders) { f.packs = []; for (let k = 0; k < f.packedIn.length; k++) { f.packs.push({ off, size: si.packSizes[pi] }); off += si.packSizes[pi++]; } }
    return si;
  }

  const METHOD = { "00": "copy", "21": "lzma2", "030101": "lzma" };
  function folderSupported(f) { return f.coders.length === 1 && f.coders[0].nIn === 1 && f.coders[0].nOut === 1 && METHOD[f.coders[0].method]; }
  function folderMethods(f) { return f.coders.map(c => METHOD[c.method] || ("0x" + c.method)).join("+"); }
  function decodeFolder(f) {
    const out = new Uint8Array(f.size), c = f.coders[0], kind = METHOD[c.method];
    const packed = readAt(f.packs[0].off, f.packs[0].size);
    if (kind === "copy") out.set(packed.subarray(0, f.size));
    else if (kind === "lzma") decodeLzma(packed, c.props, out, 0, f.size);
    else decodeLzma2(packed, out, 0, f.size);
    return out;
  }

  const sh = readAt(0, 32);
  for (let i = 0; i < 6; i++) if (sh[i] !== SIG[i]) throw new Error("not a 7z file");
  const hr = new Reader(sh); hr.p = 12;
  const lo = hr.u32(), hi = hr.u32(), nextOff = hi * 4294967296 + lo;
  const slo = hr.u32(), shi = hr.u32(), nextSize = shi * 4294967296 + slo;
  if (!nextSize) return { files: [], folders: [], warnings: [] };
  let hdr = readAt(32 + nextOff, nextSize);
  let r = new Reader(hdr), id = r.byte();
  while (id === 0x17) {
    const si = readStreamsInfo(r);
    if (!si.folders.length || !folderSupported(si.folders[0])) throw new Error("7z: header uses unsupported coder " + (si.folders[0] ? folderMethods(si.folders[0]) : "?"));
    hdr = decodeFolder(si.folders[0]); r = new Reader(hdr); id = r.byte();
  }
  if (id !== 1) throw new Error("7z: bad header");
  let si = { folders: [], subCounts: [], subSizes: [] }, names = [], emptyStream = null, emptyFile = null, numFiles = 0;
  for (;;) {
    const t = r.byte();
    if (t === 0) break;
    if (t === 2) { for (;;) { const pt = r.byte(); if (pt === 0) break; r.p += r.num(); } }
    else if (t === 3) readStreamsInfo(r);
    else if (t === 4) si = readStreamsInfo(r);
    else if (t === 5) {
      numFiles = r.num();
      for (;;) {
        const pt = r.byte(); if (pt === 0) break;
        const size = r.num(), end = r.p + size;
        if (pt === 14) emptyStream = r.bits(numFiles);
        else if (pt === 15) emptyFile = r.bits(emptyStream ? emptyStream.filter(Boolean).length : 0);
        else if (pt === 17) {
          if (r.byte() !== 0) throw new Error("7z: external names not supported");
          let s = "";
          while (r.p < end && names.length < numFiles) {
            const ch = r.b[r.p] | (r.b[r.p + 1] << 8); r.p += 2;
            if (ch === 0) { names.push(s); s = ""; } else s += String.fromCharCode(ch);
          }
        }
        r.p = end;
      }
    } else throw new Error("7z: unexpected header property " + t);
  }
  const files = []; let fi = 0, sub = 0, folderOff = 0, emptyIdx = 0;
  const nextStream = () => {
    while (fi < si.folders.length && sub >= si.subCounts[fi]) { fi++; sub = 0; folderOff = 0; }
    const size = si.subSizes[fi][sub], o = folderOff; folderOff += size; sub++;
    return { folder: fi, offset: o, size };
  };
  for (let i = 0; i < numFiles; i++) {
    const name = (names[i] || ("file" + i)).replace(/\\/g, "/");
    if (emptyStream && emptyStream[i]) {
      const isFile = emptyFile ? emptyFile[emptyIdx] : false; emptyIdx++;
      if (isFile) files.push({ name, folder: -1, offset: 0, size: 0 });
      continue;
    }
    const s = nextStream(); files.push({ name, folder: s.folder, offset: s.offset, size: s.size });
  }
  const warnings = [];
  si.folders.forEach((f, i) => { f.ok = !!folderSupported(f); if (!f.ok) warnings.push(`skipped ${files.filter(x => x.folder === i).length} file(s) packed with ${folderMethods(f)} (not supported)`); });
  return { files, folders: si.folders, warnings, decodeFolder: i => decodeFolder(si.folders[i]) };
}
if (typeof module !== "undefined") module.exports = { SevenZipOpen };
