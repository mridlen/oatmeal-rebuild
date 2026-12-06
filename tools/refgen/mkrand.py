# randomisation cases; run with OAT_RAND=1 OAT_RANDSPLIT=1 (main stream seed 1, noise on its own stream)
import sys, math, os; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
from exp import *
assert os.environ.get('OAT_RAND') == '1' and os.environ.get('OAT_RANDSPLIT')
W = ROOT + '/ref/p1/rand'
rp = lambda x: math.sqrt(x / 20) if False else x
ramp = lambda db: math.sqrt(db * 0.05)            # param 113: SQRT(v*0.05) -> v = n^2/0.05
rfreq = lambda c: math.sqrt(c * 0.000833333354)   # param 114
uni = lambda n, cents, S=0.5, R=0, P=0: {124: (n - 1) / 15, 125: math.sqrt(cents / 4800), 126: S, 127: R, 128: P}
seq = [(0, 45, 127, 0.25), (0.12, 52, 90, 0.25), (0.3, 40, 127, 0.2)]
cases = {
 'r_phase':    ({116: 0.7}, seq),
 'r_phase_full': ({115: 0.25, 116: 1.0, 0: 0.0}, seq),
 'r_pwmphase': ({0: 0.4, 3: 0.3, 4: 0.5, 5: 0.5, 118: 0.1, 119: 0.8}, seq),
 'r_pan':      ({112: 1.0}, seq),
 'r_pan_kp':   ({112: 0.6, 110: 0.65}, seq),
 'r_amp':      ({113: ramp(12)}, seq),
 'r_freq':     ({114: rfreq(50)}, seq),
 'r_all':      ({112: 0.5, 113: ramp(6), 114: rfreq(20), 116: 0.5}, seq),
 'r_restrike': ({116: 0.6, 117: 1, 112: 0.5, 113: ramp(6)}, [(0, 45, 127, 0.2), (0.1, 45, 100, 0.2), (0.25, 45, 80, 0.1)]),
 'r_reuse':    ({116: 0.6, 112: 0.5}, [(0, 45, 127, 0.05), (0.3, 48, 100, 0.1), (0.6, 50, 100, 0.1)]),
 'r_early':    ({116: 0.6, 112: 0.7}, [(0, 45, 127, 0.2), (0.005, 52, 100, 0.2), (0.009, 57, 100, 0.2)]),
 'r_uni_R':    ({**uni(5, 30, R=0.7), 116: 0.4}, seq),
 'r_uni_P':    ({**uni(4, 20, S=0.8, P=0.6)}, seq),
 'r_uni_RP':   ({**uni(7, 40, S=1.0, R=0.5, P=0.5), 112: 0.4, 113: ramp(6)}, seq),
}
sel = sys.argv[1:]
for name, (ov, ev) in cases.items():
    if sel and name not in sel: continue
    make(name, ov, ev, W, tail=0.1)
print(' '.join(cases))
