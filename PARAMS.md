# Oatmeal parameter map (v38 program layout)

Offsets are relative to the start of program data (right after the 16-byte `Oatmeal.prgm` tag).
In .omb/.omp files v36/v37 the data block is 0x2848 bytes, then a 24-byte name. v38 adds 24 bytes (0x2848-0x285f) before the name.
Range = min/max of the raw stored value across all 2114 programs in the pack. Formula = getParameter normalisation to 0..1 (v = stored value).
Other blocks: 4 x 512-float tables at +0x10, +0x810, +0x1018, +0x1818 (drawn waveforms); 2 x 64-float tables at +0x256c, +0x266c.

| # | Name | Type | Offset | Range | Normalise |
|---|---|---|---|---|---|
| 0 | 1 Waveform | int | 0x2104 | 0 … 5 | `v * 0.200000003` |
| 1 | 1 Amp | float | 0x212c | 0 … 31.6228 | `dB-curve(v)` |
| 2 | 1 Afterpitch | float | 0x210c | -32.3505 … 24 | `(v * 0.020833334 + 1.0) * 0.5` |
| 3 | 1 Pulsewidth | uint | 0x2114 | 0 … 4.29437e+09 | `uint * pow(2.0, -32.0) (= v / 2^32)` |
| 4 | 1 PWM rate | float | 0x2124 | 0 … 7.32139 | `v * 0.0625` |
| 5 | 1 PWM depth | float | 0x211c | -1 … 1 | `(v + 1.0) * 0.5 ` |
| 6 | 2 Waveform | int | 0x2108 | 0 … 5 | `v * 0.200000003` |
| 7 | 2 Amp | float | 0x2130 | 0 … 31.6228 | `dB-curve(v)` |
| 8 | 2 Afterpitch | float | 0x2110 | -43.002 … 0 | `(v * 0.020833334 + 1.0) * 0.5` |
| 9 | 2 Pulsewidth | uint | 0x2118 | 0 … 3.8717e+09 | `uint * pow(2.0, -32.0) (= v / 2^32)` |
| 10 | 2 PWM rate | float | 0x2128 | 0 … 6.96274 | `v * 0.0625` |
| 11 | 2 PWM depth | float | 0x2120 | -1 … 1 | `(v + 1.0) * 0.5 ` |
| 12 | Transpose | float | 0x2134 | -4 … 4 | `(v * 0.25 + 1.0) * 0.5` |
| 13 | Detune | float | 0x2138 | -22.3891 … 23.264 | `(v * 0.0199999996 + 1.0) * 0.5` |
| 14 | Osc aftertouch | float | 0x213c | -18.3023 … 60 | `(v/60+1)/2` |
| 15 | N amp | float | 0x2140 | 0 … 31.6228 | `dB-curve(v)` |
| 16 | N aftertouch | float | 0x2144 | -60 … 35.374 | `(v/60+1)/2` |
| 17 | N resonance | float | 0x214c | 0 … 1 | `v` |
| 18 | N transpose | float | 0x2148 | -48 … 48 | `(v * 0.020833334 + 1.0) * 0.5` |
| 19 | LFO 1 unit | int | 0x2150 | 0 … 17 | `v * 0.0588235296` |
| 20 | LFO 1 shape | int | 0x2154 | 0 … 6 | `v * 0.166666672` |
| 21 | LFO 1 speed | float | 0x215c | 0.25 … 256 | `speed-curve(v)` |
| 22 | LFO 1 quantize | int | 0x2520 | 0 … 1 | `v` |
| 23 | LFO 1 mode | int | 0x2158 | 0 … 2 | `v * 0.5` |
| 24 | LFO 1 cut 1 | float | 0x2160 | -1 … 1 | `(v + 1.0) * 0.5 ` |
| 25 | LFO 1 cut 2 | float | 0x2164 | -0.999962 … 1 | `(v + 1.0) * 0.5 ` |
| 26 | LFO 1 res | float | 0x2168 | 0 … 0.966399 | `v` |
| 27 | LFO 1 pitch | float | 0x216c | 0 … 1 | `v` |
| 28 | LFO 1 pan | float | 0x23f8 | 0 … 1 | `v` |
| 29 | LFO 1 2 | float | 0x2170 | 0 … 1 | `v` |
| 30 | LFO 1 unit | int | 0x2174 | 1 … 17 | `v * 0.0588235296` |
| 31 | LFO 2 shape | int | 0x2178 | 0 … 6 | `v * 0.166666672` |
| 32 | LFO 2 speed | float | 0x2180 | 0.25 … 256 | `LAB_1004cb29: fVar3 = fVar1 if (1.0 < fVar3) { ((fVar3 - 1.0) * 0.00392156886 + 0.5) * 0.6` |
| 33 | LFO 2 quantize | int | 0x2524 | 0 … 1 | `v` |
| 34 | LFO 2 mode | int | 0x217c | 0 … 2 | `v * 0.5` |
| 35 | LFO 2 cut 1 | float | 0x2184 | -1 … 1 | `(v + 1.0) * 0.5 ` |
| 36 | LFO 2 cut 2 | float | 0x2188 | -0.643933 … 1 | `(v + 1.0) * 0.5 ` |
| 37 | LFO 2 res | float | 0x218c | 0 … 1 | `v` |
| 38 | LFO 2 pitch | float | 0x2190 | 0 … 1 | `v` |
| 39 | LFO 2 pan | float | 0x23fc | 0 … 0.934977 | `v` |
| 40 | LFO 2 1 | float | 0x2194 | 0 … 1 | `v` |
| 41 | Filter | uint | 0x20dc | 0 … 13 | `(v & 0xffff) * 0.0666666701` |
| 42 | Filter 2 | short | 0x20de | 0 … 0 | `(int)v * 0.0666666701` |
| 43 | Cutoff | float | 0x20e0 | 0 … 1 | `v` |
| 44 | Resonance | float | 0x20e4 | 0 … 1 | `v` |
| 45 | F attack | float | 0x2060 | 0.2 … 7830.39 | `SQRT((v - 0.200000003) * 0.000100001998)` |
| 46 | F hold | float | 0x2064 | 0 … 9999.83 | `SQRT(v * 9.99999975e-05)` |
| 47 | F decay 1 | float | 0x2068 | 10 … 20000 | `SQRT((v - 10.0) * 5.00250135e-05)` |
| 48 | F breakpoint | float | 0x2088 | 0 … 1 | `break` |
| 49 | F decay 2 | float | 0x206c | 10 … 20000 | `SQRT((v - 10.0) * 5.00250135e-05)` |
| 50 | F sustain | float | 0x2090 | 0 … 1 | `break` |
| 51 | F release | float | 0x2070 | 10 … 20000 | `SQRT((v - 10.0) * 5.00250135e-05)` |
| 52 | F keytrack | float | 0x20ec | -2 … 2 | `(v * 0.5 + 1.0) * 0.5` |
| 53 | F double | int | 0x2100 | 0 … 1 | `v * 0.5` |
| 54 | F mix | float | 0x20f8 | 0 … 1 | `v` |
| 55 | F split | float | 0x20f0 | 0 … 1 | `v` |
| 56 | F envspeed | float | 0x20f4 | 0.2 … 8.77761 | `if (v < 1.0) { (1.0 / v - 1.0) * 0.125 - 0.5 } 0.5 - (v - 1.0) * 0.125 ` |
| 57 | F envmod | float | 0x20e8 | -1 … 1 | `(v + 1.0) * 0.5 ` |
| 58 | F env velo sens | float | 0x2518 | -1 … 1 | `(v + 1.0) * 0.5 ` |
| 59 | F aftertouch | float | 0x20fc | -48 … 48 | `(v * 0.020833334 + 1.0) * 0.5` |
| 60 | Attack | float | 0x201c | 0.2 … 8965.83 | `SQRT((v - 0.200000003) * 0.000100001998)` |
| 61 | Hold | float | 0x2020 | 0 … 10000 | `SQRT(v * 9.99999975e-05)` |
| 62 | Decay 1 | float | 0x2024 | 10 … 20000 | `SQRT((v - 10.0) * 5.00250135e-05)` |
| 63 | Breakpoint | float | 0x2044 | 0 … 1 | `break` |
| 64 | Decay 2 | float | 0x2028 | 10 … 20000 | `SQRT((v - 10.0) * 5.00250135e-05)` |
| 65 | Sustain | float | 0x204c | 0 … 1 | `break` |
| 66 | Release | float | 0x202c | 10 … 14848.5 | `SQRT((v - 10.0) * 5.00250135e-05)` |
| 67 | Chorus | int | 0x2198 | 0 … 4 | `v * 0.25` |
| 68 | Chorus | int | 0x219c | 0 … 2 | `v * 0.5` |
| 69 | C voices | int | 0x21a0 | 1 … 16 | `(v + -1) * 0.0666666701` |
| 70 | C speed | float | 0x21a4 | 0.001 … 4 | `SQRT((v - 0.00100000005) * 0.250062525)` |
| 71 | C delay | float | 0x21a8 | 0.1 … 61.5467 | `(v - 0.100000001) * 0.0100100096 ` |
| 72 | C depth | float | 0x21ac | 0.1 … 100 | `(v - 0.100000001) * 0.0100100096 ` |
| 73 | C feedback | float | 0x21b4 | -0.718727 … 0.886599 | `(v + 1.0) * 0.5 ` |
| 74 | C mix | float | 0x21b0 | 0 … 1 | `v` |
| 75 | Delay | int | 0x21b8 | 0 … 1 | `v` |
| 76 | D unit | int | 0x21bc | 0 … 13 | `v * 0.0714285746` |
| 77 | D quantize | int | 0x21c0 | 0 … 1 | `v` |
| 78 | D reverse | int | 0x21c4 | 0 … 2 | `v * 0.5` |
| 79 | D reverse | int | 0x21c8 | 0 … 2 | `v * 0.5` |
| 80 | D length L | float | 0x21d4 | 1 … 71.6333 | `(v - 1.0) * 0.0101010101 ` |
| 81 | D length R | float | 0x21dc | 1 … 76.1902 | `(v - 1.0) * 0.0101010101 ` |
| 82 | D feedbk L | float | 0x21d8 | -1.0627 … 1.12658 | `(v + 2.0) * 0.25 ` |
| 83 | D feedbk R | float | 0x21e0 | -1.4535 … 1.40093 | `(v + 2.0) * 0.25 ` |
| 84 | D input pan | float | 0x21cc | 0 … 1 | `v` |
| 85 | D rotation | float | 0x21d0 | -3.14059 … 3.14159 | `(v / 3.14159274 + 1.0) * 0.5` |
| 86 | D lowpass | float | 0x21e4 | 0.0266043 … 1 | `v` |
| 87 | D highpass | float | 0x21e8 | 0 … 0.850088 | `v` |
| 88 | D dry out | float | 0x21ec | 0 … 31.6228 | `dB-curve(v)` |
| 89 | D wet out | float | 0x21f0 | 0 … 31.6228 | `dB-curve(v)` |
| 90 | Reverb | int | 0x21f4 | 0 … 1 | `v` |
| 91 | R size | float | 0x21f8 | 10 … 250 | `pow((v - 10) * 0.004166666666666667, 0.3333333333333333)` |
| 92 | R length | float | 0x21fc | 0.10113 … 120 | `if (30.0 <= v) { 1.0 } SQRT((v - 0.100000001) * 0.0334448181)` |
| 93 | R dullness | float | 0x2200 | 0 … 1 | `v` |
| 94 | R brightness | float | 0x2204 | 0 … 1 | `v` |
| 95 | R dry out | float | 0x2208 | 0 … 15.8401 | `dB-curve(v)` |
| 96 | R wet out | float | 0x220c | 0 … 17.8279 | `dB-curve(v)` |
| 97 | R 1 | float | 0x2210 | -3.14159 … 3.14159 | `(v / 3.14159274 + 1.0) * 0.5` |
| 98 | R 2 | float | 0x2214 | -3.14159 … 3.14159 | `(v / 3.14159274 + 1.0) * 0.5` |
| 99 | R 3 | float | 0x2218 | -3.14159 … 3.14159 | `(v / 3.14159274 + 1.0) * 0.5` |
| 100 | R rotation | float | 0x221c | -3.00588 … 3.14159 | `(v / 3.14159274 + 1.0) * 0.5` |
| 101 | R predelay | float | 0x2220 | -500 … 500 | `(v * 0.00200000009 + 1.0) * 0.5` |
| 102 | R early mix | float | 0x2224 | 0 … 1 | `v` |
| 103 | Voice mode | int | 0x2228 | 0 … 2 | `v * 0.5` |
| 104 | Max polyphony | int | 0x222c | 1 … 32 | `(v + -1) * 0.0322580636` |
| 105 | Glide | float | 0x2230 | 0 … 500 | `SQRT(v * 0.00200000009)` |
| 106 | Glide mode | int | 0x2234 | 0 … 5 | `v * 0.166666672` |
| 107 | Output gain | float | 0x2238 | 0.00451656 … 11.5845 | `LAB_1004d25b: fVar2 = 0.0 if ((NAN(fVar3) \|\| NAN(fVar2)) \|\| fVar3 < fVar2 == (fVar3 == fVa` |
| 108 | Velocity sensitivity | float | 0x223c | -0.4329 … 1 | `(v + 1.0) * 0.5 ` |
| 109 | Aftertouch mode | int | 0x2240 | 0 … 2 | `v * 0.5` |
| 110 | Frequency pan | float | 0x2244 | -0.692575 … 0.509255 | `(v + 1.0) * 0.5 ` |
| 111 | Frequency env | float | 0x2248 | -0.945739 … 0.837816 | `(v + 1.0) * 0.5 ` |
| 112 | Random pan | float | 0x224c | 0 … 1 | `v` |
| 113 | Random amp | float | 0x2250 | 0 … 3.07328 | `SQRT(v * 0.0500000007)` |
| 114 | Random freq | float | 0x2254 | 0 … 1053.04 | `SQRT(v * 0.000833333354)` |
| 115 | Osc phase | float | 0x2258 | 0 … 0.9936 | `v` |
| 116 | Osc phase rand | float | 0x225c | 0 … 1 | `v` |
| 117 | Osc retrigger | int | 0x2260 | 0 … 1 | `v` |
| 118 | PWM phase | float | 0x2264 | 0 … 1 | `v` |
| 119 | PWM phase rand | float | 0x2268 | 0 … 1 | `v` |
| 120 | PWM retrigger | int | 0x226c | 0 … 1 | `v` |
| 121 | LFO phase | float | 0x2270 | 0 … 1 | `v` |
| 122 | LFO phase rand | float | 0x2274 | 0 … 1 | `v` |
| 123 | LFO retrigger | int | 0x2278 | 0 … 1 | `v` |
| 124 | (unused) | int | 0x2848 | 1 … 16 | `(v + -1) * 0.0666666701` |
| 125 | (unused) | float | 0x284c | 1 … 39.0804 | `SQRT(v * 0.000208333338)` |
| 126 | (unused) | float | 0x2850 | 0.25 … 0.317352 | `v` |
| 127 | (unused) | float | 0x2854 | 0 … 0 | `v` |
| 128 | (unused) | float | 0x2858 | 0 … 0 | `v` |
| 129 | Arp mode | int | 0x227c | 0 … 5 | `v * 0.200000003` |
| 130 | Arp unit | int | 0x2280 | 0 … 17 | `v * 0.0588235296` |
| 131 | Arp quantize | int | 0x2284 | 0 … 1 | `v` |
| 132 | Arp step | float | 0x2288 | 0.125 … 32 | `if (1.0 <= fVar3) { (fVar3 - 1.0) * 0.0241935477 + 0.25 } if (0.0 < fVar3) { (1.0 - (1.0 /` |
| 133 | Arp step 1 | int | 0x228c | 0 … 15 | `v * 0.0666666701` |
| 134 | Arp step 2 | int | 0x2290 | 0 … 15 | `v * 0.0666666701` |
| 135 | Arp step 3 | int | 0x2294 | 0 … 15 | `v * 0.0666666701` |
| 136 | Arp step 4 | int | 0x2298 | 0 … 15 | `v * 0.0666666701` |
| 137 | Arp step 5 | int | 0x229c | 0 … 15 | `v * 0.0666666701` |
| 138 | Arp step 6 | int | 0x22a0 | 0 … 15 | `v * 0.0666666701` |
| 139 | Arp step 7 | int | 0x22a4 | 0 … 15 | `v * 0.0666666701` |
| 140 | Arp step 8 | int | 0x22a8 | 0 … 15 | `v * 0.0666666701` |
| 141 | Arp step 9 | int | 0x22ac | 0 … 15 | `v * 0.0666666701` |
| 142 | Arp step 10 | int | 0x22b0 | 0 … 15 | `v * 0.0666666701` |
| 143 | Arp step 11 | int | 0x22b4 | 0 … 15 | `v * 0.0666666701` |
| 144 | Arp step 12 | int | 0x22b8 | 0 … 15 | `v * 0.0666666701` |
| 145 | Arp step 13 | int | 0x22bc | 0 … 15 | `v * 0.0666666701` |
| 146 | Arp step 14 | int | 0x22c0 | 0 … 15 | `v * 0.0666666701` |
| 147 | Arp step 15 | int | 0x22c4 | 0 … 15 | `v * 0.0666666701` |
| 148 | Arp step 16 | int | 0x22c8 | 0 … 8 | `v * 0.0666666701` |
| 149 | Arp pattern length | int | 0x22cc | 0 … 15 | `v * 0.0666666701` |
| 150 | Arp note 1 on | int | 0x22d0 | 0 … 1 | `v` |
| 151 | Arp note 2 on | int | 0x22d4 | 0 … 1 | `v` |
| 152 | Arp note 3 on | int | 0x22d8 | 0 … 1 | `v` |
| 153 | Arp note 4 on | int | 0x22dc | 0 … 1 | `v` |
| 154 | Arp note 5 on | int | 0x22e0 | 0 … 1 | `v` |
| 155 | Arp note 6 on | int | 0x22e4 | 0 … 1 | `v` |
| 156 | Arp note 7 on | int | 0x22e8 | 0 … 1 | `v` |
| 157 | Arp note 1 shift | float | 0x22ec | -27.0205 … 28 | `(v * 0.027777778 + 1.0) * 0.5` |
| 158 | Arp note 2 shift | float | 0x22f0 | -24.0305 … 36 | `(v * 0.027777778 + 1.0) * 0.5` |
| 159 | Arp note 3 shift | float | 0x22f4 | -24.0549 … 27.0422 | `(v * 0.027777778 + 1.0) * 0.5` |
| 160 | Arp note 4 shift | float | 0x22f8 | -28.0179 … 23.9959 | `(v * 0.027777778 + 1.0) * 0.5` |
| 161 | Arp note 5 shift | float | 0x22fc | -24.498 … 24.234 | `(v * 0.027777778 + 1.0) * 0.5` |
| 162 | Arp note 6 shift | float | 0x2300 | -18.0002 … 25.2168 | `(v * 0.027777778 + 1.0) * 0.5` |
| 163 | Arp note 7 shift | float | 0x2304 | -20.0002 … 36 | `(v * 0.027777778 + 1.0) * 0.5` |
| 164 | P env on | int | 0x2308 | 0 … 1 | `v` |
| 165 | P start | float | 0x230c | -48 … 48 | `(v * 0.020833334 + 1.0) * 0.5` |
| 166 | P attack | float | 0x2314 | 0.2 … 10000 | `SQRT((v - 0.200000003) * 0.000100001998)` |
| 167 | P peak | float | 0x231c | -46.686 … 48 | `(v * 0.020833334 + 1.0) * 0.5` |
| 168 | P decay | float | 0x2324 | 10 … 20000 | `SQRT((v - 10.0) * 5.00250135e-05)` |
| 169 | P sustain | float | 0x232c | -48 … 48 | `(v * 0.020833334 + 1.0) * 0.5` |
| 170 | P release | float | 0x2334 | -48 … 48 | `(v * 0.020833334 + 1.0) * 0.5` |
| 171 | P env velo sens | float | 0x251c | -0.108063 … 1 | `(v + 1.0) * 0.5 ` |
| 172 | Dist type | int | 0x233c | 0 … 4 | `v * 0.25` |
| 173 | Dist mode | int | 0x2340 | 0 … 3 | `v * 0.333333343` |
| 174 | Dist limit | float | 0x2344 | -28.0792 … 30 | `(v * 0.0333333351 + 1.0) * 0.5` |
| 175 | Dist pregain | float | 0x2348 | -59.895 … 60 | `(v/60+1)/2` |
| 176 | Dist postgain | float | 0x234c | -32.508 … 48.909 | `(v/60+1)/2` |
| 177 | Dist oversample | int | 0x2350 | 0 … 3 | `v * 0.333333343` |
| 178 | Tune main | float | 0x2354 | 372.488 … 479.022 | `((v - 440.0) * 0.0125000002 + 1.0) * 0.5` |
| 179 | Octave | float | 0x2358 | 1.22307 … 5 | `(v - 1.0) * 0.25 ` |
| 180 | Cut reference | float | 0x2360 | -24 … 23.9916 | `goto LAB_1004d502` |
| 181 | Pan reference | float | 0x2364 | -10.2072 … 10.5905 | `LAB_1004d502: (fVar1 * 0.0416666679 + 1.0) * 0.5` |
| 182 | Tune C | float | 0x2368 | -20.3467 … 0 | `(v * 0.00499999989 + 1.0) * 0.5` |
| 183 | Tune C#/Db | float | 0x236c | -200 … 12.9267 | `(v * 0.00499999989 + 1.0) * 0.5` |
| 184 | Tune D | float | 0x2370 | -65.6133 … 5.23996 | `(v * 0.00499999989 + 1.0) * 0.5` |
| 185 | Tune D#/Eb | float | 0x2374 | 0 … 16.3801 | `(v * 0.00499999989 + 1.0) * 0.5` |
| 186 | Tune E | float | 0x2378 | -105.233 … 0 | `(v * 0.00499999989 + 1.0) * 0.5` |
| 187 | Tune F | float | 0x237c | -200 … 0 | `(v * 0.00499999989 + 1.0) * 0.5` |
| 188 | Tune F#/Gb | float | 0x2380 | -11.2 … 115.5 | `(v * 0.00499999989 + 1.0) * 0.5` |
| 189 | Tune G | float | 0x2384 | 0 … 16.8467 | `(v * 0.00499999989 + 1.0) * 0.5` |
| 190 | Tune G#/Ab | float | 0x2388 | 0 … 14.7934 | `(v * 0.00499999989 + 1.0) * 0.5` |
| 191 | Tune A | float | 0x238c | -100.987 … 0 | `(v * 0.00499999989 + 1.0) * 0.5` |
| 192 | Tune A#/Bb | float | 0x2390 | -200 … 18.5267 | `(v * 0.00499999989 + 1.0) * 0.5` |
| 193 | Tune B | float | 0x2394 | -15.0733 … 100.94 | `(v * 0.00499999989 + 1.0) * 0.5` |
| 194 | Bend range | float | 0x2398 | 0.688633 … 24 | `SQRT(v * 0.0416666679)` |
| 195 | Global transpose | float | 0x239c | -4 … 4 | `(v * 0.25 + 1.0) * 0.5` |
| 196 | X | float | 0x23a0 | -1 … 1 | `(v + 1.0) * 0.5 ` |
| 197 | Y | float | 0x23a4 | -1 … 1 | `(v + 1.0) * 0.5 ` |
| 198 | X depth 1 | float | 0x23a8 | -1 … 1 | `(v + 1.0) * 0.5` |
| 199 | X depth 2 | float | 0x23ac | -1 … 1 | `(v + 1.0) * 0.5` |
| 200 | X depth 3 | float | 0x23b0 | -0.994078 … 1 | `(v + 1.0) * 0.5` |
| 201 | X depth 4 | float | 0x23b4 | -0.577899 … 0.976403 | `(v + 1.0) * 0.5` |
| 202 | X target 1 | int | 0x23b8 | 0 … 30 | `v * 0.0303030312` |
| 203 | X target 2 | int | 0x23bc | 0 … 31 | `v * 0.0303030312` |
| 204 | X target 3 | int | 0x23c0 | 0 … 31 | `v * 0.0303030312` |
| 205 | X target 4 | int | 0x23c4 | 0 … 30 | `v * 0.0303030312` |
| 206 | X CC | int | 0x23c8 | 0 … 96 | `v * 0.00787401572` |
| 207 | Y depth 1 | float | 0x23cc | -1 … 1 | `(v + 1.0) * 0.5` |
| 208 | Y depth 2 | float | 0x23d0 | -1 … 1 | `(v + 1.0) * 0.5` |
| 209 | Y depth 3 | float | 0x23d4 | -0.983755 … 1 | `(v + 1.0) * 0.5` |
| 210 | Y depth 4 | float | 0x23d8 | -0.779362 … 1 | `(v + 1.0) * 0.5` |
| 211 | Y target 1 | int | 0x23dc | 0 … 31 | `v * 0.0303030312` |
| 212 | Y target 2 | int | 0x23e0 | 0 … 31 | `v * 0.0303030312` |
| 213 | Y target 3 | int | 0x23e4 | 0 … 31 | `v * 0.0303030312` |
| 214 | Y target 4 | int | 0x23e8 | 0 … 31 | `v * 0.0303030312` |
| 215 | Y CC | int | 0x23ec | 0 … 81 | `v * 0.00787401572` |
| 216 | XY var radius | float | 0x23f0 | 0 … 1 | `v` |
| 217 | XY var rate | float | 0x23f4 | 0 … 16 | `v * 0.0625` |
| 218 | EQ 1 freq | float | 0x2400 | 15 … 17563.6 | `pow((v - 15) * 5.0037528146109585e-05, 0.3333333333333333)` |
| 219 | EQ 2 freq | float | 0x2404 | 15 … 20000 | `pow((v - 15) * 5.0037528146109585e-05, 0.3333333333333333)` |
| 220 | EQ 3 freq | float | 0x2408 | 15 … 20000 | `pow((v - 15) * 5.0037528146109585e-05, 0.3333333333333333)` |
| 221 | EQ 4 freq | float | 0x240c | 15 … 14589.2 | `pow((v - 15) * 5.0037528146109585e-05, 0.3333333333333333)` |
| 222 | EQ 5 freq | float | 0x2410 | 15 … 15375.9 | `pow((v - 15) * 5.0037528146109585e-05, 0.3333333333333333)` |
| 223 | EQ 1 amp | float | 0x2414 | -60 … 48.7406 | `LAB_1004d626: (fVar3 * 0.0166666675 + 1.0) * 0.5` |
| 224 | EQ 2 amp | float | 0x2418 | -60 … 36.7258 | `LAB_1004d626: (fVar3 * 0.0166666675 + 1.0) * 0.5` |
| 225 | EQ 3 amp | float | 0x241c | -59.997 … 51.12 | `LAB_1004d626: (fVar3 * 0.0166666675 + 1.0) * 0.5` |
| 226 | EQ 4 amp | float | 0x2420 | -59.9993 … 45.7845 | `LAB_1004d626: (fVar3 * 0.0166666675 + 1.0) * 0.5` |
| 227 | EQ 5 amp | float | 0x2424 | -46.2504 … 47.4437 | `LAB_1004d626: (fVar3 * 0.0166666675 + 1.0) * 0.5` |
| 228 | EQ 1 slope | float | 0x2428 | 0.0625 … 16 | `if (1.0 < fVar3) { (fVar3 - 1.0) * 0.0333333351 + 0.5 } if (fVar3 < 1.0) { 0.5 - (1.0 / fV` |
| 229 | EQ 2 slope | float | 0x242c | 0.0625 … 11.227 | `if (1.0 < fVar3) { (fVar3 - 1.0) * 0.0333333351 + 0.5 } if (fVar3 < 1.0) { 0.5 - (1.0 / fV` |
| 230 | EQ 3 slope | float | 0x2430 | 0.0625 … 14.7648 | `if (1.0 < fVar3) { (fVar3 - 1.0) * 0.0333333351 + 0.5 } if (fVar3 < 1.0) { 0.5 - (1.0 / fV` |
| 231 | EQ 4 slope | float | 0x2434 | 0.0637755 … 9.08976 | `if (1.0 < fVar3) { (fVar3 - 1.0) * 0.0333333351 + 0.5 } if (fVar3 < 1.0) { 0.5 - (1.0 / fV` |
| 232 | EQ 5 slope | float | 0x2438 | 0.0625 … 11.2397 | `if (1.0 < fVar3) { (fVar3 - 1.0) * 0.0333333351 + 0.5 } if (fVar3 < 1.0) { 0.5 - (1.0 / fV` |
| 233 | EQ 1 type | int | 0x243c | 0 … 3 | `v * 0.333333343` |
| 234 | EQ 2 type | int | 0x2440 | 0 … 3 | `v * 0.333333343` |
| 235 | EQ 3 type | int | 0x2444 | 0 … 3 | `v * 0.333333343` |
| 236 | EQ 4 type | int | 0x2448 | 0 … 3 | `v * 0.333333343` |
| 237 | EQ 5 type | int | 0x244c | 0 … 3 | `v * 0.333333343` |
| 238 | M1 attack | float | 0x2454 | 0.2 … 9999.83 | `SQRT((v - 0.200000003) * 0.000100001998)` |
| 239 | M1 hold | float | 0x2458 | 0 … 5421.82 | `SQRT(v * 9.99999975e-05)` |
| 240 | M1 decay 1 | float | 0x245c | 10 … 20000 | `SQRT((v - 10.0) * 5.00250135e-05)` |
| 241 | M1 breakpoint | float | 0x247c | 0 … 1 | `break` |
| 242 | M1 decay 2 | float | 0x2460 | 10 … 20000 | `SQRT((v - 10.0) * 5.00250135e-05)` |
| 243 | M1 sustain | float | 0x2484 | 0 … 1 | `break` |
| 244 | M1 release | float | 0x2464 | 10 … 20000 | `SQRT((v - 10.0) * 5.00250135e-05)` |
| 245 | M1 velo sens | float | 0x2510 | -1 … 1 | `(v + 1.0) * 0.5 ` |
| 246 | M1 depth 1 | float | 0x2490 | -1 … 1 | `(v + 1.0) * 0.5` |
| 247 | M1 depth 2 | float | 0x2494 | -1 … 1 | `(v + 1.0) * 0.5` |
| 248 | M1 depth 3 | float | 0x2498 | -1 … 1 | `(v + 1.0) * 0.5` |
| 249 | M1 depth 4 | float | 0x249c | -1 … 1 | `(v + 1.0) * 0.5` |
| 250 | M1 target 1 | int | 0x24a0 | 0 … 28 | `v * 0.0333333351` |
| 251 | M1 target 2 | int | 0x24a4 | 0 … 28 | `v * 0.0333333351` |
| 252 | M1 target 3 | int | 0x24a8 | 0 … 28 | `v * 0.0333333351` |
| 253 | M1 target 4 | int | 0x24ac | 0 … 28 | `v * 0.0333333351` |
| 254 | M2 attack | float | 0x24b4 | 0.2 … 9033.74 | `SQRT((v - 0.200000003) * 0.000100001998)` |
| 255 | M2 hold | float | 0x24b8 | 0 … 4982.75 | `SQRT(v * 9.99999975e-05)` |
| 256 | M2 decay 1 | float | 0x24bc | 10 … 19999.7 | `SQRT((v - 10.0) * 5.00250135e-05)` |
| 257 | M2 breakpoint | float | 0x24dc | 0 … 1 | `break` |
| 258 | M2 decay 2 | float | 0x24c0 | 10 … 19984.5 | `SQRT((v - 10.0) * 5.00250135e-05)` |
| 259 | M2 sustain | float | 0x24e4 | 0 … 1 | `break` |
| 260 | M2 release | float | 0x24c4 | 10 … 20000 | `SQRT((v - 10.0) * 5.00250135e-05)` |
| 261 | M2 velo sens | float | 0x2514 | -1 … 1 | `(v + 1.0) * 0.5 ` |
| 262 | M2 depth 1 | float | 0x24f0 | -1 … 1 | `(v + 1.0) * 0.5` |
| 263 | M2 depth 2 | float | 0x24f4 | -1 … 1 | `(v + 1.0) * 0.5` |
| 264 | M2 depth 3 | float | 0x24f8 | -1 … 1 | `(v + 1.0) * 0.5` |
| 265 | M2 depth 4 | float | 0x24fc | -1 … 1 | `(v + 1.0) * 0.5` |
| 266 | M2 target 1 | int | 0x2500 | 0 … 28 | `v * 0.0333333351` |
| 267 | M2 target 2 | int | 0x2504 | 0 … 28 | `v * 0.0333333351` |
| 268 | M2 target 3 | int | 0x2508 | 0 … 28 | `v * 0.0333333351` |
| 269 | M2 target 4 | int | 0x250c | 0 … 28 | `v * 0.0333333351` |
| 270 | MIDI channel 1 | int | 0x2528 | 1 … 1 | `v` |
| 271 | MIDI channel 2 | int | 0x252c | 1 … 1 | `v` |
| 272 | MIDI channel 3 | int | 0x2530 | 1 … 1 | `v` |
| 273 | MIDI channel 4 | int | 0x2534 | 1 … 1 | `v` |
| 274 | MIDI channel 5 | int | 0x2538 | 1 … 1 | `v` |
| 275 | MIDI channel 6 | int | 0x253c | 1 … 1 | `v` |
| 276 | MIDI channel 7 | int | 0x2540 | 1 … 1 | `v` |
| 277 | MIDI channel 8 | int | 0x2544 | 1 … 1 | `v` |
| 278 | MIDI channel 9 | int | 0x2548 | 1 … 1 | `v` |
| 279 | MIDI channel 10 | int | 0x254c | 1 … 1 | `v` |
| 280 | MIDI channel 11 | int | 0x2550 | 1 … 1 | `v` |
| 281 | MIDI channel 12 | int | 0x2554 | 1 … 1 | `v` |
| 282 | MIDI channel 13 | int | 0x2558 | 1 … 1 | `v` |
| 283 | MIDI channel 14 | int | 0x255c | 1 … 1 | `v` |
| 284 | MIDI channel 15 | int | 0x2560 | 1 … 1 | `v` |
| 285 | MIDI channel 16 | int | 0x2564 | 1 … 1 | `v` |
| 286 | Sustain pedal | int | 0x2568 | 1 … 1 | `v` |
| 287 | CC 1 | int | 0x276c | 0 … 1 | `v * 0.00787401572` |
| 288 | CC 1 depth 1 | float | 0x2770 | -1 … 1 | `(v + 1.0) * 0.5` |
| 289 | CC 1 depth 2 | float | 0x2774 | -1 … 1 | `(v + 1.0) * 0.5` |
| 290 | CC 1 depth 3 | float | 0x2778 | -0.812875 … 1 | `(v + 1.0) * 0.5` |
| 291 | CC 1 depth 4 | float | 0x277c | 0 … 1 | `(v + 1.0) * 0.5` |
| 292 | CC 1 target 1 | int | 0x2780 | 0 … 32 | `v * 0.0294117648` |
| 293 | CC 1 target 2 | int | 0x2784 | 0 … 30 | `v * 0.0294117648` |
| 294 | CC 1 target 3 | int | 0x2788 | 0 … 29 | `v * 0.0294117648` |
| 295 | CC 1 target 4 | int | 0x278c | 0 … 30 | `v * 0.0294117648` |
| 296 | CC 2 | int | 0x2790 | 0 … 0 | `v * 0.00787401572` |
| 297 | CC 2 depth 1 | float | 0x2794 | 0 … 0 | `(v + 1.0) * 0.5` |
| 298 | CC 2 depth 2 | float | 0x2798 | 0 … 0 | `(v + 1.0) * 0.5` |
| 299 | CC 2 depth 3 | float | 0x279c | 0 … 0 | `(v + 1.0) * 0.5` |
| 300 | CC 2 depth 4 | float | 0x27a0 | 0 … 0 | `(v + 1.0) * 0.5` |
| 301 | CC 2 target 1 | int | 0x27a4 | 0 … 0 | `v * 0.0294117648` |
| 302 | CC 2 target 2 | int | 0x27a8 | 0 … 0 | `v * 0.0294117648` |
| 303 | CC 2 target 3 | int | 0x27ac | 0 … 0 | `v * 0.0294117648` |
| 304 | CC 2 target 4 | int | 0x27b0 | 0 … 0 | `v * 0.0294117648` |
| 305 | CC 3 | int | 0x27b4 | 0 … 0 | `v * 0.00787401572` |
| 306 | CC 3 depth 1 | float | 0x27b8 | 0 … 0 | `(v + 1.0) * 0.5` |
| 307 | CC 3 depth 2 | float | 0x27bc | 0 … 0 | `(v + 1.0) * 0.5` |
| 308 | CC 3 depth 3 | float | 0x27c0 | 0 … 0 | `(v + 1.0) * 0.5` |
| 309 | CC 3 depth 4 | float | 0x27c4 | 0 … 0 | `(v + 1.0) * 0.5` |
| 310 | CC 3 target 1 | int | 0x27c8 | 0 … 0 | `v * 0.0294117648` |
| 311 | CC 3 target 2 | int | 0x27cc | 0 … 0 | `v * 0.0294117648` |
| 312 | CC 3 target 3 | int | 0x27d0 | 0 … 0 | `v * 0.0294117648` |
| 313 | CC 3 target 4 | int | 0x27d4 | 0 … 0 | `v * 0.0294117648` |
| 314 | CC 4 | int | 0x27d8 | 0 … 0 | `v * 0.00787401572` |
| 315 | CC 4 depth 1 | float | 0x27dc | 0 … 0 | `(v + 1.0) * 0.5` |
| 316 | CC 4 depth 2 | float | 0x27e0 | 0 … 0 | `(v + 1.0) * 0.5` |
| 317 | CC 4 depth 3 | float | 0x27e4 | 0 … 0 | `(v + 1.0) * 0.5` |
| 318 | CC 4 depth 4 | float | 0x27e8 | 0 … 0 | `(v + 1.0) * 0.5` |
| 319 | CC 4 target 1 | int | 0x27ec | 0 … 0 | `v * 0.0294117648` |
| 320 | CC 4 target 2 | int | 0x27f0 | 0 … 0 | `v * 0.0294117648` |
| 321 | CC 4 target 3 | int | 0x27f4 | 0 … 0 | `v * 0.0294117648` |
| 322 | CC 4 target 4 | int | 0x27f8 | 0 … 0 | `v * 0.0294117648` |
| 323 | CC 5 | int | 0x27fc | 0 … 0 | `v * 0.00787401572` |
| 324 | CC 5 depth 1 | float | 0x2800 | 0 … 0 | `(v + 1.0) * 0.5` |
| 325 | CC 5 depth 2 | float | 0x2804 | 0 … 0 | `(v + 1.0) * 0.5` |
| 326 | CC 5 depth 3 | float | 0x2808 | 0 … 0 | `(v + 1.0) * 0.5` |
| 327 | CC 5 depth 4 | float | 0x280c | 0 … 0 | `(v + 1.0) * 0.5` |
| 328 | CC 5 target 1 | int | 0x2810 | 0 … 0 | `v * 0.0294117648` |
| 329 | CC 5 target 2 | int | 0x2814 | 0 … 0 | `v * 0.0294117648` |
| 330 | CC 5 target 3 | int | 0x2818 | 0 … 0 | `v * 0.0294117648` |
| 331 | CC 5 target 4 | int | 0x281c | 0 … 0 | `v * 0.0294117648` |
| 332 | CC 6 | int | 0x2820 | 0 … 0 | `v * 0.00787401572` |
| 333 | CC 6 depth 1 | float | 0x2824 | 0 … 0 | `(v + 1.0) * 0.5` |
| 334 | CC 6 depth 2 | float | 0x2828 | 0 … 0 | `(v + 1.0) * 0.5` |
| 335 | CC 6 depth 3 | float | 0x282c | 0 … 0 | `(v + 1.0) * 0.5` |
| 336 | CC 6 depth 4 | float | 0x2830 | 0 … 0 | `(v + 1.0) * 0.5` |
| 337 | CC 6 target 1 | int | 0x2834 | 0 … 0 | `v * 0.0294117648` |
| 338 | CC 6 target 2 | int | 0x2838 | 0 … 0 | `v * 0.0294117648` |
| 339 | CC 6 target 3 | int | 0x283c | 0 … 0 | `v * 0.0294117648` |
| 340 | CC 6 target 4 | int | 0x2840 | 0 … 0 | `v * 0.0294117648` |
| 341 | Osc mix | int | 0x2844 | 0 … 2 | `v * 0.5 } if (fVar3 != 0.0) { fVar3 = log2(fVar3) 0.3010299956639812 * fVar3 * 0.333333343` |
