# ACNA HYDRA — native VST3

**Hydrodynamic spectral processor · stereo audio effect**

![HYDRA VST3 interface](preview.png)

![HYDRA master filter](preview-filter.png)

![HYDRA modulation feedback](preview-routing.png)

HYDRA is an **audio effect**, not an instrument. It runs a reduced-order 2D
water simulation on a background thread, maps the moving surface into
per-band modulation, and applies that movement to a logarithmic 8 / 16 / 32
band filter bank.

The editor is **static by default**. The fluid engine still runs for audio
modulation; `ANIMATE` only enables continuous repainting of the water display.

---

## Built artefacts

| Artefact | Path |
| --- | --- |
| Installer | [`dist/ACNA-HYDRA-1.0.0-x64-VST3-Setup.exe`](dist/ACNA-HYDRA-1.0.0-x64-VST3-Setup.exe) |
| VST3 bundle | [`build/HYDRA_artefacts/Release/VST3/ACNA HYDRA.vst3`](build/HYDRA_artefacts/Release/VST3/ACNA%20HYDRA.vst3) |
| Portable VST3 zip | [`dist/ACNA-HYDRA-1.0.0-VST3.zip`](dist/ACNA-HYDRA-1.0.0-VST3.zip) |
| Standalone preview | [`dist/ACNA HYDRA.exe`](dist/ACNA%20HYDRA.exe) |

The installer requires administrator rights and defaults to
`C:\Program Files\Common Files\VST3`, the standard all-users VST3 folder. You
can still choose a different VST3 folder in the installer.

The VST3 module is registered as **Fx** (not an instrument) and has no MIDI
input or output.

---

## What is implemented

### Sound engine

- Stereo VST3 effect with mono/stereo bus support.
- 8 / 16 / 32 logarithmic peaking-filter bands.
- Per-band gain: -12 dB to +12 dB, exposed as host-automatable parameters.
- Global resonance, band modulation amount and dry/wet mix.
- Post-band master filter with seven topologies:
  - **Low-pass** — 12 dB/oct low-pass at MASTER FREQ.
  - **High-pass** — 12 dB/oct high-pass at MASTER FREQ.
  - **Band-pass** — resonant band-pass at MASTER FREQ; Q follows RESONANCE.
  - **Flat** — neutral master stage (used by Init Fluid).
  - **Notch** — notch at MASTER FREQ; Q follows RESONANCE.
  - **Comb** — feedback comb with pitch set by MASTER FREQ.
  - **Bell** — +6 dB resonant bell at MASTER FREQ.
- **Flat** is the neutral identity mode. The factory presets that were designed
  around a neutral master stage load Flat; Bell is now an audible post-band
  boost.
- The spectral display includes the master filter response, and the line under
  the mode buttons explains the current mode and cutoff.
- Zero additional algorithmic latency.
- Linear dry/wet crossfade. **Mix at 0% is bit-identical to dry**.
- **Init Fluid** is a neutral insert: flat curve, zero modulation.
- Output trim applies to the wet path only; the dry path stays exact.
- Smooth gain/coefficient updates at control rate to avoid zipper noise.
- Feedback comb path with a bounded feedback coefficient.

### Hydrodynamic engine

- 64 × 40 damped wave field at approximately 120 Hz on a dedicated thread.
- Flow-driven travelling waves, ripple packets, turbulence, viscosity,
  pressure, gravity, depth, diffusion and surface tension.
- DC removal and an RMS energy limiter keep extreme settings stable.
- Surface-to-spectrum mapping with a spatial high-pass stage so the result is
  travelling movement rather than a static spectral tilt.
- Deterministic seed per preset.
- Sequencers can inject disturbances through a lock-free audio→simulation FIFO.
- Audio reads modulation through a non-blocking spin-lock attempt and falls
  back to the previous frame if the simulation is publishing.
- The audio engine never waits for the simulation or the UI.

### Modulation routing

- **Drag a source badge** (`LFO 1`, `LFO 2`, `SEQ 1`, `SEQ 2`, `ENV`) onto any
  macro knob, `RESONANCE`, `BAND AMOUNT`, `MASTER FREQ` or the band bank.
- **Right-click any modulatable control** to add/remove sources. Assigned
  sources are ticked and show their current depth.
- **Dial depth continuously**: each assigned source gets a coloured depth
  handle on the target. Drag it vertically from -100% to +100%; hold Shift for
  fine adjustment. Amounts are never chosen from a fixed list.
- Drag/drop assigns a starting depth (+50%, or +100% for band gain), then the
  depth handle lets you dial it precisely.
- **Bipolar / unipolar per source**: the `BIP` / `UNI` button beside each source
  badge switches that source between moving both positive and negative around
  the target (bipolar) and moving only upward from it (unipolar). LFOs and
  sequencers default to bipolar; the envelope defaults to unipolar.
- **See the modulation on the control**: every affected knob and slider draws
  its modulation range as a coloured arc/band plus a moving dot for the current
  value. The band bank draws moving dots for the current modulated gain of each
  band, and depth bars show how much each source is applying.
- Assigned sources appear as coloured dots and depth bars on the target;
  negative assignments carry a warning ring.
- `MOD ANIM` animates the range and current-value feedback independently of
  the water. It is on by default; `ANIMATE` can stay off, so the water remains
  static while modulation feedback moves.
- The band bank has default routes from all five sources so earlier presets
  preserve their movement. Other controls start unassigned.
- Routes and source polarity are saved in plugin state and restored with the
  session.
- Routing is source-to-control rather than the browser prototype's 8 × 8
  matrix. It covers every physical macro, resonance, band amount, master
  frequency, and the band bank.

### Modulators

- Fluid field → band gain (always active, scaled by `BAND AMOUNT`).
- Two tempo-synced LFOs: rate, shape, depth, phase, on/off.
- Two 16-step sequencers: editable steps, depth, swing, on/off.
- Envelope follower: attack, release, amount, on/off.
- Host tempo is used when available; otherwise the internal 120 BPM tempo is
  used.
- Host transport PPQ drives LFO phase and sequencer position when available.

### Tooltips

Hover any knob, slider, mode button, band fader, source badge, combo box,
transport control or card to see a tooltip. Filter-mode tooltips explain the
post-band topology, and the live line under the mode buttons states what the
current mode is doing and at what frequency.

### Editor

- Native JUCE interface with the HYDRA visual language.
- Static display by default (`ANIMATE` off).
- Interactive water surface: drag to inject disturbances.
- Spectral handles: drag to shape the nearby band.
- Per-band faders with selection and double-click zero.
- **Drag-and-drop modulation sources** and **right-click source add/remove**.
- Continuous modulation depth handles, bipolar/unipolar source switches, live
  range/current overlays on affected controls and animated band-gain dots.
- Coloured routing indicators on modulatable controls and the band bank.
- Tooltips on controls, modes, sources and transport actions.
- Preset browser with all 40 factory states.
- Bands selector, seven-mode master filter with `MASTER FREQ`, power/bypass,
  water `ANIMATE` and modulation `MOD ANIM` toggles.
- Disturb control re-seeds the field and randomises sequencer patterns.
- Resizable from 1200 × 800 to 2200 × 1467 logical pixels, fixed 3:2 aspect.
- The editor repaints on parameter changes while static; water animation and
  modulation feedback each update at 24 fps when enabled, independently.

### Presets

40 factory programs across six families plus Init / Lab:

- Still Water — 6
- Currents — 7 (including Vortex Currents)
- Ripple Fields — 6
- Vortex — 6
- Storms — 6
- Abyss — 6
- Init / Lab — 3 (Init Fluid, Liquid Mirror, Silver Rain)

Presets are exposed as host programs, so program change messages work in
addition to the editor's preset selector.

---

## Install

Run:

`dist/ACNA-HYDRA-1.0.0-x64-VST3-Setup.exe`

Then rescan plugins in your DAW. Alternatively, unzip
`dist/ACNA-HYDRA-1.0.0-VST3.zip` and copy `ACNA HYDRA.vst3` into any VST3
folder.

---

## Build

Requirements:

- Windows 10/11 x64
- Visual Studio 2022 Build Tools with the C++ workload
- CMake 3.22 or newer

From this `plugin` folder:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target HYDRA_VST3 HYDRA_Standalone HYDRA_SelfTest --parallel
```

The destination `build/` contains the VST3, standalone preview and the
headless self-test.

Build the installer with Inno Setup 6:

```powershell
& "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe" installer\HYDRA.iss
```

---

## Verification

`HYDRA_SelfTest.exe` performs a headless DSP QA pass:

```text
neutral max error: 0
dry max error: 0
bypass max error: 0
preset bank: 40/40 rendered
LFO bipolar range: -1..1 current=0.532285
LFO unipolar range: 0..1 current=0.512565
restored fluidOn=0 lfo2On=0 seq2On=0
restored routes bandGain/lfo1=0.45 mix/env=-0.75
SELFTEST PASS
```

Checks include:

- Init Fluid unity insert within 1e-4.
- Dry/wet at 0% is exact dry.
- Bypass is bit-transparent.
- All 40 presets render finite, reasonable-level audio.
- State restore for the boolean/discrete modulation controls.
- Bipolar sources span `-depth..+depth`; unipolar sources span `0..depth`.

**pluginval strictness 10** was run against the VST3, including GUI,
automation, state, buses, fuzz, parameter thread safety and audio processing.
Result: **SUCCESS**.

---

## Current native scope

The native VST3 covers the core product path and the complete physical macro
set. The following are intentionally not in this first native binary:

- The browser prototype's full 8 × 8 routing matrix and expanded
  settings/routing tabs. Native routing is a source-to-control assignment
  system covering every physical macro, resonance, band amount, master
  frequency and the band bank.
- Full MIDI disturbance triggers.
- Oversampling.
- macOS AU build (requires a macOS toolchain).
- Per-band solo, side meters and the browser's expanded settings tabs.

The audio architecture (background simulation thread, snapshot handoff,
spectral engine, lock-free routing atomics) is ready to extend with those
features.

---

## Source map

```text
plugin/
  Source/
    PluginProcessor.*     effect host, parameters, programs, state, modulation
    PluginEditor.*        native layout and parameter wiring
    Presets.h             generated 40-preset bank
    dsp/
      FluidEngine.*       reduced-order hydrodynamic engine
      SpectralEngine.*    multiband filter bank, modes, dry/wet, comb
      Biquad.h            RBJ biquad coefficients and stereo state
    ui/
      LookAndFeel.*       arc/knob/button visual language
      Controls.*          parameter knobs, LFO waves, step bars, env meter
      FluidDisplay.*      static/animated water surface and spectral curve
      BandBank.*          per-band faders
  Tests/SelfTest.cpp      headless DSP QA
  installer/HYDRA.iss     Inno Setup installer
  preview.png             native editor preview
  preview-filter.png      master-filter view
  preview-routing.png     modulation range/current feedback
```
