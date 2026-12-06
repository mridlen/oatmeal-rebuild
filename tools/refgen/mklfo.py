# LFO cases (phase 4): shapes, modes, units, destinations, cross-mod, phase / retrigger, quantize
import sys, os; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
from exp import *
os.environ['OAT_RAND'] = '1'; os.environ['OAT_RANDSPLIT'] = '1'   # deterministic rand (random LFO shapes, phase rand, XY variation)
W = ROOT + '/ref/p4/lfo'
I = lambda i, n: (i + 1e-3) / n                # int params: v * (1/n)
B = lambda x: (x + 1) / 2                      # bipolar params
SAW = {0: 0.2, 41: I(2, 15), 43: 0.3, 44: 0.4}   # saw into filter type 2
def L1(mode=0, shape=0, unit=1, speed=None, **kw):
    d = {**SAW, 23: I(mode, 2), 20: I(shape, 6), 19: I(unit, 17)}
    if speed is not None: d[21] = speed
    d.update({int(k[1:]): v for k, v in kw.items()})
    return d
def L2(mode=0, shape=0, unit=1, speed=None, **kw):
    d = {**SAW, 34: I(mode, 2), 31: I(shape, 6), 30: I(unit, 17)}
    if speed is not None: d[32] = speed
    d.update({int(k[1:]): v for k, v in kw.items()})
    return d
seq = [(0, 45, 127, 0.4), (0.3, 52, 100, 0.4), (0.5, 57, 90, 0.3)]
cases = {}
for sh in range(7):
    cases[f'l1_cut_s{sh}'] = (L1(0, sh, p24=B(0.6)), seq)
    cases[f'l2_cut_s{sh}'] = (L2(0, sh, p35=B(-0.5)), seq)
for m in range(3):
    cases[f'l1_mode{m}'] = (L1(m, 0, p24=B(0.5)), seq)
    cases[f'l2_mode{m}'] = (L2(m, 3, p35=B(0.5)), seq)
    cases[f'l1_pitch_m{m}'] = (L1(m, 0, p27=0.5), seq)
    cases[f'l2_pitch_m{m}'] = (L2(m, 1, p38=0.4), seq)
    cases[f'l1_pan_m{m}'] = (L1(m, 2, p28=0.8), seq)
    cases[f'l2_pan_m{m}'] = (L2(m, 0, p39=0.7), seq)
    cases[f'l12_pitch_m{m}'] = ({**L1(m, 0, p27=0.4), **L2(m, 3, p38=0.6)}, seq)
cases.update({
 'l12_cut2_dbl': ({**L1(0, 0, p25=B(0.6)), **L2(0, 3, p36=B(-0.5)), 42: I(4, 15), 53: I(1, 2), 54: 0.5}, seq),
 'l1_res':       (L1(0, 0, p26=0.8), seq),
 'l2_res':       (L2(0, 1, p37=0.7), seq),
 'l1_unit0':     (L1(0, 0, 0, 0.4, p24=B(0.5)), seq),
 'l1_unit2':     (L1(0, 3, 2, 0.2, p24=B(0.7)), seq),
 'l1_quant':     (L1(0, 0, 1, 0.37, p22=1, p24=B(0.5)), seq),
 'l2_quant':     (L2(0, 0, 0, 0.12, p33=1, p35=B(0.5)), seq),
 'l1_phase':     (L1(0, 0, p24=B(0.6), p121=0.3), seq),
 'l1_phaserand': (L1(0, 0, p24=B(0.6), p121=0.3, p122=0.8), seq),
 'l1_noretrig':  (L1(0, 1, p24=B(0.6), p123=0), [(0, 45, 127, 0.4), (0.2, 45, 100, 0.3)]),
 'l12_cross':    ({**L1(0, 0, 0, 0.5, p24=B(0.5), p29=0.6), **L2(0, 3, 1, 0.3, p40=0.5, p35=B(0.4))}, seq),
 'l12_cross_g':  ({**L1(2, 0, 0, 0.5, p24=B(0.5), p29=0.6), **L2(1, 3, 1, 0.3, p40=0.5, p35=B(0.4))}, seq),
 'l12_mixed1':   ({**L1(0, 0, p24=B(0.5), p27=0.3, p28=0.6), **L2(2, 1, p35=B(-0.4), p38=0.5, p39=0.5)}, seq),
 'l12_mixed2':   ({**L1(1, 2, p24=B(0.5), p27=0.3, p28=0.6), **L2(0, 0, p35=B(-0.4), p38=0.5, p39=0.5)}, seq),
 'l1_rand_g':    (L1(2, 4, p24=B(0.6)), seq),
 'l2_step_g':    (L2(1, 5, p35=B(0.6)), seq),
})
sel = sys.argv[1:]
for name, (ov, ev) in cases.items():
    if sel and name not in sel: continue
    make(name, ov, ev, W, tail=0.2)
print(' '.join(cases))
