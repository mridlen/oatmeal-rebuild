import sys, math; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
from exp import *
W = ROOT + '/ref/p1/unison'
SIN, SAW, PUL, TRI = 0.0, 0.2, 0.4, 0.6
N = lambda n: (n - 1) / 15
D = lambda c: math.sqrt(c / 4800)
g = lambda ms: math.sqrt(ms / 500)
one = [(0, 45, 127, 0.35)]
seq = [(0, 45, 127, 0.25), (0.15, 57, 100, 0.25), (0.35, 40, 127, 0.15)]
U = lambda n, c, s, **kw: {124: N(n), 125: D(c), 126: s, 127: 0, 128: 0, **kw}
cases = {
 'uni3_mono':  ({**U(3, 30, 0), 0: SAW}, one),
 'uni4_mono':  ({**U(4, 50, 0), 0: SAW, 6: TRI, 7: 0.6667}, seq),
 'uni2_st':    ({**U(2, 20, 1.0), 0: SAW}, one),
 'uni5_st':    ({**U(5, 25, 0.6), 0: SAW, 6: SAW, 7: 0.6667, 13: 0.55}, seq),
 'uni16_st':   ({**U(16, 100, 1.0), 0: SAW}, one),
 'uni3_noise': ({**U(3, 15, 0.5), 0: SAW, 15: 0.5, 17: 0.4}, one),
 'uni3_sync':  ({**U(3, 20, 0), 341: 0.5, 0: SAW, 6: SAW, 7: 0.6667, 12: 0.5 + 0.7 / 8}, one),
 'uni4_fm':    ({**U(4, 20, 0.7), 341: 1.0, 0: SIN, 6: SAW, 7: 0.6667, 1: 0.5}, one),
 'uni3_pwm':   ({**U(3, 12, 0.4), 0: PUL, 3: 0.3, 4: 0.4, 5: 0.8, 120: 1}, one),
 'uni4_glide': ({**U(4, 40, 0.3), 0: SAW, 105: g(120)}, seq),
}
sel = sys.argv[1:]
for name, (ov, ev) in cases.items():
    if sel and name not in sel: continue
    make(name, ov, ev, W, tail=0.1)
print(' '.join(cases))
