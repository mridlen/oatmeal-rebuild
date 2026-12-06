# Per-site fixes for the RandomPatch decompilation (exec'd by conv_random.py on its text `c`): x87 values Ghidra lost
# around _CIpow / ftol / helper calls. In the replacements: r01() = one draw as ld (fild q * 2^-32), bip() = 2*r01()-1,
# cipow(x, y) = _CIpow (x = st1, y = st0, both rounded to double); s3c / s30 = the stack slots [esp+0x3c] / [esp+0x30],
# which several values share; fe = the value left on the x87 stack at LAB_1001d88e.
import re, sys


def fix(old, new, n=1):
    global c
    pat = r'\s*'.join(re.escape(w) for w in old.split())
    k = len(re.findall(pat, c))
    if k != n: sys.exit('fix: %d matches (want %d) for: %s' % (k, n, old))
    c = re.sub(pat, lambda m: new, c)


def F(off): return '*(float *)((intptr_t)self_ + 0x%x)' % off


P10 = 'mt_u32(&DAT_102d2950); fVar33 = (float10)_CIpow(); %s = (float)fVar33;'
A = 'r01() * (ld)-10.0f * (ld)0.05f'
for lab, off in (('LAB_1001a7c2', 0x2114), ('LAB_1001a8bd', 0x210c), ('LAB_1001aad1', 0x2114), ('LAB_1001abcc', 0x210c),
                 ('LAB_1001b5e4', 0x21f8), ('LAB_1001fa10', 0x2150), ('LAB_1001f62a', 0x2150)):
    fix(lab + ': ' + P10 % F(off), lab + ': fVar33 = cipow(10.0, %s); %s = (float)fVar33;' % (A, F(off)))
fix('if (*(int *)((intptr_t)self_ + 0x290c) == 2) { ' + P10 % F(0x21f4),
    'if (*(int *)((intptr_t)self_ + 0x290c) == 2) { fVar33 = cipow(10.0, r01() * (ld)1.2f - (ld)0.2f); %s = (float)fVar33;' % F(0x21f4))
fix('bVar1 = true; ' + P10 % F(0x2208),
    'bVar1 = true; fVar33 = cipow(10.0, (r01() * (ld)20.0f - (ld)15.0f) * (ld)0.05f); %s = (float)fVar33;' % F(0x2208))
for lab in ('LAB_1001f783', 'LAB_1001f4d8'):
    fix(lab + ': mt_u32(&DAT_102d2950); ' + P10 % F(0x2158),
        lab + ': { const float a = (float)r01(); fVar33 = cipow(10.0, r01() * (ld)a * (ld)-10.0f * (ld)0.05f); } %s = (float)fVar33;' % F(0x2158))
# 0x21dc / 0x21e0: s3c = t*0.3+0.1 (t: the draw kept in uVar7), then ftol(2^32 * s3c + 0.5)
for off in (0x21dc, 0x21e0):
    fix('uVar7 = mt_u32(&DAT_102d2950); _CIpow(); uVar15 = ftol(); *(undefined4 *)((intptr_t)self_ + 0x%x) = uVar15;' % off,
        'uVar7 = mt_u32(&DAT_102d2950); s3c = (float)((ld)uVar7 * (ld)2.3283064370807974e-10 * (ld)0.3f + (ld)0.1f); '
        'uVar15 = ftol(cipow(2.0, 32.0) * (ld)s3c + (ld)0.5); *(undefined4 *)((intptr_t)self_ + 0x%x) = uVar15;' % off)
# wave 1 / 2 octave noise: x = s3c^3 * 0.3 + 0.6 (s3c = 2t-1 drawn at LAB_1001ade4, or the 0x21dc value above)
NX = '(float)((ld)s3c * s3c * s3c * (ld)0.3f + (ld)0.6f)'
fix('LAB_1001ade4: mt_u32(&DAT_102d2950);', 'LAB_1001ade4: s3c = (float)bip();')
fix('LAB_1001afc4: FUN_10015890();', 'LAB_1001afc4: FUN_10015890((int)(intptr_t)a0, (float *)((intptr_t)self_ + 0xd8), %s);' % NX)
fix('FUN_10015890(); }', 'FUN_10015890((int)(intptr_t)a0, (float *)((intptr_t)self_ + 0x8d8), %s); }' % NX)
fix('LAB_1001b0d2: FUN_10015400();', 'LAB_1001b0d2: FUN_10015400((int)(intptr_t)a0, (float *)((intptr_t)self_ + 0xd8));')
fix('LAB_1001bb81: FUN_10015400();', 'LAB_1001bb81: FUN_10015400((int)(intptr_t)a0, (float *)((intptr_t)self_ + 0x8d8));')
for off in (0x10e0, 0x18e0):
    fix('mt_real(&DAT_102d2950); rnd_h15c70((float *)((intptr_t)self_ + 0x%x));' % off,
        '{ const ld t = bip(); rnd_h15c70((float *)((intptr_t)self_ + 0x%x), (float)(t * t * t * (ld)0.3f + (ld)0.66f)); }' % off)
fix('iStack_944 = FUN_100161c0();', 'iStack_944 = FUN_100161c0((int)(intptr_t)a0, (float *)((intptr_t)self_ + 0x10e0));')
fix('local_988 = (float)FUN_100161c0();', 'local_988 = (float)FUN_100161c0((int)(intptr_t)a0, (float *)((intptr_t)self_ + 0x18e0));')
# filter cutoff (0x21a8): s30 = 2t-1; s30 = 2^(t*s30/120); s3c = (mt_int(4)+1)*440*s30; cutoff = ((f-20)/11980)^(1/3)
fix('auStack_728[1] = 4; mt_u32(&DAT_102d2950); mt_u32(&DAT_102d2950); _CIpow(); mt_int(&DAT_102d2950,auStack_728 + 1);',
    'auStack_728[1] = 4; s30 = (float)bip(); s30 = (float)cipow(2.0, r01() * (ld)s30 * (ld)0.008333333767950535f); '
    's3c = (float)((ld)(int)((mt_int(&DAT_102d2950,auStack_728 + 1) + 1) * 0x1b8) * (ld)s30); fe = s3c;')
fix('%s = 0xbf800000; goto LAB_1001d88e;' % '*(undefined4 *)((intptr_t)self_ + 0x21b4)',
    '*(undefined4 *)((intptr_t)self_ + 0x21b4) = 0xbf800000; fe = s3c; goto LAB_1001d88e;')
fix('*(float *)((intptr_t)self_ + 0x21b4) = (float)(fVar33 + fVar33); goto LAB_1001d88e;',
    '*(float *)((intptr_t)self_ + 0x21b4) = (float)(fVar33 + fVar33); fe = s3c; goto LAB_1001d88e;')
fix('*(undefined4 *)((intptr_t)self_ + 0x21b4) = 0x3f800000; goto LAB_1001d88e; } } mt_u32(&DAT_102d2950); mt_u32(&DAT_102d2950); } '
    'else { mt_u32(&DAT_102d2950); mt_u32(&DAT_102d2950); } LAB_1001d88e: fVar33 = (float10)_CIpow();',
    '*(undefined4 *)((intptr_t)self_ + 0x21b4) = 0x3f800000; fe = s3c; goto LAB_1001d88e; } } '
    '{ const float a = (float)r01(); s3c = (float)(r01() * (ld)a * (ld)3800.0f + (ld)200.0f); fe = s3c; } } '
    'else { s30 = (float)r01(); fe = r01() * (ld)s30 * (ld)1800.0f + (ld)200.0f; } '
    'LAB_1001d88e: fVar33 = cipow((double)((fe - (ld)20.0f) * (ld)8.347245602635667e-05f), 0.3333333432674408);')
# pitch envelope derived values (base 0x2420)
fix('fVar33 = (float10)_CIpow(); %s = (float)fVar33; } fVar33 = (float10)_CIpow(); %s = (float)fVar33; fVar33 = (float10)_CIpow(); %s = (float)fVar33;'
    % (F(0x23d8), F(0x23e8), F(0x23f8)),
    'fVar33 = cipow(%s, (ld)%s * (ld)0.0833333358168602f); %s = (float)fVar33; } ' % (F(0x2420), F(0x23d4), F(0x23d8)) +
    '%s = (float)cipow(%s, (ld)%s * (ld)0.0833333358168602f); ' % (F(0x23e8), F(0x2420), F(0x23e4)) +
    '%s = (float)cipow(%s, (ld)%s * (ld)0.0833333358168602f);' % (F(0x23f8), F(0x2420), F(0x23f4)))
SR = '*(int *)((intptr_t)self_ + 0x1e5bfc)'
fix('%s = (%s - %s) / ((float)%s * %s * 0.001); fVar33 = (float10)_CIpow(); %s = (float)fVar33; fVar33 = (float10)_CIpow(); %s = (float)fVar33;'
    % (F(0x23e0), F(0x23e8), F(0x23d8), SR, F(0x23dc), F(0x23f0), F(0x2400)),
    '%s = (float)(((ld)%s - (ld)%s) / ((ld)%s * (ld)%s * (ld)0.001f)); ' % (F(0x23e0), F(0x23e8), F(0x23d8), SR, F(0x23dc)) +
    '%s = (float)cipow((double)((ld)%s / (ld)%s), (double)(1.0L / ((ld)%s * (ld)%s * (ld)0.001f))); ' % (F(0x23f0), F(0x23f8), F(0x23e8), SR, F(0x23ec)) +
    '%s = (float)cipow(%s, (double)((ld)%s / (ld)(%s * 12)));' % (F(0x2400), F(0x2420), F(0x23fc), SR))
fix('mt_real(&DAT_102d2950); iVar21 = ftol();', 'iVar21 = ftol(r01() * (ld)-6.0f);')
# envelope derived fields: FUN_100522a0(flags 0xffff, sample rate) on the amp / filter / mod envelope blocks
fix('Smoother_setTarget_maybe(); Smoother_setTarget_maybe();',
    'envDerive((uint8_t*)self_ + 0x2124, %s); envDerive((uint8_t*)self_ + 0x2164, %s);' % (SR, SR))
fix('Smoother_setTarget_maybe();', 'envDerive((uint8_t*)self_ + 0x20e0, %s);' % SR)
# inlined strcpy/strcat: Ghidra writes dst[i] as src[dst - src] (and, into the name buffer local_200, with the delta
# folded into a fake stack symbol acStackY_V = local_200 - (V - 0x200)); index the destination instead, so the
# compiler sees which object is written
c = re.sub(r'(\w+)\[\(intptr_t\)\(acStackY_([0-9a-f]+) \+ (.+?)\)\] =',
           lambda m: 'local_200[(%s - (char*)IMG(0x%x)) + %s] =' % (m.group(1), int(m.group(2), 16) - 0x200, m.group(3)), c)
c = re.sub(r'(\w+)\[\(intptr_t\)(\w+) - \(intptr_t\)(\w+)\] =', r'\2[\1 - \3] =', c)
fix('pcVar40[(intptr_t)self_ + -0x10080584] = cVar18;', '((char*)self_ + 0x2928)[pcVar40 - (char*)IMG(0x10082eac)] = cVar18;')
if 'acStackY_' in c.replace('char acStackY_', ''): sys.exit('acStackY_ left')
c = re.sub(r'^\s*char acStackY_[0-9a-f]+ \[\d+\];\n', '', c, flags=re.M)
# int counters Ghidra typed as float (read back with value casts): int bit patterns written as denormals -> the value
fix('local_978 = 1.4013e-45;', 'local_978 = 1.0f;')
fix('local_980 = 9.80909e-45;', 'local_980 = 7.0f;')
# local_964 is the same stack slot [esp+0x3c] (s3c): wave 2's noise parameter can read it uninitialised, i.e. left
# over from the previous call (the original's bug; kept, the slot persists across calls here)
c = re.sub(r'^\s*float local_964;\n', '', c, flags=re.M)
c = re.sub(r'\blocal_964\b', 's3c', c)
# ... and before that, the name generator parks a word pointer (32-bit VA, entry + 2) in the same slot
fix('local_234 = iVar21 - 1; uVar7 = mt_int(&DAT_102d2950,&local_234);',
    'local_234 = iVar21 - 1; uVar7 = mt_int(&DAT_102d2950,&local_234); '
    '{ uint32_t va = kPtrVa[(0x10081a80 - kPtrLo) / 4 + uVar7]; if (va) va += 2; std::memcpy(&s3c, &va, 4); }')
# ... and at LAB_1001b6df a 2t-1 value goes there too (fstp [esp+0x40] after a push)
fix('LAB_1001b6df: mt_u32(&DAT_102d2950);', 'LAB_1001b6df: s3c = (float)bip();')
# plain float statements (no float10 in Ghidra's output) are x87 chains in the original: evaluate in long double, with
# float constants (DWORD operands), earlier draws spilled to float and the latest draw (still in st0) exact
_tok = re.compile(r'\(float\)\(int\)\(\(uint\)!?\w+ \* 2 \+ -1\)|\(float\)\(int\)\w+|\(float\)dVar\d+|\*\(float \*\)\(\(intptr_t\)self_ \+ (?:\w+ \* 4 \+ )?0x[0-9a-f]+\)|fVar\d+|fStack_[0-9a-f]+|\d+\.\d+(?:e-?\d+)?|(?:[-+/) \n]|\*(?!\(float \*\))|\((?!float\)))+')
def _plain(m):
    lhs, rhs = m.group(1), m.group(2)
    if 'float10' in rhs or ('(float)dVar' not in rhs and not re.search(r'\d\.\d', rhs)): return m.group(0)
    if ''.join(_tok.findall(rhs)) != rhs: return m.group(0)
    if not re.search(r'[-+*/]', re.sub(r'\(float \*\)|\(intptr_t\)self_ \+ (?:\w+ \* 4 \+ )?0x[0-9a-f]+|\(int\)\(\(uint\)!?\w+ \* 2 \+ -1\)', '', rhs)): return m.group(0)
    prev = re.findall(r'(dVar\d+) = mt_real\(', c[max(0, m.start() - 3000):m.start()])
    last = prev[-1] if prev else None
    def tok(t):
        s = t.group(0)
        if s.startswith('(float)(int)'): return '(ld)' + s[7:]
        if s.startswith('(float)dVar'): return '(ld)' + (s[7:] if s[7:] == last else s)
        if re.fullmatch(r'\d+\.\d+(?:e-?\d+)?', s): return '(ld)' + s + 'f'
        if s.startswith('*(float') or s.startswith('fVar') or s.startswith('fStack_'): return '(ld)' + s
        return s
    return lhs + '(float)(' + _tok.sub(tok, rhs) + ');'
c = re.sub(r'(\*\(float \*\)\(\(intptr_t\)self_ \+ (?:\w+ \* 4 \+ )?0x[0-9a-f]+\) =\s*|\bfVar(?:2[0-9]|3[0-2]) = |\bfStack_[0-9a-f]+ = )([^;=]+);', _plain, c)
# Ghidra prints the original's float constants in x87 (float10) chains as short decimals: make them float literals
def _fl(m):
    x = m.group(1)
    if len(re.sub(r'[^0-9]', '', x).lstrip('0')) > 8: return m.group(0)
    import struct as _s
    return m.group(0) if _s.unpack('<f', _s.pack('<f', float(x)))[0] == float(x) else '(float10)' + x + 'f'
c = re.sub(r'\(float10\)(\d+\.\d+(?:e-?\d+)?)\b(?!f)', _fl, c)
# 0x21e4 / 0x21e8: (0.5 - s3c) * (t*0.75+0.25), s3c the stored 0.3t+0.1
fix('(float)(((float10)0.5 - (float10)(float)((float10)uVar7 * (float10)2.3283064370807974e-10 * (float10)0.3f + (float10)0.1f)) *',
    '(float)(((float10)0.5 - (float10)s3c) *', 2)
# rpow(float, float) arguments: x87 chains like the plain statements above
class _M:
    def __init__(self, e, pos): self.e, self.pos = e, pos
    def group(self, i): return {0: self.e, 1: '', 2: self.e}[i]
    def start(self): return self.pos
def _rpow(m):
    out = []
    for e in m.group(1).split(',', 1):
        r = _plain(_M(e, m.start()))
        out.append(r[len('(float)('):-2] if r != e else e)   # keep the ld chain; rpow takes float (rounds)
    return 'rpow(' + ','.join(out) + ');'
c = re.sub(r'rpow\(([^;]*?)\);', _rpow, c)
# the name buffer is copied whole (24 bytes): bytes past the NUL are left over from earlier names on the original's
# stack; keep the buffer across calls, and local_1e9 is its last byte
fix('char local_200 [23];', 'static char local_200 [0x200];')   # 0x200 bytes of frame above it in the original
c = re.sub(r'^\s*undefined1 local_1e9;\n', '', c, flags=re.M)
c = re.sub(r'\blocal_1e9\b', 'local_200[23]', c)
# the release time (0x252c / 0x258c, and half of it) is a sum on the unrounded product, which Ghidra kept in fVar22
for k in ('4475.0f', '775.0f'):
    fix('fVar22 = (float)((ld)dVar35 * (ld)(float)dVar34 * (ld)%s);' % k, 'fe = (ld)dVar35 * (ld)(float)dVar34 * (ld)%s; fVar22 = (float)fe;' % k, 2)
for o in (0x252c, 0x258c):
    fix('*(float *)((intptr_t)self_ + 0x%x) = (float)((ld)fVar22 + (ld)25.0f);' % o, '*(float *)((intptr_t)self_ + 0x%x) = (float)(fe + (ld)25.0f);' % o)
    fix('*(float *)((intptr_t)self_ + 0x%x) = (float)(((ld)fVar22 + (ld)25.0f) * (ld)0.5f);' % (o + 4), '*(float *)((intptr_t)self_ + 0x%x) = (float)((fe + (ld)25.0f) * (ld)0.5f);' % (o + 4))
# consonant doubling reads the name buffer through its stack neighbour (auStack_210 + 0x10 = local_200)
c = c.replace('*(char *)((intptr_t)auStack_210 + uVar7 + 0xd)', 'local_200[uVar7 - 3]')
# the "-ish" number suffix (e.g. " 5000") is built in local_930 and copied into the name buffer (local_930 + 0x730)
fix('pcVar40[(int)local_978 + 0x730] = cVar18;', 'local_200[(pcVar40 - local_930) + (int)local_978] = cVar18;')
# the original hangs here when the name is already too long for any word (~1 in 330 patches): give up after many
# tries (randomPatch() then generates again from the current generator state)
fix('local_2d4 = iVar8 - 1; uVar7 = mt_int(&DAT_102d2950,&local_2d4); } while( true );',
    'local_2d4 = iVar8 - 1; uVar7 = mt_int(&DAT_102d2950,&local_2d4); if (++g_spin > 100000) throw RandomHang{}; } while( true );')
