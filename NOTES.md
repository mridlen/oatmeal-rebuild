# Oatmeal.dll reverse-engineering notes

Binary: Oatmeal.dll (PE32 i386, MSVC 6, built 2008-03-05), VST SDK 2.3-era (no processDoubleReplacing).
Ghidra project: ~/re/oatmeal/project/Oatmeal.gpr   Helper: ./run.sh <Script.java> [args]

## Plugin identity (from constructor 0x10047150)
- uniqueID 'FzOm', 64 programs, 342 parameters, 0 inputs, 2 outputs, isSynth
- Plugin object: 0x2295c8 bytes (~2.2 MB); AEffect embedded at +0x20
- Program in memory: 0x2888 = 10376 bytes, tag "Oatmeal.prgm", current version 38 (0x26)
  (files on disk: 10352 bytes/program, versions 36/37 seen -> 24 bytes not serialized / version diffs)
- Bank: "Oatmeal.bank" + version + 64 programs (0xa2210 bytes in memory)
- Defaults: sampleRate 44100, value 21000.0 (double) stored next to it
- On load reads <plugin dir>\oatmealprs.dat (factory bank)

## VST entry -> vtable (class vtable 0x1007d890, VST 2.3 slot order)
| slot | method | addr |
|---|---|---|
| 1 | setParameter | 10048260 |
| 2 | getParameter | 1004ddf0 |
| 4 | process (accumulating) | 10050400 |
| 5 | processReplacing | 10050420 |
| 6 | dispatcher (SDK base) | 10001ab0 |
| 10 | setProgram | 10047840 |
| 13/14/15 | getParameterLabel/Display/Name | 1004f680 / 1004f5b0 / 1004de10 |
| 17/18 | getChunk / setChunk | 1004f740 / 1004f880 |
| 19 | setSampleRate | 1004f690 |
| 21/22 | suspend / resume | 10047b80 / 10047cd0 |

## Render (0x10068040)  — Render(outputs, frames, replacing)
Labelled by leftover debug-log calls ("work called", "voices", "effects"...).
1. If pending patch/bank flag (+0xb2/+0xb3): apply via setChunk (patch/bank load is deferred to audio thread).
2. Per-block parameter prep: pow/log conversions, one-pole smoothing of controller values.
3. Internal stereo-interleaved float buffer; processed in **64-frame blocks**:
   - RenderVoices_block (1000c2e0) -> Voice_render_BIG (1005d560, 26 KB); the voice filter is FUN_10007450.
     ("Filter_render_BIG" 1002e820, 27 KB, is actually the **distortion**: 8x polyphase FIR oversampling + clip.)
   - AdvanceEvents_block (1000e430): MIDI/event handling, voice allocation (uses rand)
4. Effects: optional global distortion pass (1002e820, distortion mode "Global" / "Double"),
   FX1 (10002a60, uses rand), FX2 (10004560, allocates buffer, floor -> delay-like),
   FX3 (1002ccb0, allocates buffer), then always FX_output_stage (100061a0).
5. Copy/accumulate into host outputs; byte +0xb0 = mute flag.

DSP code size estimate: ~110 KB of 486 KB .text. Two big functions (~53 KB) dominate — likely
heavily inlined oscillator/filter variants (switch on type).

## Next
- Map preset fields: setChunk / setParameter / getParameterName (names + display strings give the param list).
- Identify FX1-3 and output stage; break down Voice_render_BIG and Filter_render_BIG.

## Step 2 results — parameters & presets
- All 342 names extracted from getParameterName's jump table (out/param_names.json). Quirks in the original:
  param 30 is labelled "LFO 1 unit" (really LFO 2 unit); 67/68 both "Chorus"; 78/79 both "D reverse"; 124-128 unnamed (v38-only fields at 0x2848..).
- Storage map from getParameter (FUN_1004c890) -> out/param_map.json, readable table in PARAMS.md.
- Program = 16-byte tag + data + 24-byte name. Data is a raw memcpy of the live synth state (live copy at plugin+0x1e3398).
  v36/v37: 0x2848 data bytes (file record 0x2870), loaded by memcpy + fixup FUN_10052b70; v38: 0x2860.
  v31-35 have separate converters (FUN_10052c20/c50/c80/cb0/ce0) — v35 banks (2 in pack) not decoded yet.
- Init/default program: FUN_10052d70.
- Mod targets in old versions stored as FourCC codes (NULL CUT1 CUT2 RESO FENV PTCH PAN DIST LF1S ... ) converted to indices by the fixup.
- tools/omdecode.py decodes .omb/.omp; tools/sanity.py range-checks: 2114 programs, 0 NaN, int ranges match formulas.

## Harness (step 2b) — run the original DLL headless under Wine
- Source: harness/oathost.cpp (own minimal VST2 ABI defs, no SDK). Build:
  `i686-w64-mingw32-g++ -O2 -static -o harness/oathost.exe harness/oathost.cpp`
- Wrapper: ./oat.sh (dedicated WINEPREFIX ~/re/oatmeal/wineprefix, converts Linux paths)
  - `oat.sh info`
  - `oat.sh params FILE PROG|all OUT.tsv`  (FILE = .omb/.omp, or - for plugin's own bank)
  - `oat.sh sweep FILE PROG STEPS OUT.tsv` (display text across 0..1)
  - `oat.sh render FILE PROG EVENTS OUT.wav [SR] [TAIL]`  events: "start_sec note vel dur_sec"
- Renders are bit-identical run to run (rand() seeded the same per process) -> usable for A/B.
- PARAM_DISPLAY.md: every parameter's display values (waveforms, 13 filter types, LFO units, mod targets...).
- ref/banks/*.tsv: DLL-reported values + display text for every program in the pack (incl. v35 banks).
- tools/crosscheck.py: decoder+formulas vs DLL: 586,945 values match, 0 mismatches (291 params with simple formulas).
- Quirks of the original: Voice mode display is always blank; Filter 2 display is fixed text; display strings truncated ~22 chars.
- oatmealprs.dat is not loaded as the default bank at startup (programs are "Init N"); its purpose is still unknown.

## Step 3 — DSP (in progress)
### Test setup
- Init patch must be loaded through setChunk (`ref/dsp/init_v38.omp`, made with `oat.sh savechunk - 0`); loading nothing = silence.
- Deterministic overrides: `108=0.5 112=0 113=0 114=0 116=0 117=1` (vel sens 0%, no random pan/amp/freq/phase, osc retrigger on);
  flat envelope: `60=0 65=1` (attack 0.2 ms, sustain 100%).
- oathost: `dumpmem ADDR LEN OUT` (image address), `savechunk FILE PROG OUT.omp`, render overrides `idx=value`.
- Python venv with numpy/scipy: ~/re/oatmeal/venv (tools/wavinfo.py, tools/tables.py, tools/oscfit.py).
### Oscillator — DONE, matches DLL to -123..-129 dB (engine/src/oscillator.*, wavetables.*)
- Osc render FUN_10010650 (osc mix "normal"); FUN_100111a0 = hardsync; FUN_1001287c (via 10012870) = FM.
- Per-voice osc objects at voice words 0x18 (osc1) and 0x378 (osc2): [0]=wave [1]=target level [2]=level
  [4]=phase u32 [5]=mod inc [6]=base inc [7..9]=glide [0xb]=pw [0xc..0xf]=PWM state.
- Phase inc = round(f*2^32/sr); phase starts at 0 with retrigger on. Level ramps linearly over each block.
- Sine: fixed 32768 table (0x10174078). Saw/Pulse: mip set 0x10194090. Triangle: 0x102334b0. User: per-program (FUN_1000fc20, FFT).
- Tables built in FUN_1000f9e0/FUN_1000fcd0: saw = sqrt(i/32768)*1.5-1 (!), tri = integral of saw - saw(+half);
  levels 32768..1024 decimated (NOT band-limited); 512-tables k=0..127 keep bins 0..256-k; 256 base = 512 lowpassed to bin 128, decimated; 256-tables keep bins 0..128-k.
- Table pick FUN_10010060: inc<2^23 -> by size; [2^23,2^24): k=int(257-256/(inc/2^23)) (k>127 -> 256 base); [2^24,2^25): 256 base; >=2^25: k=int(129-128/(inc/2^24)) cap 127.
- Pulse/UserPWM = saw(ph) - saw(ph+pw).
- Engine test: `cd engine && cmake -S . -B build && cmake --build build && ./build/osc_vs_dll ../ref/tables ../ref/dsp`
### Next
- Amp envelope (attack/hold/decay1/breakpoint/decay2/sustain/release), velocity, output gain, voice start/stop timing.
- Then: glide, PWM, osc2 + osc mix modes (hardsync, FM), noise, user waves, unison; filters; LFOs; FX.
### Amp envelope — DONE, matches DLL to -122..-131 dB (engine/src/envelope.*, test tests/env_vs_dll.cpp, data ref/env)
- Per-sample envelope FUN_100050c0; per-block variant FUN_10005a00 (used for mod envelopes M1/M2, untested).
- Envelope block in program data (0x44 bytes): amp @0x2018, filter @0x205c, M1 @0x2450(?). Fields:
  +0 fade ms (4) +4 attack +8 hold +c decay1 +10 decay2 +14 release (ms) | +1c fadeRate +20 attackRate +24 holdSamples
  +28 d1Mult +2c breakpoint +30 d2Mult +34 sustain +38 relMult +3c rel2Mult. Coefficients recomputed by FUN_100522a0(mask, sr)
  on every render call (mask 0xffff) — values stored in files are stale snapshots, ignore them.
- Formulas: rate = 1000/(sr*ms); hold = floor(ms*sr/1000+0.5); d1 = bp^(1/n); d2 = (sus/bp)^(1/n); rel = 10^(-3/n); rel2 = 10^(-3/(n/2)), n = sr*ms/1000 (>=1); bp,sus > 0.998 -> 1.
- Shapes: attack out=(2-x)x, x linear; decays: x exponential, out = cubic smoothstep between levels; release out=(x-0.001)*L/(L-0.001);
  output smoothed y += (t-y)*(1-10^(-2000/sr)). Stage transitions recompute the same sample. Sustain < 0.001 ends voice.
- Env speed factor raises all multipliers to the power `speed`; a flag (likely sustain pedal) slows release 128x.
- Events (note on/off) take effect at the next 64-sample block boundary.
- Re-struck sounding key: same voice, osc phase reset (retrigger on), attack continues from current level (noteOn without fade).
### Velocity / output gain (measured; engine/src/gain.h)
- r = min(1, vel/125); sens>0: r^(2*sens); sens<=0: 1 + sens*r. Output gain raw value is linear.

### Phase 1 — pitch, osc 2, PWM — DONE, -130..-142 dB (engine/src/voice.*, patch.*, tests/voice_vs_dll.cpp, data ref/p1/{pitch,voice})
Experiment helper: tools/exp.py (make(name, {param: norm}, events, dir) = savechunk + render via the DLL; BASE makes
patches deterministic: vel sens 0, no random pan/amp/freq/phase, PWM phase rand 0 (Init has 119 = 1.0!), osc retrigger).
`voice_vs_dll DIR CASE...` runs the engine voice against any CASE.omp/.evt/.wav set (also passes ref/env A-F).
- Base frequency (passed to note-on as double): f = Tune * O^((note-69)/12), O = Octave ratio (0x2358, 2 = normal).
  inc = ftol(2^32 * f / sr + 0.5) -> osc +0x18.
- Pitch offset C (1000d981, float): cents[note%12]*0.01f + GlobalTranspose*12 + bend. NOT in the base increment.
  Per block (10060f10): M = float(pow(O, (A*x + B*y + C) * (1/12)f) * g). Osc1 m = p1*afterpitch1*M, osc2 m = afterpitch2*M
  (p1 = [esp+0x48], osc-1-only pitch mod; A,B,x,y,g = mod inputs not yet traced, 1/0 here). Then * unison factor (+0x1be0).
- Osc render (FUN_10010650 entry): extra (+0x14) ramps to target = ftol((m-1)*base + .5): step = ftol(idiv(target-extra, n) + .5);
  per sample: phase += base + extra; extra += step. extra = 0 at note-on => offsets glide in over the first block.
- Osc 2 base (per block, 10061455): ftol((base1*sr*2^-32 * O^(Transpose + semimod/12) + DetuneHz) * 2^32/sr + .5).
- PWM (osc +0x2c base, +0x30 current, +0x34 LFO phase, +0x38 LFO inc, +0x3c depth*0.5): if |depth| > 1e-4, per block
  phase += inc*n; target = (base*2^-32 + (sine[phase>>17]+1)*depth) * 2^32; diff wrapped to +-2^31, /n, if < 0 += 2^32,
  step = ftol(+.5); per sample current += step before reading. Else current = base.
  Current width starts at 0x80000000 (50 %) and is never reset at note-on (carries over within a voice).
- PWM rate inc: rate' = mod > 0 ? (16-rate)*mod + rate : (mod+1)*rate ; ftol(rate'*2^32/sr + .5).
- PWM phase init (FUN_10010440, if PWM retrigger): ftol(((rand()*K - 1)*phaseRand*0.5 + phase) * 2^32 + .5)
  (rand() is consumed even when phaseRand = 0); phaseRand path w/o retrigger: random 32-bit from 3 rand() calls.
  Osc phase init FUN_100103b0 same shape (+0x10).
- Regression: `engine/run_tests.sh` (rebuild + every suite under ref/).

### Phase 1 — glide, noise, velocity, voice pool — DONE, -131..-152 dB (data ref/p1/{glide,noise})
- Glide (note-on 1006426b): gs = ftol(GlideMs*sr*0.001 + .5); glides if gs > 10, a source voice exists (the voice that
  got the previous note-on and is still alive), and not (this voice already sounding and source != this).
  o = |ln(target/srcInc) / [0x235c]| (0x235c is stored in programs = ln 2, NOT ln Octave). Mode k: 0: 1; 1,4: o;
  2,5: 1/max(o,.001); 3,6: o+1/o; modes 4-6 add 1. samples = ftol(gs*k + .5). Osc1 base = source voice's osc1 base,
  then FUN_10013ad0(target, samples): if |diff| > 1000: step = round-half-away(diff/samples) (+0x24), count =
  ftol(|diff/step| + .5) (+0x20), flag (+0x28); else jump. Render: block start: step==0 -> count=0, flag -> base=target;
  if flag: count <= n -> snap to target now, else count -= n. Per sample base += step, clamped at target (up: >, down: <).
  Osc2 base each block = f(osc1 base after osc1's block); if osc1 gliding, osc2 glides to f(osc1 target) over osc1's count.
- Noise (voice +0x20, FUN_1000f310(buf, M, aftertouch, ampFactor, resMod, n)): freq = sr*osc1base*2^-32 * O^(Ntranspose/12)
  (set per block before the oscs; glides with osc1 via FUN_1000f2b0 if count >= 65). amp = ampFactor*Namp (ampFactor is
  the mod-matrix product, 1 here; NOT velocity) * aftertouch dB. Res <= 0: out = (rand*2^-14 - 1)*amp.
  Res > 0: in = rand*2^-14 - 1; fc = 2*pi*M*freq*0.5/sr clamped to float(pi*.98); f = min(1.2, 2 sin(fc/2));
  r = 1-(1-res')^2 clamped, res' = res modulated by resMod; d = 1 - .995 r; g = amp*.05/(d f). f, d, g ramp linearly over
  the block. Two cascaded SVFs, iterated twice per sample, output (h_B + h_A) * g. First render after voice reset
  (FUN_1005d3a0 -> FUN_1000f280) runs a warm-up of ftol((sr+1)*.5) samples of noise (rand consumed!). x87 care:
  `fst` keeps the extended value on the stack (see noise.cpp). Noise buffer is the voice buffer; oscs add to it.
- rand(): msvcrt import at IAT 0x1007b134. Harness hook: OAT_RAND=seed (reset at render start), OAT_RANDLOG=Z:\path
  (log "hostblock caller_rva" per call), OAT_RANDSPLIT=1 (noise sites 0xf310..0xf800 get their own stream).
  Many consumers: note-on (random amp 63e68, random pan 63f0c, 16x unison phase inits 10349/1035f/103e5/10475 even with
  rand amounts 0), FUN_100104d0, FUN_1005d3a0, LFO FUN_10009340/9470, chorus FX1, Render, AdvanceEvents_block, ...
  Engine tests use split mode: noise stream bit-exact; main-stream consumers only matter when random amounts > 0.
- Velocity (note-on arg) r = min(1, vel*0.007999f). Note-on +0x2a0c = 10^((rand*2^-14-1)*RandomAmp*0.05) (rand always
  consumed). Per block vg = (S>0 ? r^(2S) : S*r+1) * randAmp -> +0x2a10; +0x2a14 = current, set equal at note-on of an
  idle voice, else smoothed per sample cur = (1-.998f)*vg + .998f*cur while |vg-cur| > 1e-5.
  Applied at the voice OUTPUT after the filters: out = ((1-m)*f1 + m*f2) * env * cur, then * pan L/R (no-dist path
  100629b0; dist modes 2/3 apply env*vel before the filters, mode 1 after). Not on osc levels.
- Voice pool (matches DLL on all tests): re-struck sounding key reuses its voice; otherwise next idle voice
  round-robin after the last allocated; voices render newest-first (list head); a voice is freed right after the
  chunk in which its amp envelope reaches Off. Note-on of an idle voice (+9 clear) always re-inits osc/PWM phases
  (16x unison loop); a sounding voice only if the retrigger switches are on. Current PWM width and noise filter state
  persist in the voice object across notes.

### Phase 1 — osc mix, wavetables, user waves — DONE, -130..-150 dB (data ref/p1/{oscmix,user})
- Hardsync (FUN_100111a0, osc mix 1): osc 1 (master) writes per sample k = sub-sample position of a phase wrap
  (smallest k in 1..32 with phase - k*((base+extra)>>5) underflowing; 0 = no wrap). Osc 2 (slave): out += ((s1-s2) +
  ring[idx]) * lvl; ring[idx] = 0; idx = (idx+1)&31; phase += base+extra; if k: phase = (k-1)*((base+extra)>>5),
  jump = (s1(new)-v_old) - s2(new), ring[(idx+j)&31] += jump*kBlep[k-1][j] (j<16; tables .rdata 0x1007bf70, blep_tables.h).
- FM (FUN_10012870, osc mix 2): osc 1 is silent; its output v goes through y1 = (v-x1)*B + (2B-1)*y1 (x1 = v),
  then two one-poles l = (y1-l)*A + l (A = 1-10^(-3/(sr*.002)), B = 10^(-2/(sr*.01))); mod[i] = l2, mod[128] = max(0, l2).
  Carrier: phase += ftol((base+extra) * mod[i]) before the read; table selected with sel = base+extra + ftol(sel*mod[128]).
- Wavetables: the original's real FFT is Laurent de Soras' FFTReal (FUN_100066e0 ctor: bit-rev LUT, cos LUT
  cos(i*pi/2^l) from fpatan*4 + fcos, sqrt(2)/2; FUN_10006890 do_fft, FUN_10006cc0 do_ifft, FUN_10007130 rescale).
  engine/src/fftreal.* ports it with x87-extended temporaries -> saw/tri/sine tables are now bit-identical to the
  DLL dumps (a generic FFT was ~1 ulp off, which FM exposes at waveform edges).
  Triangle source: acc (extended) += saw[i] - saw[i-16384]; tri = float(acc); sum += acc; mean = float(sum/32768);
  v = float(tri - mean); peak = float(max |v_ext|) from 1e-12; tri = float((1/peak)_ext * v).
- User waves (FUN_1000fc20): program +0x10 (osc 1) and +0x810 (osc 2), 512 floats each. fft512, *0.001953125f, bins
  0..256 real / 1..255 imag into a zeroed 32768 half-complex spectrum, ifft32768, then the normal mip build FUN_1000fcd0.
  User / User PWM render exactly like Saw / Pulse with the user mip set. (+0x1018/+0x1818: two more 512 tables, unused here.)

### Unison — DONE for R = P = 0, -130..-152 dB (data ref/p1/unison; engine Voice osc_[2][16])
- Params 124..128 = 0x2848 count N (1..16), 0x284c detune cents D, 0x2850 spread S (clamped +-1), 0x2854 detune
  randomness R, 0x2858 pan randomness P. Init: N=1, S=0.25. GUI has no names for them (v38-only fields).
- Voice has 16 osc pairs: osc1[k] at voice+0x60+k*0xd8, osc2[k] at +0xde0+k*0xd8. Voice reset (1005d3fd) per k:
  random phases (FUN_100104d0, also sets the osc "snap" flag +0xc), [0x1be0/0x1c20/0x1c60 + 4k] = 1,
  rnd1[k] (+0x1b60) = (rand*c41c - 1)/1200, rnd2[k] (+0x1ba0) = rand*c41c - 1 (c41c = 6.1037e-5).
- Osc +0xc snap: first render after voice reset sets level = target (no note-on level reset at all).
- Osc levels: float(sqrt(1/N) * oscAmp * aftertouchFactor) when N > 1 (1005f1f3).
- Factors (10060d0e, per block, +0x1be0): N<2: f0 = 1. Odd N: f0 = R>0 ? O^(R*rnd1[0]*D*(1/1200)) : 1; k>=1:
  step = float(1/((((N-2)>>1)+1)*1200)), idx = ((k-1)>>1)+1. Even N: step = float(1/((((N-1)>>1)+1)*1200)), k>=0:
  idx = (k>>1)+1. f[k] = O^((idx*step*float(1-R) + R*rnd1[k]) * (k odd ? -D : D)).
- Render: osc1[k>=1] copy settings from osc1[0] just before it renders (FUN_10010600: wave, target level, base,
  glide target/count/step/flag, pw base, PWM depth/inc); same for osc2 after its base/glide setup. osc[0] uses m*f0.
  k = 1..N-1: osc1[k] (normal mode m*f[k]; hardsync/FM: m without f[k]), osc2[k] base = f(osc1[k] base) via
  setIncrement only (glide fields as copied), osc2[k].
- Stereo path when N >= 2 and (S != 0 or voice+8): voice+8 = 1 (sticky until voice reset). Copies k >= 1 render into
  their own buffers; noise renders into its own buffer and the voice buffer is zeroed.
  Pan p = voice+0x2a18 (+ key pan 0x2244, mod inputs), clamped 0..1; gains a = 1-p, g = 2/sqrt(2 - 4ap),
  L = a*g, R = p*g (ramp per block from voice+0x2a1c/0x2a20, step = (target - cur) * float(1/n)).
  pos[k] = ((k*float(2/(N-1)) - 1)*(1-P) + P*rnd2[k]) * float(min(p,1-p)*S) + p, then swap pos[0] <-> pos[N>>1];
  each copy gets its own constant-power gains (ramped from +0x1c20/+0x1c60): copy 0 writes L/R, others add.
  Noise is added with the voice pan gains (ramped); without noise the voice pan gains jump to target.
  Output stage (stereo): L,R each = ((1-m)*f1 + m*f2) * env * vel; mono: v * pan gains (ramped).

## Pitch envelope (params 164–171) — DONE (14 cases, ref/p1/penv, generator tools/refgen/mkpenv.py)

Program fields: 0x2308 on, 0x230c start st, 0x2310 startRatio, 0x2314 attack ms, 0x2318 attack rate, 0x231c peak st,
0x2320 peakRatio, 0x2324 decay ms, 0x2328 decay coef, 0x232c sus st, 0x2330 susRatio, 0x2334 release st/s,
0x2338 release coef, 0x2248 env key tracking, 0x2364 key-track reference, 0x251c velocity sensitivity.
Derived (setParameter 1004996e..10049be6), computed in Patch::pitchEnv from the raw fields:
  startR = start > -48 ? O^(start*(1/12)f) : 0;   peakR = O^(peak/12);   susR = O^(sus/12)
  attackRate = (peakR - startR) / (sr*attackMs*0.001f);   decayCoef = (susR/peakR)^(1/(sr*decayMs*0.001f))
  relCoef = O^(rel/float(sr*12))
Voice state +0x2a34 value / +0x2a38 state, per block in render (1005ee00), dt = 1.0 * voice+0x2a24, nf = n:
  0 value=0 · 1 move to startR by dt*nf/(sr*0.002f), then state 2 · 2 attack (rising: start<value ? linear
  rate*dt*nf : catch-up (start-v+1)*rate*dt*nf/(peak-start); falling branch adds the step TWICE — original bug;
  at peak -> 6 if sus>peak else 5) · 5/6 value *= decayCoef^(dt*nf), clamp at sus -> 7 · 7 value = sus ·
  8 value *= relCoef^(dt*nf); <1e-4 -> 0/state 0; >1048576 clamp.
  Factor = value, or value^((vel_r-1)*s+1) (s>0.001) / value^(vel_r*s+1) (s<-0.001); multiplies the pitch multiplier.
voice+0x2a24 (note-on 100640ab) = O^((ln(f/tune)/[0x235c] - ref*(1/12)f) * 2*keytrack).
Note-on (10064100, mode 0x2228 < 2): idle voice value=startRatio(0x2310), state 2; sounding voice state 1.
Note-off (1006459f) sets state 8 unconditionally.
Two findings outside the envelope itself:
  * A re-struck voice keeps the oscillator's pitch-modulation ramp (+0x14 extra); only idle voices reset it.
  * After a chunk load the DLL still holds the saved derived fields when the first note-on (before any rendered
    block) is processed: that note starts from the saved 0x2310. Modelled as Patch::staleDerived(), set by load()
    and cleared by the host after the first block. Later note-ons see the recomputed value.

## MIDI controllers: aftertouch, pitch bend — DONE (ref/p1/after 9, ref/p1/bend 6)
Harness: oathost reads raw MIDI lines "m TIME STATUS D1 D2" in .evt files (exp.make accepts ('m', t, st, d1, d2)).
processEvents (10050480) handles pressure/bend immediately, i.e. at the start of the host block (512 in the harness),
while notes are queued for their 64-sample chunk. Engine: src/midistate.h (MidiState).
* Curve (program 0x266c, 64 floats, default i/63): x = v*(1/127)f*64, i = trunc(x), lerp T[min(i,63)], T[min(i+1,63)].
* Note-on (vel > 0) sets channel pressure AND poly[key] to curve(vel); 0xd0 -> channel; 0xa0 -> poly[key].
* 0xe0: bend = float(((msb-64)*128 + lsb) * range(0x2398) * 2^-13) semitones.
* Per host block (10068484): |bend| < 0.01 -> 0; smoothed values snap to raw when |diff| < 0.001.
  Per 64-chunk (100687a9): s = float((raw - s)*k + s), k = 1 - p^64, p = 10^(-2/(sr*0.05)) (via 1-(1-p)).
* Voice manager (1000d901): at = 1 (mode 0x2240 = 0), smoothed channel (1), poly[key] (2); pitch offset
  C = float(cents*0.01f + G*12 + bend) recomputed every chunk.
* Voice render (100610d8..10061221): osc level *= 10^((at-1)*dB*0.05) for dB(0x213c) > 0.01, 10^(at*dB*0.05) for
  dB < -0.01; osc k multiplier = float(O^(at*AP_k*(1/12)f) * M) when |AP_k| > 0.01 (0x210c / 0x2110);
  noise (1000f345) the same dB rule with 0x2144.

## Frequency (key) pan — DONE (ref/p1/keypan 6)
Voice frequency ramp +0x10 from / +0x14 to / +0x18 pos / +0x1c step: note-on sets to = float(freq), pos = 2 (none);
with a glide of S samples: step = 1/S, from = source voice's current point, pos = 0. Per block pos += n*step (clamp 1).
Pan position (10061a19) = pan_ + kp*(ln(M/tune*f_ramp)/[0x235c] - [0x2364]*(1/12)f), clamped [0,1];
note-on (idle) computes the initial gains the same way from the note frequency (without M).

## Randomisation / main rand() stream — DONE (ref/p1/rand 14, OAT_RAND=1 OAT_RANDSPLIT=1)
Order of msvcrt rand() calls (OAT_RANDLOG), per note-on:
  idle voice (471): freq(1000de96) · 64 (FUN_10010330 x32) · voice reset FUN_1005d3a0 without program
  [4 · 16x(osc reset 6+6, rnd1, rnd2) · 4] · voice reset with program [16x(osc reset 2+2, rnd1, rnd2) · 6] ·
  amp(10063e68) · pan(10063f0c) · 16x(phase1, phase2, pwm1, pwm2) · 6 (FUN_100093a0 x2)
  re-strike: freq · amp · [16x(phase1, phase2) if osc retrigger] · [16x(pwm1, pwm2) if PWM retrigger] · 6
  plus 2 draws in Render after the first 64-chunk of the run (10068586) and 64 at suspend (FUN_10002810 x16).
Formulas (r = rand()):
  freq offset = float((r*2^-14 - 1) * cents(0x2254) * 0.01f) semitones; f = O^((note-69 + off)*(1/12 double)) * tune
  randAmp = 10^((r*2^-14 - 1) * 0x2250 * 0.05); pan = (r*2^-15 - 0.5) * 0x224c + 0.5 (gains from the unrounded value)
  phase = ftol(((r*2^-14 - 1) * rand * 0.5 + phase) * 2^32 + 0.5) (osc 0x2258/0x225c, PWM 0x2264/0x2268)
  rnd1[u] = float((r*6.10370189e-05f - 1) * 0.000833333354f), rnd2[u] = float(r*6.10370189e-05f - 1)
The noise generator draws from the same stream in the real plugin (the harness splits it with OAT_RANDSPLIT).

## Phase 2 — voice manager, sustain pedal, channel filter — DONE (ref/p2/alloc 17, ref/p2/midi 15, ref/p2/ampkt 3)
Engine: `engine/src/voicemanager.*` (VoiceManager), `Voice::create/reset/noteOn`, MidiState pedal + channel filter.
Plugin object layout (this = plugin): live patch at +0x1e3398; context object at +0x1e5bf8 (byte 0 = sustain pedal,
+4 sample rate, +8 double tempo) shared by the note handler, the voice manager (+0x304) and every envelope (+0);
note handler at +0x1e5c10 (held keys, 32-slot event queue, arp); voice manager at +0x1e6858 (list head +0x30c,
key-released flags at +note).
- **Note entry** FUN_10050480 (processEvents): event dropped unless patch int 0x2528+4*ch != 0 (params 270-285).
  Notes -> FUN_1000df20: inserted into the held-key list (FUN_1000e0f0, sorted by note, timestamp counter), then
  FUN_1000dd90 at once (offset 0) or via the queue (AdvanceEvents_block).
- **FUN_1000dd90**: note-off = key flag 1 and FUN_100645a0 (age 0, release all envelopes, pitch env state 8) on every
  voice with that note; note-on = velocity curve 0x256c (64-point lerp), rand() freq offset, FUN_1000bc20.
- **FUN_1000bc20 allocation**: a voice holding the same key is re-struck (vel += its amp env x_ +0x297c) and moved to
  the head; mode 2 plays on the head voice (glide source itself); else new voice while count < polyphony, else steal
  the voice with the largest age (+0x2a04, samples since note-off, -1 = held; ties: later in list), or the tail.
  A stolen voice with amp x_ < 1e-4 that is not the head is reset (FUN_1005d3a0); otherwise it plays the note as a
  sounding voice (re-strike path). Then mode != 1 releases all voices after the head (mode 0 "mono").
  New voice: 64 + 4 rand() in the constructors, reset(no program) 6+6 per copy..., reset(program) — see rand section.
- **Legato (mode 2)** sounding voice: amp/other envelopes are only retriggered if released (FUN_10005080(2):
  state Off/8/9); pitch env keeps running, clamped to states 2..7.
- **Note-off re-trigger** (FUN_1000e210): with amp sustain (0x204c) > 0.001 or mode != 1, when the released key had a
  held voice (or was not flagged released), the held key with the oldest timestamp and no held voice is played again
  (timestamp refreshed), before the released key's own note-off.
- **Render** (1000c2e0): list order from the head; a voice whose amp envelope ends is deleted in that chunk; voices
  beyond the polyphony limit are deleted.
- **CC**: 64 = pedal (value >= 63) only with option 0x2568 (param 286) on, cleared each process() if the option is off;
  123-127 = FUN_1000dd10 -> FUN_1000c1e0 "vm_stopall": delete all voices immediately, key flags 1, held list and
  event queue cleared (notes queued earlier in the same host block are lost). 120/121 are ignored. Other CCs
  (except 0) are stored as value/127 for the CC modulation (phase 4); two learnable CCs drive params 196/197.
- **Pedal** = context byte 0: amp env (FUN_100050c0) release exponent speed * 1/128 (0x1007be64); block envelopes
  (FUN_10005a00: 0x2990/0x29b0, mod envs) release mult ^ (1/128) (0x1007be78).
- **Amp env speed** (1005edbe) = mod-matrix amp speed * voice +0x2a24 (envelope key tracking, param 111).
- Not yet: global FUN_10005f80 x2 / FUN_100093a0 at note-on (LFO/mod env resets, phase 4).

## Phase 3 — voice filters — DONE (ref/p3/filter 50, ref/p3/double 20)
Engine: `engine/src/filter.*` (Filter = FUN_10007450), `Envelope::processBlock` (FUN_10005a00), voice routing.
- **Host block chunking** (10068563): a host block of B samples is cut into ((B-129)>>6)+1 chunks of 64 when B > 128,
  then the rest r as one chunk if r <= 96, else 64 + (r-64). Voice buffers are therefore up to 96 (alloc 128).
  `VoiceManager::chunkSizes`; the test harness uses it (only visible in the final partial host block).
- **Filter objects** (voice +0x1ca0 F1 L, +0x1ec8 F2 L, +0x20f0 F1 R, +0x2318 F2 R; 0x228 bytes): +0 settings ptr
  (patch+0x2058), +4 context, +8 "second" flag, +0xc envelope, +0x30 fresh flag, state from +0x34 (see per type).
  Type: patch 0x20dc low short (F1); F2 = signed high short (0x20de) if != 0, else F1's ("same as filter 1"); 0 = off
  (returns before the envelope runs), -1 ("F2 off") runs the envelope but passes the signal through.
- **FUN_10007450 args** (ret 0x38): buf (slot reused for the env value), mod sources, cutoff mod (F1 param_18 /
  F2 param_7), reso mod, LFO1/2, n, keyFreq, velocity (+0x2a08), keyMul, aftertouch, matrix mod values,
  env speed = matrix filter-env speed * voice +0x2a24 (envelope key tracking).
- **Per block**: sr >= 44100; env = processBlock(n, speed); velocity sens 0x2518: > 0.001 -> pow(vel, 2s)*env,
  < -0.001 -> (vel*s + 1)*env. cut = c^3*10980 + 20; aftertouch 0x20fc: * O^(at*a/12); keytrack 0x20ec:
  * exp2(log2(keyFreq/tune * max(keyMul, 1/16)) * ln2 * kt + cutRef(0x2360) * lnO / 12) (lnO = 0x235c, recomputed
  as ln(octave) at every host block start). envmod 0x20e8 (+ matrix target 4) clamped +-1. Exponent (octaves of O):
  4 * (matrix/LFO sums) [+ 2 * split 0x20f0 for F2] + envmod * env * 8; cut *= O^E, then O^(cutoffMod/12); >= 5 Hz.
  R = reso 0x20e4 (+ mods) clamped 0..1. w = 2/sr * pi_f * cut, halved for types 2, 3, 8, 9, 11, 12, <= 0.98 pi.
  Coefficient smoothing sm = 1 - 10^(-n*1.5 / (sr*0.02)): target = (new - old) * sm + old; per-sample linear ramp
  from old to target over the chunk (fresh filter: snap).
- **Types** (state offsets in the filter object):
  1/4 1P LP/HP (0x34 / 0x40): g = (sin w + cos w - 1)/cos w * 0.5 (HP: 1 - g); y = (1-2g) y1 + (x+x1) g (HP: (2g-1) y1 + (x-x1) g).
  SVF family: f = 2 sin(w/2) <= 1.2, q = 1 - 0.995 R; L += f B; H = q x - L - q B; B += f H.
  2 2P LP (0x4c..): two passes, out = L * sqrt(1/q).   5 2P HP (0x5c..): one pass, out = (H + H') * sqrt(1/q)/2.
  3 4P LP (0x70..): LP into LP, two passes, out = L2 / q.   6 4P HP (0x88..): HP into HP, out = (H2 + H2') * 0.5/q.
  7 2P wide BP (0xa4..): 1P LP with k = a(1-g) + g then 1P HP with m = 1 - g + a g, a = 1 - R, g = type-1 coefficient
    (not smoothed).   8 2P narrow BP (0xc0..): two passes, out = (B + B_pass1) * sqrt(0.01/(f q))/2.
  9 4P BP (0xd0..): LP stage into HP stage, two passes, out = (H2 + H2_pass1) * 0.005/(f q).
  10 notch (0xec..): no smoothing, out = (H + L)/q.   11 nonlinear 2P LP: as 2 with L soft-clipped.
  12 nonlinear 4P LP: as 3 with the second stage's L soft-clipped.
  13/14/15 phasers (0xfc fb, 0x100 a, 0x104/0x194 36 allpass states, 0x224 out): 4/12/36 first-order allpasses
    a = (1-t)/(1+t), t = 2/w * pi * {1/2, 1/6, 1/18}; input x - shape(y_prev) * R. The ramps go from the smoothed
    value to the unsmoothed target (original quirk).
  Soft clip: 4097-entry table T[i] = tanh((i/2048 - 1) * 8) (10007230, _CItanh), index = clamp(x,-8,8)*256 + 2048
  linear interpolation; types 11/12 take the fraction from the float-rounded index, phasers from the 80-bit one.
- **F2 envelope**: settings block patch+0x209c, rebuilt before every host block (10068228): hold/attack/decays/
  release = F1's (0x205c) * "F envspeed" 0x20f4 (default 2.0, so F2's envelope is twice as slow), breakpoint and
  sustain copied, fade its own (4 ms). No parameter writes 0x209c directly.
- **Envelope triggers**: voice modes 0/1 trigger all four filter envelopes at note-on (arg 1); modes >= 2 only the
  left ones (+0x1cac, +0x1ed4), never the right-channel ones (+0x20fc, +0x2324) — stereo-unison legato patches
  have the R filters' envelopes at 0. Note-off releases all four.
- **F double** 0x2100 (#53): 0 F1 only; 1 parallel (input copied, F1 and F2, output (1-m) F1 + m F2 inside the output
  loop, m = voice +0x2a28 ramped per sample to the target); 2 serial: m == 0.5 exactly (bits) and target 0.5 ->
  F1 then F2; else if m or target > 0.5: F1, then buf += (m - 0.5) * input * 8 where m > 0.5 (m ramp restored after);
  if m or target < 0.5: F2, then buf += (0.5 - m) * F1-output * 8 where m < 0.5, m keeps the ramp (else m = target).
  The blends only touch the mono/left buffer (original quirk). Mix target: mod m' in [-1, 1] (matrix target, phase 4):
  m' <= 0 ? (m'+1) * mix : mix + (1 - mix) m'. m is 0 at construction and snapped to mix (0x20f8) when an idle voice
  starts (1006410c).
- "Global" in the filter-mode area is the distortion's mode menu (per voice before/after filter, double, global):
  there is no global voice filter.

## Phase 4 — modulation (engine/src/lfo.*, voice.cpp render front end, voicemanager.cpp render, filter.cpp mods)
DONE: ref/p4/lfo 51, ref/p4/matrix 44, ref/p4/sync 20 — all bit-exact (-138..-142 dB). Generators tools/refgen/mk{lfo,matrix,sync}.py
(all with OAT_RAND=1 OAT_RANDSPLIT=1). Not covered: XY/CC target 7 (distortion; phase 5).
### LFO (object 0x18: +0 program, +4 context {+4 sr int, +8 samples per quarter double}, +8 which, +0xc phase, +0x10/+0x14 r0/r1)
- ctor FUN_10009340: phase 0, r0, r1 = rand*2^-15 (2 draws). Reset FUN_100093a0: phase = ftol(((r*2^-14-1)*phaseRand(0x2274)*0.5 + phase(0x2270))*2^32+.5), then r0, r1 (3 draws; 2 without program).
- Tick FUN_10009470(n, X, Y): XY target 8 (LFO 2: target 9 terms first, then target 8 too — quirk), |s|>0.01 -> n = ftol(2^(2 float(s)) n + .5).
  speed 0x215c/0x2180 as double; quantize 0x2520/0x2524: s*3<2 ? 1/floor(1/s+.5) : floor(s+.5).
  unit 0x2150/0x2174: 0 sr*s*0.001, 1 *0.01, 2 *1, 3..17 s*spq*{.2,1/6,.25,.4,1/3,.5,.8,2/3,1,1.6,4/3,2,3.2,8/3,4} (>17: period = s).
  inc = ftol(2^32/period + .5); phase += inc*n. Shapes 0-3 tables (FUN_10009250, 32769 entries, idx phase>>17, frac*2^-17),
  4 smooth random (new r1 on wrap, lerp by phase*2^-32), 5 step random (r1), 6 user table at program 0x1018 / 0x1818 (512, idx >>23).
- Tempo (10068184): getTimeInfo(0x400); if the host returns one, +0x1e5c00 = 60.0 / tempo(+0x20) * ftol(sr+.5) (double), else it keeps
  its last value. Harness: env OAT_BPM; test: CASE.bpm sidecar (ref/p4/sync, tools/refgen/mksync.py, all 15 sync units).
- Global LFO ctors (manager) draw r0, r1 each from the process rand(): in a fresh process the first 4 calls (seed 1, before the
  harness hook is reset) — matters only for free-running (mode 2) random shapes.
### Voice (Voice_render_BIG 1005d560), order
1. XY-depth factor (M1/M2 target 28 with last chunk's scaled M values +0x2a2c/+0x2a30, CC target 28): product of depthFactor, X/Y *= f, clamp +-2.
   depthFactor(d, v): d>0: k=10^(-3d), (1-k)v+k ; else k=10^(3d), (1-v)(1-k)+k. Matrix slots are always iterated slot-major (slot 0 of every source, then slot 1...).
2. Env speeds (XY 28..31 / CC 29..32 -> amp, filter, mod, pitch), 80-bit sums, 2^(2s), 1 if 0.
3. Voice M envs (+0x2990/+0x29b0, blocks 0x2450/0x24b0) processBlock(n, mod speed); velo sens 0x2510/0x2514 (pow(vel,2s) / vel*s+1); XY/CC 26/27: *= (v*d+1).
4. LFO depth (M 20/21, CC 10/11; 2^(3s)) and speed (M 18/19, CC 8/9; 2^(2s)).
5. Per-note LFOs (mode 0): n1 = ftol((L2->1 * prevLfo2 * depth2 * 3 + speed1) * n + .5); n2 = ftol((depth1 * L1->2 * lfo1 * 3 + speed2) * n + .5).
   Pitch amount = p^4 * 24; XY target 10/11 sums scale pitch (O^(2s) when both per note, O^(4s) otherwise — quirk) and pan/value (2^(4s)).
   pitch arg += (2 lfo - 1) * amount, pan arg += (2 lfo - 1) * pan * k. +0x2a00 = lfo2 (after k), then lfo *= depth.
6. Amp env runs (speed amp * keytrack); if it finished, the voice returns before rendering anything.
7. Matrix (M1, M2, X, Y, CC1..6 per slot). M2 target 29 (unison detune) uses M1's depth and value (bug).
8. M = O^((depth1*pitch1 + depth2*pitch2 + C)/12) * pitch env; osc 1 pitch * P1 factor; osc 2 exponent float(P2/12) + transpose;
   noise exponent PN + transpose, noise amp AN, reso NR; PW ints added (2^32 units), PWM rate: mod>0 ? (16-r)mod+r : (mod+1)r.
   Pan += depth1*pan1 + depth2*pan2 + panMod. Filter mix target m (clamped +-1): m>0 ? mix+(1-mix)m : (m+1)mix.
9. Filter (FUN_10007450 args buf, CC*, cutMod C1/C2, R, lfo1, lfo2, n, keyFreq, vel, M, at, X, Y, envSpeed):
   envmod e = 0x20e8 + XY/CC target 4 (clamped +-1); cutoff exponent ((lfo2*L2c + lfo1*L1c + Xsum*X + Ysum*Y + CCsum)*4 + 2 split) + e*env*8;
   reso r = (lfo2*L2r + lfo1*L1r)(1-reso) + reso, then each term t (X sum*X, float(Y sum*Y), CC sum, matrix R) adds t>0 ? (1-reso)t : t*reso.
### Manager (RenderVoices_block 1000c2e0)
- No voices: both global LFOs tick with raw n, X, Y. Otherwise: XY-depth factor (global M values), global M envs (speed: float
  accumulator XY 30 / CC 31; depth XY/CC 26/27; no velocity) -> +0x598/+0x59c; LFO speeds (M 18/19, CC 8/9); global LFO 1, 2 ticks
  (same n' formulas, no depth); +0x594 = lfo2. Mode > 0: pitch arg = amount(O^(4s) scaled) * bip, pan arg, value *= k (targets 10/11).
- pitch = bend + XY*d*24 + (2cc-1)*d*24 (target 5); pan = same without 24 (target 6); PW array targets 12..17 ([0],[3] -> ftol(x*2^32+.5)).
- Note-on (1000bc95): global M envs retrigger unless a key-down voice exists in voice mode 2; global LFO k reset if mode < 2.
  Release path (1000ddf4): no key-down voice left -> global M envs release. stopAll zeroes +0x594/598/59c and resets them.
- Voice note-on: M envs follow filter 1's retrigger rule; LFO retrigger 0x2278 -> both voice LFOs reset (3 draws each).
### MIDI CC / XY sources (Render)
- 0xb0 cc>0: raw[cc] = value/127 (plugin +0x2293ac + 4cc). Per chunk: X, Y (program 0x23a0/0x23a4) and the 6 CC sources (number at 0x276c+0x24k)
  smoothed with the pressure coefficient (1 - p^n for a remainder chunk of n); X/Y snap at host block start within 0.001.
  The smoothed X/Y (+0x229370 / +0x229374) start at 0 when the plugin is created and glide to the program values.
- X CC / Y CC (0x23c8 / 0x23ec, 100507be): a matching controller sets param 196 / 197 = 2 * value/127 - 1 (program X / Y).
- XY variation (radius +0x1e5788 = 0x23f0, rate +0x1e578c = 0x23f4 Hz): Catmull-Rom spline through random points
  (r = sqrt(rand 2^-15) radius, angle = rand pi 2^-14; x = cos, y = sin), phase +0x2293a0 starts at 1, a new point when >= 1
  (2 main-stream draws, at chunk start), phase += rate/sr * n. X/Y handed to the manager = smoothed + spline.
- Order per chunk: queued MIDI events are dispatched at the end of the previous chunk (1000e430), i.e. before the spline draw
  and smoothing of the next one — matters for rand order when a note starts in a chunk where the spline wraps.
- The manager's XY-depth factor (target 28, global M values) scales only its own X/Y; voices get the raw pad and apply theirs.

## Phase 5 — effects (engine/src/effects.*; test: voices mix into the host block, then Effects::process)
Render chain per host block (100694b6): voices -> [global distortion 1002e820 if mode 0/3 and a voice sounded] -> FX1 chorus
(+0x1e7010, if 0x1e5530) -> FX2 delay (+0x227144) -> FX3 reverb (+0x227190) -> EQ output stage (+0x229300, always) ->
output gain (+0x1e55d0 = program 0x2238); no signal after the EQ -> block zeroed. Each stage takes/returns "signal"
(manager: true if a voice rendered, 1000da2a). Output gain is NOT per voice (moved out of Voice::render).
Precision: the envelope's per-sample stages now use 80-bit expressions as in 100050c0 (was SSE float): nearly every suite
is now exactly 0 error. Remaining 1-ulp residuals (-131..-142 dB): hard sync (hs_*, u_sync, uni3_sync), amp keytrack
(p2/ampkt), restrike (a_restrike_vs, r_restrike, a_poly_stack_sus), f2_release.
Envelope: hold length = ftol(holdSamples * speed) (10005383); multipliers use 80-bit pow.
### EQ (100061a0) — DONE, ref/p5/eq 10, bit-exact
5 bands (0x2400 freq, 0x2414 gain dB, 0x2428 slope/Q, 0x243c type 0 off/1 peak/2 low shelf/3 high shelf), RBJ biquads with
x87 intermediates (see Eq::process), w = 2 pi f / sr clamped to 0.98 pi, TDF-II float state; a denormal offset 1e-15 (sign
flipped per block) is added to L and subtracted from R. Skips when !signal and the 0.05 s tail ran out.
### Chorus FX1 (10002a60) — DONE, ref/p5/chorus 18, bit-exact
Tables: 3 LFO shapes (32769: (1+sin 2pi x)/2, sin((x^16+x) pi/2), (1+sin 2pi(x+0.7 sin 2pi x))/2), tanh table 4097
(_CItanh((i/2048-1)*8)) used as a 10*tanh(x/10) feedback clip. Modes 1-3: N voices with phase offsets 2^32 (j/2N)^2,
delay = d0 + shape * range, linear-interp 32768 ring buffers, out = (sum/sqrt N - in) mix + in, feedback fb^3 through a
DC blocker (0.999 / 0.998). Mode 4: per-voice random-walk delays (15.17 fixed) bouncing between delay and delay+depth,
new rand() step at each bounce; increments re-rolled (rand) when the speed changes and when the phase accumulator wraps.
rand(): the chorus reset draws 64 (4 per voice) — the plugin resets it twice before oathost resets the hook (ctor with
the Init program): the test emulates that with draws 64..127 of seed 1 and Init's chorus params.
### Delay FX2 (10004560) — DONE, ref/p5/delay 15, bit-exact
Lengths L/R = param * unit (0 ms, 1 cs, 2 s, 3..14 quarter * {.2, 1/6, .25, .4, 1/3, .5, .8, 2/3, 1, 1.6, 4/3, 2}),
optionally floor(x+.5) first ("quantize"), ftol(+.5), clamped 2..1323000; a buffer is reallocated and zeroed when its length
changes. Equal lengths -> R read pointer follows L. Per sample: read (reverse 2 = windowed read at len-1-rp, window
1-((cos(k pi/512)+1)/2)^32 over the cycle, before feedback; reverse 1 = only the output reads reversed), one-pole LP
(a = ((sin w + cos w) - 1)/cos w/2, w = 2 pi (x^3 10980 + 20)/sr) then HP, +1e-15 each, feedback through a rotation matrix
(angle smoothed linearly over the block when it changes; cos/sin times fb L/R) with input pan gains 2-2p / 2p, written via
the 10*tanh(x/10) table clip (+1e-15); out = dry*in + wet*delayed. Silent after len L + len R samples of < 1e-9 output.
### Reverb FX3 (1002ccb0) — DONE, ref/p5/reverb 11, bit-exact
8-line FDN. S = float(sr*size*0.001); line j length ftol(S*k_j), k = {1.03,.92,.73,.638,1.0689,.883,.747,.677}, fraction f
clamped .1..1.1 -> first-order allpass (1-f)/(1+f) (lines + coefs re-made only when |S - S_prev| > 0.1). Per line: read,
one-pole LP (dullness: w = 2 pi (x*16980+20)/sr, clamp .99 pi) and HP (brightness: x^3*10980+20), allpass, gain
10^(-3 len/(sr*decay)) (1 if decay >= 30). Feedback matrix 4x4 from 3 angles (setup 1002d851, c1 = cos a1 kept 80-bit) applied
per half (lines 0-3 -> 4 sums, lines 4-7 -> 4 sums, ER-mixed input added to sums 0 / 6), then the 8 sums pairwise rotated by
the output angle (+/-1e-15) into the lines. Wet L/R = sum of allpass outputs of lines 0-3 / 4-7. Early reflections: 1024
ring buffers, 8 taps per side (4 tap sets chosen by sr: <46050, <68100, <92100, else), gains fixed, mixed with (1-er) * in.
Predelay ring sr*0.5+4.5: pd > 0.1 delays the wet, pd < -0.1 the dry. Denormal +-1e-12 flipped per block (reset value).
Reset clears silent (the reverb runs from the first block); silent after |pd|*sr*0.001 + 4*len4 quiet samples.
Precision: many partial sums live on the x87 stack (see Reverb::process; accumulator for line-4..7 sum 2 is rounded at line 5).
### Distortion (1002e820) — DONE, ref/p5/dist 51, bit-exact
Args (buf, cc[6], X, Y, n, global). Limit mod m = float(((sum X-depths * X + sum Y-depths * Y) + sum CC-depth*cc) * 30) over
XY/CC slots with target 7; lim = limit - m; pre = 10^((pregain - lim) * 0.05), post = 10^((lim + postgain + m) * 0.05)
(post = 1 for the per-voice call in mode 3); both ramp linearly over the block from the previous values (first call: jump).
Oversampling P = 1/2/4/8: input * pre * P into a 32-ring at stride P; P phases of 32/P taps (tables per sample rate set,
engine/src/dist_tables.h), clip, 32-tap decimation FIR over the clipped 32-ring, * post. Clips: 1 hard (|1+x|-|x-1|)/2,
2 tanh table (x in -8..8, 128/unit), 3 sin(2 pi x) table (2048-periodic, floor = trunc - (x<0)), 4 Gompertz-like table
2 exp(-exp((2-u)/ln2) ln2) - 1, u = clamp(x,-2,14)+2. Tables built in 1002e690 (K = float(ln 2)).
Precision: the global (stereo, interleaved) variant rounds R's FIR sums to float before the clip (L stays 80-bit); 1x:
types 1/3 round R's input, 2/4 R's clip output; types 2-4 at 1x multiply L by the unrounded 80-bit post ramp (fst).
Global: before FX1 when a voice sounded and mode is 0 or 3 (X/Y = smoothed + variation, cc = plugin +0x2295ac).
Per voice (objects voice +0x2540 / +0x2758, built with the voice, never reset; mono calls for L and, stereo voices, R):
 mode 2/3: before the filters, x *= env * velocity gain (80-bit smoothed gain) then distort; output stage skips env/gain.
 mode 1: after the filters the same amp stage (F double 1: (m F2 + (1-m) F1) * env * float gain), then distort.
 Then (modes 1-3) samples with amp env < 1/16 are faded x * env * 16 (only if some sample in the chunk is below), pan.
 F double 1 + stereo voice + mode 2/3 + env < 1/16: the original writes R 64 frames ahead (+0x200) and fades a stale R slot;
 this runs off the manager's buffer and page-faults (verified: oathost crashes) -> the port writes R to its own slot.
Side fix: the no-distortion output of F double 0/2 uses the 80-bit smoothed velocity gain for L / mono (10063b08); this
made a_restrike_vs and r_restrike exact.

## Phase 6 — arpeggiator — DONE (ref/p6/arp 31: 30 exact, u_qfrac -147 dB)
Engine: `engine/src/notehandler.*` = note handler object (plugin +0x1e5c10), state kept in the original int layout:
+0 previous step value, +4 restart / +5 force flags (force is only set by GUI code: never in audio), +8/+0xc direction /
previous direction, +0x10 phase (double), +0x18 step index, +0x1c current note id, +0x20/+0x24 key index / previous,
held keys (sorted by note, max 128): +0x28 detune, +0x228 vel, +0x428 note, +0x630 per-key note slot, +0x834 timestamp;
+0x628/+0x62c global note slot / previous, +0x830 "last step played a note", +0xa34 timestamp counter, +0xa38 count,
+0xa48 queue 32 x {note, detune, vel, offset} (note -1 = free; insert takes the first slot with note < 1, sic, else the
one with the smallest offset). Insert shifts only note/vel/timestamp (not detune / per-key slot) and bumps the key
indices at or after the position; removal decrements them (also when the removed key is the last and current).
- processEvents: offset 0 -> FUN_1000df20 at once, else queued. AdvanceEvents_block(n) runs after every voice chunk:
  queue offsets -= n, due events fire in slot order (each restarts the scan), then (arp on) one clock tick.
- Note ids: key + 0x100 * slot for the shifted "note k" voices; FUN_1000dd90 pitch uses id & 0xff + detune (the shift),
  note-off releases every voice whose low byte matches; bc20 compares the full id (re-strike), its 4th arg is unused.
- Arp off: key-off re-trigger (FUN_1000e210) as before. Arp modes 1-3: keys only enter the held list (no voice), the
  clock plays them; key-off does nothing to voices. Modes 4/5: key-on plays at once while the pattern is on a note
  step, key-off releases at once.
- Clock: len = step (0x2288; quantize: 3s < 2 -> 1/ftol(1/s + .5) else ftol(s + .5)) * unit (0 sr*.001, 1 sr*.01,
  2 sr, 3..17 spq * {.1, 1/12, .125, .2, 1/6, .25, .4, 1/3, .5, .8, 2/3, 1, 1.6, 4/3, 2}), min 1. phase += n (80-bit,
  stored double); a step when phase >= len (phase -= ftol(phase/len)*len). First key down (count becomes 1): next tick
  steps at once with direction 0, phase 0, step 0. Step index wraps past the pattern length (0x22cc) or 15.
- Step actions (value of 0x228c + 4*step): see notehandler.h. 0 releases the current note (current id kept, so the next
  step re-triggers it). Random ones draw rand() (main stream): 5/6 one draw, 8/9 only when direction is 0, 15
  ftol(r * (count-1) * 2^-15 + .5).
- Then mode 3 plays the key and all enabled slots; modes 1/2 add one slot (rotation per key / global; step 7 stays on
  the last slot) - only if one of note slots 1-4 is on (slots 5-7 alone are ignored, sic). The previous note is
  released first unless voice mode is legato (2); the same note on consecutive note steps is not re-struck.
- Modes 4/5: rest releases all held keys; 4 plays all keys + all slots after a rest; 5 re-plays all keys at the next
  slot whenever the slot changes (or after a rest).
- With no keys a note step "plays" id -1 with the velocity of key -1 (= the last detune slot, 0): a note-off of key 255.

## Phase 7 — presets & compatibility (engine/src/preset.*, test preset_vs_dll)
- setChunk (1004f880): program chunk (isPreset 1) into the current slot, bank chunk (0) over all 64 slots; both capped
  at one record (0x2888) / one bank (0xa2210). Magic "Oatmeal." + "prgm"/"bank" (3 LE ints), version int.
  * v38: raw memcpy over the record / whole bank (a short chunk replaces only its prefix; the rest stays).
  * program v39+: MessageBox "try loading anyway?" -> raw memcpy. Other unknown versions: rejected.
  * v31..37 (per program, also inside banks; record = 16-byte tag + data prefix + 24-byte name):
    stride 0x2420/0x2428/0x2538/0x2548/0x2550/0x2870/0x2870, data words 0x8fe/0x900/0x944/0x948/0x94a/0xa12/0xa12,
    name at record+0x2408/0x2410/0x2520/0x2530/0x2538/0x2858/0x2858. Name copied, FUN_10052d70 defaults, the old
    data copied over the start of the data block (old layouts are prefixes of v38), then fix-up FUN_10052b70(version):
    for versions < 35 the mod-env targets 0x24a0[4] and 0x2500[4] are mapped old -> FourCC (0x1007dc10) -> new
    (FUN_10052860): 0-6 same, 7..20 -> 8..21 (PCH1 inserted), 21 stays; XY targets 0x23b8[4] / 0x23dc[4] through
    0x1007db40 / FUN_10052660 = identity. The record's tag is not touched. Banks shorter than 64 records of their version
    are rejected whole ("Not enough data").
  * After loading the current record is copied to the live state, user wavetables rebuilt, ln(octave) recomputed.
- getChunk (1004f740): first copies live user waves (data+0x10, +0x810), +0x1018, +0x1818 (0x800 each) and the curves
  data+0x256c / +0x266c (64 floats) back into the current record; returns the record (0x2888) or the whole bank with
  header "Oatmeal.bank" v38. Records keep their own tag (an old-version load leaves the slot's previous tag).
- FUN_10052d70 writes the whole data block except its last word (data+0x285c): an old-version load keeps the slot's
  previous value there (verified by loading over a marker-filled slot).
- data+0x2058 of every record holds a heap pointer (fresh slot i: base + i * 0x2888): garbage, ignored in comparisons.
- Fresh plugin: every slot = FUN_10052d70 defaults named "Init N" (engine: kInitProgram = ref/dsp/init_v38.omp).
- oatmealprs.dat (plugin dir) = the factory bank, a v38 bank chunk: the constructor (10047600) reads it into a pending
  buffer (FUN_10035b80, flag +0xb3) which the first process() call applies via setChunk. A host setChunk before the
  first block clears the pending flags, so a restored session never sees it (and neither does oathost).
- .fxp / .fxb in the pack: VST2 opaque chunks ('CcnK', 'FPCh' / 'FBCh', fxID 'FzOm', fxVersion 1) around the
  Oatmeal chunks: 85 fxp (all v35 programs), 40 fxb (v35 x14, v36 x4, v37 x20, v38 x2; one truncated v37 bank that
  the original rejects as too short). .oms files are skins.
- Verification: oathost `savebank FILE OUT [FILE2...]` (unwraps fxp/fxb like a host, loads in order, saves the bank);
  tools/refgen/mkpresets.py (whole pack -> ref/p7) and mksynth.py (v31-37 programs, v31/v33 banks, short v35 bank,
  short v38 program/bank, old loads over a filled slot -> ref/p7/synth). All byte-identical apart from data+0x2058.
- Writers: v38 chunks exactly as getChunk; .fxp (FPCh v1) / .fxb (FBCh v2, current program) re-load identically in
  the original. CLI: engine/build/oatpreset list FILE | convert IN OUT [PROGRAM].

## Phase 8 — plugin shell (M3: playable)
- engine/src/synth.*: Synth = bank + current program + engine, driven per host block like the tests (processEvents,
  64-sample chunks + NoteHandler::advance, effects, output gain); host blocks > 512 are split into 512s. One rand()
  stream for everything (as the original; the tests split noise/main via OAT_RANDSPLIT). Verified: oatrender (offline
  render with Synth) is identical to the DLL refs for deterministic cases (reverb/delay cases: max diff 0).
- engine/plugin/oatmeal_clap.cpp: CLAP instrument "org.oatmeal-rebuild.oatmeal": stereo out, note port (CLAP + MIDI
  dialects), param 0 = Program (text "N: name"), state = "OatC" + program + v38 bank chunk (664088 bytes), tempo from
  the transport. Factory bank: $OATMEAL_BANK or oatmealprs.dat next to the .clap; else Init bank.
- VST3: third_party/clap-wrapper (VST3 shim loading Oatmeal.clap; needs vst3sdk tag v3.8.0_build_66 — newer SDK
  heads fail to compile with the wrapper). Carla 2.5.10 (installed) has no CLAP support but finds the VST3 (synth,
  2 out, 1 MIDI in; the 2097 params are the wrapper's MIDI-CC mapping params + Program).
- engine/plugin/clap_host_test.cpp: dlopens the .clap, checks params/program text, renders notes, state save/load into
  a second instance (identical audio). engine/build_plugin.sh [install] builds both and installs to ~/.clap, ~/.vst3.
- Not yet: GUI, Windows/macOS builds.

## Phase 8 — parameter layer (setParameter / getParameter / display)
- setParameter (10048260) writes the stored field(s) into the bank record AND the live copy (+0x1e3398); handlers
  that have derived fields (envelopes via 100522a0, pitch env 165-170, octave 179 -> ln at 0x235c) write those only
  into the live copy. The engine computes derived values itself, so the port writes raw fields only.
  tools/setparam_cases.py (per-parameter asm, constants annotated) -> tools/gen_setparam.py -> engine/src/param_table.h
  (kind, offset, a, b per parameter; 19 kinds, param.h). harness "setdiff FILE PROG OUT": per parameter and value the
  object/record words setParameter changed (no writes outside record + live copy). param_vs_dll: 3 x 9,918 sets exact.
- getParameter (FUN_1004c890, reads the live copy): Ghidra C turned into C++ by tools/gen_getparam.py
  (getparam_gen.inc; constant sizes from the asm, the 4 lost _CIpow argument lists patched). 4,118 of 342,342 values
  differ by 1 ulp: exact halfway cases the original's x87 -> float rounds the other way.
- Display (getParameterDisplay 1004f5b0 -> formatter 100405f0, text after "Name:", 22 visible chars): discrete labels
  generated from the DLL (tools/gen_labels.py -> param_labels.h, 36 sets); continuous formats hand-written in
  param.cpp; some parameters are formatted from the normalised value (recomputed), most from the stored field; MSVC
  printf rounds decimal halfway cases up. 342,321 / 342,342 identical.
- Names: out/param_names.json with duplicates fixed for hosts (30 LFO 2 unit, 68 C stereo, 78/79 D reverse L/R,
  124-128 Unison voices / detune / spread / detune rand / pan rand).
- Pitch envelope derived values (found via override renders): Render recomputes them at the start of EVERY host block
  (100682f1..100683e8) — start ratio with base 2.0 (not the octave ratio: original quirk), peak/sus/release with the
  octave ratio, rates from those. The 165 handler writes an octave-ratio start ratio into 0x2310, which note-ons
  processed before the next block read (Patch::staleDerived, now also cleared right after processEvents).
- Synth::setParameter / getParameter / paramText; CLAP: ids 1..342 = parameter index + 1 (0..1, text from paramText),
  host rescan on program change / state load. oatrender takes idx=value overrides and OAT_REF=ref.wav to compare.
- ref/p8: setdiff_*.txt, sweep_init.tsv (1001 steps), render/*.args+wav (angles0 patch + overrides, OAT_BPM=120 —
  without it the harness has no tempo and synced delays differ). Generator tools/refgen/mkp8.sh.

## Phase 8 — GUI (own skin engine)
- The original's skins: .oms text (format documented in default.oms comments) + PNGs. Action names: the original's
  table FUN_100367bb (strcmp chain: 342 names = parameter index, out/action_map.json -> gui/action_names.h) and
  FUN_100365f4 (15 specials: About, EditWave1/2, EditLFO1/2, RandomPatch, Prev/NextPatch, Panic, ResetPatch,
  Save/LoadPatch, Save/LoadBank, SelectSkin); page buttons name pages. "oatmeal skins/current" holds the selected skin.
- engine/gui: image.* (libpng), skin.* (loader: sections type by type, last image/control/page list carried over),
  editor.* (renders a page into an RGB framebuffer from EditorModel; knob drag = skin multipliers % per pixel, switches
  cycle (right click back), sliders jump, wheel), window_x11.* (child window, XPutImage; pumped by the host timer).
  Data tables: user waves 0x10/0x810, LFO shapes 0x1018/0x1818 (512 floats), velocity / aftertouch curves
  0x256c / 0x266c (64 floats); XY pad = params 196/197, its CC selectors 206/215.
- Plugin: CLAP gui (X11) + timer-support; skin = $OATMEAL_SKIN, else "oatmeal skins/current" next to the .clap, else
  default.oms (build_plugin.sh install copies the skins folder). GUI edits -> mutex-guarded queue -> process()/flush:
  synth.setParameter + CLAP gesture begin/value/end output events; shadow values until applied. Prev/Next/Reset/Panic
  run on the audio thread.
- Tests: tools oatgui_render (offline PNG of a page), plugin/clap_gui_test (xvfb-run: embeds the GUI, synthetic knob
  drag -> parameter + output events, page switch, screenshots).
- GUI special dispatch: 10051cd8 switch (id+... jump table 0x10051e60): About = MessageBox(0x1008a060 text,
  0x1008a220 caption); EditWave1/2 10046f60; EditLFO1/2 10047060; RandomPatch 10017450; Prev/Next 100509e0/10050a00;
  Panic 10047c70; Reset 1002c890 (asks "Are you sure..."); Save/Load patch 100354d0/10035710 (*.omp), Save/Load bank
  10035890/10035a00 (*.omb); SelectSkin 10035e00 (writes "oatmeal skins\current", applies on the next editor open).
- RandomPatch 10017450..1002c366: one ~87 KB function; MT19937 helpers 1002c470 (double [0,1): uint * 2^-32),
  1002c590, 1002c6a0 (state 624 words, index at +0x9c0/+0x9c4); also builds random names (strings 0x82f04.. "Our",
  "Their", "Mrs.", "ied By", ...).
- Random patch port (engine/src/random_patch.*), BIT-EXACT vs the DLL (ref/p8/random: 288 records over 4 seeds incl.
  Yes-answered questions, + the 6 table helpers): the Ghidra decompilation is compiled as is (random_gen.inc,
  generated by tools/conv_random.py) inside a small emulation (MT globals, DLL image bytes random_img.h, scratch plugin
  object); hand port of the table helpers in random_helpers.inc. tools/random_fixes.py patches what the decompiler
  lost or got wrong — each kind is a trap for any Ghidra-to-C port of x87 MSVC code:
  * _CIpow / ftol / helper call arguments (x87 stack values): rewritten per site from the asm (cipow = st1^st0 as
    doubles; pow(10, r*-10*0.05) gain draws, 2^32*s+0.5 seeds, the pitch-env derived values, 21a8 cutoff cube root).
  * One stack slot ([esp+0x3c], "s3c") shared by several values that Ghidra split: noise-wave parameter, a name-word
    pointer (32-bit VA bits read back as a float!), local_964, and a write via fstp [esp+0x40] after a push. Wave 2's
    octave-noise x reads it possibly stale.
  * Plain float statements are x87 long-double chains with float constants; Ghidra's text has double literals and
    float rounding: rewritten generically (latest draw exact, earlier spilled draws rounded to float). Short
    (float10)0.1-style literals are float constants. A float-typed temp (fVar22) that is really an unrounded register.
  * Int counters typed float (local_978/980) with int bit patterns written as denormals (9.80909e-45 = 7).
  * Inlined strcpy/strcat written as src[dst - src] (breaks -O2 alias analysis) and fake stack symbols
    acStackY_V = local_200 - (V - 0x200); stack-neighbour reads (auStack_210 + 0x10 = local_200, local_930 + 0x730).
  * The name buffer is 0x200 bytes of frame (not 23) and persists: the record copies 24 bytes incl. stale tail.
  * FUN_100522a0 (envelope derived fields) ported as envDerive.
  Harness: oathost random SEED N OUT [OAT_ANSWER=6, OAT_MTLOG=file draw trace with caller RVA (+ 15890 x arg),
  OAT_STACKFILL]; random_vs_dll random REF SEED SR [v] (RVD_YES=1, OAT_MTLOG = same trace with .inc line numbers).
  * The ORIGINAL HANGS (~1 in 330 patches, e.g. seed 42 record 329, confirmed in the DLL): the noun loop near the
    end retries forever when the name is already too long for every word. The port caps it (100000 tries) and starts
    the patch over from the current MT state; every patch that the original completes is unchanged.
  Plugin: kRandomPatch generates on the main thread into the current slot (like Load patch); the rare questions are a
  blocking zenity yes/no (Dialog::askNow), modal like the original MessageBox. Seeded once from /dev/urandom.
- Table edits (waves, LFO shapes, curves) are not parameters: Synth::setTable writes bank record + live copy (user
  waves rebuild their oscillator tables); the plugin queues them to the audio thread and calls host state mark_dirty.
  Editor draws from its own edit buffer until Synth::generation() changes (program change / load).
- Dialogs: gui/dialog.* spawns zenity (else kdialog) and polls it from the CLAP timer.

## Windows build (MinGW-w64 cross compile)
- Toolchain: engine/cmake/mingw64.cmake (Fedora mingw64-gcc-c++, -libpng-static, -zlib-static, -winpthreads-static).
  MinGW, not MSVC/clang-cl: the bit-exact DSP needs 80-bit `long double`; MSVC's long double is 64-bit. Everything is
  linked statically; Oatmeal.clap imports only kernel32/user32/gdi32/comdlg32/msvcrt.
- x87 precision control: Linux threads start with 64-bit mantissa precision. A Windows host thread may use 53-bit (MSVC
  default), which would change every long-double result. `X87Extended` (src/x87.h) sets PC=extended and restores the
  host's control word in every CLAP entry point that runs synth code, the Win32 window proc and randomPatch().
- Platform layer: gui/window.h `NativeWindow` (window_x11.cpp | window_win32.cpp, a WS_CHILD window, BGRX DIB = the
  Editor's 0x00RRGGBB framebuffer, SetDIBitsToDevice); gui/dialog.h (dialog_posix.cpp zenity/kdialog |
  dialog_win32.cpp modal common dialogs + MessageBox, poll() then reports the result). Paths are UTF-8 throughout:
  openFile() (preset.h, _wfopen on Windows); skin and PNG loading go through readFile.
- Verification under Wine: `./run_tests.sh win` runs every DLL suite with the .exe tests — all identical to Linux
  (wine hides HOME: the tests take OAT_HOME). clap_host_test.exe renders a byte-identical WAV to the Linux plugin
  (needs oatmealprs.dat next to the .clap); clap_gui_test.exe drives the Win32 GUI under xvfb-run + wine (knob drag,
  page, wave drawing, context menu, random patch). The file-dialog step is skipped on Windows (modal).
- Package: `./build_plugin.sh win` -> engine/dist/Oatmeal-win64/{Oatmeal.vst3 (bundle), CLAP/..., README.txt} + .zip.

## Self-contained VST3 (both platforms)
- engine/CMakeLists.txt target oatmeal_vst3: plugin/oatmeal_clap.cpp + engine + GUI, with clap-wrapper's VST3 layer
  linked in (add_subdirectory(third_party/clap-wrapper) + target_add_vst3_wrapper) and STATICALLY_LINKED_CLAP_ENTRY=1 on
  clap-wrapper-shared-detail, so the wrapper uses this module's clap_entry: no .clap file at runtime (the old
  stand-alone shim build in third_party/clap-wrapper/build* is obsolete). Needs CMAKE_POSITION_INDEPENDENT_CODE ON
  (the wrapper's static libs go into the module) and PREFIX "" (MinGW adds lib).
- No SINGLE_PLUGIN_TUID: the VST3 class ID is derived from the CLAP id exactly as the old shim did
  (cid 8329C9156A5A5332AA4C71BC988F680D), so projects saved with the shim still find the plugin.
- Bundle: Oatmeal.vst3/Contents/{x86_64-linux/Oatmeal.so | x86_64-win/Oatmeal.vst3, Resources/{oatmealprs.dat,
  oatmeal skins}}. resourceDir() (oatmeal_clap.cpp) = module folder if it holds the bank/skins (CLAP layout), else
  ../Resources. The skin button's choice goes to a per-user file (configDir(): %APPDATA%\Oatmeal\skin,
  ~/.config/oatmeal/skin), read before "oatmeal skins/current" (the original pack's choice) — bundles in Program Files
  are read-only.
- Steinberg validator: tools/vst3validator (just the SDK with examples off; MinGW needs -municode). run_tests.sh [win]
  runs it on the bundle: 47/47 on Linux and on Windows (under Wine). clap_host_test/clap_gui_test also load the VST3
  module directly (it still exports clap_entry): render byte-identical, GUI test passes.

## macOS build (GitHub Actions; no Mac here)
- Repo: private github.com/mridlen/oatmeal-rebuild (source, ref/ without banks, assets/ = factory bank + skins;
  third_party is cloned in CI at the pinned tags). Workflow .github/workflows/macos.yml on macos-latest (Apple
  Silicon): `engine/build_plugin.sh mac` (universal arm64+x86_64, everything incl. tests; bundles ad-hoc signed —
  arm64 refuses unsigned code), validator build, then run_tests.sh twice: native arm64 and OAT_RUN="arch -x86_64"
  (the Intel slice under Rosetta). Artifacts: Oatmeal-macos.zip, test logs, GUI screenshots.
- Apple Silicon has no 80-bit long double (long double == double, no x87). Simulated on Linux (sources with long
  double -> double, OAT_NO_X87): 24/27 voice suites still bit-exact; chorus worst -129.9 dB, delay -194.8 dB, dist
  -248.3 dB; random patch 2/40 + 2/200 records differ (different but valid patches). So arm64 just uses double.
  Apple's libm may round differently from glibc in the last bit; the CI runs show the real numbers.
- Platform layer: gui/window_cocoa.mm (NSView subclass created at runtime under a per-module name, so a CLAP and a VST3
  copy in one host never share an ObjC class; flipped; CGImage of the xRGB framebuffer; Cmd = Ctrl, ctrl-click =
  right click; trackpad scroll accumulated 16 pt per step), gui/dialog_cocoa.mm (modal NSOpenPanel / NSSavePanel /
  NSAlert). libpng v1.6.44 built from source (FetchContent, no SIMD) — macOS ships zlib only. Settings:
  ~/Library/Application Support/Oatmeal/skin. CLAP is a bundle (Oatmeal.clap/Contents/{MacOS,Resources}).
- clap_gui_test on macOS: plugin/clap_gui_host_cocoa.mm (NSWindow host, events sent straight to the view,
  screenshots via cacheDisplayInRect). The stand-in dialog step is Linux only (modal dialogs elsewhere).
- run_tests.sh is now location independent (ROOT from the script; OAT_ROOT for voice_vs_dll), OAT_NOBUILD=1,
  OAT_RUN prefix, OAT_SHOTS; macOS bash 3.2 compatible.
- CI result (run 47657686203, macos-latest arm64 runner): both slices pass every DSP / preset / parameter / render
  suite (arm64 render diffs exactly as the Linux double simulation predicted: fx 9.09e-13, rest as x87), plugin
  render + state round trip, Cocoa GUI test (screenshots identical in look to Linux/Windows), validator 47/47 on both.
  Random patch: arm64 38/40, 35/40, 8/8, 191/200 records exact; x86_64 under Rosetta 40/40, 36/40, 8/8, 199/200
  (Apple libm / Rosetta x87 differ slightly from the DLL's CRT) — informational, generated patches stay valid.
- Gotcha: macOS `tr` aborts on non-UTF-8 bytes (patch names) -> test wrappers use tr only for Wine (LC_ALL=C).
- Package: CI artifact Oatmeal-macos.zip (Oatmeal.vst3 + Oatmeal.clap bundles, ad-hoc signed, README with the
  quarantine command; not notarized — that needs a paid Apple Developer ID).

## Full-pack A/B (tools/fullab)
- Every program of oatmealprs.dat + the 35 banks + 2 .omp of the pack (2242) rendered with phrase.evt (single notes at
  3 velocities, a low note, a held chord with mod wheel 0->127->0 and pitch bend, a high note, overlapping notes, 2 s
  tail) by the DLL (oat.sh render, OAT_BPM=120, OAT_RAND=1) and by oatrender (OAT_RAND=1), compared sample by sample.
  `run.sh OUTDIR [JOBS]` (8 in parallel, ~8 min) -> results.tsv; `summary.py results.tsv [-v]`; `cluster.py` lists the
  parameter values that separate differing from matching presets; `diffinfo.py REF NEW` level envelope / 1/3-octave
  spectrum; renders differing by more than -90 dB are kept (oatrender OAT_KEEP).
- Unseeded, nearly every preset differs (the rand() stream state); seeded both use the harness's stream. oatrender in
  OAT_RAND mode emulates the harness's pre-render calls: the stream is at draw 65 when the harness's setProgram runs
  (draws 1..64 went to the suspend inside setChunk), bank files load before setProgram, program files after it.
- Found and fixed (all regression suites still pass):
  1. setProgram (10047840) suspends first (10047b80) with the outgoing program live, also for the same program:
     notes off, effects reset (chorus random walk drawn with the OLD program's delay range, 64 draws), pressure / bend
     / pedal / CC sources / XY variation cleared, smoothed X/Y jump to the old program's X/Y and glide to the new
     ones. Loading a chunk no longer resets X/Y (it was set to 0). The plugin only calls setProgram for a changed
     Program value (hosts repeat automation; a suspend stops notes).
  2. The suspend's chorus reset (10002810) does not store the chorus speed (only 100027e0 does): with an unchanged
     speed the increments are not re-rolled at the next block.
  3. A NEW voice always resets its two LFOs (1006401d jumps to the reset at 10064093); LFO retrigger (0x2278) only
     decides for a re-struck voice. Audible in normal use: with retrigger off the rebuild's LFOs never restarted.
- Second round (the presets that still differed in level / spectrum), all fixed:
  4. Note-off level (Envelope::shaped): the decay smoothstep is evaluated in 80-bit (as 100050c0); in float it
     cancels badly when the breakpoint is close to 1 (core_oatmeal_01_32:22, then amplified by resonant noise).
  5. Envelope coefficients (FUN_100522a0): x87 throughout, sr as an integer operand, sample counts stored as float,
     exponents 1/n and -3/n extended, 80-bit pow, rounded once (was float/double steps).
  6. Oscillator pitch-mod step (FUN_10010650): target = _ftol (64-bit, low 32 bits: wraps for huge multipliers), and
     (target - extra) is a 32-bit difference before the idiv (sub/cdq/idiv). Mattered for osc 2 transposed +48 st with
     a pitch envelope (Four_Coverta_Meet:14).
  7. Wavetable index above 0x800000 (FUN_10010060): 257 - 256/(inc*2^-23) in extended precision before _ftol.
  8. The coefficient update works in place on the live program's envelope block, so an M env sustain > 0.998 is
     read back as 1.0 by the mod matrix's (m - sustain) pitch / cutoff targets (Four_Coverta_Meet:63, 24 st).
- Result (2242): bit-exact 588, <= -120 dB 1257, -120..-90 dB 312, -90..-60 dB 74, > -60 dB 9, silent 2 (error
  energy relative to the reference). None of the 83 above -90 dB differs in level envelope (mean > 0.1 dB) or
  1/3-octave spectrum (> 0.5 dB): all are small sample offsets that FM / hard sync / high resonance enlarge.
- Other sample rates (OAT_SR=48000 / 96000 in one.sh and oatrender): only fix needed was the envelope's 0.5 ms
  smoothing coefficient, which must be 1 - 10^(-1/(sr*0.0005)) in extended precision (in double it differs from 48k on).
  48k: bit-exact 1194, <= -120 dB 664, -120..-90 290, -90..-60 84, > -60 8. 96k: 1214 / 637 / 273 / 109 / 7.
  No level / spectrum difference at either rate. (96k factory 1, -62 dB: Global transpose -48 + pitch bend, not chased.)
- Known small residuals (not chased): a global free LFO at minimum speed with 24 st pitch depth (-90 dB on Init);
  M1 attack into an osc pitch target at high notes (Third_Raieck:49, -83 dB); XY driven by a MIDI CC (~1e-4 after
  the CC step).

## CPU (2026-12-06)
- Stress test: 12-note chord held 4 s + 32 fast notes, 9 s of audio; render-loop time (OAT_TIME=1 in oathost and
  oatrender), same core, Ryzen 5 2500U (2017 laptop).
- Profile (eu-stack sampling; gprof misses libm): about half the time was glibc powl, mostly EnvelopeSettings::update
  (per envelope, voice and block) plus per-block pow in filter / distortion / pitch env / voice. Fix, bit-identical:
  EnvelopeSettings::update memoised (64 slots per thread), and powc() (x87.h) = std::pow on two long doubles with a
  512-slot per-thread memo, used in the hot files (static_assert: long double operands only).
- -msse3 on x86-64 (option OAT_SSE3): fisttp instead of fnstcw/fldcw around each truncation; ~3 %.
- Result, every 10th preset (225): rebuild/original CPU 0.68 overall (median 0.67, p90 0.93, worst 1.85 on a light
  preset); heaviest rebuild preset 20 % of one core under the stress test. Full pack unchanged (588 bit-exact).

## Release naming / packaging (2026-12-06)
- Name: Oatmeal64 by Fuzzpilz (CLAP name "Oatmeal64", vendor "Fuzzpilz"); files Oatmeal64.{clap,vst3,component}.
  The CLAP id (org.oatmeal-rebuild.oatmeal) and so the VST3 class id are unchanged: saved projects still load.
- AUv2 (macOS): clap-wrapper target_add_auv2_wrapper, explicit config aumu / Oatm / Fzpz; auval in macOS CI.
- build_plugin.sh linux|win|mac -> dist/Oatmeal64-*.zip: plugins, "Oatmeal Manual" (the original oatmeal.html +
  images, from assets/oatmeal manual; the build fails without it), Banks (pack collection + BLANK.omb), README.txt.
