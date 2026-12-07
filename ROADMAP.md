# Oatmeal 64-bit rebuild — roadmap

Goal: a native 64-bit (and later multi-platform) re-implementation of Fuzzpilz's Oatmeal VSTi that sounds the
same as the original 32-bit Oatmeal.dll and loads all existing banks/presets. Method: understand each part of the
original in Ghidra, port it to clean C++ in `engine/`, and prove it against renders from the original DLL running
under Wine (`oat.sh`). "Matches" below means a sample-level comparison of -90 dB or better unless stated.

Status key: ✅ done · 🔶 in progress / partial · ⬜ not started.  Size: S (one session), M (2-3), L (4+).
Parameter numbers (#) refer to `PARAMS.md` / `PARAM_DISPLAY.md`.

---

## Phase 0 — Tooling & groundwork ✅
| | Item | Notes |
|---|---|---|
| ✅ | Ghidra project, headless scripts, function naming | `project/`, `scripts/`, `run.sh` |
| ✅ | Plugin structure: entry, vtable, render loop, 64-sample blocks | `NOTES.md` step 1 |
| ✅ | Parameter map: 342 names, offsets, types, normalisation | `PARAMS.md`, `out/param_map.json`; 586,945 values cross-checked |
| ✅ | Preset decoder for v36-v38 `.omb`/`.omp` | `tools/omdecode.py` |
| ✅ | Wine harness: info / params / sweep / render / savechunk / dumpmem | `harness/oathost.cpp`, `oat.sh`; bit-exact renders |
| ✅ | Display values for every parameter | `PARAM_DISPLAY.md` |
| ✅ S | Harness: host tempo (needed for any tempo-synced test) | env OAT_BPM -> audioMasterGetTime (the original reads only the tempo, flag 0x400); ref/p4/sync, p8/render |
| ✅ S | Harness: pitch bend, CC, channel/poly aftertouch, sustain pedal events | raw MIDI lines (`m TIME STATUS D1 D2`), any channel |
| ✅ S | Harness: other sample rates (48k, 96k) in regression runs | full pack at 48k / 96k: 53-54 % bit-exact, 99.6 % within -60 dB, no level/spectrum difference |

## Phase 1 — Sound sources ✅ (size: L)
| | Item | Params | Notes |
|---|---|---|---|
| ✅ | Wavetables: sine, sqrt-saw, triangle, mip sets + selection | — | bit-exact / 1 ulp |
| ✅ | Oscillator core: phase, interpolation, pulse = saw - saw | #0, #3, #6, #9 | -123..-129 dB |
| ✅ | Osc level / afterpitch / transpose / detune / osc mix balance | #1, #2, #7, #8, #12, #13, #341 | ref/p1/pitch, after |
| ✅ | PWM (rate, depth, phase, phase random, retrigger) | #4, #5, #10, #11, #118-120 | bit-exact |
| ✅ | User waveforms (drawn 512-point tables, FFT mip build) | #0/#6 = 4, 5 | FFTReal port, bit-exact |
| ✅ | Osc mix modes: hardsync, FM (1→2) | #341 | bit-exact |
| ✅ | Noise generator (amp, transpose, resonance, aftertouch) | #15-18 | bit-exact |
| ✅ | Unison (voices, detune, spread + params 124-128) | #124-128 | incl. random R/P |
| ✅ | Glide (7 modes) | #105, #106 | bit-exact |
| ✅ | Pitch envelope | #164-171 | bit-exact |
| ✅ | Randomisation: phase, pan, amp, freq | #112-116 | bit-exact: main rand() order reproduced |
| ✅ | Tuning: main tune, octave, per-note tuning, global transpose, bend range | #178-179, #182-195 | incl. pitch bend |

## Phase 2 — Voice architecture ✅ (size: M)
| | Item | Params | Notes |
|---|---|---|---|
| ✅ | Amp envelope (all stages, release, retrigger) | #60-66 | -122..-131 dB |
| ✅ | Velocity sensitivity, output gain | #107, #108 | measured; code path not yet traced |
| ✅ | Voice allocation: polyphony limit, stealing, voice modes (mono/poly/legato), re-strike, held-key stack | #103, #104 | `engine/src/voicemanager.*`; ref/p2/alloc 17 cases. The 4 ms fade (envelope Fade state) is only used by the filter/mod envelopes → phases 3/4 |
| ✅ | Frequency pan, frequency env, random pan → stereo voice output | #110-112 | |
| ✅ | Aftertouch modes (channel / polyphonic) | #109, #14, #16 | |
| ✅ | MIDI channel filter, sustain pedal, all notes off (CC 123-127) | #270-286 | ref/p2/midi 15 cases; pedal = amp release 128x slower |
| ✅ | Amp envelope speed follows envelope key tracking ("Frequency env") | #111 | ref/p2/ampkt 3 cases (was missing) |
| ✅ | Global LFO / mod-env resets at note-on (FUN_10005f80 x2, FUN_100093a0 when LFO mode < 2) | #19-40 | done in phase 4 |

## Phase 3 — Filters ✅ (size: L) — biggest single contributor to the sound
| | Item | Params | Notes |
|---|---|---|---|
| ✅ | 15 filter types (1/2/4-pole LP/HP, BP wide/narrow, 4P BP, notch, nonlinear 2P/4P LP, phasers 4/12/36) | #41, #43, #44 | FUN_10007450; ref/p3/filter 50 cases |
| ✅ | Filter 2, double mode, split, mix | #42, #53-55 | ref/p3/double 20 cases; mix ramp from mod matrix untested until phase 4 |
| ✅ | Filter envelope (block-rate FUN_10005a00), env speed (F2 env = F1 x speed), env mod, velocity, aftertouch | #45-52, #56-59 | |
| ✅ | Keytracking, cut reference, octave / tune | #52, #178-180 | ln(octave) recomputed per host block |
| ✅ | Host-block chunking (64-sample chunks, remainder <= 96) | — | was only visible in the last partial host block |
| ➡️ | "Global filter mode" — not a filter: it is the distortion mode menu (moved to phase 5) | — | |

## Phase 4 — Modulation ✅ (size: L) — 115 cases bit-exact (ref/p4/lfo 51, ref/p4/matrix 44, ref/p4/sync 20)
| | Item | Params | Notes |
|---|---|---|---|
| ✅ | LFO 1/2: 7 shapes, sync units, quantize, modes (per note / global reset / free), phase | #19-40, #121-123 | engine/src/lfo.*; harness tempo via OAT_BPM |
| ✅ | LFO destinations: cutoff 1/2, resonance, pitch, pan, cross-mod | #24-29, #35-40 | |
| ✅ | Mod envelopes M1/M2 (block-rate envelope `FUN_10005a00`), 4 targets each | #238-269 | |
| ✅ | Mod matrix: 34 targets (cutoff, reso, env speeds, unison…) | — | target list in `PARAM_DISPLAY.md` |
| ✅ | XY pad: X/Y, depths, targets, CC, variation radius/rate | #196-217 | target 7 (distortion) waits for phase 5 |
| ✅ | CC 1-6 → 4 targets each | #287-340 | |

## Phase 5 — Effects ✅ (size: L) — 105 cases bit-exact (ref/p5/dist 51, chorus 18, delay 15, reverb 11, eq 10)
| | Item | Params | Notes |
|---|---|---|---|
| ✅ | Distortion: 4 types; mode per voice before / after filter, double, global; limit, gains, oversampling | #172-177 | 1002e820 (1x-8x polyphase FIR); per voice in Voice::render (mode 2/3 pre-filter, 1 post-filter); XY/CC target 7. F double 1 + stereo voice + mode 2/3 crashes the original: port writes R properly |
| ✅ | Chorus: 5 modes, mono/stereo, voices, speed, delay, depth, feedback, mix | #67-74 | FX1 `FUN_10002a60` (uses rand) |
| ✅ | Delay: sync, reverse modes, L/R length & feedback, pan, rotation, LP/HP, dry/wet | #75-89 | FX2 `FUN_10004560` |
| ✅ | Reverb: size, length, dullness, brightness, R1-3, rotation, predelay, early mix | #90-102 | FX3 `FUN_1002ccb0` |
| ✅ | 5-band EQ (peak/notch, shelves) | #218-237 | output stage `FUN_100061a0` (always runs; then output gain) |

## Phase 6 — Arpeggiator ✅ (size: M) — 31 cases (ref/p6/arp; 30 bit-exact, u_qfrac -147 dB voice-start ulp)
| | Item | Params | Notes |
|---|---|---|---|
| ✅ | 5 modes, unit/sync, quantize, step length, 16-step pattern, note on/shift | #129-163 | engine/src/notehandler.* (note handler +0x1e5c10: queue, held keys, arp; steps per voice chunk) |

## Phase 7 — Presets & compatibility ✅ (size: M) — every preset file in the pack loads byte-identically to the original
| | Item | Notes |
|---|---|---|
| ✅ | v36-v38 programs and banks | engine/src/preset.* (setChunk/getChunk port) |
| ✅ | v31-v35 converters (2 banks in the pack are v35) | defaults + old prefix + target fix-up (< v35); v31-34 verified with synthetic files (ref/p7/synth) |
| ✅ | `.fxb` / `.fxp` import (125 files in the pack) | VST2 opaque chunks; 85 fxp + 14 fxb are v35 |
| ✅ | Factory bank / `oatmealprs.dat` | v38 bank, applied on the first audio block unless the host sets a chunk first |
| ✅ | Save format for the new plugin | writes v38 chunks / .omb .omp .fxb .fxp, readable by the original (round-trip checked) |
| ✅ | CLI | engine/build/oatpreset list / convert |
Tests: preset_vs_dll — ref/p7 (163 files, 4,951 programs, vs oathost savebank) and ref/p7/synth (15 cases); only the
address-dependent pointer word at data+0x2058 is masked.

## Phase 8 — Plugin shell & GUI 🔶 (size: L) — M3 reached: playable CLAP + VST3 on Linux, all 342 parameters automatable
| | Item | Notes |
|---|---|---|
| ✅ | Choose framework and formats | shell: plain CLAP (no framework) + self-contained VST3 (free-audio/clap-wrapper linked in); GUI: own skin engine (original .oms skins), software-rendered, X11 and Win32 backends |
| ✅ | Parameter layer: 342 params, same names/order/ranges/display text | engine/src/param.*: setParameter bit-exact (29,754 sets, 3 programs), getParameter (342,342 values, within 1 ulp), display text 99.99 %; renders with overrides match the DLL (ref/p8) |
| ✅ | Minimal generic-UI build, playable in a DAW | engine/src/synth.* + engine/plugin/oatmeal_clap.cpp; factory bank, program select, host state = v38 bank chunk |
| 🔶 | Real GUI (original layout; `oatmeal skins/` folder) | engine/gui: skin loader (all 36 skins load), editor (knobs, switches, sliders, buttons, page buttons, CC selectors, curves, wave/LFO views, XY pad, status bar), X11 window in the CLAP gui extension; edits -> host as gestures/values |
| ✅ | GUI: remaining actions | ✅ wave / LFO shape / curve drawing + context menu (undo, revert, copy, paste, fix, soften, presets); ✅ load/save patch & bank (zenity/kdialog, .omp/.omb/.fxp/.fxb), skin select, reset confirm, about; ✅ random patch (FUN_10017450 port, bit-exact incl. names and questions: ref/p8/random) |
| 🔶 | Builds: Linux ✅, Windows x64 ✅ (MinGW cross build, Win32 GUI; all DLL suites pass under Wine; awaiting a test on real Windows), macOS ✅ (universal arm64+x86_64, Cocoa GUI; GitHub Actions mridlen/oatmeal-rebuild: all suites pass on both slices, validator 47/47; not notarized; untested on a real Mac) | engine/build_plugin.sh [install \| win] -> self-contained Oatmeal.vst3 bundle (+ Oatmeal.clap), dist/Oatmeal-win64.zip; run_tests.sh [win] incl. Steinberg validator 47/47 |

## Phase 9 — Validation & release ⬜ (size: M, ongoing)
| | Item | Notes |
|---|---|---|
| ✅ | Full-pack A/B: render every preset (~2,200) with a fixed MIDI phrase on old and new, report per-preset difference | tools/fullab (NOTES "Full-pack A/B"): 2242 presets: 26 % bit-exact, 96.3 % within -90 dB, 99.6 % within -60 dB; none with a measurable level/spectrum difference |
| ➖ | Listening tests | dropped (decision 2026-12-06): the full-pack A/B at 44.1/48/96k shows no level or spectrum difference anywhere |
| ✅ | CPU profiling | rebuild uses 0.68x the original's CPU (225 presets, stress phrase); heaviest 20 % of one 2017 laptop core; NOTES "CPU" |
| ✅ | Audio Unit (AUv2) build for GarageBand / Logic | clap-wrapper AUv2 (aumu/Oatm/Fzpz), universal; `auval -strict` passes in macOS CI (343 parameters); real-Mac test after release |
| ✅ | Rename to **Oatmeal64 by Fuzzpilz** | plugin name / vendor / bundle names / zips; IDs unchanged |
| 🔶 | Release packaging (zips built for Linux / Windows; macOS from CI; tag 1.0 left) | per-OS zips with CLAP + VST3 (+ AU on macOS), factory bank, skins, banks pack, **the original manual (`oatmeal manual/`, required in every package)**, README with install notes + credits; tagged 1.0 on GitHub |
| ⬜ | Archival copy of the original pack | |
| ⬜ | Real-Mac testing (after release) | by friends with Macs; CI covers build + tests on arm64 and x86_64 |

---

## Milestones
| | Milestone | Needs | What you get |
|---|---|---|---|
| ✅ | **M1 – A note** | osc core ✅, amp env ✅ | single sine/saw/pulse/tri notes identical to the original |
| ✅ | **M2 – All sources** | phase 1 | every oscillator/noise/unison/glide feature |
| ✅ | **M3 – Playable plugin** | M2 + filters + minimal shell | load in a DAW, play the simpler presets (no FX/LFO) |
| ✅ | **M4 – Full voice** | modulation | most presets sound right "dry" |
| ✅ | **M5 – Complete engine** | effects + arp | every preset reproduced; full-pack A/B report |
| ⬜ | **M6 – Release** | CPU profile, AU, rename, packaging | Oatmeal64 by Fuzzpilz 1.0 |

Suggested order: finish phase 1 → filters (phase 3) → minimal plugin shell (M3, so it can be played early) →
modulation → effects → arp → presets → GUI → release. Harness additions are done just before the phase that needs them.

## Open decisions
1. Plugin framework: JUCE (most hosts/formats, GPL or paid licence) or iPlug2 (permissive licence, lighter).
2. Formats: **decided — CLAP + VST3 everywhere, AU on macOS (GarageBand / Logic).**
3. Name: **decided — "Oatmeal64 by Fuzzpilz"**, in honour of the creator; the goal is an exact 64-bit copy of Oatmeal. The original manual ships in every package.
4. GUI: recreate the original look (the pack contains skins) or a new, resizable UI.
5. Exactness target for randomised features: statistical match vs. bit-exact rand() emulation.

## Risks
- Filters and effects are the largest, most inlined code (`Voice_render_BIG` 26 KB, distortion 1002e820 27 KB);
  nonlinear filters may need careful float-order work to match.
- Tempo-synced features need host transport in the harness first.
- Some behaviour depends on rand() state; full-preset bit-exact A/B will not be possible for those presets.
