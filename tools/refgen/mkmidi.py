# sustain pedal, MIDI channel filter, all notes off (phase 2); run with OAT_RAND=1 OAT_RANDSPLIT=1
import sys, os; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
from exp import *
assert os.environ.get('OAT_RAND') == '1' and os.environ.get('OAT_RANDSPLIT')
W = ROOT + '/ref/p2/midi'
poly = lambda n: (n - 1) / 31
R = {116: 0.5, 112: 0.5}                     # random phase + pan: rand() order
PED = {**R, 286: 1.0}
cc = lambda t, c, v, ch=0: ('m', t, 0xb0 | ch, c, v)
on = lambda t, n, v, ch=0: ('m', t, 0x90 | ch, n, v)
off = lambda t, n, ch=0: ('m', t, 0x80 | ch, n, 0)
chord = [(0, 45, 127, 0.1), (0.02, 52, 100, 0.1), (0.04, 57, 90, 0.1)]
cases = {
 'p_pedal':         (PED, [cc(0.05, 64, 127)] + chord + [cc(0.5, 64, 0)]),
 'p_pedal_optoff':  ({**R, 286: 0.0}, [cc(0.05, 64, 127)] + chord + [cc(0.5, 64, 0)]),
 'p_pedal_late':    ({**PED, 69: 0.5}, chord + [cc(0.13, 64, 100), cc(0.4, 64, 62)]),
 'p_pedal_thresh':  (PED, [cc(0.05, 64, 63)] + chord + [cc(0.3, 64, 62), cc(0.35, 64, 63), cc(0.6, 64, 10)]),
 'p_pedal_restrike':(PED, [cc(0.0, 64, 127), (0, 45, 127, 0.1), (0.2, 45, 80, 0.1), (0.4, 45, 100, 0.1), cc(0.6, 64, 0)]),
 'p_pedal_poly2':   ({**PED, 104: poly(2)}, [cc(0.0, 64, 127)] + chord + [(0.2, 60, 100, 0.1), cc(0.5, 64, 0)]),
 'p_pedal_mono':    ({**PED, 103: 0.0}, [cc(0.0, 64, 127)] + chord + [cc(0.4, 64, 0)]),
 'c_ch2_off':       ({**R, 271: 0.0}, [on(0, 45, 127, 1), on(0.05, 52, 100, 0), off(0.2, 45, 1), off(0.25, 52, 0),
                                       on(0.3, 57, 100, 1), off(0.4, 57, 1)]),
 'c_ch1_off':       ({**R, 270: 0.0}, [on(0, 45, 127, 1), on(0.05, 52, 100, 0), off(0.2, 45, 1), off(0.25, 52, 0)]),
 'c_ch_offnote':    ({**R, 271: 0.0}, [on(0, 45, 127, 0), off(0.1, 45, 1), off(0.3, 45, 0)]),
 'c_ch_pedal':      ({**PED, 271: 0.0}, [cc(0.0, 64, 127, 1), on(0, 45, 127, 0), off(0.1, 45, 0), on(0.4, 50, 100, 0), cc(0.42, 64, 127, 0), off(0.45, 50, 0)]),
 'n_cc123':         (R, chord + [(0.12, 60, 100, 0.5), cc(0.2, 123, 0), (0.3, 64, 100, 0.1)]),
 'n_cc120':         (R, chord + [(0.12, 60, 100, 0.5), cc(0.2, 120, 0), (0.3, 64, 100, 0.1)]),
 'n_cc127':         ({**R, 103: 0.0}, chord + [cc(0.07, 127, 0), (0.15, 64, 100, 0.1)]),
 'n_cc123_block':   (R, [(0, 45, 127, 0.3), on(0.1 + 100/44100, 52, 100), cc(0.1 + 300/44100, 123, 0),
                         on(0.1 + 400/44100, 57, 100), off(0.3, 52), off(0.35, 57)]),
}
sel = sys.argv[1:]
for name, (ov, ev) in cases.items():
    if sel and name not in sel: continue
    make(name, ov, ev, W, tail=0.2)
print(' '.join(cases))
