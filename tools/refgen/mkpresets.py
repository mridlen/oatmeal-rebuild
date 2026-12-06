# Preset compatibility (phase 7): every .omb/.omp/.fxp/.fxb in the pack (and oatmealprs.dat) loaded by the DLL and
# saved back as a bank chunk (oathost savebank) -> ref/p7/NNN.bank + index.tsv (NNN <TAB> source path)
import os, subprocess, sys
PACK = '/home/mridlen/Dropbox/Apps/Fuzzpilz_Oatmeal_VSTi_All-In-One_Pack'
W = '/home/mridlen/re/oatmeal/ref/p7'
files = [os.path.join(PACK, 'oatmealprs.dat')]
for r, _, fs in sorted(os.walk(PACK)):
    for f in sorted(fs):
        if f.rsplit('.', 1)[-1].lower() in ('omb', 'omp', 'fxp', 'fxb'): files.append(os.path.join(r, f))
os.makedirs(W, exist_ok=True)
with open(os.path.join(W, 'index.tsv'), 'w') as idx:
    for n, p in enumerate(files):
        out = os.path.join(W, f'{n:03d}.bank')
        r = subprocess.run(['/home/mridlen/re/oatmeal/oat.sh', 'savebank', p, out], capture_output=True, text=True, timeout=120)
        ok = r.returncode == 0 and os.path.exists(out)
        idx.write(f'{n:03d}\t{p}\t{"ok" if ok else "FAIL " + (r.stdout + r.stderr).strip()[-80:]}\n')
        if not ok: print('FAIL', p, (r.stdout + r.stderr)[-200:], file=sys.stderr)
print(len(files), 'files')
