# Extract parameter names: byte jump-index table + switch cases from decompiled getParameterName.
import re, sys, json
dll = open(sys.argv[1], 'rb').read()
src = open(sys.argv[2]).read()
fn = src.split('// ===== Oatmeal_getParameterName')[1].split('// =====')[0]
def cstr(addr):
    o = addr - 0x10000000; e = dll.index(b'\0', o); return dll[o:e].decode('latin-1')
cases = {}
for m in re.finditer(r'case (0x[0-9a-f]+|\d+):(.*?)(?=case (?:0x[0-9a-f]+|\d+):|default:|\Z)', fn, re.S):
    n = int(m.group(1), 0); body = m.group(2)
    s = re.search(r's_\w*?_([0-9a-f]{8})\b', body)
    cases[n] = cstr(int(s.group(1), 16)) if s else '?? ' + ' '.join(body.split())[:80]
tbl = 0x1004f454 - 0x10000000
names = [cases.get(dll[tbl + i], '??') for i in range(0x156)]
json.dump(names, open(sys.argv[3], 'w'), indent=0)
for i, n in enumerate(names): print(i, n)
