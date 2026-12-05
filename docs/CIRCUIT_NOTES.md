# Model Seventy (formerly BassVT) circuit notes: Ampeg SVT (1970s), cross-examined from three schematic sets

## Sources

| File | Content |
|---|---|
| SVT_1 p.1 | Ampeg "SVT Power Amp Schematic", dwg 591720 (5-7-74), 120/240 V |
| SVT_1 p.2 | Ampeg "SVT Pre Amp", dwg 591719 (5-7-74, revised 12-8-75 and later) |
| SVT_3 p.1 | The same 591719 drawing, a different scan (used to confirm hard-to-read values) |
| SVT_3 p.2 | Ampeg "Model SVT Power Amplifier (6550 output tubes)", dwg 05800 (10/1970) |
| SVT_2 p.1 | Joe Piazza redraw: SVT power amplifier, 1970 (6550A) |
| SVT_2 p.2 | Joe Piazza redraw: SVT pre-amp, 1972 |

## Where the documents disagree, and what the model uses

| Part | 591719 / 591720 (factory) | Piazza redraw | Used | Why |
|---|---|---|---|---|
| P.E.C. treble caps | .00047 / .0047 µF | 47 pF / 470 pF | **470 pF / 4.7 nF** | Factory values give a flat response at noon and treble +17/−16 dB at 4 kHz. The redraw's values give almost no treble range. The redraw is consistently 10× low on these caps. |
| Bright caps C1/C8 | "0047" | 470 pF | **.0047 µF** | Same factor-10 pattern as above. |
| V1, V3, V4 type | 12AX7 | 12DW7 | **revision switch** | 591719's printed voltages fit 12DW7 halves (V3a 200 V / 3.2 V; V4b cathode follower at 2.5 mA). Its parts list fits 12AX7. |
| V1b cathode R6 | 220K | 47K | **revision switch** | 47K suits a 12AU7-type follower, 220K a 12AX7 one. |
| V3a cathode R25 | 4.7K | 1.5K | **revision switch** | 1.5K is consistent with the drawing's own 200 V / 3.2 V (2.1 mA through 47K). |
| PA coupling C1/C3/C4 | "Q1" (591720); "0.1" (05800) | .1 µF | **0.1 µF** | The same draughtsman writes 0.1 as "Q1" on 591719 (C7 "0.1", C9/C10/C22 "Q1"). |
| HV supply | 660/462/362 V, R49 4K7 (1974) | 695/485/380 V, R49 8K2 (1970) | **revision switch** | Both are factory drawings, from different years. |
| 6550 plate resistors | 5.1 Ω (1974) / 3.6 Ω (1970) | 10 Ω | neglected | Less than 1 % of the plate load. |
| Speakers | 8 × 32 Ω in parallel (both drawings) | 8 × 32 Ω | 4 Ω 8x10 | — |

**Revision "Early 70s":** 12DW7 in V1/V3/V4, R6 47K, R25 1K5, B+ 695 V.

**Revision "Late 70s":** 12AX7, R6 220K, R25 4K7, B+ 660 V.

The late set is 591719's final parts list combined with the 1974 power-amp supply.

## Preamp (591719)

**Channel 1 front end (block A)**
- **Input jacks:** J1 Bright → R1 100K ‖ C1 .0047; J2 Normal → R2 47K; R4 5.6M to ground. An empty J2 shorts its tip to ground, so the Bright jack is attenuated by 47K/147K at low frequencies.
- **V1a:** R3 220K plate, R5 3K3 cathode.
- **V1b cathode follower:** grid wired straight to V1a's plate; cathode resistor R6.
- **Bass Select SW1** (slide switch, two rows of four contacts), after C2 0.1:
  - Parts: R8 and R9 150K in series, with C3 .002 from their junction to ground; C4 and C5 .002 in series, with R10 820K + R11 68K from their junction to ground.
  - **Bass Cut:** C4–C5 high-pass (the 888K shunt).
  - **Off:** the input is wired straight to the volume pot.
  - **Ultra Low:** the R and C paths run in parallel and R10 is shorted, forming a twin-T notch centred near 500 Hz.
- **Volume 1:** VR1 1M linear. Ultra Hi SW2: C6 500 pF from top to wiper.
- **V3a:** R24 47K plate, R25 cathode. C7 0.1 into the P.E.C.

**Bass/treble network, P.E.C. 250762-1** (both channels)
- Input → 220K → top of Bass (1M audio).
- .001 µF from the bass top to its wiper; .01 µF from the wiper to the bass bottom; 22K from the bass bottom to ground.
- R26 120K from the bass wiper to the output.
- Treble (1M audio) between .00047 µF from the input and .0047 µF to ground; its wiper is the output.

**Channel 1 back end (block B)**
- **V3b:** C14 .01 in; R27 1M grid return to the R29 560 / R30 7K5 junction; R28 220K plate.
- **V4a:** C15 .01 in, R31 1M, R32 470K plate, R33 3K3 cathode.
- **V4b cathode follower:** DC-coupled to V4a; R37 47K + R36 6K8 cathode load.
- **R35 56K** from V4b's cathode back to V3b's cathode. This local loop explains the drawing's 20 V at V3b's cathode.
- **Midrange:**
  - V3b cathode → C16 .68 → R34 470 → VR7 50K linear → R39 620 → C19 .68 → R37/R36 junction. R38 220K from the pot's right end to ground.
  - The wiper goes to tap 4 of toroid L1 (320821-1). SW5 grounds tap 1 directly, tap 2 through C18 .15 (R41 220K), or tap 3 through C17 .033 (R40 220K).
  - Tap inductances (~0.8 / 0.3 / 0.1 H) and winding resistance are estimated. The model then centres at about 210 / 820 / 2860 Hz.
- **Output:** C20 0.1 → R42 100K → mix node.

**Channel 2 (block C)**
- **Inputs:** R12 100K ‖ C8 .0047 (Bright), R13 47K (Normal), R15 5.6M.
- **V2a:** R14 220K plate, R16 3K3 cathode. C9 0.1 out.
- **Ultra Lo SW3:**
  - On: the node is wired straight to Volume 2, with C10 0.1 + R18 68K to ground (R17 1M keeps C10 discharged).
  - Off: coupling goes only through R19 10M ‖ C11 .001, so the channel is bass-light.
- **Volume 2:** VR2 1M linear. Ultra Hi SW4: C12 500 pF.
- **V2b:** R20 100K plate, R21 3K3 cathode. C13 0.1 → P.E.C. → R23 100K → mix node.

**Mixer and output (block D)**
- Mix node → C21 .02 → V5 grid (6C4). R43 1M is bootstrapped to the R44 1K / R45 47K junction.
- Output: C22 0.1, R46 100K.
- Into the power amp: R51 1K, patch jacks, R1 1K, D1/D2 1N456 clamp to ground, R2 470K.

**Preamp B+:** +300 V, fed through R47 8K2 5 W with C23 40 µF.

## Power amp (591720 / 05800)

Same circuit as the V-9 power amp:
- 12DW7 V1a, with the NFB from the 4 Ω tap through R46 47K ‖ C7 120 pF into R4 2K2 / R5 220 Ω.
- V1b cathodyne: R6 15K plate; cathode R8 1K + R9 10K + VR3 rheostat. The cathode-side output is taken at the R8/R9 junction.
- 12BH7 gain stages (R15/R14 47K from H, R12/R13 1K8), with C5/C6 .047 + R16–R19 150K into cathode followers (R24/R25 47K to −150 V).
- Bias: VR1/VR2 in a D → 39K → 15K → 22K divider, set for 0.072 V across each bank's 1 Ω.
- Output stage: 3 × 6550 per side with 47K grid stoppers and 22 Ω screen resistors from E.
- OT 320825-1, 4 Ω tap.

## Solver and switches (v0.03)

- **Solver:** when Newton doesn't converge from the extrapolated start in 40 iterations, it restarts from the previous sample's solution with damped (line-searched) steps. If that fails too, it walks the linear part from the previous sample's input to this one in 8 (then 32) steps, solving each from the last (continuation), then restarts from slightly jittered points (deterministic). The line search minimises the sum of squared residuals; a residual at the round-off floor is accepted. v0.01 gave up after 40 iterations and could lock onto a non-physical state on a hard pick (V1a / V2a into grid conduction from cut-off within a sample).
- **Switches:** each contact is a resistor that glides over 60 ms: a log sweep from its open value (1 GΩ) down to 0.1 Ω, then its closed value (1 mΩ). Control rate 4 samples (v0.01: 32). A jump at the open end (1 GΩ → 300 MΩ) rang the trapezoidal integration, so the sweep starts at the open value itself.
- **Mid Frequency selector:** one leg per position (tap L + DCR, then C ‖ R to ground), each through its own contact, instead of one leg whose values change. With one leg selected the circuit is the same as before.
- **Bass Select, Bass Cut:** the node after C2 has no DC path in this position (C2 and C4 only). It now gets a 22M bleed to ground, in Bass Cut only.
- **Input jacks:** the signal moves between jack sources along a 60 ms ramp; the Bright jack's contact glides as above. An unused Normal jack is still grounded (0 V source).

## Not on any drawing (estimated)

- OT winding data.
- Mid-toroid tap inductances and resistance.
- 10" driver data. The original 32 Ω CTS drivers are undocumented, so BP102 mechanics are used, impedance-scaled.

## Tube data vs printed voltages

- **V3a (early):** 2.1 mA at −3.2 V grid implies a much weaker tube than a data-sheet 12AU7 (≈ 9 mA). The model sits at ≈ 3.4 mA, 138 V. Every other preamp stage lands within a few volts of the drawing.
