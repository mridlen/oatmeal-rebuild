import sys, math; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
from exp import *
W = ROOT + '/ref/p1/bend'
br = lambda st: math.sqrt(st / 24)
def pb(t, v): v = int(v); return ('m', t, 0xe0, v & 0x7f, (v >> 7) & 0x7f)   # v = 0..16383, centre 8192
one = [(0, 45, 100, 0.45)]
sweep = [pb(0.03 + i * 0.015, 8192 + (i - 10) * 800) for i in range(21)] + [pb(0.4, 8192)]
cases = {
 'pb_2':     ({194: br(2)}, one + sweep),
 'pb_12':    ({194: br(12), 0: 0.0}, one + sweep),
 'pb_jump':  ({194: br(7)}, one + [pb(0.1, 16383), pb(0.2, 0), pb(0.3, 8200), pb(0.35, 8192)]),
 'pb_held':  ({194: br(5)}, [pb(0.0, 12000)] + [(0.05, 45, 100, 0.2), (0.15, 52, 100, 0.2)] + [pb(0.25, 4000)]),
 'pb_uni':   ({194: br(3), 124: 2 / 15, 125: math.sqrt(20 / 4800), 126: 0.5, 127: 0, 128: 0}, one + sweep),
 'pb_glide': ({194: br(4), 105: math.sqrt(150 / 500)}, [(0, 45, 100, 0.2), (0.12, 52, 100, 0.3)] + sweep),
}
sel = sys.argv[1:]
for name, (ov, ev) in cases.items():
    if sel and name not in sel: continue
    make(name, ov, ev, W, tail=0.1)
print(' '.join(cases))
