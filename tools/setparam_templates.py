import re, collections
blocks = {}; cur = None
for l in open('out/setparam_cases.txt'):
    m = re.match(r'=== param (\d+)', l)
    if m: cur = int(m.group(1)); blocks[cur] = []; continue
    blocks[cur].append(l.rstrip())
BOIL = re.compile(r'^(mov\s+(e[a-d]x|esi|edi),DWORD PTR \[esi\+0x(18|a4b50)\]|imul\s+e..,e..,0x2888|pop|add\s+esp|ret)')
def simplify(b):
    out = []; offs = []
    for l in b:
        a, s = l.split(' ', 1)
        if BOIL.match(s): continue
        s = re.sub(r'\s+', ' ', s)
        def off(m): offs.append(int(m.group(1), 16)); return '+O%d]' % (len(offs) - 1)
        s = re.sub(r'\*1\+0x([0-9a-f]+)\]', off, s)
        s = re.sub(r'\[esi\+0x(1e[0-9a-f]+)\]', lambda m: (offs.append(int(m.group(1), 16)), '[L%d]' % (len(offs) - 1))[1], s)
        s = re.sub(r'0x1004[89abc][0-9a-f]{3}', 'J', s)
        s = re.sub(r'ds:0x1007[0-9a-f]{4} ', '', s)
        s = re.sub(r'e[a-d]x', 'r', s)
        out.append(s)
    return tuple(out), offs
T = collections.OrderedDict()
for p in range(342):
    t, offs = simplify(blocks[p])
    T.setdefault(t, []).append((p, [hex(o - 0x20) if o < 0x10000 else hex(o - 0x1e3398) for o in offs]))
print(len(T), 'templates')
for t, ps in T.items():
    print('#### params', ' '.join('%d%s' % (p, o) for p, o in ps).replace("'", ''))
    print('  ' + '\n  '.join(t))
