# amp envelope speed with envelope key tracking ("Frequency env", param 111); run with OAT_RAND=1 OAT_RANDSPLIT=1
import sys, os; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
from exp import *
W = ROOT + '/ref/p2/ampkt'
kt = lambda v: (v + 1) / 2
ENV = {60: 0.3, 62: 0.35, 63: 0.6, 64: 0.4, 65: 0.3, 66: 0.4}
seq = [(0, 33, 127, 0.25), (0.35, 57, 110, 0.2), (0.7, 81, 100, 0.2), (1.0, 96, 100, 0.15)]
cases = {
 'k_amp_kt_pos':  ({**ENV, 111: kt(0.8)}, seq),
 'k_amp_kt_neg':  ({**ENV, 111: kt(-0.6)}, seq),
 'k_amp_kt_ped':  ({**ENV, 111: kt(0.5), 286: 1.0}, [('m', 0.1, 0xb0, 64, 127)] + seq + [('m', 1.3, 0xb0, 64, 0)]),
}
sel = sys.argv[1:]
for name, (ov, ev) in cases.items():
    if sel and name not in sel: continue
    make(name, ov, ev, W, tail=0.4)
print(' '.join(cases))
