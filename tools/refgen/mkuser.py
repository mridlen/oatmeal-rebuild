import sys, os, struct, math; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
import numpy as np
import exp
from exp import *
W = ROOT + '/ref/p1/user'
os.makedirs(W, exist_ok=True)
rng = np.random.default_rng(7)
t = np.arange(512) / 512
waves = {
 'harm':  np.sin(2*np.pi*t) + 0.5*np.sin(2*np.pi*3*t + 1) + 0.3*np.sin(2*np.pi*7*t),
 'noise': rng.uniform(-1, 1, 512),
 'step':  np.where(t < 0.3, 0.8, -0.4) + 0.2*t,
 'ramp':  1 - 2*t,
}
U, UP = 0.8, 1.0
one = [(0, 45, 127, 0.35)]
seq = [(0, 45, 127, 0.25), (0.15, 69, 100, 0.25), (0.35, 33, 127, 0.15)]
hi = [(0, 93, 127, 0.25), (0.15, 105, 127, 0.15)]
cases = {   # name: (overrides, events, wave1, wave2)
 'u1_harm':   ({0: U}, one, 'harm', 'ramp'),
 'u1_noise':  ({0: U}, seq, 'noise', 'harm'),
 'u2_step':   ({0: 0.2, 6: U, 7: 0.6667, 1: 0}, one, 'harm', 'step'),
 'u2_noise':  ({6: U, 7: 0.6667, 1: 0}, seq, 'ramp', 'noise'),
 'u_hi':      ({0: U, 6: U, 7: 0.6667}, hi, 'noise', 'step'),
 'upwm_1':    ({0: UP, 3: 0.3}, one, 'harm', 'ramp'),
 'upwm_mod':  ({0: UP, 3: 0.4, 4: 0.4, 5: 0.3, 120: 1}, seq, 'noise', 'harm'),
 'u_sync':    ({341: 0.5, 0: U, 6: U, 7: 0.6667, 12: 0.5 + 0.8 / 8}, one, 'ramp', 'noise'),
 'u_fm':      ({341: 1.0, 0: U, 6: U, 7: 0.6667, 1: 0.5}, one, 'harm', 'step'),
}
for name, (ov, ev, w1, w2) in cases.items():
    if len(sys.argv) > 1 and name not in sys.argv[1:]: continue
    o = dict(BASE); o.update(ov)
    omp, evt, wav = (os.path.join(W, name + e) for e in ('.omp', '.evt', '.wav'))
    with open(evt, 'w') as f:
        for s, n, v, d in ev: f.write(f'{s} {n} {v} {d}\n')
    exp._run(['savechunk', INIT, 0, omp] + [f'{k}={v}' for k, v in o.items()])
    b = bytearray(open(omp, 'rb').read())
    for k, wn in ((0, w1), (1, w2)):
        b[16 + 0x10 + 0x800*k: 16 + 0x10 + 0x800*k + 2048] = np.asarray(waves[wn], '<f4').tobytes()
    open(omp, 'wb').write(b)
    exp._run(['render', omp, 0, evt, wav, SR, 0.1])
print(' '.join(cases))
