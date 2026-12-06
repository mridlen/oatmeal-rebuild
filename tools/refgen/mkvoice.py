import sys; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
from exp import *
W = ROOT + '/ref/p1/voice'
SAW, PUL, TRI = 0.2, 0.4, 0.6
one = [(0, 57, 127, 0.4)]
seq = [(0, 48, 100, 0.3), (0.2, 55, 90, 0.4), (0.35, 64, 127, 0.2), (0.7, 48, 60, 0.2)]
cases = {
 'o2_saw_tr':   ({0: SAW, 6: SAW, 7: 0.6, 12: 0.5625}, one),
 'o2_tri_det':  ({0: TRI, 6: TRI, 13: 0.62}, one),
 'o2_mix_seq':  ({0: SAW, 6: PUL, 7: 0.55, 12: 0.4375, 13: 0.47}, seq),
 'pul_static':  ({0: PUL, 3: 0.3}, one),
 'pwm1':        ({0: PUL, 3: 0.3, 4: 0.2, 5: 0.8}, one),
 'pwm_neg':     ({0: PUL, 3: 0.7, 4: 0.05, 5: 0.15}, one),
 'pwm_fast':    ({0: PUL, 3: 0.5, 4: 0.9, 5: 1.0}, one),
 'pwm_both':    ({0: PUL, 6: PUL, 3: 0.4, 4: 0.3, 5: 0.7, 9: 0.6, 10: 0.1, 11: 0.9, 7: 0.6, 12: 0.5625}, seq),
 'pwm_ph':      ({0: PUL, 3: 0.3, 4: 0.2, 5: 0.8, 118: 0.37}, seq),
 'pwm_noretrig':({0: PUL, 3: 0.3, 4: 0.2, 5: 0.8, 120: 0}, seq),
 'tune':        ({0: SAW, 178: 0.8, 179: 0.4, 195: 0.5625, 182: 0.7, 186: 0.2}, seq),
 'osc_phase':   ({0: SAW, 115: 0.3}, seq),
 'noretrig':    ({0: SAW, 117: 0}, seq),
}
for name, (ov, ev) in cases.items():
    make(name, ov, ev, W, tail=0.1)
    print(name)
