import sys, math; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
from exp import *
W = ROOT + '/ref/p1/glide'
SAW = 0.2
g = lambda ms: math.sqrt(ms / 500)
sep  = [(0, 48, 127, 0.2), (0.3, 60, 127, 0.3), (0.7, 41, 127, 0.3)]
ovl  = [(0, 48, 127, 0.4), (0.2, 67, 127, 0.4), (0.45, 55, 127, 0.3), (0.5, 56, 127, 0.3)]
cases = {f'mode{m}': ({0: SAW, 105: g(120), 106: m / 6}, ovl) for m in range(7)}
cases.update({
 'sep_sine':  ({105: g(80)}, sep),
 'o2':        ({0: SAW, 6: 0.6, 7: 0.6, 12: 0.5625, 13: 0.55, 105: g(200)}, ovl),
 'short':     ({105: g(0.2)}, ovl),
 'long_sep':  ({0: SAW, 105: g(500), 106: 0.5}, sep),
 'tuned':     ({0: SAW, 105: g(60), 195: 0.5625, 186: 0.3}, ovl),
})
for name, (ov, ev) in cases.items(): make(name, ov, ev, W, tail=0.1)
print(' '.join(cases))
