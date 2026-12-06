// Oatmeal rebuild — RandomPatch's table generators, hand-ported (the decompiler loses the inlined MT draws and x87
// arguments in these): user waveforms 10013f80 / 10014ab0 / 10015400 / 10015890, LFO shapes 10015c70 / 100161c0.
// Included by random_patch.cpp (MT, FFT and question helpers in scope).
typedef long double ld;

inline ld r01() { return (ld)mt_u32(nullptr) * (ld)2.3283064370807974e-10; }   // fild q * 2^-32 (exact)
inline ld bip() { const ld r = r01(); return (r + r) - 1.0L; }
inline int ftol(ld x) { return (int)(long long)x; }
const float kQ = 3.9999999e-05f;   // chance of a question instead of a coin flip
inline const char* questionText(uint i) { return g_ptr[(0x10081c78 - kPtrLo) / 4 + i]; }
bool ask(int hwnd) {
  uint n = uint((DAT_102d3340 < 1 ? 1 : DAT_102d3340) - 1);
  const uint i = mt_int(nullptr, &n);
  return rp_question((void*)(intptr_t)hwnd, questionText(i)) != 7;
}
// the original's decision primitive: true with probability p (or by the answer to a rare question)
bool chance(int hwnd, float p) {
  if ((double)kQ <= (double)mt_u32(nullptr) * 2.3283064370807974e-10) return (double)mt_u32(nullptr) * 2.3283064370807974e-10 < (double)p;
  return ask(hwnd);
}
inline float tabf(uint32_t va) { float v; std::memcpy(&v, IMG(va), 4); return v; }

// 3-tap-ish circular smoothing pass used by the generators (c = copy of w, wrap 512)
void smooth512(float* w) {
  float c[512];
  std::memcpy(c, w, sizeof c);
  for (int k = 0; k < 512; k++) {
    auto C = [&](int i) { return (ld)c[i & 511]; };
    w[k] = (float)(((((C(k - 1) + C(k + 1)) * 3.0L + C(k - 3) + C(k - 2) + C(k + 3) + C(k + 2) + C(k) * 4.0L) *
                     (ld)0.0714285746216774f) - (ld)w[k]) * 0.5L + (ld)w[k]);
  }
}
void normalizePeak(float* w, float floor) {
  float peak = floor;
  for (int i = 0; i < 512; i++) if (peak < std::fabs(w[i])) peak = std::fabs(w[i]);
  const ld f = 1.0L / (ld)peak;
  for (int i = 0; i < 512; i++) w[i] = (float)(f * (ld)w[i]);
}
void removeMeanNormalize(float* w, float floor, bool meanAsFloat = false) {
  ld sum = 0;
  for (int i = 0; i < 512; i++) sum += (ld)w[i];
  ld mean = sum * (ld)0.001953125f;
  if (meanAsFloat) mean = (ld)(float)mean;
  float peak = floor;
  for (int i = 0; i < 512; i++) {
    w[i] = (float)((ld)w[i] - mean);
    if (peak < std::fabs(w[i])) peak = std::fabs(w[i]);
  }
  const ld f = 1.0L / (ld)peak;
  for (int i = 0; i < 512; i++) w[i] = (float)(f * (ld)w[i]);
}
// FFT low-pass used by 13f80 / 14ab0: forward, rescale, DC = 0, bins 100..255 rolled off, Nyquist scaled, inverse
void spectralSoften(float* w) {
  float s[512];
  fft().forward(s, w);
  fft().rescale(s);
  s[0] = 0;
  for (int i = 100; i < 256; i++) {
    const ld d = (ld)(i - 100), g = 1.0L / (d * d * d * d * (ld)9.9999997e-05f + 1.0L);
    s[i] = (float)(g * (ld)s[i]);
    s[i + 256] = (float)(g * (ld)s[i + 256]);
  }
  s[256] = (float)((ld)s[256] * (ld)1.6884736e-05f);
  fft().inverse(s, w);
  for (int k = 0; k < 3; k++) smooth512(w);
}

// 10013f80: random breakpoints joined by straight lines, softened
void rnd_h13f80(float* w) {
  if (!w) return;
  const ld a = r01(), b = r01();
  int n = ftol(a * b * 15.0L + 1.5L);
  n = n < 1 ? 1 : n > 16 ? 16 : n;
  int pts[18], pos = 0;
  float ya[18], yb[18];
  for (int k = 0; k < n; k++) {
    if (pos > 0x1ff) { n = k; break; }
    pts[k] = pos;
    pos += ftol((bip() * 256.0L + 512.0L) / (ld)n + 0.5L);
    ya[k] = (float)bip();
    yb[k + 1] = (float)bip();
  }
  ya[n] = (float)bip();
  yb[n + 1] = (float)bip();
  if (pos > 0x1ff) pos = 0x1ff;
  pts[n] = pos;
  pts[n + 1] = 0x1ff;
  for (int i = 0; i <= n; i++) {
    const int s = pts[i], e = pts[i + 1];
    const ld len = (ld)(e - s - 1);
    const ld sc = 1.0L <= len ? 1.0L / len : 1.0L;
    const float d = (float)((ld)yb[i + 1] - (ld)ya[i]);
    for (int j = s, t = 0; j < e; j++, t++) w[j] = (float)((ld)t * (ld)d * sc + (ld)ya[i]);
  }
  spectralSoften(w);
  normalizePeak(w, 9.9999999e-13f);
}

// 10014ab0: random steps, softened
void rnd_h14ab0(float* w) {
  if (!w) return;
  const ld a = r01(), b = r01();
  int n = ftol(a * b * 14.0L + 2.5L);
  n = n < 1 ? 1 : n > 16 ? 16 : n;
  int pts[18], pos = 0;
  float yb[18];
  for (int k = 0; k < n; k++) {
    if (pos > 0x1ff) { n = k; break; }
    pts[k] = pos;
    pos += ftol((bip() * 256.0L + 512.0L) / (ld)n + 0.5L);
    yb[k + 1] = (float)bip();
  }
  yb[n + 1] = (float)bip();
  if (pos > 0x1ff) pos = 0x1ff;
  pts[n] = pos;
  pts[n + 1] = 0x1ff;
  for (int i = 0; i <= n; i++)
    for (int j = pts[i]; j < pts[i + 1]; j++) w[j] = yb[i + 1];
  spectralSoften(w);
  normalizePeak(w, 9.9999999e-13f);
}

// 10015400: random harmonic spectrum (per-harmonic probabilities in a table at 0x1007c7b8), inverse FFT
void FUN_10015400(int hwnd, float* w) {
  float s[512] = {};
  int count = 0;
  for (int h = 2; h < 0x41; h++) {
    if (!chance(hwnd, tabf(0x1007c7b8 + 4 * h))) continue;
    count++;
    const float ph = (float)(bip() * (ld)3.1415927f);
    const ld amp = (ld)std::pow((double)h, (double)-(r01() * 1.5L + 0.5L));
    s[h] = (float)(x87sin((ld)ph) * amp);
    s[256 + h] = (float)(x87cos((ld)ph) * amp);
  }
  if (count == 0 || chance(hwnd, tabf(0x1007c7bc))) {
    const ld ph = bip() * (ld)3.1415927f;
    s[1] = (float)x87sin(ph);
    s[257] = (float)x87cos(ph);
  }
  fft().inverse(s, w);
  removeMeanNormalize(w, 9.9999997e-10f);
}

// 7 octaves of random points with 5th-order interpolation, octave gain g (10015890 / 10015c70)
void octaveNoise(float* w, float x) {
  for (int i = 0; i < 512; i++) w[i] = 0;
  const ld g = (ld)std::pow(2.0, (double)((ld)x * 4.0L - 2.0L));
  float amp = 1.0f;
  int n = 128, step = 4;
  for (int oct = 0; oct < 7; oct++) {
    float v[129];
    v[0] = 0;
    for (int i = 1; i <= n; i++) v[i] = (float)bip();
    const uint mask = uint(n - 1);
    float* p = w;
    for (int m = 0; m < n; m++) {
      auto V = [&](int d) { return v[(uint(m + d) & mask) + 1]; };
      const float f1 = V(-2), f2 = V(-1), f6 = v[m + 1], f3 = V(1), f4 = V(2), f5 = V(3);
      const float c1 = (float)(((ld)f3 - f2) * 0.5L);
      const float c2 = (float)((((ld)f4 - ((ld)f6 + f6)) + f1) * 0.125L);
      const float c3 = (float)((((((ld)f2 * 25 + (ld)f3 * 54) - (ld)f4 * 19) - (ld)f1 * 3) - (ld)f6 * 58 + f5) * 0.125L);
      const float c4 = (float)((((ld)f4 * 31 + (((ld)f6 * 86 - (ld)f3 * 84) - (ld)f2 * 34)) + (ld)f1 * 3 - ((ld)f5 + f5)) * 0.125L);
      const float c5 = (float)(((ld)f2 * 13 + ((ld)f3 * 34 - ((ld)f6 * 34 + (ld)f4 * 13 + f1)) + f5) * 0.125L);
      for (int t = 0; t < step; t++) {
        const ld tt = (ld)t / (ld)step;
        p[t] = (float)((((((((ld)c5 * tt + c4) * tt + c3) * tt + c2) * tt + c1) * tt + f6) * (ld)amp) + (ld)p[t]);
      }
      p += step;
    }
    amp = (float)((ld)amp * (ld)(float)g);
    n >>= 1;
    step <<= 1;
  }
}
void FUN_10015890(int, float* w, float x) {
  if (g_mtLog) std::fprintf(g_mtLog, "15890x %08x %.9g\n", *(uint32_t*)&x, x);
  octaveNoise(w, x);
  removeMeanNormalize(w, 9.9999999e-13f, true);
}
void rnd_h15c70(float* w, float x) {   // LFO: 0..1
  octaveNoise(w, x);
  float mx = -1000.0f, mn = 1000.0f;
  for (int i = 0; i < 512; i++) { if (mx < w[i]) mx = w[i]; if (w[i] < mn) mn = w[i]; }
  ld range = (ld)mx - (ld)mn;
  if (range < (ld)9.9999997e-10f) range = (ld)9.9999997e-10f;
  const ld f = 1.0L / range;
  for (int i = 0; i < 512; i++) w[i] = (float)(((ld)w[i] - mn) * f);
}

// 100161c0: LFO of n ramps/steps (n from {2,4,8,16} / {3,6,12} / {5,10,20} / {7,14}), optionally smoothed; returns n
int FUN_100161c0(int hwnd, float* w) {
  if (!w) return 0;
  int n;
  if (chance(hwnd, 0.8f)) { uint u; do u = mt_u32(nullptr); while (3 < (u & 3)); n = 1 << ((u & 3) + 1); }
  else if (chance(hwnd, 0.7f)) { uint u; do u = mt_u32(nullptr); while (2 < (u & 3)); n = (1 << (u & 3)) * 3; }
  else if (chance(hwnd, 0.7f)) { uint u; do u = mt_u32(nullptr); while (2 < (u & 3)); n = (1 << (u & 3)) * 5; }
  else { uint u; do u = mt_u32(nullptr) & 1; while (1 < u); n = (1 << u) * 7; }
  int pos = 0;
  float v0 = (float)r01();
  for (int i = 0; i < n; i++) {
    const float v1 = chance(hwnd, 0.1f) ? v0 : (float)r01();
    const float v2 = chance(hwnd, 0.1f) ? v1 : (float)r01();
    bool dbl = false;
    if (n >= 3 && i < n - 1) {
      const float a = (i & 1) == 0 ? 0.2f : 0.0f, b = (i & 3) == 0 ? 0.2f : 0.0f;
      dbl = chance(hwnd, (float)((double)b + (double)a + (double)0.2f));
    }
    const int end = int(uint(i + (dbl ? 2 : 1)) * 0x200) / n;
    const ld k = dbl ? (ld)0.0009765625f : (ld)0.001953125f;
    for (int j = 0; pos < end; pos++, j += n) w[pos] = (float)((ld)(float)j * ((ld)v2 - v1) * k + v1);
    if (dbl) i++;
    v0 = v2;
  }
  while (chance(hwnd, 0.45f)) {
    float c[512];
    std::memcpy(c, w, sizeof c);
    for (int k = 0; k < 512; k++) {
      auto C = [&](int i) { return (ld)c[i & 511]; };
      w[k] = (float)(((((C(k - 1) + C(k + 1)) * 3.0L + C(k - 3) + C(k - 2) + C(k + 3) + C(k + 2) + C(k) * 4.0L) *
                       (ld)0.0714285746216774f) - (ld)w[k]) * 0.5L + (ld)w[k]);
    }
  }
  float mx = -9.9999999e-13f, mn = 1.0f;
  for (int i = 0; i < 512; i++) { if (mx < w[i]) mx = w[i]; if (w[i] < mn) mn = w[i]; }
  ld range = (ld)mx - (ld)mn;
  if (range < (ld)9.9999999e-13f) range = (ld)9.9999999e-13f;
  const ld f = 1.0L / range;
  for (int i = 0; i < 512; i++) w[i] = (float)(((ld)w[i] - mn) * f);
  return n;
}
