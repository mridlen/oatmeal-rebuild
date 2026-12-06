import sys, math; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
from exp import *
W = ROOT + '/ref/p1/after'
dB = lambda x: (x / 60 + 1) / 2
st = lambda s: (s / 48 + 1) / 2
CH, POLY = 0.5, 1.0
def cp(t, v): return ('m', t, 0xd0, v, 0)
def pp(t, k, v): return ('m', t, 0xa0, k, v)
one = [(0, 45, 100, 0.4)]
ramp = [cp(0.05 + i * 0.012, int(i * 127 / 20)) for i in range(21)]
cases = {
 'at_ignore':   ({14: dB(-30), 2: st(7), 109: 0}, one + ramp),
 'at_lvl_vel':  ({14: dB(-24), 109: CH}, [(0, 45, 60, 0.3), (0.15, 52, 120, 0.2)]),
 'at_lvl_pos':  ({14: dB(18), 109: CH}, one + ramp),
 'at_lvl_neg':  ({14: dB(-40), 109: CH}, one + ramp),
 'at_pitch':    ({2: st(12), 109: CH, 0: 0.0}, one + ramp),
 'at_pitch2':   ({8: st(-7), 109: CH, 0: 0.2, 6: 0.6, 7: 0.6667}, one + ramp),
 'at_poly':     ({14: dB(-30), 2: st(5), 109: POLY}, [(0, 45, 100, 0.4), (0.02, 52, 50, 0.4), pp(0.1, 45, 20), pp(0.2, 52, 127), pp(0.25, 45, 90)]),
 'at_noise':    ({16: dB(-30), 15: 0.5, 109: CH}, one + ramp),
 'at_uni':      ({14: dB(-20), 2: st(3), 109: CH, 124: 2 / 15, 125: math.sqrt(20 / 4800), 126: 0.5, 127: 0, 128: 0}, one + ramp),
}
sel = sys.argv[1:]
for name, (ov, ev) in cases.items():
    if sel and name not in sel: continue
    make(name, ov, ev, W, tail=0.1)
print(' '.join(cases))
