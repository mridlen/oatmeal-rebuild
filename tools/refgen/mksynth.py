# Synthetic preset files for versions the pack lacks (31-34; 35-37 for coverage), truncated v38 chunks and loads over a
# non-fresh slot -> ref/p7/synth/*.{omp,omb} + list.tsv ("name <TAB> files loaded in order")
import os, struct
W = '/home/mridlen/re/oatmeal/ref/p7/synth'
os.makedirs(W, exist_ok=True)
init = open('/home/mridlen/re/oatmeal/ref/dsp/init_v38.omp', 'rb').read()
DATA = bytearray(init[16:16 + 0x2860])
OLD = {31: (0x2420, 0x8fe, 0x2408), 32: (0x2428, 0x900, 0x2410), 33: (0x2538, 0x944, 0x2520), 34: (0x2548, 0x948, 0x2530),
       35: (0x2550, 0x94a, 0x2538), 36: (0x2870, 0xa12, 0x2858), 37: (0x2870, 0xa12, 0x2858)}
def tag(kind, v): return b'mtaO.lae' + (b'mgrp' if kind == 'p' else b'knab') + struct.pack('<i', v)
def data(seed):
    d = bytearray(DATA)
    for k in range(4):
        struct.pack_into('<i', d, 0x24a0 + 4 * k, (7 + seed + 5 * k) % 24)   # incl. out-of-range 22, 23
        struct.pack_into('<i', d, 0x2500 + 4 * k, (3 + seed + 6 * k) % 23)
        struct.pack_into('<i', d, 0x23b8 + 4 * k, (5 + seed + 4 * k) % 19)
        struct.pack_into('<i', d, 0x23dc + 4 * k, (1 + seed + 7 * k) % 19)
    struct.pack_into('<f', d, 0x2238, 0.3 + 0.01 * seed)   # output gain: distinguishes programs
    for o in range(0x23f8, 0x2860, 4): struct.pack_into('<I', d, o, 0x11110000 + o + seed)   # beyond old prefixes
    return d
def record(v, seed, name):
    stride, words, noff = OLD[v]
    r = bytearray(stride); r[:16] = tag('p', v); r[16:16 + 4 * words] = data(seed)[:4 * words]
    n = name.encode()[:23]; r[noff:noff + len(n)] = n
    return bytes(r)
cases = []
def put(fn, b): open(os.path.join(W, fn), 'wb').write(b); return os.path.join(W, fn)
for v in OLD:
    cases.append((f'p{v}', [put(f'p{v}.omp', record(v, v, f'Synth v{v}'))]))
cases.append(('b33', [put('b33.omb', tag('b', 33) + b''.join(record(33, i, f'B33 {i}') for i in range(64)))]))
cases.append(('b31', [put('b31.omb', tag('b', 31) + b''.join(record(31, i, f'B31 {i}') for i in range(64)))]))
cases.append(('b35short', [put('b35short.omb', (tag('b', 35) + b''.join(record(35, i, f'S {i}') for i in range(64)))[:-100])]))
full38 = tag('p', 38) + bytes(data(3)) + b'Synth v38'.ljust(24, b'\0')
cases.append(('p38short', [put('p38short.omp', full38[:5000])]))
bank38 = tag('b', 38) + b''.join(tag('p', 38) + bytes(data(i)) + f'B38 {i}'.encode().ljust(24, b'\0') for i in range(64))
cases.append(('b38short', [put('b38short.omb', bank38[:16 + 0x2888 * 10 + 1234])]))
fill = tag('p', 38) + b'\x41' * 0x2860 + b'Fill'.ljust(24, b'\0')
put('fill.omp', fill)
for v in (31, 35, 37):
    cases.append((f'stale{v}', [os.path.join(W, 'fill.omp'), os.path.join(W, f'p{v}.omp')]))
with open(os.path.join(W, 'list.tsv'), 'w') as f:
    for n, fs in cases: f.write(n + '\t' + '\t'.join(fs) + '\n')
print(len(cases), 'cases')
