# per-parameter asm of setParameter (10048260): jump table -> case block, float constants annotated
import re, struct, subprocess, json
DLL = '/home/mridlen/Dropbox/Apps/Fuzzpilz_Oatmeal_VSTi_All-In-One_Pack/Oatmeal.dll'
raw = open(DLL, 'rb').read()
pe = struct.unpack_from('<I', raw, 0x3c)[0]
nsec = struct.unpack_from('<H', raw, pe + 6)[0]; opt = struct.unpack_from('<H', raw, pe + 20)[0]
secs = []
for i in range(nsec):
    o = pe + 24 + opt + 40 * i
    vs, va, rs, rp = struct.unpack_from('<IIII', raw, o + 8)
    secs.append((0x10000000 + va, max(vs, rs), rp))
def rd(va, n):
    for b, s, rp in secs:
        if b <= va < b + s: return raw[rp + va - b: rp + va - b + n]
lines = {}
order = []
for l in open('out/full.asm'):
    m = re.match(r'^([0-9a-f]{8}):\t[0-9a-f ]+\t(.*)', l)
    if m:
        a = int(m.group(1), 16)
        if 0x10048260 <= a < 0x1004c404: lines[a] = m.group(2); order.append(a)
tab = rd(0x1004c734, 342); jt = struct.unpack('<204I', rd(0x1004c404, 204 * 4))
def ann(s):
    def rep(m):
        va = int(m.group(2), 16); sz = m.group(1)
        if sz == 'DWORD': return m.group(0) + ' {%.9g}' % struct.unpack('<f', rd(va, 4))[0]
        if sz == 'QWORD': return m.group(0) + ' {%.17g}' % struct.unpack('<d', rd(va, 8))[0]
        return m.group(0)
    return re.sub(r'(DWORD|QWORD) PTR ds:0x(1007[0-9a-f]{4})', rep, s)
idx = {a: i for i, a in enumerate(order)}
out = {}
for p in range(342):
    a = jt[tab[p]]; i = idx[a]; blk = []
    while i < len(order):
        s = lines[order[i]]; blk.append('%x %s' % (order[i], ann(s)))
        if s.startswith('ret') or re.match(r'jmp\s+0x1004c3f', s) or (s.startswith('jmp') and len(blk) > 1 and 'DWORD PTR' not in s and int(s.split('0x')[-1], 16) < a): break
        i += 1
        if len(blk) > 80: break
    out[p] = (tab[p], blk)
with open('out/setparam_cases.txt', 'w') as f:
    for p in range(342):
        f.write('=== param %d (case %d)\n' % (p, out[p][0])); f.write('\n'.join(out[p][1]) + '\n')
