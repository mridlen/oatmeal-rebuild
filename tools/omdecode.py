#!/usr/bin/env python3
"""Decode Oatmeal .omb (bank) / .omp (program) files into raw parameter values.
usage: omdecode.py MAP.json FILE [program_index|all] [--json OUT]"""
import sys, json, struct
MAGIC_BANK, MAGIC_PRGM = b'mtaO.laeknab', b'mtaO.laemgrp'
# program data length per version (bytes after the 16-byte program tag)
def rec_len(ver): return 0x2878 if ver == 0x26 else 0x2860 if ver in (0x24, 0x25) else None
def programs(buf):
    tag, ver = buf[:12], struct.unpack_from('<i', buf, 12)[0]
    if tag == MAGIC_PRGM:
        yield 0, ver, buf[16:]; return
    if tag != MAGIC_BANK: raise SystemExit('not an Oatmeal file')
    n = rec_len(ver)
    if n is None: raise SystemExit(f'bank version {ver} not supported yet (only 36-38)')
    for i in range(64):
        r = buf[16 + i*(n+16) - 0: 16 + (i+1)*(n+16)]
        yield i, struct.unpack_from('<i', r, 12)[0], r[16:]
def name_of(data, ver):
    off = 0x2860 if ver == 0x26 else 0x2848
    return data[off:off+24].split(b'\0')[0].decode('latin-1')
def fourcc(v): return struct.pack('<I', v & 0xffffffff)[::-1].decode('latin-1')
def decode(data, ver, pmap):
    out = []
    for p in pmap:
        o, t = p['offset'], p['type']
        if o is None or o + 4 > (0x2860 if ver == 0x26 else 0x2848): out.append(None); continue
        v = {'float': '<f', 'int': '<i', 'uint': '<I', 'short': '<h'}[t]
        val = struct.unpack_from(v, data, o)[0]
        if 'target' in p['name'] and t == 'int' and val > 0xffff: val = fourcc(val)
        out.append(val)
    return out
if __name__ == '__main__':
    a = sys.argv[1:]; pmap = json.load(open(a[0])); buf = open(a[1], 'rb').read()
    sel = a[2] if len(a) > 2 and not a[2].startswith('--') else '0'
    res = []
    for i, ver, data in programs(buf):
        if sel != 'all' and i != int(sel): continue
        vals = decode(data, ver, pmap)
        res.append({'program': i, 'version': ver, 'name': name_of(data, ver),
                    'params': {f"{p['index']:03d} {p['name']}": v for p, v in zip(pmap, vals)}})
    if '--json' in a: json.dump(res, open(a[a.index('--json')+1], 'w'), indent=1)
    for r in res:
        print(f"== program {r['program']} v{r['version']} '{r['name']}'")
        if sel != 'all':
            for k, v in r['params'].items(): print(f'  {k:24s} {v!r}')
