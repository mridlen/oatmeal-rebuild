import sys, os, math; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
os.environ['OAT_RAND'] = '1'; os.environ['OAT_RANDSPLIT'] = '1'
from exp import *
W = ROOT + '/ref/p1/noise'
one = [(0, 57, 127, 0.3)]
NO = {1: 0, 15: 0.6666667}
cases = {
 'white':     ({**NO, 17: 0}, one),
 'white_vel': ({**NO, 17: 0, 108: 0.8}, [(0, 57, 70, 0.3)]),
 'res05':     ({**NO, 17: 0.5}, one),
 'res1':      ({**NO, 17: 1.0}, one),
 'res01_tr':  ({**NO, 17: 0.1, 18: 0.7}, one),
 'res_hi':    ({**NO, 17: 0.8, 18: 1.0}, [(0, 96, 127, 0.3)]),
 'res_osc':   ({0: 0.2, 1: 0.6, 15: 0.55, 17: 0.6}, one),
 'res_seq':   ({**NO, 17: 0.7}, [(0, 48, 127, 0.15), (0.25, 60, 100, 0.2)]),
 'res_glide': ({**NO, 17: 0.7, 105: math.sqrt(150 / 500)}, [(0, 48, 127, 0.3), (0.15, 72, 127, 0.3)]),
 'res_tune':  ({**NO, 17: 0.6, 195: 0.5625, 186: 0.3}, [(0, 52, 127, 0.3)]),
}
for name, (ov, ev) in cases.items(): make(name, ov, ev, W, tail=0.05)
print(' '.join(cases))
