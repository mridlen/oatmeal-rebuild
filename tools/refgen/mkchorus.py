# FX1 chorus (phase 5): 67 mode, 68 stereo, 69 voices, 70 speed, 71 delay, 72 depth, 73 feedback, 74 mix
import sys, os, math; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
from exp import *
os.environ['OAT_RAND'] = '1'; os.environ['OAT_RANDSPLIT'] = '1'
W = ROOT + '/ref/p5/chorus'
I = lambda i, n: (i + 1e-3) / n
SAW = {0: 0.2, 41: I(2, 15), 43: 0.5, 44: 0.3}
spd = lambda hz: math.sqrt((hz - 0.001) * 0.250062525)
ms = lambda v: (v - 0.1) * 0.0100100096
def C(mode, st, voices, hz, dly, dep, fb, mix): return {**SAW, 67: I(mode, 4), 68: I(st, 2), 69: (voices - 1 + 1e-3) / 15, 70: spd(hz), 71: ms(dly), 72: ms(dep), 73: (fb + 1) / 2, 74: mix}
seq = [(0, 45, 127, 0.3), (0.2, 57, 100, 0.25)]
cases = {}
for m in (1, 2, 3):
    for s in (0, 1, 2):
        cases[f'm{m}_s{s}'] = C(m, s, 3, 1.3, 7, 4, 0.3, 0.5)
cases.update({
 'm1_v1':    C(1, 1, 1, 0.7, 12, 6, 0.0, 0.6),
 'm1_v16':   C(1, 2, 16, 2.5, 3, 9, 0.5, 0.4),
 'm1_fbneg': C(1, 1, 4, 0.4, 20, 10, -0.7, 0.7),
 'm2_fbhot': C(2, 0, 2, 3.0, 5, 3, 0.85, 0.5),
 'm1_long':  C(1, 1, 2, 0.2, 60, 40, 0.2, 1.0),
 'm4_s0':    C(4, 0, 3, 1.3, 7, 4, 0.3, 0.5),
 'm4_s1':    C(4, 1, 3, 1.3, 7, 4, 0.3, 0.5),
 'm4_s2':    C(4, 2, 3, 1.3, 7, 4, 0.3, 0.5),
 'm4_fast':  C(4, 1, 8, 3.5, 2, 15, 0.6, 0.6),
})
sel = sys.argv[1:]
for name, ov in cases.items():
    if sel and name not in sel: continue
    make(name, ov, seq, W, tail=0.4)
print(' '.join(cases))
