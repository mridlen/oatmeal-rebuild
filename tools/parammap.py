# Build parameter storage map from decompiled getParameter switch (FUN_1004c890) + byte index table.
import re, sys, json, struct, subprocess
DLL, SRC, NAMES, OUT = sys.argv[1:5]
dll = open(DLL,'rb').read(); B = 0x10000000
names = json.load(open(NAMES))
src = open(SRC).read().replace('(float10)', '')
body = src[src.index('switch'):]
# constant sizes from disassembly (DWORD vs QWORD loads)
asm = subprocess.run(['objdump','-d','-M','intel','--start-address=0x1004c890','--stop-address=0x1004dc60',DLL],capture_output=True,text=True).stdout
size = {}
for m in re.finditer(r'(DWORD|QWORD) PTR (?:ds:)?0x(1007[0-9a-f]{4})', asm): size[int(m.group(2),16)] = m.group(1)
def const(a):
    a = int(a,16); raw = dll[a-B:a-B+8]
    v = struct.unpack('<d', raw)[0] if size.get(a) == 'QWORD' else struct.unpack('<f', raw[:4])[0]
    return float(f'{v:.9g}')
cases = {}
parts = re.split(r'\n  case (0x[0-9a-f]+|\d+):', body)
for k in range(1, len(parts), 2):
    n = int(parts[k], 0); code = parts[k+1].split('\n  case ')[0].split('\n  default')[0]
    code = re.sub(r'_DAT_([0-9a-f]{8})', lambda m: repr(const(m.group(1))), code)
    fields = [(t, int(o,16), bool(ix)) for t, o, ix in re.findall(r'\*\((float|int|uint|short) \*\)\(param_1 \+ 0x([0-9a-f]+)( \+ param_2 \* 4)?\)', code)]
    cases[n] = {'fields': fields, 'code': ' '.join(code.split())}
tbl = 0x1004dc60 - B
out = []
for p in range(342):
    c = cases.get(dll[tbl+p], {'fields': [], 'code': '(default)'})
    f = c['fields'][0] if c['fields'] else None
    off = (f[1] + (4*p if f[2] else 0)) if f else None
    out.append({'index': p, 'name': names[p], 'case': dll[tbl+p], 'type': f[0] if f else None,
                'offset': off, 'formula': c['code'][:300]})
json.dump(out, open(OUT,'w'), indent=1)
for o in out:
    print(f"{o['index']:3d} {o['name'][:22]:22s} {o['type'] or '-':5s} {hex(o['offset']) if o['offset'] is not None else '-':7s} {o['formula'][:110]}")
