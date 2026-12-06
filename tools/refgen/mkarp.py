# Arpeggiator (phase 6): 129 mode, 130 unit, 131 quantize, 132 step, 133-148 pattern, 149 pattern length,
# 150-156 note slot on, 157-163 note slot shift (semitones, +-36)
import sys, os, math; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
from exp import *
os.environ['OAT_RAND'] = '1'; os.environ['OAT_RANDSPLIT'] = '1'
W = ROOT + '/ref/p6/arp'
I = lambda i, n: (i + 1e-3) / n
SAW = {0: 0.2, 41: I(2, 15), 43: 0.5, 44: 0.3}
STEP = lambda s: 0.25 + (s - 1) * 0.0241935477 if s >= 1 else s   # s >= 1: steps; below: raw normalised value
def A(mode, steps, unit=8, step=1, quant=1, slots=None, **kw):
    d = {**SAW, 129: I(mode, 5), 130: I(unit, 17), 131: float(quant), 132: STEP(step), 149: I(len(steps) - 1, 15)}
    for i in range(16): d[133 + i] = I(steps[i] if i < len(steps) else 0, 15)
    for k in range(7): d[150 + k] = 0.0; d[157 + k] = 0.5
    for k, v in (slots or {}).items(): d[150 + k - 1] = 1.0; d[157 + k - 1] = (v / 36 + 1) / 2
    d.update({int(k[1:]): v for k, v in kw.items()}); return d
held = [(0, 48, 100, 1.0), (0.01, 55, 90, 0.95), (0.02, 52, 110, 0.97), (0.33, 60, 80, 0.4)]
two = [(0, 50, 100, 0.5), (0.003, 57, 70, 0.5), (0.75, 45, 120, 0.3), (0.76, 52, 60, 0.25)]   # all released, restart
NS = {1: 12, 3: 7}
cases = {
 'a1_up':      (A(1, [1]), held),
 'a1_down':    (A(1, [3]), held),
 'a1_stop':    (A(1, [2, 2, 2, 2, 2, 4, 4, 4, 4, 4]), held),
 'a1_pp':      (A(1, [9]), held),
 'a1_cont':    (A(1, [8, 8, 8, 13, 8, 8, 14]), held),
 'a1_rand':    (A(1, [15]), held),
 'a1_rnd5':    (A(1, [5]), held),
 'a1_rnd6':    (A(1, [6]), held),
 'a1_prev':    (A(1, [1, 1, 10, 11, 12, 13, 14, 7, 10, 12]), held),
 'a1_rest':    (A(1, [1, 0, 1, 1, 0, 7]), held),
 'a1_restart': (A(1, [1, 1, 0]), two),
 'a1_init':    (A(1, [1, 0, 0, 1, 0, 0, 1, 0]), held),
 'a1_slots':   (A(1, [1, 1, 7, 1, 3], slots=NS), held),
 'a1_hislot':  (A(1, [1], slots={6: 5}), held),
 'a2_slots':   (A(2, [1, 1, 7, 1, 3], slots={1: 12, 2: -5, 4: 3}), held),
 'a3_chord':   (A(3, [1, 1, 0, 3, 7], slots=NS), held),
 'a3_plain':   (A(3, [1, 3, 0]), held),
 'a4_gate':    (A(4, [1, 1, 0, 1, 0, 0], slots=NS), held),
 'a4_plain':   (A(4, [1, 0]), held),
 'a5_rot':     (A(5, [1, 1, 7, 0, 1], slots={1: 12, 2: 7}), held),
 'a5_plain':   (A(5, [1, 0, 1]), held),
 'u_ms':       (A(1, [1], unit=0, step=32), held),
 'u_cs':       (A(1, [1], unit=1, step=9), held),
 'u_sec':      (A(1, [1], unit=2, step=0.18, quant=0), held),
 'u_frac':     (A(1, [1, 3], unit=5, step=1.5, quant=0), held),
 'u_qfrac':    (A(1, [1, 3], unit=4, step=0.1, quant=1), held),
 'u_dot':      (A(1, [1], unit=13, step=2), held),
 'u_half':     (A(1, [1], unit=17), held),
 'v_legato':   (A(1, [1, 7, 3], p103=1.0), held),
 'v_mono':     (A(1, [1, 3], p103=0.0), held),
 'v_legato3':  (A(3, [1, 0, 1], slots=NS, p103=1.0), held),
}
BPM = {'u_ms': 120, 'u_cs': 120, 'u_sec': 120}
sel = sys.argv[1:]
for name, (ov, ev) in cases.items():
    if sel and name not in sel: continue
    bpm = BPM.get(name, 140)
    os.environ['OAT_BPM'] = str(bpm)
    make(name, ov, ev, W, tail=0.3)
    open(os.path.join(W, name + '.bpm'), 'w').write(f'{bpm}\n')
print(' '.join(cases))
