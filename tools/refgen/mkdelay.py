# FX2 delay (phase 5): 75 on, 76 unit, 77 quantize, 78/79 reverse L/R, 80/81 length L/R, 82/83 feedback L/R, 84 input pan,
# 85 rotation, 86 lowpass, 87 highpass, 88 dry, 89 wet
import sys, os, math; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
from exp import *
os.environ['OAT_RAND'] = '1'; os.environ['OAT_RANDSPLIT'] = '1'
W = ROOT + '/ref/p5/delay'
I = lambda i, n: (i + 1e-3) / n
SAW = {0: 0.2, 41: I(2, 15), 43: 0.5, 44: 0.3}
ln = lambda v: (v - 1.0) * 0.0101010101
fb = lambda v: (v + 2.0) * 0.25
rot = lambda r: (r / math.pi + 1) / 2
def D(unit, l, r, fl, fr, pan=0.5, ang=0.0, lp=1.0, hp=0.0, dry=0.6, wet=0.6, rl=0, rr=0, q=0):
    return {**SAW, 75: 1, 76: I(unit, 14), 77: q, 78: I(rl, 2), 79: I(rr, 2), 80: ln(l), 81: ln(r), 82: fb(fl), 83: fb(fr),
            84: pan, 85: rot(ang), 86: lp, 87: hp, 88: dry, 89: wet}
seq = [(0, 45, 127, 0.15), (0.3, 57, 100, 0.1)]
cases = {
 'basic':     D(0, 30, 45, 0.5, 0.4),
 'pingpong':  D(0, 25, 25, 0.6, 0.6, pan=0.0, ang=math.pi / 2),
 'rot':       D(0, 33, 47, 0.7, 0.5, pan=0.3, ang=0.9),
 'filters':   D(0, 40, 40, 0.8, 0.8, lp=0.4, hp=0.3),
 'hot':       D(0, 12, 17, 1.1, -1.05, pan=0.8, ang=-2.0),
 'unit1':     D(1, 7.3, 11.2, 0.5, 0.3),
 'unit2':     D(2, 0.13, 0.21, 0.4, 0.4),
 'quant':     D(1, 7.4, 11.6, 0.5, 0.5, q=1),
 'rev2':      D(0, 60, 70, 0.5, 0.4, rl=2, rr=2),
 'rev1':      D(0, 60, 70, 0.5, 0.4, rl=1, rr=1),
 'rev_mix':   D(0, 50, 50, 0.6, 0.6, rl=2, rr=1, ang=0.5),
 'sync8_120': D(8, 0.3, 0.45, 0.5, 0.4),
 'sync5_97':  D(5, 0.5, 0.75, 0.5, 0.5, ang=0.3),
 'sync14_140':D(14, 0.25, 0.2, 0.4, 0.4),
 'drywet':    D(0, 20, 31, 0.3, 0.3, dry=0.0, wet=1.0),
}
sel = sys.argv[1:]
for name, ov in cases.items():
    if sel and name not in sel: continue
    bpm = {'sync8_120': 120, 'sync5_97': 97.3, 'sync14_140': 140}.get(name)
    if bpm: os.environ['OAT_BPM'] = str(bpm)
    else: os.environ.pop('OAT_BPM', None)
    make(name, ov, seq, W, tail=0.6)
    if bpm: open(os.path.join(W, name + '.bpm'), 'w').write(f'{bpm}\n')
print(' '.join(cases))
