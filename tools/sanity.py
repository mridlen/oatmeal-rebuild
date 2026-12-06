import sys, json, glob, math, collections, importlib.util
spec = importlib.util.spec_from_file_location('omd', sys.argv[1]); omd = importlib.util.module_from_spec(spec); spec.loader.exec_module(omd)
pmap = json.load(open(sys.argv[2])); files = sys.argv[3:]
rng = collections.defaultdict(lambda: [math.inf, -math.inf, 0]); nprog = 0; bad = []
for f in files:
    try: progs = list(omd.programs(open(f,'rb').read()))
    except SystemExit as e: print('SKIP', f.split('/')[-1], e); continue
    for i, ver, data in progs:
        nprog += 1
        for p, v in zip(pmap, omd.decode(data, ver, pmap)):
            if v is None or isinstance(v, str): continue
            if isinstance(v, float) and (math.isnan(v) or math.isinf(v)): bad.append((f, i, p['name'])); continue
            r = rng[p['index']]; r[0] = min(r[0], v); r[1] = max(r[1], v); r[2] += 1
print('programs decoded:', nprog, ' NaN/inf fields:', len(bad))
for p in pmap:
    r = rng.get(p['index'])
    if r: print(f"{p['index']:3d} {p['name'][:22]:22s} {p['type']:5s} min={r[0]:<14.6g} max={r[1]:<14.6g}")
