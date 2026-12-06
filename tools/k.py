"""Read constants from Oatmeal.dll by virtual address.  usage: k.py ADDR[:f|d|i|I] ..."""
import struct, sys
DLL = '/home/mridlen/Dropbox/Apps/Fuzzpilz_Oatmeal_VSTi_All-In-One_Pack/Oatmeal.dll'
d = open(DLL, 'rb').read()
pe = struct.unpack_from('<I', d, 0x3c)[0]
nsec = struct.unpack_from('<H', d, pe + 6)[0]; opt = struct.unpack_from('<H', d, pe + 20)[0]
base = struct.unpack_from('<I', d, pe + 24 + 28)[0]
secs = []
for i in range(nsec):
    o = pe + 24 + opt + 40 * i
    va, rsz, rptr = struct.unpack_from('<I', d, o + 12)[0], struct.unpack_from('<I', d, o + 16)[0], struct.unpack_from('<I', d, o + 20)[0]
    secs.append((base + va, rsz, rptr))
def off(a):
    for va, sz, p in secs:
        if va <= a < va + sz: return p + a - va
    raise KeyError(hex(a))
def get(a, t='f'):
    fmt = {'f': '<f', 'd': '<d', 'i': '<i', 'I': '<I'}[t]
    return struct.unpack_from(fmt, d, off(a))[0]
if __name__ == '__main__':
    for s in sys.argv[1:]:
        a, _, t = s.partition(':'); a = int(a, 16)
        ts = t or 'fd'
        print(hex(a), *[f'{c}={get(a, c)!r}' for c in ts])
