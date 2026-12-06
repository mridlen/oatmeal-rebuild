# diffinfo.py REF.wav NEW.wav: first differing frame, level envelope and 1/3-octave spectrum differences
import sys, numpy as np
def rd(p):
    b = open(p, 'rb').read(); i = 12
    while i + 8 <= len(b):
        n = int.from_bytes(b[i+4:i+8], 'little')
        if b[i:i+4] == b'data': return np.frombuffer(b[i+8:i+8+n], '<f4').reshape(-1, 2).astype(np.float64)
        i += 8 + n
a, c = rd(sys.argv[1]), rd(sys.argv[2]); n = min(len(a), len(c)); a, c = a[:n], c[:n]
d = np.abs(a - c).max(1); nz = np.nonzero(d > 0)[0]
print('first diff frame', nz[0] if len(nz) else None, '(%.4f s)' % (nz[0] / 44100) if len(nz) else '')
w = 2205; m = n // w
ea = 10*np.log10((a[:m*w]**2).reshape(m, -1).mean(1) + 1e-20); ec = 10*np.log10((c[:m*w]**2).reshape(m, -1).mean(1) + 1e-20)
loud = ea > ea.max() - 40
print('level env (50 ms, within 40 dB of peak): max |diff| %.2f dB, mean %.2f dB' % (np.abs(ea-ec)[loud].max(), np.abs(ea-ec)[loud].mean()))
def bands(x):
    X = np.abs(np.fft.rfft(x.mean(1)))**2; f = np.fft.rfftfreq(len(x), 1/44100)
    e = [X[(f >= 25*2**(k/3)) & (f < 25*2**((k+1)/3))].sum() for k in range(29)]
    return 10*np.log10(np.array(e) + 1e-20)
ba, bc = bands(a), bands(c); ok = ba > ba.max() - 50
print('1/3-oct spectrum (within 50 dB of max band): max |diff| %.2f dB' % np.abs(ba-bc)[ok].max())
