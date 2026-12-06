import sys, os, struct, math; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
import exp
from exp import *
W = '/tmp/claude-1000/s/881361929047/scratchpad/penv'; os.makedirs(W, exist_ok=True)
def fields(ov):
    o = os.path.join(W, 'p.omp')
    exp._run(['savechunk', INIT, 0, o] + [f'{k}={v}' for k, v in ov.items()])
    b = program(o)
    return [struct.unpack_from('<f', b, off)[0] for off in range(0x2308, 0x233c, 4)] + [struct.unpack_from('<f', b, 0x251c)[0]]
names = ['on', 'start', 'f2310', 'attack', 'f2318', 'peak', 'f2320', 'decay', 'f2328', 'sus', 'f2330', 'rel', 'f2338', 'vel']
for ov in ({164: 1}, {164: 1, 165: 0.75, 166: 0.1, 167: 0.25, 168: 0.2, 169: 0.6, 170: 0.3},
           {164: 1, 165: 0.25, 166: 0.3, 167: 0.9, 168: 0.05, 169: 0.4, 170: 0.8}):
    f = fields(ov)
    print({n: (round(v, 9) if n != 'on' else v) for n, v in zip(names, f)})
