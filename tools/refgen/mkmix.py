import sys, math; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
from exp import *
W = ROOT + '/ref/p1/oscmix'
SIN, SAW, PUL, TRI = 0.0, 0.2, 0.4, 0.6
HS, FM = 0.5, 1.0
one = [(0, 45, 127, 0.4)]
seq = [(0, 45, 127, 0.3), (0.2, 52, 100, 0.3), (0.45, 40, 127, 0.2)]
g = lambda ms: math.sqrt(ms / 500)
cases = {
 'hs_saw':      ({341: HS, 0: SAW, 6: SAW, 7: 0.6667, 12: 0.5 + 0.7 / 8}, one),
 'hs_sine':     ({341: HS, 0: SIN, 6: SIN, 7: 0.6667, 12: 0.5 + 1.3 / 8, 1: 0}, one),
 'hs_pulse':    ({341: HS, 0: SAW, 6: PUL, 7: 0.6667, 9: 0.3, 12: 0.5 + 0.45 / 8, 1: 0.5}, seq),
 'hs_pwm':      ({341: HS, 0: TRI, 6: PUL, 7: 0.6667, 9: 0.4, 10: 0.2, 11: 0.8, 120: 1, 12: 0.5 + 0.9 / 8}, one),
 'hs_det':      ({341: HS, 0: SAW, 6: SAW, 7: 0.6667, 13: 0.58, 12: 0.5 + 0.25 / 8}, seq),
 'hs_glide':    ({341: HS, 0: SAW, 6: TRI, 7: 0.6667, 12: 0.5 + 0.6 / 8, 105: g(150)}, seq),
 'fm_sine':     ({341: FM, 0: SIN, 6: SIN, 7: 0.6667, 1: 0.5}, one),
 'fm_deep':     ({341: FM, 0: SIN, 6: SIN, 7: 0.6667, 1: 0.75, 12: 0.5 + 1 / 8}, one),
 'fm_saw':      ({341: FM, 0: SAW, 6: SAW, 7: 0.6667, 1: 0.45}, seq),
 'fm_pulse':    ({341: FM, 0: TRI, 6: PUL, 7: 0.6667, 9: 0.35, 1: 0.6, 12: 0.5 - 1 / 8}, one),
 'fm_pwm':      ({341: FM, 0: PUL, 6: PUL, 7: 0.6667, 3: 0.3, 4: 0.3, 5: 0.9, 120: 1, 9: 0.6, 1: 0.5}, one),
 'fm_glide':    ({341: FM, 0: SIN, 6: SAW, 7: 0.6667, 1: 0.55, 105: g(120)}, seq),
 'fm_det':      ({341: FM, 0: SIN, 6: TRI, 7: 0.6667, 1: 0.6, 13: 0.4}, one),
}
for name, (ov, ev) in cases.items(): make(name, ov, ev, W, tail=0.1)
print(' '.join(cases))
