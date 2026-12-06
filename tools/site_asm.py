#!/usr/bin/env python3
"""site_asm.py GENFILE LINE... : for each line of the generated random code, show the asm from the nearest preceding
LAB_ label (or function start) through the matching call (_CIpow 79e22, ftol 79e1c, mt helpers, FUN_xxx)."""
import re, sys
R = '/home/mridlen/re/oatmeal/'
L = open(sys.argv[1]).read().split('\n')
A = open(R + 'out/full.asm').read().split('\n')
idx = {l.split(':')[0]: i for i, l in enumerate(A) if re.match(r'^[0-9a-f]{8}:', l)}
kinds = {'_CIpow': '0x10079e22', 'ftol': '0x10079e1c', 'FUN_10015890': '0x10015890', 'FUN_10015400': '0x10015400',
         'FUN_100161c0': '0x100161c0', 'Smoother_setTarget_maybe': '0x100522a0', 'rnd_h15c70': '0x10015c70'}
for ln in map(int, sys.argv[2:]):
    line = L[ln - 1]
    kind = next(k for k in kinds if k + '(' in line)
    FN = {'FUN_10013e20': '10013e20', 'rnd_h13f80': '10013f80', 'rnd_h14ab0': '10014ab0', 'FUN_10015400': '10015400',
          'FUN_10015890': '10015890', 'rnd_h15c70': '10015c70', 'FUN_100161c0': '100161c0', 'RandomPatch': '10017450'}
    lab = start = None
    for j in range(ln - 1, -1, -1):
        mm = re.match(r'^LAB_(1[0-9a-f]{7}):', L[j])
        if mm: lab, start = mm.group(1), j; break
        mf = re.match(r'^static .*?\b(\w+)\(', L[j])
        if mf and mf.group(1) in FN: lab, start = FN[mf.group(1)], j; break
    k = sum(L[j].count(kind + '(') for j in range(start, ln - 1)) + 1
    i = idx[lab]; out = []; n = 0
    while i < len(A) and len(out) < 2000:
        ins = A[i].split('\t')[-1].strip()
        out.append(ins)
        if 'call' in ins and kinds[kind] in ins:
            n += 1
            if n == k: break
        i += 1
    print(f'== line {ln} {kind} #{k} after LAB_{lab}:', '; '.join(out[-22:]))
