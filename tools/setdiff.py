# parse oathost setdiff output -> {(param, value): {"R":{dataoff:word}, "X":{objoff:word}}} ; live-copy writes folded into R
import sys, collections
LIVE = 0x1e3398
def parse(path):
    out = []
    for line in open(path):
        t = line.split()
        p, v = int(t[0]), float(t[1])
        R, L, X = {}, {}, {}
        for w in t[2:]:
            k, val = w[1:].split('=')
            k, val = int(k, 16), int(val, 16)
            if w[0] == 'R': R[k] = val
            elif LIVE <= k < LIVE + 0x2860: L[k - LIVE] = val
            else: X[k] = val
        out.append((p, v, R, L, X))
    return out
if __name__ == '__main__':
    d = parse(sys.argv[1])
    summ = collections.defaultdict(lambda: [set(), set(), set(), 0])
    for p, v, R, L, X in d:
        s = summ[p]; s[0] |= set(R); s[1] |= set(L); s[2] |= set(X)
        if R != L: s[3] += 1
    for p in sorted(summ):
        R, L, X, mism = summ[p]
        f = lambda S: ' '.join('%x' % k for k in sorted(S))
        print(p, 'R:', f(R), '| L!=R' if mism else '', ('L: ' + f(L)) if mism else '', '| X:', f(X) if X else '')
