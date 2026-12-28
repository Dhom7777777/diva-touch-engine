import sys, struct, zlib, lzma, os

def num(v):
    for n in range(9):
        if n == 8 or v < (1 << (8 * n + 7 - n)):
            first = ((0xFF << (8 - n)) & 0xFF) | (v >> (8 * n) if n < 8 else 0)
            return bytes([first]) + (v & ((1 << (8 * n)) - 1)).to_bytes(n, 'little')

def bits(vec):
    out = bytearray(); cur = 0; m = 0x80
    for b in vec:
        if b: cur |= m
        m >>= 1
        if not m: out.append(cur); cur = 0; m = 0x80
    if m != 0x80: out.append(cur)
    return bytes(out)

def coder(kind, lc=3, lp=0, pb=2):
    if kind == 'copy': return bytes([0x01, 0x00]), lambda d: d
    if kind == 'bcj':
        return bytes([0x02, 0x04, 0x03, 0x03, 0x01, 0x03, 0x21, 0x21, 0x01, 0x18, 0x00, 0x01]), lambda d: lzma.compress(d, format=lzma.FORMAT_RAW, filters=[{"id": lzma.FILTER_LZMA2}])
    if kind == 'lzma2':
        return bytes([0x21, 0x21, 0x01, 0x18]), lambda d: lzma.compress(d, format=lzma.FORMAT_RAW, filters=[{"id": lzma.FILTER_LZMA2, "preset": 6}])
    if kind == 'lzma':
        props = bytes([(pb * 5 + lp) * 9 + lc]) + (1 << 22).to_bytes(4, 'little')
        return bytes([0x23, 0x03, 0x01, 0x01, 0x05]) + props, lambda d: lzma.compress(d, format=lzma.FORMAT_RAW, filters=[{"id": lzma.FILTER_LZMA1, "dict_size": 1 << 22, "lc": lc, "lp": lp, "pb": pb}])
    raise ValueError(kind)

def streams_info(pack_pos, folders, sub=None, folder_crc=None):
    o = bytearray([0x06]) + num(pack_pos) + num(len(folders)) + bytes([0x09])
    for _, pl, _ in folders: o += num(pl)
    o += bytes([0x00, 0x07, 0x0B]) + num(len(folders)) + bytes([0x00])
    for cb, _, _ in folders: o += (cb if cb[0] == 0x02 and len(cb) > 6 and cb[1] == 0x04 else bytes([0x01]) + cb)
    o += bytes([0x0C])
    for cb, _, ul in folders: o += num(ul) * (2 if cb[0] == 0x02 and len(cb) > 6 and cb[1] == 0x04 else 1)
    if folder_crc is not None:
        o += bytes([0x0A, 0x01]) + b''.join(struct.pack('<I', c) for c in folder_crc)
    o += bytes([0x00])
    if sub is not None:
        counts, sizes, crcs = sub
        o += bytes([0x08, 0x0D]) + b''.join(num(c) for c in counts) + bytes([0x09])
        for fsz in sizes:
            for s in fsz[:-1]: o += num(s)
        o += bytes([0x0A, 0x01]) + b''.join(struct.pack('<I', c) for c in crcs) + bytes([0x00])
    o += bytes([0x00])
    return bytes(o)

def main():
    out, mode, paths = sys.argv[1], sys.argv[2], sys.argv[3:]
    entries = [(p.replace(os.sep, '/'), open(p, 'rb').read()) for p in paths]
    if mode == 'bcj':
        plan = [('lzma2', entries[:-1]), ('bcj', entries[-1:])]
    elif mode == 'mixed':
        kinds = ['lzma2', 'lzma', 'copy']
        groups = [[] for _ in kinds]
        for i, e in enumerate(entries): groups[i % 3].append(e)
        plan = [(k, g) for k, g in zip(kinds, groups) if g]
    else:
        k = {'lzma2': 'lzma2', 'lzma': 'lzma', 'copy': 'copy', 'lzma2-enc': 'lzma2', 'lc0lp2': 'lzma'}[mode]
        plan = [(k, entries)]
    packs = b''; folders = []; counts = []; sizes = []; crcs = []; order = []
    for k, g in plan:
        cb, enc = coder(k, *((0, 2, 2) if mode == 'lc0lp2' else ()))
        raw = b''.join(d for _, d in g)
        pk = enc(raw)
        folders.append((cb, len(pk), len(raw))); packs += pk
        counts.append(len(g)); sizes.append([len(d) for _, d in g]); crcs += [zlib.crc32(d) for _, d in g]
        order += [n for n, _ in g]
    names = order + ['empty.txt', 'some_dir']
    n = len(names)
    empty_stream = [False] * len(order) + [True, True]
    empty_file = [True, False]
    fi = bytearray([0x05]) + num(n)
    es = bits(empty_stream); fi += bytes([0x0E]) + num(len(es)) + es
    ef = bits(empty_file); fi += bytes([0x0F]) + num(len(ef)) + ef
    nb = bytes([0x00]) + b''.join(x.encode('utf-16-le') + b'\0\0' for x in names)
    fi += bytes([0x19]) + num(3) + b'\0\0\0'
    fi += bytes([0x11]) + num(len(nb)) + nb
    attrs = bytes([0x01, 0x00]) + b''.join(struct.pack('<I', 0x20) for _ in range(n))
    fi += bytes([0x15]) + num(len(attrs)) + attrs
    fi += bytes([0x00])
    header = bytes([0x01, 0x04]) + streams_info(0, folders, (counts, sizes, crcs)) + bytes(fi) + bytes([0x00])
    body = packs
    if mode == 'lzma2-enc':
        cb, enc = coder('lzma')
        hp = enc(header)
        enc_pos = len(body); body += hp
        header = bytes([0x17]) + streams_info(enc_pos, [(cb, len(hp), len(header))], None, [zlib.crc32(header)])
    nh_off, nh_size, nh_crc = len(body), len(header), zlib.crc32(header)
    start = struct.pack('<QQI', nh_off, nh_size, nh_crc)
    sig = b'7z\xbc\xaf\x27\x1c' + bytes([0, 4]) + struct.pack('<I', zlib.crc32(start)) + start
    open(out, 'wb').write(sig + body + header)

if __name__ == '__main__':
    main()
