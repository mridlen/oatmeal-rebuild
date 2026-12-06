# Fit the oscillator model (tables + 32-bit phase + linear interp) against DLL renders.
import numpy as np, sys, importlib.util
spec = importlib.util.spec_from_file_location('t', sys.argv[1]); T = importlib.util.module_from_spec(spec); spec.loader.exec_module(T)
spec = importlib.util.spec_from_file_location('w', sys.argv[2]); W = importlib.util.module_from_spec(spec); spec.loader.exec_module(W)
d = sys.argv[3]
sine, saw, tri = T.sources()
SAW, TRI = T.mipset(saw), T.mipset(tri)
SINE = np.append(sine, sine[0])
LV = [(0x20000,17,0x7f414//4),(0x40000,18,0x6f410//4),(0x80000,19,0x6740c//4),(0x100000,20,0x63408//4),(0x200000,21,0x61404//4),(0x400000,22,0x60400//4),(0x800000,23,0x20200//4)]
def select(inc):
    for lim, sh, off in LV:
        if inc < lim: return sh, off
    if inc < 0x1000000:
        k = int(np.float32(257.0) - np.float32(256.0) / np.float32(np.float32(inc) * np.float32(2**-23)))
        return (24, 0) if k > 127 else (23, (0x20200 + max(k,0)*0x804)//4)
    if inc < 0x2000000: return 24, 0
    k = int(np.float32(129.0) - np.float32(128.0) / np.float32(np.float32(inc) * np.float32(2**-24)))
    return 24, (min(k,127))*0x404//4
def osc(wave, inc, ph0, n, pw=0x80000000):
    ph = (ph0 + inc * np.arange(n, dtype=np.uint64)) & 0xffffffff
    def rd(tab, sh, off, p):
        i = (p >> sh).astype(np.int64); fr = (p & ((1 << sh) - 1)).astype(np.float32) * np.float32(2.0**-sh)
        return fr * tab[off + i + 1] + (np.float32(1) - fr) * tab[off + i]
    if wave == 0: return rd(SINE, 17, 0, ph)
    tab = TRI if wave == 3 else SAW; sh, off = select(inc)
    if wave == 2: return rd(tab, sh, off, ph) - rd(tab, sh, off, (ph + pw) & 0xffffffff)
    return rd(tab, sh, off, ph)
notes = [33, 45, 57, 69, 93]
for n in notes:
    sr, x = W.load(f'{d}/osc_w0_n{n}.wav'); y = x[:,0].astype(np.float64)
    f = 440 * 2 ** ((n - 69) / 12); est = f / sr * 2**32
    s = slice(2000, 20000); best = None
    for inc in range(int(est) - 40, int(est) + 41):
        w = 2*np.pi*inc/2**32; k = np.arange(len(y))[s]
        M = np.stack([np.sin(w*k), np.cos(w*k)], 1); c, *_ = np.linalg.lstsq(M, y[s], rcond=None)
        r = np.abs(M@c - y[s]).max()
        if best is None or r < best[0]: best = (r, inc, c)
    r, inc, c = best
    amp = np.hypot(*c); ph0 = (np.arctan2(c[1], c[0]) / (2*np.pi)) % 1 * 2**32
    print(f'note {n}: f={f:.3f} inc={inc} (f*2^32/sr={est:.2f}) amp={amp:.6f} phase0={ph0/2**32:.6f} cyc  sine-fit max resid={r:.2e}')
    for wv in (1, 2, 3):
        sr, x = W.load(f'{d}/osc_w{wv}_n{n}.wav'); y = x[:,0].astype(np.float64)
        m = osc(wv, inc, int(round(ph0)) & 0xffffffff, len(y)).astype(np.float64)
        g = np.dot(m[s], y[s]) / np.dot(m[s], m[s]); e = np.abs(g*m[s] - y[s]).max()
        print(f'     wave {wv}: gain={g:.6f} max|err|={e:.2e} ({20*np.log10(e/np.abs(y[s]).max()+1e-30):.1f} dB rel)')
