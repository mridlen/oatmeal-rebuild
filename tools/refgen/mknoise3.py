import sys, os; sys.path.insert(0, '/home/mridlen/re/oatmeal/tools')
os.environ['OAT_RAND'] = '1'; os.environ['OAT_RANDSPLIT'] = '1'
from exp import *
W = ROOT + '/ref/p1/noise'
NO = {1: 0, 15: 0.6666667, 17: 0.7}
make('res_n60', NO, [(0, 60, 100, 0.2)], W, tail=0.05)
make('res_two_same', NO, [(0, 48, 127, 0.15), (0.25, 48, 127, 0.2)], W, tail=0.05)
make('res_ovl', NO, [(0, 48, 127, 0.3), (0.1, 60, 127, 0.3)], W, tail=0.05)
