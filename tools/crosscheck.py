# Compare decoder raw values + getParameter formulas (simple forms) against the real DLL's normalised values.
import sys, json, csv, re, math, glob, os, importlib.util, collections
spec = importlib.util.spec_from_file_location('omd', sys.argv[1]); omd = importlib.util.module_from_spec(spec); spec.loader.exec_module(omd)
pmap = json.load(open(sys.argv[2])); bankdir, refdir = sys.argv[3], sys.argv[4]
num = r'(-?[0-9.e+-]+)'
FIELD = r'\*\((?:float|int|uint|short) \*\)\(param_1 \+ 0x[0-9a-f]+(?: \+ param_2 \* 4)?\)'
def make_eval(f):
    f = re.sub(FIELD, 'v', f).strip()
    pats = [(rf'^return v \* {num};$', lambda a: lambda v: v*a[0]),
            (rf'^return v;$', lambda a: lambda v: v),
            (rf'^return \(v \+ {num}\) \* {num} ?;$', lambda a: lambda v: (v+a[0])*a[1]),
            (rf'^return \(v \* {num} \+ {num}\) \* {num};$', lambda a: lambda v: (v*a[0]+a[1])*a[2]),
            (rf'^return \(v \+ -1\) \* {num};$', lambda a: lambda v: (v-1)*a[0]),
            (rf'^return SQRT\(\(v - {num}\) \* {num}\);$', lambda a: lambda v: math.sqrt(max(0,(v-a[0])*a[1]))),
            (rf'^return SQRT\(v \* {num}\);$', lambda a: lambda v: math.sqrt(max(0,v*a[0]))),
            (r'^uint \* pow', lambda a: lambda v: v / 2**32),
            (rf'^pow\(\(v - {num}\) \* {num}, {num}\)$', lambda a: lambda v: max(0,(v-a[0])*a[1])**a[2])]
    for p, mk in pats:
        m = re.match(p, f)
        if m: return mk([float(x) for x in m.groups()])
    return None
evals = {p['index']: make_eval(p['formula']) for p in pmap}
stats = collections.Counter(); worst = collections.defaultdict(float); ex = {}
for path in sorted(glob.glob(os.path.join(bankdir, '*.om?'))):
    ref = os.path.join(refdir, os.path.splitext(os.path.basename(path))[0] + '.tsv')
    if not os.path.exists(ref): continue
    try: progs = {i: omd.decode(d, ver, pmap) for i, ver, d in omd.programs(open(path,'rb').read())}
    except SystemExit: stats['file_skipped'] += 1; continue
    for r in csv.DictReader(open(ref, encoding='latin-1'), delimiter='\t', quoting=csv.QUOTE_NONE):
        pi, ix = int(r['program']), int(r['index'])
        fn = evals.get(ix); raw = progs.get(pi, [None]*342)[ix]
        if fn is None or raw is None or isinstance(raw, str): stats['not_checked'] += 1; continue
        got, want = fn(raw), float(r['value'])
        # getParameter clamps nothing; compare loosely (float32 vs python double)
        err = abs(got - want)
        if err < 1e-4: stats['match'] += 1
        else:
            stats['mismatch'] += 1
            if err > worst[ix]: worst[ix] = err; ex[ix] = (os.path.basename(path), pi, raw, got, want)
print(dict(stats))
print('params with a checkable formula:', sum(1 for v in evals.values() if v))
for ix in sorted(worst, key=lambda k: -worst[k])[:15]: print(ix, pmap[ix]['name'], 'maxerr=%.4g' % worst[ix], ex[ix])
