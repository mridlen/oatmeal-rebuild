# Verify envelope coefficient formulas against the coefficients stored in every program of the pack.
import sys, glob, struct, math, importlib.util, collections
spec = importlib.util.spec_from_file_location('omd', sys.argv[1]); omd = importlib.util.module_from_spec(spec); spec.loader.exec_module(omd)
SR = 44100.0
ENVS = {'amp': 0x2018, 'filter': 0x205c, 'mod1': 0x2450, 'mod2': None}
def fl(d, o): return struct.unpack_from('<f', d, o)[0]
def coeffs(fade, att, hold, d1, d2, rel, bp, sus):
    s = SR / 1000
    def mult(ratio, ms):
        n = ms * s
        return ratio ** (1 / n) if n > 0 and ratio > 0 else float('nan')
    return {'fade': 1 / (fade * s), 'attack': 1 / (att * s), 'hold': hold * s,
            'd1': mult(bp, d1), 'd2': mult(sus / bp if bp > 0 else 0, d2), 'rel': mult(0.001, rel)}
errs = collections.defaultdict(list); n = 0
for f in sorted(glob.glob(sys.argv[2] + '/*.om?')):
    try: progs = list(omd.programs(open(f, 'rb').read()))
    except SystemExit: continue
    for i, ver, d in progs:
        b = 0x2018; n += 1
        fade, att, hold, d1, d2, rel = (fl(d, b + 4*k) for k in range(6))
        bp, sus = fl(d, b + 0x2c), fl(d, b + 0x34)
        c = coeffs(fade, att, hold, d1, d2, rel, bp, sus)
        stored = {'fade': fl(d, b+0x1c), 'attack': fl(d, b+0x20), 'hold': struct.unpack_from('<i', d, b+0x24)[0],
                  'd1': fl(d, b+0x28), 'd2': fl(d, b+0x30), 'rel': fl(d, b+0x38), 'rel2': fl(d, b+0x3c)}
        for k in ('fade', 'attack', 'hold', 'd1', 'd2', 'rel'):
            if not math.isnan(c[k]): errs[k].append((abs(c[k] - stored[k]) / max(abs(stored[k]), 1e-9), f.split('/')[-1], i, c[k], stored[k], (fade, att, hold, d1, d2, rel, bp, sus)))
        errs['rel2'].append((abs(stored['rel'] ** 2 - stored['rel2']), f.split('/')[-1], i, stored['rel']**2, stored['rel2'], ()))
print('programs:', n)
for k, v in errs.items():
    v.sort(key=lambda t: -t[0]); bad = sum(1 for t in v if t[0] > 1e-4)
    print(f'{k:7s} checked={len(v)} >1e-4 rel.err: {bad}   worst: {v[0][:5]}  inputs={v[0][5]}')
