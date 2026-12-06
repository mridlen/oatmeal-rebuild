# Regenerate Oatmeal's oscillator wavetables and compare with dumps from the DLL.
import numpy as np, sys
f32 = np.float32
def mipset(src):
    """src: 32768-sample cycle (float32). Returns flat float32 array laid out like the DLL (0x27d06 floats)."""
    out = np.zeros(0x27d06, f32)
    def put(off, tab): out[off:off+len(tab)] = tab; out[off+len(tab)] = tab[0]
    lv = src.astype(f32); offs = [0x1fd05, 0x1bd04, 0x19d03, 0x18d02, 0x18501, 0x18100]
    for o in offs: put(o, lv); lv = lv[::2]
    t512 = lv                                   # 512 samples
    put(0x8080, t512)
    F = np.fft.rfft(t512.astype(np.float64))    # bins 0..256
    for k in range(1, 128):                     # table k: top k bins removed (256, 255, ...)
        G = F.copy(); G[257-k:] = 0
        put(0x8080 + k*0x201, np.fft.irfft(G, 512).astype(f32))
    last = np.fft.irfft(np.where(np.arange(257) <= 128, F, 0), 512)  # final pass: bins 0..128 kept
    t256 = last[::2].astype(f32)
    put(0, t256)
    F2 = np.fft.rfft(t256.astype(np.float64))   # bins 0..128
    for k in range(1, 128):
        G = F2.copy(); G[129-k:] = 0
        put(k*0x101, np.fft.irfft(G, 256).astype(f32))
    return out
def sources():
    i = np.arange(32768, dtype=np.float64)
    sine = np.sin(float(f32(np.pi)) * i * 2.0**-14).astype(f32)
    saw = (np.sqrt(i * 2.0**-15) * 1.5 - 1.0).astype(f32)
    # triangle: integrate (saw - saw shifted by half), remove mean, normalise
    d = saw.astype(np.float64) - saw[(np.arange(32768) - 0x4000) & 0x7fff]
    acc = np.cumsum(d.astype(f32).astype(np.float64))
    tri = acc - acc.sum() * 2.0**-15
    tri = (tri / np.abs(tri).max()).astype(f32)
    return sine, saw, tri
if __name__ == '__main__':
    d = sys.argv[1]
    sine, saw, tri = sources()
    ref = np.fromfile(f'{d}/sine.bin', '<f4')
    print('sine   max|err| =', np.abs(ref[:32768] - sine).max(), ' guard', ref[32768])
    for name, src in (('saw', saw), ('tri', tri)):
        ref = np.fromfile(f'{d}/{name}.bin', '<f4'); mine = mipset(src)
        regions = {'32768..1024 decimated': slice(0x18100, 0x27d06), '513 x128 filtered': slice(0x8080, 0x18100), '257 x128 filtered': slice(0, 0x8080)}
        for r, s in regions.items():
            e = np.abs(ref[s] - mine[s]); print(f'{name:4s} {r:22s} max|err|={e.max():.3g}  mean={e.mean():.3g}')
