import sys; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
from exp import *
W = ROOT + '/ref/p1/voice'
PUL = 0.4
one = [(0, 57, 127, 0.4)]
seq = [(0, 48, 100, 0.3), (0.2, 55, 90, 0.4), (0.35, 64, 127, 0.2), (0.7, 48, 60, 0.2)]
cases = {
 'pwmR1':    ({0: PUL, 3: 0.3, 4: 0.2, 5: 0.8, 120: 1}, one),
 'pwmR_neg': ({0: PUL, 3: 0.7, 4: 0.05, 5: 0.15, 120: 1}, one),
 'pwmR_fast':({0: PUL, 3: 0.5, 4: 0.9, 5: 1.0, 120: 1}, one),
 'pwmR_ph':  ({0: PUL, 3: 0.3, 4: 0.2, 5: 0.8, 118: 0.37, 120: 1}, seq),
 'pwmR_both':({0: PUL, 6: PUL, 3: 0.4, 4: 0.3, 5: 0.7, 9: 0.6, 10: 0.1, 11: 0.9, 7: 0.6, 12: 0.5625, 120: 1}, seq),
}
for name, (ov, ev) in cases.items(): make(name, ov, ev, W, tail=0.1)
