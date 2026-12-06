# voice allocation cases (phase 2); run with OAT_RAND=1 OAT_RANDSPLIT=1
import sys, math, os; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
from exp import *
assert os.environ.get('OAT_RAND') == '1' and os.environ.get('OAT_RANDSPLIT')
W = ROOT + '/ref/p2/alloc'
poly = lambda n: (n - 1) / 31
MODE = {'mono': 0.0, 'poly': 0.5, 'legato': 1.0}
def P(mode, n, **kw):
    d = {103: MODE[mode], 104: poly(n), 116: 0.5, 112: 0.5}   # random phase + pan: checks the rand() order
    d.update({int(k[1:]): v for k, v in kw.items()})
    return d
chord = [(0, 45, 127, 0.4), (0.05, 49, 110, 0.4), (0.1, 52, 100, 0.4), (0.15, 57, 90, 0.3)]
stac  = [(0, 45, 127, 0.03), (0.1, 49, 110, 0.03), (0.2, 52, 100, 0.03), (0.3, 57, 90, 0.03)]
stack = [(0, 45, 127, 0.6), (0.1, 52, 110, 0.3), (0.2, 57, 100, 0.1), (0.5, 60, 90, 0.1)]
cases = {
 'a_poly1_held':  (P('poly', 1), chord),
 'a_poly2_held':  (P('poly', 2), chord),
 'a_poly3_held':  (P('poly', 3), chord),
 'a_poly2_rel':   (P('poly', 2), stac),
 'a_poly3_mixed': (P('poly', 3), [(0, 45, 127, 0.5), (0.05, 49, 110, 0.05), (0.15, 52, 100, 0.05), (0.25, 57, 90, 0.2), (0.3, 60, 80, 0.2)]),
 'a_poly8':       (P('poly', 8), chord + stac),
 'a_mono':        (P('mono', 8), chord),
 'a_mono_stack':  (P('mono', 8), stack),
 'a_legato':      (P('legato', 8), chord),
 'a_legato_stack':(P('legato', 8), stack),
 'a_legato_gap':  (P('legato', 8), [(0, 45, 127, 0.1), (0.2, 52, 100, 0.1), (0.25, 57, 100, 0.2)]),
 'a_poly_stack_sus0': (P('poly', 8, p65=0.0), stack),
 'a_poly_stack_sus':  (P('poly', 8, p65=0.6), stack),
 'a_restrike':    (P('poly', 4), [(0, 45, 60, 0.3), (0.1, 45, 60, 0.3), (0.2, 45, 100, 0.2)]),
 'a_restrike_vs': (P('poly', 4, p108=0.9), [(0, 45, 40, 0.3), (0.1, 45, 40, 0.3), (0.2, 45, 80, 0.2)]),
 'a_mono_glide':  (P('mono', 4, p105=0.3), chord),
 'a_legato_glide':(P('legato', 4, p105=0.3), stack),
}
sel = sys.argv[1:]
for name, (ov, ev) in cases.items():
    if sel and name not in sel: continue
    make(name, ov, ev, W, tail=0.2)
print(' '.join(cases))
