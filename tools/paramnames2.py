# Param names via byte table -> jump table -> case code; strings found from the case's disassembly.
import re, sys, json, subprocess
DLL = sys.argv[1]; dll = open(DLL, 'rb').read()
B = 0x10000000
def u32(a): return int.from_bytes(dll[a-B:a-B+4], 'little')
def cstr(a):
    o = a - B; return dll[o:dll.index(b'\0', o)].decode('latin-1')
def is_str(a):
    if not (0x1007b000 <= a < 0x1008e000): return False
    s = dll[a-B:a-B+40].split(b'\0')[0]
    return len(s) >= 1 and all(32 <= c < 127 for c in s)
lo, hi, btab, jtab = int(sys.argv[2],16), int(sys.argv[3],16), int(sys.argv[4],16), int(sys.argv[5],16)
asm = subprocess.run(['objdump','-d','-M','intel',f'--start-address={lo:#x}',f'--stop-address={hi:#x}',DLL],capture_output=True,text=True).stdout
lines = [(int(m.group(1),16), m.group(2)) for m in re.finditer(r'^\s*([0-9a-f]+):\s+(?:[0-9a-f]{2} )+\s*(.*)$', asm, re.M)]
def case_info(t):
    i = next(k for k,(a,_) in enumerate(lines) if a == t)
    strs, imms = [], []
    for a, ins in lines[i:i+40]:
        for h in re.findall(r'0x([0-9a-f]+)', ins):
            v = int(h, 16)
            if is_str(v) and cstr(v) not in strs: strs.append(cstr(v))
            elif v < 64 and ins.startswith('push'): imms.append(v)
        if ins.startswith(('ret', 'jmp')): break
    return strs, imms
out = []
for p in range((hi and 0) or 0, int(sys.argv[6])):
    t = u32(jtab + 4*dll[btab - B + p])
    strs, imms = case_info(t)
    out.append({'index': p, 'case_addr': hex(t), 'strings': strs, 'push_imms': imms})
json.dump(out, open(sys.argv[7], 'w'), indent=1)
for o in out: print(o['index'], o['case_addr'], ' | '.join(o['strings']), o['push_imms'] or '')
