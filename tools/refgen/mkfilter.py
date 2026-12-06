# voice filter cases (phase 3), F double = 0 (filter 1 only)
import sys, math, os; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
from exp import *
W = ROOT + '/ref/p3/filter'
typ = lambda t: t / 15
att = lambda ms: math.sqrt((ms - 0.2) * 1e-4)
dec = lambda ms: math.sqrt((ms - 10) * 5.00250135e-05)
SAW = {0: 0.2}
def F(t, cut, res=0.0, envmod=0.0, **kw):
    d = {**SAW, 41: typ(t), 43: cut, 44: res, 57: (envmod + 1) / 2}
    d.update({int(k[1:]): v for k, v in kw.items()})
    return d
FENV = dict(p45=att(20), p47=dec(150), p48=0.6, p49=dec(300), p50=0.3, p51=dec(200))
seq = [(0, 45, 127, 0.3), (0.35, 57, 100, 0.25), (0.65, 33, 80, 0.3)]
cases = {}
for t in range(1, 16):
    cases[f'f{t}_static'] = (F(t, 0.35, 0.5), seq)
    cases[f'f{t}_env'] = (F(t, 0.15, 0.7, 0.7, **FENV), seq)
cases.update({
 'f2_env_neg':  (F(2, 0.6, 0.3, -0.5, **FENV), seq),
 'f2_velsens':  (F(2, 0.2, 0.4, 0.6, p58=0.85, **FENV), [(0, 45, 127, 0.2), (0.25, 45, 40, 0.2), (0.5, 45, 90, 0.2)]),
 'f2_velsens_neg': (F(2, 0.2, 0.4, 0.6, p58=0.2, **FENV), [(0, 45, 127, 0.2), (0.25, 45, 40, 0.2)]),
 'f2_after':    (F(2, 0.3, 0.4, p59=(24 / 48 + 1) / 2, p109=0.5), [(0, 45, 100, 0.5), ('m', 0.1, 0xd0, 30, 0), ('m', 0.25, 0xd0, 127, 0)]),
 'f2_keytrack': (F(2, 0.3, 0.4, p52=(0.7 * 0.5 + 1) * 0.5), seq),
 'f2_keytrack_neg': (F(2, 0.3, 0.4, p52=(-1.0 * 0.5 + 1) * 0.5), seq),
 'f2_kt_ref':   (F(2, 0.3, 0.4, p52=(0.8 * 0.5 + 1) * 0.5, p180=(12 / 24 + 1) / 2), seq),
 'f2_kt_refneg': (F(3, 0.3, 0.4, p52=(1.0 * 0.5 + 1) * 0.5, p180=(-19 / 24 + 1) / 2), seq),
 'f2_kt_oct':   (F(2, 0.3, 0.4, 0.4, p52=(0.6 * 0.5 + 1) * 0.5, p179=(3 - 1) * 0.25, p180=(5 / 24 + 1) / 2, **FENV), seq),
 'f2_kt_tune':  (F(2, 0.3, 0.4, p52=(0.9 * 0.5 + 1) * 0.5, p178=((415 - 440) * 0.0125 + 1) * 0.5), seq),
 'f2_high':     (F(2, 1.0, 0.2, 0.9, **FENV), seq),
 'f2_reso1':    (F(2, 0.3, 1.0), seq),
 'f2_release':  (F(2, 0.1, 0.5, 0.8, p45=att(5), p47=dec(50), p48=1.0, p50=1.0, p51=dec(400), p66=0.3), [(0, 45, 127, 0.15), (0.3, 50, 127, 0.1)]),
 'f11_hot':     ({**F(11, 0.3, 0.95), 0: 1.0}, seq),
 'f12_hot':     ({**F(12, 0.3, 0.95), 0: 1.0}, seq),
 'f13_fb':      ({**F(13, 0.4, 0.95), 0: 1.0}, seq),
 'f15_neg':     (F(15, 0.2, 0.8, -0.6, **FENV), seq),
 'f8_low':      (F(8, 0.03, 0.9, 0.3, **FENV), seq),
 'f10_deep':    (F(10, 0.25, 0.9, 0.6, **FENV), seq),
 'f2_restrike': (F(2, 0.1, 0.5, 0.8, **FENV), [(0, 45, 127, 0.3), (0.12, 45, 100, 0.2)]),
})
sel = sys.argv[1:]
for name, (ov, ev) in cases.items():
    if sel and name not in sel: continue
    make(name, ov, ev, W, tail=0.2)
print(' '.join(cases))
