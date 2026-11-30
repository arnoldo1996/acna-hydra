# ACNA HYDRA

**Hydrodynamic spectral processor · VST3 audio effect + browser prototype**

![ACNA HYDRA](plugin/preview.png)

HYDRA is a creative **audio effect**, not a synthesiser. A reduced-order 2D
water simulation generates modulation trajectories, and those trajectories
move a logarithmic 8 / 16 / 32 band filter bank. The simulation never processes
audio samples directly; it drives the spectral engine.

The VST3 editor is **static by default**. The fluid engine still runs on its own
thread so audio modulation continues, but the water display only animates when
**ANIMATE** is enabled.

---

## Native VST3

| Item | Location |
| --- | --- |
| Installer | [`plugin/dist/ACNA-HYDRA-1.0.0-x64-VST3-Setup.exe`](plugin/dist/ACNA-HYDRA-1.0.0-x64-VST3-Setup.exe) |
| VST3 bundle | [`plugin/build/HYDRA_artefacts/Release/VST3/ACNA HYDRA.vst3`](plugin/build/HYDRA_artefacts/Release/VST3/ACNA%20HYDRA.vst3) |
| Portable VST3 zip | [`plugin/dist/ACNA-HYDRA-1.0.0-VST3.zip`](plugin/dist/ACNA-HYDRA-1.0.0-VST3.zip) |
| Standalone preview | [`plugin/dist/ACNA HYDRA.exe`](plugin/dist/ACNA%20HYDRA.exe) |
| Native documentation | [`plugin/README.md`](plugin/README.md) |

The VST3 is registered as **Fx** with no MIDI input. It supports mono and
stereo buses, exposes 40 factory programs, and reports zero algorithmic
latency.

### Install

Run `ACNA-HYDRA-1.0.0-x64-VST3-Setup.exe` and approve the administrator prompt,
then rescan plugins in your DAW. The default install path is
`C:\Program Files\Common Files\VST3`; the installer still lets you choose a
different VST3 folder.

### Controls

- **FLOW / RIPPLE / TURBULENCE / VISCOSITY / PRESSURE / GRAVITY / DEPTH /
  DIFFUSION / SURFACE TENSION / MIX** — the physical macro row.
- **BANDS** — 8, 16 or 32 logarithmic bands.
- **MODE / MASTER FILTER** — post-band Low-pass, High-pass, Band-pass, Flat,
  Notch, Comb or Bell, with a `MASTER FREQ` control and the response drawn in
  the display.
- **BAND BANK** — drag any band to set its gain.
- **Drag a modulation source** (`LFO 1/2`, `SEQ 1/2`, `ENV`) onto any macro
  knob, resonance, band amount, master frequency or the band bank.
- **Right-click a modulatable control** to add/remove sources; **drag the
  coloured depth handles** on the target to dial amount continuously from
  -100% to +100% (Shift for fine control).
- **BIP / UNI** beside each source switches between bipolar movement (positive
  and negative) and unipolar movement (upward only).
- Affected knobs and sliders show their modulation range plus a moving current
  marker; the band bank shows moving per-band modulation dots.
- Hover controls for tooltips, including a live explanation of the master
  filter mode and cutoff.
- **ANIMATE** — off by default; enables continuous water/curve repainting.
- **MOD ANIM** — on by default; animates modulation ranges and current markers
  without animating the water.
- **POWER** — effect bypass. The host also sees this as the VST3 bypass
  parameter.
- **DISTURB** — re-seeds the field and randomises the sequence patterns.
- **Preset selector** — all 40 factory states, also exposed as host programs.
- **Fluid, LFO 1, LFO 2, SEQ 1, SEQ 2, ENV FOLLOW** cards — modulation depth,
  rate, phase, steps, swing and envelope shaping.
- Drag the water surface to inject a disturbance. Drag a spectral handle to
  shape the nearby band.

### Native validation

- `HYDRA_SelfTest.exe`: neutral insert = 0 error, dry at 0% = 0 error,
  bypass = 0 error, all 40 presets render, state round-trip passes.
- **pluginval strictness 10: SUCCESS**, including GUI, automation, state, buses,
  fuzz and parameter-thread-safety tests.

Build instructions, architecture and current native scope are in
[`plugin/README.md`](plugin/README.md).

---

## Browser prototype

The browser build remains available as the visual/reference prototype and as a
zero-dependency way to audition the concept.

- Open [`index.html`](index.html) directly, or run `node serve.js` from this
  folder and visit `http://127.0.0.1:4173`.
- Press **Space** or click power to start the built-in demo loop.
- The browser prototype includes the full routing matrix, expanded envelope
  view, editable sequencers, demo audio and custom state save/load. It is not
  the VST3 binary.

### Browser limitations

- Not a native plugin: Web Audio, browser throttling and no host automation.
- The live UI animation is always active in the browser reference.
- Oversampling is a UI placeholder.

---

## Project layout

```text
ACNA HYDRA/
  plugin/               native JUCE VST3 project
    Source/             processor, editor, DSP, presets, UI
    Tests/              headless DSP self-test
    installer/          Inno Setup installer
    build/              compiled VST3 and standalone
    dist/               installer, portable zip, standalone
  index.html            browser prototype
  styles.css
  app.js
  serve.js
  preview.png           browser prototype screenshot
```

The browser and native builds share the same product model and preset bank;
the native build is a self-contained JUCE project with its own JUCE checkout.
No part of this project references or modifies the separate WVNDER project.
