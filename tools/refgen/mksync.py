# tempo-synced LFO units 3..17 (phase 4); oathost gets the tempo from OAT_BPM, the test from CASE.bpm
import sys, os; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
from exp import *
os.environ['OAT_RAND'] = '1'; os.environ['OAT_RANDSPLIT'] = '1'
W = ROOT + '/ref/p4/sync'
I = lambda i, n: (i + 1e-3) / n
B = lambda x: (x + 1) / 2
SAW = {0: 0.2, 41: I(2, 15), 43: 0.3, 44: 0.4}
seq = [(0, 45, 127, 0.5), (0.3, 52, 100, 0.4)]
cases = {}
for u in range(3, 18):
    cases[f'u{u}_120'] = (120, {**SAW, 23: I(0, 2), 20: I(0, 6), 19: I(u, 17), 21: 0.2, 24: B(0.6)})
for bpm in (97.3, 174):
    cases[f'u9_{bpm}'] = (bpm, {**SAW, 23: I(0, 2), 20: I(3, 6), 19: I(9, 17), 21: 0.3, 24: B(0.6)})
    cases[f'l2u5_{bpm}'] = (bpm, {**SAW, 34: I(2, 2), 31: I(1, 6), 30: I(5, 17), 32: 0.25, 35: B(0.5), 38: 0.3})
cases['u12_q_140'] = (140, {**SAW, 23: I(0, 2), 19: I(12, 17), 21: 0.43, 22: 1, 24: B(0.6)})
sel = sys.argv[1:]
for name, (bpm, ov) in cases.items():
    if sel and name not in sel: continue
    os.environ['OAT_BPM'] = str(bpm)
    make(name, ov, seq, W, tail=0.2)
    open(os.path.join(W, name + '.bpm'), 'w').write(f'{bpm}\n')
print(' '.join(cases))
