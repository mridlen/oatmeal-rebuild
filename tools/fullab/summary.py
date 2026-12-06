# summary.py RESULTS.tsv: the full-pack A/B as classes (error relative to the reference, whole render)
import sys, re, collections
rows = [l.rstrip('\n').split('\t') for l in open(sys.argv[1])]
cls = collections.Counter(); bad = []
for f, p, d, e in rows:
    m = re.search(r'max diff ([^,]+), ref peak ([^,]+), err/ref rms (\S+) dB', e)
    if not m: cls['no result'] += 1; bad.append((999, f, p, e)); continue
    md, pk, rel = float(m[1]), float(m[2]), float(m[3])
    if pk == 0 and md == 0: k = 'silent in both'
    elif md == 0: k = 'bit-exact'
    elif rel <= -120: k = '<= -120 dB (rounding level)'
    elif rel <= -90: k = '-120..-90 dB'
    elif rel <= -60: k = '-90..-60 dB'
    else: k = '> -60 dB'
    cls[k] += 1
    if rel > -90: bad.append((rel, f, p, e))
order = ['bit-exact', '<= -120 dB (rounding level)', '-120..-90 dB', '-90..-60 dB', '> -60 dB', 'silent in both', 'no result']
for k in order:
    if cls[k]: print(f'{k:30s} {cls[k]:5d}  {100*cls[k]/len(rows):5.1f} %')
print(f'{"total":30s} {len(rows):5d}')
if '-v' in sys.argv:
    for rel, f, p, e in sorted(bad, reverse=True): print(f'{rel:7.1f}  {f.split("/")[-1]}:{p}')
