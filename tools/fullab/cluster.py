# cluster.py RESULTS.tsv: which parameter settings separate the differing presets (> -60 dB) from the close ones
import sys, re, subprocess, collections
OP = sys.argv[2] if len(sys.argv) > 2 else '/home/mridlen/re/oatmeal/engine/build/oatpreset'
names = {}
for l in open('/home/mridlen/re/oatmeal/PARAMS.md'):
    m = re.match(r'\|\s*(\d+)\s*\|\s*([^|]+?)\s*\|', l)
    if m: names.setdefault(int(m[1]), m[2])
bad, good = [], []
for f, p, d, e in (l.rstrip('\n').split('\t') for l in open(sys.argv[1])):
    m = re.search(r'err/ref rms (\S+) dB', e)
    if not m: continue
    rel = float(m[1]); v = subprocess.run([OP, 'params', f, p], capture_output=True, text=True).stdout.split('\n')
    feats = {int(x.split('\t')[0]): round(float(x.split('\t')[1]), 3) for x in v if '\t' in x}
    (bad if rel > float(__import__("os").environ.get("BAD", "-60")) else good if rel <= -90 else []).append(feats)
print(len(bad), 'bad', len(good), 'good')
cnt = collections.Counter(); cb = collections.Counter()
for g in good:
    for k in g.items(): cnt[k] += 1
for b in bad:
    for k in b.items(): cb[k] += 1
res = []
for k, nb in cb.items():
    ng = cnt[k]; rb, rg = nb / len(bad), ng / len(good)
    if nb >= 15: res.append((rb / (rg + 0.01), nb, ng, k))
for score, nb, ng, (i, v) in sorted(res, reverse=True)[:30]:
    print(f'{score:6.1f}  bad {nb:3d}/{len(bad)}  good {ng:4d}/{len(good)}  {i:3d} {names.get(i, "?")} = {v}')
