import sys; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
from exp import *
W = ROOT + '/ref/p1/oscmix'
one = [(0, 45, 127, 0.4)]
cases = {
 'fm_sawmod': ({341: 1.0, 0: 0.2, 6: 0.0, 7: 0.6667, 1: 0.45}, one),
 'fm_sawcar': ({341: 1.0, 0: 0.0, 6: 0.2, 7: 0.6667, 1: 0.45}, one),
 'fm_trimod': ({341: 1.0, 0: 0.6, 6: 0.0, 7: 0.6667, 1: 0.45}, one),
}
for name, (ov, ev) in cases.items(): make(name, ov, ev, W, tail=0.1)
