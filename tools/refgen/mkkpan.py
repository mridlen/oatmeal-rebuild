import sys, math; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
from exp import *
W = ROOT + '/ref/p1/keypan'
kp = lambda x: (x + 1) / 2
g = lambda ms: math.sqrt(ms / 500)
seq = [(0, 45, 127, 0.25), (0.12, 64, 90, 0.25), (0.3, 33, 127, 0.2)]
cases = {
 'kp_pos':    ({110: kp(0.3)}, seq),
 'kp_neg':    ({110: kp(-0.5), 0: 0.0}, seq),
 'kp_full':   ({110: kp(1.0)}, [(0, 81, 127, 0.3), (0.05, 21, 100, 0.3)]),
 'kp_glide':  ({110: kp(0.4), 105: g(150)}, seq),
 'kp_penv':   ({110: kp(0.25), 164: 1, 165: (-12/48+1)/2, 166: math.sqrt((50-0.2)*0.000100001998), 167: (12/48+1)/2, 168: math.sqrt((100-10)*5.00250135e-05), 169: 0.5, 170: 0.5}, seq),
 'kp_uni':    ({110: kp(0.3), 124: 2 / 15, 125: math.sqrt(20 / 4800), 126: 0.5, 127: 0, 128: 0}, seq),
}
sel = sys.argv[1:]
for name, (ov, ev) in cases.items():
    if sel and name not in sel: continue
    make(name, ov, ev, W, tail=0.1)
print(' '.join(cases))
