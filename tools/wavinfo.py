# quick analysis: f0 (via FFT peak + parabolic interp), level, onset, envelope
import sys, struct, numpy as np
def load(p):
    d = open(p,'rb').read(); i = d.index(b'data'); n = struct.unpack_from('<I', d, i+4)[0]
    sr = struct.unpack_from('<I', d, 24)[0]
    return sr, np.frombuffer(d[i+8:i+8+n], '<f4').reshape(-1, 2)
if __name__ == '__main__':
    sr, x = load(sys.argv[1]); L = x[:,0]
    nz = np.nonzero(np.abs(L) > 1e-6)[0]
    print(f'sr={sr} frames={len(L)} peakL={np.abs(L).max():.6f} peakR={np.abs(x[:,1]).max():.6f} first_nonzero={nz[0] if len(nz) else None}')
    seg = L[int(.3*sr):int(.3*sr)+32768] * np.hanning(32768)
    F = np.abs(np.fft.rfft(seg)); k = int(np.argmax(F)); a,b,c = np.log(F[k-1:k+2]+1e-30)
    f0 = (k + 0.5*(a-c)/(a-2*b+c)) * sr / 32768
    h = [20*np.log10(F[int(round(f0*m*32768/sr))]/F[k]+1e-12) for m in range(2,6)]
    print(f'f0={f0:.3f} Hz  harmonics 2..5 dB rel: {[round(v,1) for v in h]}')
    for t in (0.001,0.002,0.005,0.01,0.02,0.05,0.1,0.3,0.6,0.9,1.0,1.02,1.05,1.1,1.2):
        i = int(t*sr); w = L[max(0,i-32):i+32]; print(f'  t={t:5.3f}s rms={np.sqrt(np.mean(w*w)):.6f}')
