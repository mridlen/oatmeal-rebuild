# 5-band EQ output stage (phase 5): params 218-222 freq, 223-227 gain, 228-232 slope, 233-237 type (0 off, 1 peak, 2/3 shelves)
import sys, os; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
from exp import *
os.environ['OAT_RAND'] = '1'; os.environ['OAT_RANDSPLIT'] = '1'
W = ROOT + '/ref/p5/eq'
I = lambda i, n: (i + 1e-3) / n
SAW = {0: 0.2, 41: I(2, 15), 43: 0.5, 44: 0.3}
NOI = {**SAW, 15: 0.6}
seq = [(0, 45, 127, 0.3), (0.2, 57, 100, 0.25)]
def band(k, typ, f, g, q): return {218 + k: f, 223 + k: g, 228 + k: q, 233 + k: I(typ, 3)}
cases = {
 'peak_up':    {**SAW, **band(0, 1, 0.3, 0.8, 0.6)},
 'peak_down':  {**SAW, **band(1, 1, 0.5, 0.2, 0.3)},
 'peak_noise': {**NOI, **band(2, 1, 0.7, 0.9, 0.8)},
 'low_shelf':  {**SAW, **band(0, 2, 0.25, 0.85, 0.5)},
 'low_cut':    {**SAW, **band(3, 2, 0.4, 0.1, 0.7)},
 'high_shelf': {**NOI, **band(4, 3, 0.6, 0.8, 0.5)},
 'high_cut':   {**NOI, **band(1, 3, 0.45, 0.15, 0.2)},
 'all5':       {**NOI, **band(0, 2, 0.2, 0.7, 0.5), **band(1, 1, 0.35, 0.3, 0.6), **band(2, 1, 0.55, 0.75, 0.9),
                **band(3, 1, 0.75, 0.4, 0.4), **band(4, 3, 0.9, 0.65, 0.5)},
 'hi_freq':    {**NOI, **band(0, 1, 1.0, 0.8, 0.5), **band(1, 3, 0.98, 0.2, 0.9)},
 'gain0':      {**SAW, **band(2, 1, 0.5, 0.5, 0.5)},
}
sel = sys.argv[1:]
for name, ov in cases.items():
    if sel and name not in sel: continue
    make(name, ov, seq, W, tail=0.3)
print(' '.join(cases))
