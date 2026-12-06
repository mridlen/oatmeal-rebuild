# FX3 reverb (phase 5): 90 on, 91 size, 92 length, 93 dullness, 94 brightness, 95 dry, 96 wet, 97..99 matrix angles,
# 100 rotation, 101 predelay, 102 early mix
import sys, os, math; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
from exp import *
os.environ['OAT_RAND'] = '1'; os.environ['OAT_RANDSPLIT'] = '1'
W = ROOT + '/ref/p5/reverb'
SAW = {0: 0.2, 41: 2.001 / 15, 43: 0.5, 44: 0.3}
ang = lambda r: (r / math.pi + 1) / 2
pdl = lambda ms: (ms * 0.002 + 1) / 2
def R(size=0.5, length=0.5, dull=0.3, bright=0.2, a1=0.6, a2=-1.1, a3=2.0, rot=0.4, pd=0.0, er=0.3, dry=None, wet=None):
    d = {**SAW, 90: 1, 91: size, 92: length, 93: dull, 94: bright, 97: ang(a1), 98: ang(a2), 99: ang(a3), 100: ang(rot),
         101: pdl(pd), 102: er}
    if dry is not None: d[95] = dry
    if wet is not None: d[96] = wet
    return d
seq = [(0, 45, 127, 0.12), (0.25, 57, 100, 0.08)]
cases = {
 'basic':    R(),
 'big':      R(size=0.9, length=0.8),
 'small':    R(size=0.1, length=0.3, er=0.0),
 'inf':      R(length=1.0),
 'filters':  R(dull=0.8, bright=0.6),
 'er_only':  R(er=1.0),
 'pre_wet':  R(pd=120.0),
 'pre_dry':  R(pd=-80.0),
 'angles0':  R(a1=0.0, a2=0.0, a3=0.0, rot=0.0),
 'angles':   R(a1=-2.5, a2=1.7, a3=-0.3, rot=-1.2, er=0.6),
 'mix':      R(dry=0.3, wet=0.9),
}
sel = sys.argv[1:]
for name, ov in cases.items():
    if sel and name not in sel: continue
    make(name, ov, seq, W, tail=1.2)
print(' '.join(cases))
