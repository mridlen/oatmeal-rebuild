# mod matrix cases (phase 4): mod envelopes M1 / M2, XY pad, CC sources
import sys, math, os; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
from exp import *
os.environ['OAT_RAND'] = '1'; os.environ['OAT_RANDSPLIT'] = '1'   # deterministic rand (random LFO shapes, phase rand, XY variation)
W = ROOT + '/ref/p4/matrix'
I = lambda i, n: (i + 1e-3) / n
B = lambda x: (x + 1) / 2
att = lambda ms: math.sqrt((ms - 0.2) * 1e-4)
dec = lambda ms: math.sqrt((ms - 10) * 5.00250135e-05)
SAW = {0: 0.2, 41: I(2, 15), 43: 0.3, 44: 0.4}
MENV1 = {238: att(40), 240: dec(100), 242: dec(300), 244: dec(200)}
MENV2 = {254: att(120), 256: dec(60), 258: dec(500), 260: dec(150)}
def M1(*slots, base=SAW, **kw):   # slots: (target, depth)
    d = {**base, **MENV1}
    for i, (t, dep) in enumerate(slots): d[250 + i] = I(t, 30); d[246 + i] = B(dep)
    d.update({int(k[1:]): v for k, v in kw.items()}); return d
def M2(*slots, base=SAW, **kw):
    d = {**base, **MENV2}
    for i, (t, dep) in enumerate(slots): d[266 + i] = I(t, 30); d[262 + i] = B(dep)
    d.update({int(k[1:]): v for k, v in kw.items()}); return d
def XY(x, y, xs=(), ys=(), base=SAW, **kw):
    d = {**base, 196: B(x), 197: B(y)}
    for i, (t, dep) in enumerate(xs): d[202 + i] = I(t, 33); d[198 + i] = B(dep)
    for i, (t, dep) in enumerate(ys): d[211 + i] = I(t, 33); d[207 + i] = B(dep)
    d.update({int(k[1:]): v for k, v in kw.items()}); return d
def CC(num, slots, k=0, base=SAW, **kw):
    o = 287 + 9 * k
    d = {**base, o: (num + 1e-3) / 127}
    for i, (t, dep) in enumerate(slots): d[o + 5 + i] = I(t, 34); d[o + 1 + i] = B(dep)
    d.update({int(k_[1:]): v for k_, v in kw.items()}); return d
seq = [(0, 45, 127, 0.4), (0.3, 52, 100, 0.4), (0.5, 57, 70, 0.3)]
ccseq = lambda num: [(0, 45, 127, 0.6), ('m', 0.0, 0xb0, num, 20), ('m', 0.15, 0xb0, num, 100), ('m', 0.3, 0xb0, num, 64),
                     (0.4, 52, 100, 0.3)]
UNI = {124: 3 / 15, 125: math.sqrt(20 / 4800), 126: 0.5}
PUL = {0: 0.4, 41: I(2, 15), 43: 0.3, 44: 0.4}
NOI = {**SAW, 15: 0.6, 17: 0.3}
DBL = {**SAW, 42: I(4, 15), 53: I(1, 2), 54: 0.3}
cases = {
 'm1_cut1':   (M1((1, 0.5)), seq),
 'm1_cut2':   (M1((2, -0.4), base=DBL), seq),
 'm1_res':    (M1((3, 0.7)), seq),
 'm1_amp1':   (M1((4, 0.8)), seq),
 'm1_amp1n':  (M1((4, -0.6)), seq),
 'm1_pitch1': (M1((7, 0.2)), seq),
 'm1_pitch2': (M1((8, -0.3), p6=0.2, p7=0.6), seq),
 'm1_pw':     (M1((10, 0.3), (12, 0.5), (11, 0.4), base=PUL), seq),
 'm1_pan':    (M1((16, 0.7)), seq),
 'm1_lfo':    (M1((18, 0.6), (20, -0.5), base={**SAW, 23: 0, 20: 0, 24: B(0.5)}), seq),
 'm1_mix':    (M1((22, 0.8), base=DBL), seq),
 'm1_uni':    (M1((23, 0.4), (25, -0.2), (26, 0.3)), seq),
 'm1_xydep':  (M1((28, 0.7), base=XY(0.5, 0, [(1, 0.6)])), seq),
 'm1_det':    (M1((29, 0.5), (30, -0.6), base={**SAW, **UNI}), seq),
 'm1_noise':  (M1((6, 0.7), (9, 0.3), (17, 0.5), base=NOI), seq),
 'm1_velo':   (M1((1, 0.6), p245=B(0.7)), seq),
 'm1_velon':  (M1((1, 0.6), p245=B(-0.5)), seq),
 'm2_cut1':   (M2((1, -0.5), (7, 0.1)), seq),
 'm2_det_bug':({**M1((1, 0.3)), **M2((29, 0.5), base={**SAW, **UNI})}, seq),
 'm12_amp':   ({**M1((5, 0.5), p6=0.2), **M2((4, -0.4))}, seq),
 'xy_cut':    (XY(0.6, -0.3, [(1, 0.5)], [(2, 0.4)]), seq),
 'xy_res_env':(XY(0.4, 0.8, [(3, 0.5)], [(4, 0.6)], p45=att(20), p47=dec(150), p48=0.6, p49=dec(300), p50=0.3), seq),
 'xy_pitch':  (XY(0.5, -0.7, [(5, 0.3)], [(21, 0.2), (22, -0.1)], p6=0.2), seq),
 'xy_pan':    (XY(-0.6, 0.3, [(6, 0.5)], [(18, 0.3)]), seq),
 'xy_lfo':    (XY(0.7, 0.4, [(8, 0.5), (10, 0.4)], [(9, -0.3), (11, 0.6)],
                 base={**SAW, 23: 0, 34: 0, 24: B(0.5), 27: 0.3, 35: B(0.4), 39: 0.5}), seq),
 'xy_lfo_g':  (XY(0.7, 0.4, [(8, 0.5), (10, 0.4)], [(9, -0.3), (11, 0.6)],
                 base={**SAW, 27: 0.3, 28: 0.5, 38: 0.4}), seq),
 'xy_pw':     (XY(0.5, 0.5, [(12, 0.3), (13, 0.4)], [(14, 0.5)], base=PUL), seq),
 'xy_amp':    (XY(-0.5, 0.6, [(18, 0.4), (20, 0.3)], [(19, -0.5)], base=NOI), seq),
 'xy_mix':    (XY(0.3, -0.4, [(24, 0.9)], [(25, 0.5)], base=DBL), seq),
 'xy_menv':   ({**XY(0.8, -0.5, [(26, 0.6)], [(30, 0.5)]), **M1((1, 0.5))}, seq),
 'xy_speeds': (XY(0.6, -0.4, [(28, 0.5), (29, 0.4)], [(31, 0.5)], p45=att(20), p47=dec(150), p48=0.6,
                 p164=1, p165=0.3), seq),
 'xy_uni':    (XY(0.5, -0.5, [(32, 0.6)], [(33, 0.7)], base={**SAW, **UNI}), seq),
 'xy_cc':     (XY(0.0, 0.0, [(1, 0.6)], [(5, 0.2)], p206=I(16, 127), p215=I(17, 127)),
               [(0, 45, 127, 0.6), ('m', 0.05, 0xb0, 16, 110), ('m', 0.2, 0xb0, 17, 20), ('m', 0.35, 0xb0, 16, 10), (0.4, 52, 100, 0.3)]),
 'xy_var':    (XY(0.2, -0.1, [(1, 0.6)], [(5, 0.3)], p216=0.6, p217=3 / 16), seq),
 'xy_var_fast':(XY(0.0, 0.0, [(6, 0.7)], [(1, 0.5)], p216=1.0, p217=12 / 16), seq),
 'cc_cut':    (CC(1, [(1, 0.6), (2, 0.3)]), ccseq(1)),
 'cc_pitch':  (CC(1, [(5, 0.2), (21, 0.1)]), ccseq(1)),
 'cc_pan':    (CC(7, [(6, 0.6), (18, -0.5)]), ccseq(7)),
 'cc_amp':    (CC(2, [(19, 0.5), (20, -0.4)], base=NOI, p6=0.2), ccseq(2)),
 'cc_xydep':  (CC(1, [(28, 0.7)], base=XY(0.5, 0.4, [(1, 0.5)])), ccseq(1)),
 'cc_lfo':    (CC(1, [(8, 0.5), (10, 0.6)], base={**SAW, 23: 0, 24: B(0.5)}), ccseq(1)),
 'cc_res_mix':(CC(1, [(3, 0.6), (24, 0.5), (25, 0.4)], base=DBL), ccseq(1)),
 'cc_uni':    (CC(1, [(33, 0.6), (34, 0.5)], base={**SAW, **UNI}), ccseq(1)),
 'cc_k3':     (CC(11, [(1, -0.5), (31, 0.6)], k=2), ccseq(11)),
}
sel = sys.argv[1:]
for name, (ov, ev) in cases.items():
    if sel and name not in sel: continue
    make(name, ov, ev, W, tail=0.2)
print(' '.join(cases))
