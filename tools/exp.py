"""Experiment helpers: make a patch from Init + overrides with the real DLL, render it, read raw values, measure.
Run with the venv python:  ~/re/oatmeal/venv/bin/python -I script.py   (script does sys.path.insert for tools/)."""
import json, os, struct, subprocess, numpy as np

ROOT = os.path.expanduser('~/re/oatmeal')
OAT = os.path.join(ROOT, 'oat.sh')
INIT = os.path.join(ROOT, 'ref/dsp/init_v38.omp')
PMAP = json.load(open(os.path.join(ROOT, 'out/param_map.json')))
# deterministic base: vel sens 0, no random pan/amp/freq/phase/PWM phase, osc retrigger on, instant attack, full sustain
BASE = {108: 0.5, 112: 0, 113: 0, 114: 0, 116: 0, 117: 1, 119: 0, 60: 0, 65: 1}
SR = 44100

def _run(args):
    r = subprocess.run([OAT] + [str(a) for a in args], capture_output=True, text=True, timeout=120)
    if r.returncode != 0: raise RuntimeError(r.stderr + r.stdout)
    return r.stdout

def make(name, overrides, events, workdir, tail=0.05, base=True):
    """overrides: {param_index: normalised}. events: [(start, note, vel, dur)]. Returns (program_data, left, right)."""
    os.makedirs(workdir, exist_ok=True)
    ov = dict(BASE) if base else {}
    ov.update(overrides)
    omp, evt, wav = (os.path.join(workdir, name + ext) for ext in ('.omp', '.evt', '.wav'))
    with open(evt, 'w') as f:
        for e in events:   # (start, note, vel, dur) or ('m', time, status, d1, d2) raw MIDI
            f.write(' '.join(map(str, e)) + '\n' if e[0] == 'm' else '{} {} {} {}\n'.format(*e))
    ovs = [f'{k}={v}' for k, v in ov.items()]
    _run(['savechunk', INIT, 0, omp] + ovs)
    _run(['render', omp, 0, evt, wav, SR, tail])
    return program(omp), *wav_lr(wav)

def program(path): return open(path, 'rb').read()[16:]
def raw(data, index):
    p = PMAP[index]; fmt = {'float': '<f', 'int': '<i', 'uint': '<I', 'short': '<h'}[p['type']]
    return struct.unpack_from(fmt, data, p['offset'])[0]
def f32(data, off): return struct.unpack_from('<f', data, off)[0]

def wav_lr(path):
    d = open(path, 'rb').read(); x = np.frombuffer(d[44:], '<f4').reshape(-1, 2).astype(np.float64)
    return x[:, 0], x[:, 1]

def fit_sine(y, a, b, inc_guess, search=60):
    """Best integer phase increment near inc_guess for y[a:b] ~ A*sin(2pi*inc*n/2^32 + phi). Returns (inc, amp, phase_cycles, maxresid)."""
    n = np.arange(a, b); seg = y[a:b]; best = None
    for inc in range(int(inc_guess) - search, int(inc_guess) + search + 1):
        w = 2 * np.pi * inc / 2**32
        M = np.stack([np.sin(w * n), np.cos(w * n)], 1)
        c, *_ = np.linalg.lstsq(M, seg, rcond=None)
        r = np.abs(M @ c - seg).max()
        if best is None or r < best[3]: best = (inc, float(np.hypot(*c)), float(np.arctan2(c[1], c[0]) / (2 * np.pi)), r)
    return best

def freq_estimate(y, a, b):
    seg = y[a:b] * np.hanning(b - a); F = np.abs(np.fft.rfft(seg, 8 * (b - a))); k = int(np.argmax(F[1:])) + 1
    al, be, ga = np.log(F[k - 1:k + 2] + 1e-30); k = k + 0.5 * (al - ga) / (al - 2 * be + ga)
    return k * SR / (8 * (b - a))

def measure(y, t0=0.05, t1=0.25):
    a, b = int(t0 * SR), int(t1 * SR)
    f = freq_estimate(y, a, b)
    inc, amp, ph, r = fit_sine(y, a, min(b, a + 4000), f / SR * 2**32, search=int(max(60, f / SR * 2**32 * 2e-5)))
    return {'f': f, 'inc': inc, 'amp': amp, 'phase': ph, 'resid': r}

def note_inc(note, sr=SR): return 440 * 2 ** ((note - 69) / 12) / sr * 2**32
