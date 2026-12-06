import sys; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
from exp import *
W = ROOT + '/ref/p1/noise'
one = [(0, 57, 127, 0.3)]
d, L, R = make('white', {1: 0, 15: 0.6666667, 17: 0}, one, W, tail=0.05)
print('namp', raw(d, 15), 'res', raw(d, 17), 'ntr', raw(d, 18), 'nat', raw(d, 16))
def rng(seed):
    while True:
        seed = (seed * 214013 + 2531011) & 0xffffffff
        yield (seed >> 16) & 0x7fff
K = 6.103701E-05  # placeholder, printed above
g = rng(1); seq = np.array([next(g) for _ in range(200000)], float)
x = L[:64]
print('first ref samples', x[:6])
# find offset: x = (r*K - 1)*A ; solve for r given A=1 guess via correlation
for K in (2/32767, 1/16384):
    r = (x / 1.0 + 1) / K
    print('K', K, 'implied r', np.round(r[:8], 2))
