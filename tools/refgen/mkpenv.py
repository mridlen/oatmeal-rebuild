import sys, math; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
from exp import *
W = ROOT + '/ref/p1/penv'
st = lambda s: (s / 48 + 1) / 2
at = lambda ms: math.sqrt((ms - 0.2) * 0.000100001998)
dc = lambda ms: math.sqrt((ms - 10) * 5.00250135e-05)
g = lambda ms: math.sqrt(ms / 500)
PE = lambda s, a, p, d, u, kw={}: {164: 1, 165: st(s), 166: at(a), 167: st(p), 168: dc(d), 169: st(u), 170: 0.5, **kw}
one = [(0, 45, 127, 0.4)]
seq = [(0, 45, 127, 0.25), (0.12, 52, 90, 0.25), (0.3, 40, 127, 0.2)]
re = [(0, 45, 127, 0.2), (0.12, 45, 127, 0.25)]
cases = {
 'pe_up':      ({**PE(-12, 50, 12, 100, 0), 0: 0.2}, one),
 'pe_down':    ({**PE(7, 30, -5, 200, 3), 0: 0.2}, one),
 'pe_down2':   ({**PE(19, 80, 2, 60, -7), 0: 0.0}, one),
 'pe_fast':    ({**PE(24, 0.5, 0, 15, 5), 0: 0.2}, seq),
 'pe_vel':     ({**PE(-12, 40, 12, 150, 0, {171: 0.75}), 0: 0.2}, [(0, 45, 70, 0.3), (0.2, 57, 120, 0.2)]),
 'pe_velneg':  ({**PE(-5, 40, 9, 150, 2, {171: 0.2}), 0: 0.2}, [(0, 45, 50, 0.3), (0.2, 57, 120, 0.2)]),
 'pe_retrig':  ({**PE(-12, 60, 7, 80, 0), 0: 0.2, 117: 0}, re),
 'pe_retrig_off': ({**PE(-12, 60, 7, 80, 0), 164: 0, 0: 0.2, 117: 0}, re),
 'pe_retrig_on': ({**PE(-12, 60, 7, 80, 0), 0: 0.2, 117: 1}, re),
 'pe_retrig_sine': ({**PE(-12, 60, 7, 80, 0), 0: 0.0, 117: 0}, re),
 'pe_retrig_hi': ({**PE(-12, 60, 7, 80, 0), 0: 0.0, 117: 0}, [(0, 81, 127, 0.2), (0.12, 81, 127, 0.25)]),
 'pe_min':     ({**PE(-48, 100, 0, 50, 0), 0: 0.0}, one),
 'pe_uni':     ({**PE(-7, 40, 5, 120, 0), 0: 0.2, 124: 2 / 15, 125: math.sqrt(20 / 4800), 126: 0.5, 127: 0, 128: 0}, seq),
 'pe_glide':   ({**PE(12, 30, -3, 90, 0), 0: 0.2, 6: 0.6, 7: 0.6667, 105: g(150)}, seq),
}
sel = sys.argv[1:]
for name, (ov, ev) in cases.items():
    if sel and name not in sel: continue
    make(name, ov, ev, W, tail=0.1)
print(' '.join(cases))
