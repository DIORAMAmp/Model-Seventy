# Model Seventy v1.00 — DIORAMAmp

A VST3 model of the 1970s SVT bass amplifier, built at component level from the schematics. No cabinet simulation — use your IR loader.

![Model Seventy](docs/Model-Seventy-GUI.png)

*All trademarks, service marks, and trade names are the property of their respective owners. Any references to third-party products or brands are for identification and compatibility purposes only and do not indicate sponsorship, endorsement, or affiliation by the trademark holders.*

## What's modelled

The 1970s Ampeg SVT 300 W bass head ("curved line"), component by component.

**Sources:**
* Ampeg drawings 591719 (preamp) and 591720 / 05800 (power amp, 1974 and 1970).
* Joe Piazza's 1970 and 1972 redraws, cross-checked against the factory drawings. See `docs/CIRCUIT_NOTES.md` for every disagreement and how it was resolved.

**Circuit:**
* **Preamp:** two channels, each with Bright and Normal inputs.
  * Channel 1: Bass Select (Bass Cut / Off / Ultra Low), Ultra Hi, Bass, Midrange with the toroid selector, Treble.
  * Channel 2: Ultra Lo, Ultra Hi, Bass, Treble.
  * The channels mix into a 6C4 cathode follower.
* **Power amp:** 12DW7 (early) or 12AX7 (late), 2 × 12BH7 with cathode-follower drivers, **six 6550s**, 300 W into 4 Ω.
* **Load:** the amp drives the electrical load of an **8x10** cabinet (eight 32 Ω speakers in parallel, two sealed 4x10 sections).

The plugin is called "Model Seventy" (file `Model Seventy.vst3`). Each new version installs over the previous one, and projects open with it. The version number is shown at the bottom left of the panel and in the host's plugin info.

## Controls

**Inputs:** click a channel LED to select that input; its LED lights.
* Channel One / Two, Bright / Normal (default Channel One Normal).
* **Bright input:** goes through 100K ∥ .0047 µF while the empty Normal jack grounds the grid through 47K: about −10 dB in the bass, full level in the treble.

**Channel One:** Volume, Treble, Midrange, Bass, plus the switches above the panel:
* **Ultra Hi:** left = Off, right = On.
* **Midrange frequency:** left 220 Hz, centre 800 Hz, right 3000 Hz.
* **Ultra Lo (Bass Select):** left Bass Cut, centre Off, right On.
  * Ultra Low: a twin-T notch around 500 Hz (−18 dB at 500 Hz, −3 dB at 40 Hz).
  * Bass Cut: a high-pass (−17 dB at 40 Hz).

**Channel Two:** Volume, Treble, Bass, plus **Ultra Hi** and **Ultra Lo** (left = Off, right = On).
* With Ultra Lo off, Channel Two feeds its volume through only .001 µF, so it is bass-light, as on the amp.
* Ultra Lo on restores the lows (+4 dB at 40 Hz) and lowers the rest by about 8 dB.

**Power:** up = on (rectangle LED lit); down = bypassed. It's also the host's bypass.
* Bypassed, the output is the input delayed by the plugin's latency (so it stays time-aligned), with a 10 ms crossfade.

**Revision:** click "early '70s" (12DW7) or "Late '70s" (12AX7); the selected one is marked (default early '70s). Changing it re-warms the amp: the sound fades out over 10 ms and back in over 0.25 s.

**Sag** (0–10, default 5): 0 = stiff, 5 = the stock supply, 10 = twice as saggy. The idle voltages stay the same; only the drop under load changes.

**Plugin**
* **Input Level:** −inf … +12 dB, 0 dB at noon.
* **Output Level:** −36 … +24 dB, 0 dB at noon.
* **Oversampling:** 1× / 2× / 4× (default 2×); click one to circle it. 1× halves the CPU, 4× doubles it.

**Output level:** 0 dBFS = 50 V peak at the 4 Ω tap (300 W into 4 Ω = 49 V peak).

## Using the panel

* **Knobs:**
  * Hover to show the value (and the MIDI mapping, if any). Drag up or right to turn up, down or left to turn down.
  * Ctrl+drag (Cmd on Mac) moves in 0.01 steps; the mouse wheel works too.
  * Alt+click (Option on Mac) returns to the default.
  * Double-click to type a value: Enter applies it, Esc or a click outside the box cancels it.
* **Slide switches** (top): click the zone for the position you want.
* **Toggles** (Calibration, Noise Gate) and **Power:** click to flip.
* **Hand-written options** (Revision, Oversampling): click one to select it.
* **Window size:** drag the hand-drawn lines in the bottom-right corner. The window snaps to 75 / 100 / 125 % (1350 × 675 / 1800 × 900 / 2250 × 1125).
  * The sizes are in screen pixels whatever the system's display scaling. On a Mac they're in points.
  * Every new instance opens at the last size used (`Editor.xml`, next to the presets).
* **Fonts:** TeX Gyre Heros Cn Bold for the boxes and values, TeX Gyre Heros Regular for the version number (GUST Font License), embedded with the artwork (`gui/`).

## Input calibration

**Calibrate Input** (Off / On, default Off) and **Calibration Level** (dBu, default +12 dBu).
* **Off:** 0 dBFS = 1 V peak at the amp's input jack.
* **On:** a full-scale sine (0 dBFS) is treated as your audio interface's maximum input level in dBu, so the first tube sees the voltage your bass actually produced.
  * Set the Calibration Level to the dBu level that reaches 0 dBFS on your interface's instrument input, at the gain you record with.
  * If you raise the interface's input gain, lower the Calibration Level by the same amount.
* **Input Level** works as an extra trim on top.

## Noise Gate

**Noise Gate** (Off / On, default Off), first in the chain: on the DI signal, before Input Level and the amp.
* **Threshold:** −100 … 0 dBFS, default −80.
* **Hold:** 1 … 200 ms, default 1 ms.
* **Fixed:** pre-open 0 ms, attack 1 ms, release 200 ms, hysteresis 0 dB, full mute when closed.

If the gate chatters on notes dying right at the threshold, raise Hold.

## Presets

The **Preset** box shows the current preset; a `*` after the name means a setting differs from it (it disappears if you set things back). Click it for:
* **Save preset...** — name and save the current settings. It asks before replacing a preset; "Default" is reserved.
* **Save as default** — the current settings become "Default", which every **new** instance starts with. Existing projects are never changed: the host restores each instance's own settings.
* **Rename...** / **Delete current preset** — for user presets. Default can't be renamed or deleted.
* Then **Default** and your presets in alphabetical order (✓ = current).

A preset stores every control except the power switch (bypass). Until you use "Save as default", Default = the factory settings.
* **Folder:**
  * Windows `%APPDATA%\DIORAMAmp\Model Seventy\`
  * macOS `~/Library/Application Support/DIORAMAmp/Model Seventy/`
  * Linux `~/.config/DIORAMAmp/Model Seventy/`
* **Files:** `Default.m70preset` and `Presets/<name>.m70preset` (plain XML). Presets saved in one instance appear in all others.
* **BassVT:** the first time Model Seventy runs, presets, the Default preset and MIDI mappings from a `DIORAMAmp/BassVT` folder are copied over.
* **Other versions:** presets from older or newer versions load safely; controls a preset doesn't contain take their default value.

## MIDI

* **MIDI Learn:** right-click any knob, switch, LED or option → **MIDI Learn**, then move a pedal or press a footswitch.
  * While learning, the control is outlined in orange. Right-click → **Forget MIDI** removes the mapping.
  * One CC or note drives one control: learning it on another control moves it.
* **Knobs** follow a CC over their full range.
  * **Input Level** is the exception: heel = silence (−inf), toe = 0 dB, never above 0 dB, with a volume-pedal taper.
* **Switches and options** latch: each press (CC value ≥ 64, or a Note On) flips or steps to the next position; releases are ignored. Set the footswitch to momentary mode.
* **MIDI box:** shows the channel. Click it to choose the channel (Omni / 1–16) or clear all mappings.
* **Program Change** selects presets: 0 = Default; 1, 2, … = your presets in alphabetical order.
* **Scope:** mappings and the channel are global (all instances, projects and versions), stored in `MidiMap.xml` in the preset folder.
* **Routing:** the plugin needs to receive MIDI on its track. If the track's input is audio, send your controller to it from a MIDI track.

## How it's modelled

* **Nodal solver:** every block is a netlist of the drawings' parts, solved implicitly every sample by Newton's method. A solve that doesn't converge on a hard pick restarts from the previous sample with damped steps.
* **Tubes:** Koren models with grid current and interelectrode capacitances; the 6550 bias is set as on the amp (0.072 V per bank = 24 mA per tube).
* **Mid toroid:** the Midrange control's inductor and its three taps.
* **Output transformer:** 1.9 kΩ plate to plate, with leakage, winding capacitance, DCR, core loss and saturation.
* **Load:** an electrical analogue of the 8x10's drivers in their sealed sections.
* **Supply:** the rails sag under load; Sag scales the supply impedance.
* **Switches are pop-free:** they glide instead of jumping.

**Estimated parts** (not printed on any drawing):
* Output transformer winding data (1.9 kΩ plate-to-plate).
* Mid-toroid tap inductances and resistance.
* 10" driver mechanics: Eminence Legend BP102, impedance-scaled to the original 32 Ω.

**Model checks** (`tests/tests.cpp`):

| Check | Result |
|---|---|
| Output power, 4 Ω, 3 % THD (late revision) | 314 W at 1 kHz, 299 W at 40 Hz |
| 6550 bias, 0.072 V per bank | 24.0 mA per tube |
| PA voltages: V1 207 V, cathodyne 280 / 95 V, drivers 159 V, 6550 grids −47 V | 208 / 271 / 99 / 157 / −44 V |
| Preamp voltages: V1a 170, V3b cathode 20, V4a 130, V4b 135, V2b 230, 6C4 170 V | 191 / 20.4 / 135 / 135 / 238 / 186 V |
| Treble (today's SVT-CL manual: +15 / −20 dB at 4 kHz) | +17.6 / −16.5 dB |
| Bass (SVT-CL: ±12 dB at 40 Hz) | +15.6 / −10.5 dB |
| Midrange | +20 … +22 / −17 … −18 dB at 210 / 820 / 2860 Hz |
| Sensitivity | 26 mV rms at Channel One Normal (Volume 10) for 300 W |
| Hard picks (1.4 / 4 V, 98 / 392 / 1175 Hz, 96 and 192 kHz) | no solver failures |
| Switches (each way, idle and while playing) | idle pop < −90 dBFS, click < 20 dB re the steady treble |

## Building

Requires CMake ≥ 3.22 and a C++17 compiler. JUCE 8 is fetched automatically (or place it in `./JUCE`).

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target ModelSeventy_VST3
```

The `.vst3` bundle ends up in `build/ModelSeventy_artefacts/Release/VST3/`.

**Processor:** built for AVX2 / FMA: an Intel processor from 2013 (Haswell) or later, or any AMD Ryzen. For older processors, build with `-DM70_AVX2=OFF`. macOS builds don't use it.

**GitHub:** push this folder to a GitHub repo, including the hidden `.github` folder. `.github/workflows/build.yml` builds Windows x64, macOS universal and Linux VST3s, runs the model checks, and attaches the plugins as downloadable artifacts (Actions tab).

**Install:**
* Windows `C:\Program Files\Common Files\VST3\`
* macOS `~/Library/Audio/Plug-Ins/VST3/` (unsigned build: `xattr -dr com.apple.quarantine "~/Library/Audio/Plug-Ins/VST3/Model Seventy.vst3"`)
* Linux `~/.vst3/`

Then rescan plugins in your host.

## Tests

`m70_tests` (built alongside) prints:
* DC operating points for both revisions vs the drawings;
* output power;
* tone-control, Ultra Hi / Ultra Lo / Bass Cut and Midrange responses;
* sensitivity;
* hard-pick solver checks;
* switch transients;
* CPU use.
