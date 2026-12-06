# filter doubling cases (phase 3): F double 1 (parallel + mix) / 2 (serial + blend), split, filter 2 type
import sys, math, os; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
from exp import *
W = ROOT + '/ref/p3/double'
typ = lambda t: t / 15
att = lambda ms: math.sqrt((ms - 0.2) * 1e-4)
dec = lambda ms: math.sqrt((ms - 10) * 5.00250135e-05)
UNI = {124: 2 / 15, 125: math.sqrt(20 / 4800), 126: 0.5, 127: 0, 128: 0}
def D(mode, t1, t2, mix=0.5, split=0.0, cut=0.3, res=0.5, envmod=0.0, **kw):
    d = {0: 0.2, 41: typ(t1), 42: typ(t2), 43: cut, 44: res, 57: (envmod + 1) / 2, 53: mode / 2, 54: mix, 55: split}
    d.update({int(k[1:]): v for k, v in kw.items()})
    return d
FENV = dict(p45=att(20), p47=dec(150), p48=0.6, p49=dec(300), p50=0.3, p51=dec(200))
seq = [(0, 45, 127, 0.3), (0.35, 57, 100, 0.25), (0.65, 33, 80, 0.3)]
cases = {
 'd1_mix0':     (D(1, 2, 5, 0.0, 0.4), seq),
 'd1_mix03':    (D(1, 2, 5, 0.3, 0.4, envmod=0.6, **FENV), seq),
 'd1_mix1':     (D(1, 2, 5, 1.0, 0.4), seq),
 'd1_env_m0':  (D(1, 2, 5, 0.0, 0.4, envmod=0.6, **FENV), seq),
 'd1_env_m1':  (D(1, 2, 5, 1.0, 0.4, envmod=0.6, **FENV), seq),
 'd1_same':     (D(1, 2, 0, 0.5, 0.7), seq),
 'd1_bp':       (D(1, 8, 8, 0.5, 0.9, cut=0.2, res=0.8, envmod=0.5, **FENV), seq),
 'd1_uni':      ({**D(1, 3, 4, 0.6, 0.3, envmod=0.4, **FENV), **UNI}, seq),
 'd2_serial':   (D(2, 2, 4, 0.5, 0.2), seq),
 'd2_mix02':    (D(2, 2, 4, 0.2, 0.2, envmod=0.5, **FENV), seq),
 'd2_mix08':    (D(2, 2, 4, 0.8, 0.2, envmod=0.5, **FENV), seq),
 'd2_mix0':     (D(2, 11, 13, 0.0, 0.5, res=0.7), seq),
 'd2_mix1':     (D(2, 9, 6, 1.0, 0.3), seq),
 'd2_uni':      ({**D(2, 3, 5, 0.7, 0.3, envmod=0.4, **FENV), **UNI}, seq),
 'd2_uni_ser':  ({**D(2, 12, 7, 0.5, 0.3), **UNI}, seq),
 'd1_espeed_lo': (D(1, 2, 8, 0.6, 0.3, envmod=0.7, p56=0.2, **FENV), seq),
 'd1_espeed_hi': (D(1, 2, 8, 0.6, 0.3, envmod=0.7, p56=0.9, **FENV), seq),
 'd2_espeed':   (D(2, 4, 2, 0.4, -0.3 / 2 + 0.5, envmod=-0.5, p56=0.65, **FENV), seq),
 'd1_legato_uni': ({**D(1, 2, 5, 0.5, 0.4, envmod=0.6, **FENV), **UNI, 103: 1.0}, [(0, 45, 127, 0.5), (0.2, 50, 100, 0.5), (0.6, 40, 90, 0.3)]),
 'd2_legato':   ({**D(2, 2, 4, 0.3, 0.2, envmod=0.5, **FENV), 103: 1.0}, [(0, 45, 127, 0.5), (0.2, 50, 100, 0.5)]),
}
sel = sys.argv[1:]
for name, (ov, ev) in cases.items():
    if sel and name not in sel: continue
    make(name, ov, ev, W, tail=0.2)
print(' '.join(cases))
