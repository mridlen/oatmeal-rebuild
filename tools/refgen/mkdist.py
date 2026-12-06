# Distortion (phase 5): 172 type, 173 mode, 174 limit (dB), 175 pregain, 176 postgain, 177 oversampling
import sys, os, math; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
from exp import *
os.environ['OAT_RAND'] = '1'; os.environ['OAT_RANDSPLIT'] = '1'
W = ROOT + '/ref/p5/dist'
I = lambda i, n: (i + 1e-3) / n
SAW = {0: 0.2, 41: I(2, 15), 43: 0.5, 44: 0.3}
def D(t, m=0, os_=3, *extra, lim=-6.0, pre=0.6, post=0.5, **kw):
    d = {**SAW, 172: I(t, 4), 173: I(m, 3), 174: (lim / 30 + 1) / 2, 175: pre, 176: post, 177: I(os_, 3)}
    for e in extra: d.update(e)
    d.update(kw); return d
seq = [(0, 45, 127, 0.15), (0.3, 57, 100, 0.1)]
cases = {}
for t in (1, 2, 3, 4):
    for o in (3, 2, 1, 0):
        cases[f'g_t{t}_o{o}'] = D(t, 0, o)
for t in (1, 2, 3, 4):
    for m in (1, 2, 3):
        cases[f'v_t{t}_m{m}'] = D(t, m, 3)
cases['v_t2_m1_o1'] = D(2, 1, 1); cases['v_t3_m2_o0'] = D(3, 2, 0); cases['v_t4_m3_o2'] = D(4, 3, 2)
cases['g_t2_hot'] = D(2, 0, 3, lim=-20.0, pre=0.9, post=0.4)
B = lambda x: (x + 1) / 2
UNI = {124: 3 / 15, 125: math.sqrt(20 / 4800), 126: 0.5}
DBL = lambda m: {53: I(m, 2), 42: I(5, 15), 54: 0.4, 55: 0.3}
def XY(x, y, xs=(), ys=()):
    d = {196: B(x), 197: B(y)}
    for i, (t, dep) in enumerate(xs): d[202 + i] = I(t, 33); d[198 + i] = B(dep)
    for i, (t, dep) in enumerate(ys): d[211 + i] = I(t, 33); d[207 + i] = B(dep)
    return d
for m in (1, 2, 3):
    cases[f'v_uni_m{m}'] = D(2, m, 3, UNI)
    cases[f'v_d1_m{m}'] = D(2, m, 3, DBL(1))
    if m == 1: cases[f'v_d1_uni_m{m}'] = D(1, m, 2, DBL(1), UNI)   # modes 2/3 here crash the original (see NOTES)
    cases[f'v_d2_m{m}'] = D(4, m, 3, DBL(2))
cases['v_d2_uni_m1'] = D(3, 1, 1, DBL(2), UNI)
cases['v_t2_m1_o0'] = D(2, 1, 0); cases['v_t4_m2_o0'] = D(4, 2, 0); cases['v_uni_t4_m1_o0'] = D(4, 1, 0, UNI)
cases['g_xy'] = D(2, 0, 3, XY(0.6, -0.4, [(7, 0.5)], [(7, 0.3)]))
cases['v_xy'] = D(2, 1, 3, XY(0.6, -0.4, [(7, 0.5)], [(7, 0.3)]))
cases['g_cc'] = D(1, 0, 2, {287: (16 + 1e-3) / 127, 292: I(7, 34), 288: B(0.7)})
cases['v_cc'] = D(3, 3, 3, {287: (16 + 1e-3) / 127, 292: I(7, 34), 288: B(-0.5)})
SEQS = {'g_cc': [(0, 45, 127, 0.4), ('m', 0.05, 0xb0, 16, 110), ('m', 0.2, 0xb0, 16, 20), (0.3, 52, 100, 0.2)],
        'v_cc': [(0, 45, 127, 0.4), ('m', 0.05, 0xb0, 16, 110), ('m', 0.2, 0xb0, 16, 20), (0.3, 52, 100, 0.2)],
        'v_restrike': [(0, 45, 127, 0.3), (0.12, 45, 40, 0.2), (0.2, 45, 110, 0.2)]}
cases['v_restrike'] = D(2, 1, 3)
sel = sys.argv[1:]
for name, ov in cases.items():
    if sel and name not in sel: continue
    make(name, ov, SEQS.get(name, seq), W, tail=0.1)
print(' '.join(cases))
