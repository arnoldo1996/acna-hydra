/* ══════════════════════════════════════════════════════════════════════
   ACNA HYDRA · hydrodynamic spectral processor
   Browser prototype: fluid simulation → spectral modulation → audio
   ══════════════════════════════════════════════════════════════════════ */
(() => {
  'use strict';

  const TAU = Math.PI * 2;
  const $ = (sel, root = document) => root.querySelector(sel);
  const $$ = (sel, root = document) => Array.from(root.querySelectorAll(sel));
  const clamp = (v, lo, hi) => Math.min(hi, Math.max(lo, v));
  const lerp = (a, b, t) => a + (b - a) * t;
  const ease = t => t * t * (3 - 2 * t);

  function mulberry32(a) {
    return function () {
      a |= 0; a = a + 0x6D2B79F5 | 0;
      let t = Math.imul(a ^ a >>> 15, 1 | a);
      t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t;
      return ((t ^ t >>> 14) >>> 0) / 4294967296;
    };
  }

  function bandCenter(i, n) {
    return 20 * Math.pow(1000, n <= 1 ? 0 : i / (n - 1));
  }

  function formatFreq(f) {
    return f >= 1000 ? `${(f / 1000).toFixed(f >= 10000 ? 1 : 2)} kHz` : `${Math.round(f)} Hz`;
  }

  const pct = v => `${Math.round(v * 100)}%`;
  const signedPct = v => `${v < 0 ? '−' : ''}${Math.abs(Math.round(v * 100))}%`;

  /* ───────────────────────── parameter definitions ───────────────────────── */

  const PARAM_DEFS = [
    { id: 'flow', label: 'FLOW', min: 0, max: 1, step: 0.01, def: 0.72, format: pct, pattern: 'flow' },
    { id: 'ripple', label: 'RIPPLE', min: 0, max: 1, step: 0.01, def: 0.68, format: pct, pattern: 'ripple' },
    { id: 'turbulence', label: 'TURBULENCE', min: 0, max: 1, step: 0.01, def: 0.45, format: pct, pattern: 'turbulence' },
    { id: 'viscosity', label: 'VISCOSITY', min: 0, max: 1, step: 0.01, def: 0.58, format: pct, pattern: 'viscosity' },
    { id: 'pressure', label: 'PRESSURE', min: 0, max: 1, step: 0.01, def: 0.73, format: pct, pattern: 'pressure' },
    { id: 'gravity', label: 'GRAVITY', min: -1, max: 1, step: 0.01, def: -0.24, format: signedPct, pattern: 'gravity' },
    { id: 'depth', label: 'DEPTH', min: 0, max: 1, step: 0.01, def: 0.62, format: pct, pattern: 'depth' },
    { id: 'diffusion', label: 'DIFFUSION', min: 0, max: 1, step: 0.01, def: 0.38, format: pct, pattern: 'diffusion' },
    { id: 'tension', label: 'SURFACE TENSION', min: 0, max: 1, step: 0.01, def: 0.71, format: pct, pattern: 'tension' },
    { id: 'mix', label: 'MIX', min: 0, max: 1, step: 0.01, def: 0.82, format: pct, pattern: 'mix' }
  ];

  const MODE_NAMES = {
    lowpass: 'LOW-PASS',
    highpass: 'HIGH-PASS',
    bandpass: 'BAND-PASS',
    notch: 'NOTCH',
    bell: 'BELL',
    comb: 'COMB'
  };
  const MODE_PATHS = {
    lowpass: 'M2 20 C10 20 12 5 24 5 H40',
    highpass: 'M2 5 C18 5 20 20 40 20',
    bandpass: 'M2 19 C9 19 11 5 18 5 C25 5 27 19 40 19',
    notch: 'M2 7 C12 7 15 20 20 20 C25 20 28 7 40 7',
    bell: 'M2 18 C10 18 13 5 20 5 C27 5 30 18 40 18',
    comb: 'M3 6v12M8 6v12M13 6v12M18 6v12M23 6v12M28 6v12M33 6v12M38 6v12'
  };

  const DEFAULT_PARAMS = {
    flow: 0.72, ripple: 0.68, turbulence: 0.45, viscosity: 0.58,
    pressure: 0.73, gravity: -0.24, depth: 0.62, diffusion: 0.38,
    tension: 0.71, mix: 0.82
  };

  const FAMILIES = {
    still: { title: '01 · STILL WATER', note: 'AMBIENT · PADS · TEXTURES' },
    currents: { title: '02 · CURRENTS', note: 'TECHNO · BASS · RHYTHM' },
    ripple: { title: '03 · RIPPLE FIELDS', note: 'PERCUSSION · PLUCKS · SEQUENCES' },
    vortex: { title: '04 · VORTEX', note: 'SOUND DESIGN · LEADS · ATMOSPHERES' },
    storms: { title: '05 · STORMS', note: 'INDUSTRIAL · EXPERIMENTAL · DISTORTION' },
    abyss: { title: '06 · ABYSS', note: 'DRONES · CINEMATIC · DEEP AMBIENT' },
    init: { title: 'INIT / LAB', note: 'NEUTRAL STATES' }
  };

  /* ───────────────────────── preset bank ───────────────────────── */

  function makeCurve(seed, opts = {}) {
    return {
      seed,
      zero: !!opts.zero,
      tilt: opts.tilt ?? 0,
      mid: opts.mid ?? 0,
      noise: opts.noise ?? 0.55,
      bumps: opts.bumps ?? []
    };
  }

  function generateCurve(n, curve) {
    const out = new Float32Array(n);
    if (!curve || curve.zero) return out;

    const rand = mulberry32(Math.max(1, curve.seed || 1) * 7919);
    const p1 = rand() * TAU, p2 = rand() * TAU, p3 = rand() * TAU;
    for (let i = 0; i < n; i++) {
      const x = n === 1 ? 0.5 : i / (n - 1);
      let g = (curve.tilt || 0) * (0.5 - x) * 2;
      g += (curve.mid || 0) * Math.sin(Math.PI * x) * 0.46;

      for (const bump of curve.bumps || []) {
        const [pos, amount, width] = bump;
        const d = x - pos;
        g += amount * Math.exp(-(d * d) / (2 * width * width));
      }

      const ripple = Math.sin(x * TAU * 2.35 + p1) * 0.66
        + Math.sin(x * TAU * 4.4 + p2) * 0.36
        + Math.sin(x * TAU * 1.55 + p3) * 0.28;
      g += ripple * (curve.noise || 0) * 1.18;
      out[i] = clamp(g * 1.32, -11.5, 11.5);
    }

    // Three-point smoothing retains the moving spectral ridges without hard edges.
    const smooth = new Float32Array(out.length);
    for (let i = 0; i < n; i++) {
      smooth[i] = (out[Math.max(0, i - 1)] + out[i] * 2 + out[Math.min(n - 1, i + 1)]) * 0.25;
    }
    return smooth;
  }

  const PRESETS = [
    // ── 01 · still water
    {
      family: 'still', name: 'Still Water', mode: 'lowpass', resonance: 0.2, amount: 0.34,
      params: { flow: 0.28, ripple: 0.3, turbulence: 0.12, viscosity: 0.82, pressure: 0.2, gravity: 0.05, depth: 0.74, diffusion: 0.28, tension: 0.86, mix: 0.58 },
      curve: makeCurve(101, { tilt: 0.4, mid: 0.4, noise: 0.24, bumps: [[0.18, 0.8, 0.1], [0.72, 0.5, 0.12]] }),
      lfoDepth: [0.22, 0.16], seqDepth: [0.18, 0.12]
    },
    {
      family: 'still', name: 'Glass Pond', mode: 'bell', resonance: 0.12, amount: 0.28,
      params: { flow: 0.22, ripple: 0.48, turbulence: 0.08, viscosity: 0.72, pressure: 0.35, gravity: -0.08, depth: 0.66, diffusion: 0.55, tension: 0.92, mix: 0.64 },
      curve: makeCurve(102, { mid: 1.1, noise: 0.3, bumps: [[0.76, 2.2, 0.09], [0.3, -0.8, 0.15]] }),
      lfoDepth: [0.2, 0.12], seqDepth: [0.22, 0.1]
    },
    {
      family: 'still', name: 'Paper Lake', mode: 'lowpass', resonance: 0.18, amount: 0.32,
      params: { flow: 0.34, ripple: 0.52, turbulence: 0.18, viscosity: 0.74, pressure: 0.26, gravity: 0.12, depth: 0.62, diffusion: 0.42, tension: 0.81, mix: 0.6 },
      curve: makeCurve(103, { tilt: 0.7, mid: 0.2, noise: 0.36, bumps: [[0.5, 1.4, 0.14]] }),
      lfoDepth: [0.3, 0.2], seqDepth: [0.2, 0.16]
    },
    {
      family: 'still', name: 'Slow Bloom', mode: 'bell', resonance: 0.24, amount: 0.4,
      params: { flow: 0.18, ripple: 0.34, turbulence: 0.2, viscosity: 0.68, pressure: 0.4, gravity: -0.06, depth: 0.72, diffusion: 0.6, tension: 0.77, mix: 0.7 },
      curve: makeCurve(104, { mid: 1.7, noise: 0.4, bumps: [[0.62, 2.8, 0.12], [0.22, -1.1, 0.12]] }),
      lfoDepth: [0.36, 0.24], seqDepth: [0.28, 0.18]
    },
    {
      family: 'still', name: 'Tidal Air', mode: 'bandpass', resonance: 0.3, amount: 0.38,
      params: { flow: 0.4, ripple: 0.42, turbulence: 0.22, viscosity: 0.64, pressure: 0.32, gravity: 0.18, depth: 0.6, diffusion: 0.5, tension: 0.7, mix: 0.66 },
      curve: makeCurve(105, { tilt: 0.2, mid: 1.2, noise: 0.52, bumps: [[0.4, 1.9, 0.16], [0.88, 1.5, 0.08]] }),
      lfoDepth: [0.4, 0.3], seqDepth: [0.26, 0.2]
    },
    {
      family: 'still', name: 'Quiet Basin', mode: 'lowpass', resonance: 0.16, amount: 0.24,
      params: { flow: 0.24, ripple: 0.26, turbulence: 0.1, viscosity: 0.88, pressure: 0.18, gravity: -0.12, depth: 0.8, diffusion: 0.25, tension: 0.9, mix: 0.55 },
      curve: makeCurve(106, { tilt: 1.1, mid: 0.1, noise: 0.18, bumps: [[0.08, 2.1, 0.08], [0.54, -1.2, 0.2]] }),
      lfoDepth: [0.16, 0.12], seqDepth: [0.14, 0.1]
    },

    // ── 02 · currents
    {
      family: 'currents', name: 'Currents', mode: 'bell', resonance: 0.38, amount: 0.68,
      params: { flow: 0.78, ripple: 0.5, turbulence: 0.38, viscosity: 0.47, pressure: 0.5, gravity: -0.18, depth: 0.5, diffusion: 0.45, tension: 0.62, mix: 0.76 },
      curve: makeCurve(201, { tilt: 1.8, mid: 1.5, noise: 0.7, bumps: [[0.28, 2.4, 0.11], [0.58, 3.1, 0.1], [0.9, 1.2, 0.09]] }),
      lfoDepth: [0.55, 0.3], seqDepth: [0.48, 0.25]
    },
    {
      family: 'currents', name: 'Vortex Currents', mode: 'bell', resonance: 0.42, amount: 0.76,
      params: { flow: 0.72, ripple: 0.68, turbulence: 0.45, viscosity: 0.58, pressure: 0.73, gravity: -0.24, depth: 0.62, diffusion: 0.38, tension: 0.71, mix: 0.82 },
      curve: makeCurve(202, { tilt: 0.2, mid: 1.05, noise: 1.15, bumps: [[0.04, -3.8, 0.055], [0.19, 3.6, 0.06], [0.37, 5.0, 0.065], [0.51, -3.6, 0.055], [0.63, 2.4, 0.055], [0.76, 5.8, 0.06], [0.89, -2.0, 0.05], [0.98, 2.0, 0.045]] }),
      lfoDepth: [0.68, 0.42], seqDepth: [0.71, 0.38]
    },
    {
      family: 'currents', name: 'Gulf Stream', mode: 'bell', resonance: 0.32, amount: 0.7,
      params: { flow: 0.86, ripple: 0.38, turbulence: 0.3, viscosity: 0.4, pressure: 0.45, gravity: 0.28, depth: 0.42, diffusion: 0.58, tension: 0.55, mix: 0.74 },
      curve: makeCurve(203, { tilt: 1.2, mid: 2.2, noise: 0.66, bumps: [[0.3, 3.2, 0.13], [0.7, 2.0, 0.12]] }),
      lfoDepth: [0.6, 0.36], seqDepth: [0.42, 0.3]
    },
    {
      family: 'currents', name: 'Undertow', mode: 'highpass', resonance: 0.46, amount: 0.78,
      params: { flow: 0.72, ripple: 0.62, turbulence: 0.5, viscosity: 0.7, pressure: 0.62, gravity: -0.42, depth: 0.72, diffusion: 0.42, tension: 0.66, mix: 0.79 },
      curve: makeCurve(204, { tilt: -1.7, mid: 1.3, noise: 1.0, bumps: [[0.62, 3.8, 0.16], [0.18, -2.8, 0.12]] }),
      lfoDepth: [0.62, 0.48], seqDepth: [0.52, 0.34]
    },
    {
      family: 'currents', name: 'North Drift', mode: 'bell', resonance: 0.28, amount: 0.62,
      params: { flow: 0.66, ripple: 0.44, turbulence: 0.28, viscosity: 0.5, pressure: 0.38, gravity: 0.36, depth: 0.48, diffusion: 0.72, tension: 0.58, mix: 0.72 },
      curve: makeCurve(205, { tilt: 1.5, mid: 1.1, noise: 0.5, bumps: [[0.82, 2.7, 0.14]] }),
      lfoDepth: [0.46, 0.32], seqDepth: [0.36, 0.28]
    },
    {
      family: 'currents', name: 'Rip Current', mode: 'bandpass', resonance: 0.52, amount: 0.86,
      params: { flow: 0.94, ripple: 0.58, turbulence: 0.68, viscosity: 0.32, pressure: 0.58, gravity: -0.26, depth: 0.38, diffusion: 0.34, tension: 0.44, mix: 0.83 },
      curve: makeCurve(206, { tilt: -0.4, mid: 2.9, noise: 1.3, bumps: [[0.45, 4.6, 0.1], [0.75, -3.0, 0.1]] }),
      lfoDepth: [0.74, 0.58], seqDepth: [0.64, 0.4]
    },
    {
      family: 'currents', name: 'Jetstream', mode: 'highpass', resonance: 0.3, amount: 0.8,
      params: { flow: 1.0, ripple: 0.48, turbulence: 0.55, viscosity: 0.22, pressure: 0.5, gravity: 0.52, depth: 0.3, diffusion: 0.66, tension: 0.42, mix: 0.78 },
      curve: makeCurve(207, { tilt: -2.2, mid: 2.1, noise: 1.1, bumps: [[0.72, 4.1, 0.12], [0.9, 2.3, 0.08]] }),
      lfoDepth: [0.7, 0.5], seqDepth: [0.55, 0.38]
    },

    // ── 03 · ripple fields
    {
      family: 'ripple', name: 'Ripple Fields', mode: 'bell', resonance: 0.38, amount: 0.78,
      params: { flow: 0.5, ripple: 0.92, turbulence: 0.35, viscosity: 0.55, pressure: 0.68, gravity: 0.08, depth: 0.6, diffusion: 0.48, tension: 0.7, mix: 0.76 },
      curve: makeCurve(301, { mid: 1.4, noise: 0.85, bumps: [[0.22, 2.7, 0.08], [0.46, 1.6, 0.07], [0.68, 3.1, 0.08], [0.88, 1.1, 0.1]] }),
      lfoDepth: [0.44, 0.3], seqDepth: [0.8, 0.48]
    },
    {
      family: 'ripple', name: 'Rain Garden', mode: 'bell', resonance: 0.3, amount: 0.7,
      params: { flow: 0.42, ripple: 0.86, turbulence: 0.4, viscosity: 0.5, pressure: 0.56, gravity: -0.12, depth: 0.52, diffusion: 0.62, tension: 0.62, mix: 0.72 },
      curve: makeCurve(302, { mid: 1.1, noise: 1.0, bumps: [[0.35, 3.4, 0.06], [0.55, 2.1, 0.06], [0.75, 2.8, 0.07]] }),
      lfoDepth: [0.38, 0.3], seqDepth: [0.76, 0.54]
    },
    {
      family: 'ripple', name: 'Droplet Choir', mode: 'bell', resonance: 0.5, amount: 0.72,
      params: { flow: 0.36, ripple: 0.98, turbulence: 0.25, viscosity: 0.62, pressure: 0.62, gravity: 0.02, depth: 0.58, diffusion: 0.55, tension: 0.74, mix: 0.68 },
      curve: makeCurve(303, { mid: 1.8, noise: 0.6, bumps: [[0.3, 3.8, 0.07], [0.6, 3.0, 0.07], [0.82, 2.2, 0.08]] }),
      lfoDepth: [0.42, 0.24], seqDepth: [0.7, 0.62]
    },
    {
      family: 'ripple', name: 'Concentric', mode: 'notch', resonance: 0.44, amount: 0.82,
      params: { flow: 0.3, ripple: 1.0, turbulence: 0.18, viscosity: 0.7, pressure: 0.76, gravity: 0, depth: 0.7, diffusion: 0.35, tension: 0.82, mix: 0.8 },
      curve: makeCurve(304, { mid: 2.4, noise: 0.5, bumps: [[0.18, 3.2, 0.08], [0.5, 2.6, 0.08], [0.82, 3.5, 0.08]] }),
      lfoDepth: [0.35, 0.25], seqDepth: [0.88, 0.5]
    },
    {
      family: 'ripple', name: 'Pebble Beach', mode: 'bandpass', resonance: 0.34, amount: 0.74,
      params: { flow: 0.55, ripple: 0.82, turbulence: 0.58, viscosity: 0.44, pressure: 0.5, gravity: -0.28, depth: 0.48, diffusion: 0.58, tension: 0.54, mix: 0.75 },
      curve: makeCurve(305, { tilt: -0.6, mid: 1.3, noise: 1.3, bumps: [[0.42, 3.2, 0.1], [0.7, -2.1, 0.09]] }),
      lfoDepth: [0.48, 0.32], seqDepth: [0.82, 0.58]
    },
    {
      family: 'ripple', name: 'Interference', mode: 'bell', resonance: 0.56, amount: 0.88,
      params: { flow: 0.48, ripple: 0.9, turbulence: 0.42, viscosity: 0.6, pressure: 0.8, gravity: 0.18, depth: 0.56, diffusion: 0.74, tension: 0.6, mix: 0.82 },
      curve: makeCurve(306, { mid: 2.0, noise: 1.4, bumps: [[0.26, 4.0, 0.07], [0.52, -3.5, 0.07], [0.78, 4.2, 0.07]] }),
      lfoDepth: [0.62, 0.4], seqDepth: [0.9, 0.66]
    },

    // ── 04 · vortex
    {
      family: 'vortex', name: 'Coriolis', mode: 'bell', resonance: 0.44, amount: 0.8,
      params: { flow: 0.92, ripple: 0.3, turbulence: 0.5, viscosity: 0.36, pressure: 0.6, gravity: 0.18, depth: 0.42, diffusion: 0.3, tension: 0.4, mix: 0.8 },
      curve: makeCurve(401, { tilt: -1.2, mid: 2.3, noise: 1.1, bumps: [[0.38, 4.0, 0.1], [0.64, -2.4, 0.08], [0.86, 3.4, 0.08]] }),
      lfoDepth: [0.72, 0.54], seqDepth: [0.56, 0.44]
    },
    {
      family: 'vortex', name: 'Whirlpool', mode: 'bell', resonance: 0.52, amount: 0.84,
      params: { flow: 0.88, ripple: 0.48, turbulence: 0.55, viscosity: 0.48, pressure: 0.72, gravity: 0.24, depth: 0.5, diffusion: 0.44, tension: 0.46, mix: 0.84 },
      curve: makeCurve(402, { mid: 3.2, noise: 1.2, bumps: [[0.25, -3.4, 0.1], [0.52, 4.8, 0.1], [0.78, -2.0, 0.08]] }),
      lfoDepth: [0.78, 0.5], seqDepth: [0.64, 0.48]
    },
    {
      family: 'vortex', name: 'Maelstrom', mode: 'notch', resonance: 0.66, amount: 0.94,
      params: { flow: 0.98, ripple: 0.62, turbulence: 0.78, viscosity: 0.24, pressure: 0.85, gravity: 0.4, depth: 0.3, diffusion: 0.5, tension: 0.3, mix: 0.9 },
      curve: makeCurve(403, { mid: 3.5, noise: 1.8, bumps: [[0.2, 5.0, 0.08], [0.42, -4.2, 0.08], [0.64, 5.2, 0.08], [0.86, -3.5, 0.07]] }),
      lfoDepth: [0.9, 0.72], seqDepth: [0.74, 0.58]
    },
    {
      family: 'vortex', name: 'Twin Gyre', mode: 'bell', resonance: 0.48, amount: 0.86,
      params: { flow: 0.82, ripple: 0.58, turbulence: 0.62, viscosity: 0.42, pressure: 0.65, gravity: -0.35, depth: 0.38, diffusion: 0.68, tension: 0.48, mix: 0.81 },
      curve: makeCurve(404, { mid: 2.6, noise: 1.0, bumps: [[0.3, 4.6, 0.12], [0.68, 4.2, 0.12], [0.5, -4.0, 0.06]] }),
      lfoDepth: [0.7, 0.66], seqDepth: [0.6, 0.52]
    },
    {
      family: 'vortex', name: 'Eye Wall', mode: 'bandpass', resonance: 0.58, amount: 0.9,
      params: { flow: 0.9, ripple: 0.72, turbulence: 0.7, viscosity: 0.3, pressure: 0.78, gravity: 0.1, depth: 0.34, diffusion: 0.42, tension: 0.36, mix: 0.87 },
      curve: makeCurve(405, { mid: 3.4, noise: 1.1, bumps: [[0.48, 5.8, 0.06], [0.28, -3.6, 0.08], [0.72, -2.4, 0.1]] }),
      lfoDepth: [0.86, 0.62], seqDepth: [0.72, 0.56]
    },
    {
      family: 'vortex', name: 'Black Tide', mode: 'lowpass', resonance: 0.62, amount: 0.82,
      params: { flow: 0.74, ripple: 0.66, turbulence: 0.6, viscosity: 0.56, pressure: 0.7, gravity: -0.55, depth: 0.62, diffusion: 0.55, tension: 0.5, mix: 0.78 },
      curve: makeCurve(406, { tilt: 2.8, mid: 1.4, noise: 0.9, bumps: [[0.15, 4.2, 0.12], [0.48, -2.8, 0.1], [0.8, 1.5, 0.12]] }),
      lfoDepth: [0.64, 0.5], seqDepth: [0.62, 0.46]
    },

    // ── 05 · storms
    {
      family: 'storms', name: 'Storms', mode: 'notch', resonance: 0.6, amount: 0.92,
      params: { flow: 1.0, ripple: 0.85, turbulence: 1.0, viscosity: 0.18, pressure: 0.9, gravity: 0.35, depth: 0.24, diffusion: 0.66, tension: 0.18, mix: 0.92 },
      curve: makeCurve(501, { mid: 2.2, noise: 2.6, bumps: [[0.2, -4.0, 0.08], [0.4, 6.0, 0.06], [0.62, -4.6, 0.07], [0.84, 5.2, 0.06]] }),
      lfoDepth: [0.92, 0.74], seqDepth: [0.88, 0.7]
    },
    {
      family: 'storms', name: 'Squall Line', mode: 'highpass', resonance: 0.56, amount: 0.9,
      params: { flow: 0.96, ripple: 0.72, turbulence: 0.92, viscosity: 0.22, pressure: 0.82, gravity: 0.42, depth: 0.26, diffusion: 0.58, tension: 0.2, mix: 0.9 },
      curve: makeCurve(502, { tilt: -2.1, mid: 2.4, noise: 2.2, bumps: [[0.3, 5.2, 0.07], [0.55, -4.2, 0.08], [0.8, 5.6, 0.06]] }),
      lfoDepth: [0.88, 0.62], seqDepth: [0.82, 0.64]
    },
    {
      family: 'storms', name: 'Pressure Front', mode: 'bell', resonance: 0.64, amount: 0.92,
      params: { flow: 0.74, ripple: 0.6, turbulence: 0.86, viscosity: 0.32, pressure: 0.98, gravity: 0.3, depth: 0.35, diffusion: 0.7, tension: 0.28, mix: 0.88 },
      curve: makeCurve(503, { mid: 2.8, noise: 2.0, bumps: [[0.25, 4.6, 0.1], [0.52, 6.2, 0.06], [0.75, -3.6, 0.08]] }),
      lfoDepth: [0.8, 0.58], seqDepth: [0.84, 0.62]
    },
    {
      family: 'storms', name: 'Whitewater', mode: 'notch', resonance: 0.7, amount: 1.0,
      params: { flow: 1.0, ripple: 0.9, turbulence: 1.0, viscosity: 0.12, pressure: 1.0, gravity: -0.1, depth: 0.16, diffusion: 0.82, tension: 0.14, mix: 0.95 },
      curve: makeCurve(504, { mid: 3.0, noise: 3.2, bumps: [[0.18, 6.4, 0.05], [0.38, -5.0, 0.05], [0.58, 6.8, 0.05], [0.78, -5.2, 0.05], [0.93, 4.4, 0.05]] }),
      lfoDepth: [1.0, 0.86], seqDepth: [0.94, 0.78]
    },
    {
      family: 'storms', name: 'Breakwater', mode: 'lowpass', resonance: 0.48, amount: 0.84,
      params: { flow: 0.88, ripple: 0.78, turbulence: 0.9, viscosity: 0.4, pressure: 0.84, gravity: 0.28, depth: 0.4, diffusion: 0.5, tension: 0.36, mix: 0.86 },
      curve: makeCurve(505, { tilt: 2.2, mid: 1.8, noise: 1.9, bumps: [[0.34, 4.8, 0.1], [0.64, -3.2, 0.09], [0.9, 2.6, 0.08]] }),
      lfoDepth: [0.76, 0.54], seqDepth: [0.78, 0.58]
    },
    {
      family: 'storms', name: 'Undertow Storm', mode: 'bandpass', resonance: 0.58, amount: 0.94,
      params: { flow: 0.92, ripple: 0.68, turbulence: 0.84, viscosity: 0.46, pressure: 0.8, gravity: -0.4, depth: 0.44, diffusion: 0.6, tension: 0.38, mix: 0.9 },
      curve: makeCurve(506, { tilt: -2.4, mid: 2.6, noise: 2.4, bumps: [[0.36, 5.8, 0.09], [0.6, -4.4, 0.08], [0.83, 4.0, 0.08]] }),
      lfoDepth: [0.84, 0.68], seqDepth: [0.86, 0.68]
    },

    // ── 06 · abyss
    {
      family: 'abyss', name: 'Abyss', mode: 'lowpass', resonance: 0.44, amount: 0.62,
      params: { flow: 0.22, ripple: 0.32, turbulence: 0.3, viscosity: 0.9, pressure: 0.55, gravity: -0.5, depth: 0.86, diffusion: 0.62, tension: 0.82, mix: 0.62 },
      curve: makeCurve(601, { tilt: 3.4, mid: 0.4, noise: 0.5, bumps: [[0.12, 4.6, 0.12], [0.44, -1.8, 0.15]] }),
      lfoDepth: [0.32, 0.2], seqDepth: [0.22, 0.16]
    },
    {
      family: 'abyss', name: 'Midnight Trench', mode: 'lowpass', resonance: 0.38, amount: 0.56,
      params: { flow: 0.16, ripple: 0.26, turbulence: 0.22, viscosity: 0.94, pressure: 0.65, gravity: -0.58, depth: 0.9, diffusion: 0.5, tension: 0.88, mix: 0.58 },
      curve: makeCurve(602, { tilt: 4.0, mid: 0.2, noise: 0.4, bumps: [[0.1, 5.2, 0.1], [0.5, -2.2, 0.2]] }),
      lfoDepth: [0.24, 0.18], seqDepth: [0.16, 0.12]
    },
    {
      family: 'abyss', name: 'Hadal Drift', mode: 'lowpass', resonance: 0.34, amount: 0.6,
      params: { flow: 0.28, ripple: 0.34, turbulence: 0.32, viscosity: 0.88, pressure: 0.6, gravity: -0.46, depth: 0.84, diffusion: 0.72, tension: 0.8, mix: 0.64 },
      curve: makeCurve(603, { tilt: 3.0, mid: 0.7, noise: 0.6, bumps: [[0.18, 3.6, 0.16], [0.58, -1.4, 0.18]] }),
      lfoDepth: [0.3, 0.24], seqDepth: [0.2, 0.16]
    },
    {
      family: 'abyss', name: 'Deep Resonance', mode: 'bell', resonance: 0.72, amount: 0.74,
      params: { flow: 0.2, ripple: 0.56, turbulence: 0.36, viscosity: 0.84, pressure: 0.92, gravity: -0.38, depth: 0.78, diffusion: 0.4, tension: 0.76, mix: 0.72 },
      curve: makeCurve(604, { tilt: 3.8, mid: 0.8, noise: 0.5, bumps: [[0.16, 5.8, 0.1], [0.5, 2.2, 0.1], [0.84, -1.5, 0.1]] }),
      lfoDepth: [0.38, 0.24], seqDepth: [0.26, 0.18]
    },
    {
      family: 'abyss', name: 'Submerged Bell', mode: 'bell', resonance: 0.52, amount: 0.68,
      params: { flow: 0.24, ripple: 0.64, turbulence: 0.28, viscosity: 0.82, pressure: 0.86, gravity: -0.2, depth: 0.8, diffusion: 0.48, tension: 0.84, mix: 0.68 },
      curve: makeCurve(605, { tilt: 2.6, mid: 1.0, noise: 0.45, bumps: [[0.24, 3.4, 0.12], [0.66, 4.8, 0.08], [0.9, 2.2, 0.08]] }),
      lfoDepth: [0.3, 0.22], seqDepth: [0.24, 0.18]
    },
    {
      family: 'abyss', name: 'Slow Sink', mode: 'lowpass', resonance: 0.3, amount: 0.48,
      params: { flow: 0.12, ripple: 0.28, turbulence: 0.18, viscosity: 1.0, pressure: 0.5, gravity: -0.65, depth: 0.94, diffusion: 0.35, tension: 0.94, mix: 0.6 },
      curve: makeCurve(606, { tilt: 4.6, mid: 0.1, noise: 0.3, bumps: [[0.08, 5.8, 0.08], [0.46, -2.4, 0.22]] }),
      lfoDepth: [0.18, 0.14], seqDepth: [0.12, 0.1]
    },

    // ── init / lab
    {
      family: 'init', name: 'Init Fluid', mode: 'bell', resonance: 0.3, amount: 0,
      params: { flow: 0, ripple: 0, turbulence: 0, viscosity: 0.5, pressure: 0, gravity: 0, depth: 0.5, diffusion: 0, tension: 0.5, mix: 0.5 },
      curve: makeCurve(1, { zero: true }),
      lfoDepth: [0, 0], seqDepth: [0, 0], lfoOn: false, seqOn: false, envAmount: 0
    },
    {
      family: 'init', name: 'Liquid Mirror', mode: 'bell', resonance: 0.26, amount: 0.45,
      params: { flow: 0.3, ripple: 0.6, turbulence: 0.15, viscosity: 0.8, pressure: 0.4, gravity: 0, depth: 0.7, diffusion: 0.7, tension: 0.9, mix: 0.67 },
      curve: makeCurve(701, { mid: 1.0, noise: 0.2, bumps: [[0.5, 1.4, 0.2]] }),
      lfoDepth: [0.24, 0.16], seqDepth: [0.2, 0.14]
    },
    {
      family: 'init', name: 'Silver Rain', mode: 'bell', resonance: 0.42, amount: 0.66,
      params: { flow: 0.5, ripple: 0.84, turbulence: 0.3, viscosity: 0.55, pressure: 0.62, gravity: 0.08, depth: 0.6, diffusion: 0.56, tension: 0.64, mix: 0.75 },
      curve: makeCurve(702, { tilt: -1.8, mid: 1.6, noise: 0.8, bumps: [[0.46, 3.2, 0.08], [0.7, 3.8, 0.07], [0.9, 2.2, 0.08]] }),
      lfoDepth: [0.44, 0.3], seqDepth: [0.52, 0.36]
    }
  ];

  const PRESET_INDEX = new Map(PRESETS.map((p, i) => [p.name, i]));

  /* ───────────────────────── state ───────────────────────── */

  const initialPreset = PRESETS.find(p => p.name === 'Vortex Currents') || PRESETS[0];
  const state = {
    presetName: initialPreset.name,
    presetFamily: initialPreset.family,
    presetIndex: PRESET_INDEX.get(initialPreset.name),
    dirty: false,
    params: { ...DEFAULT_PARAMS, ...initialPreset.params },
    bands: 32,
    bandGains: generateCurve(32, initialPreset.curve),
    effectiveGains: new Float32Array(32),
    mode: initialPreset.mode || 'bell',
    resonance: initialPreset.resonance ?? 0.42,
    effectiveResonance: initialPreset.resonance ?? 0.42,
    bandAmount: initialPreset.amount ?? 0.76,
    selectedBand: 16,
    soloBand: false,
    powered: true,
    simPaused: false,
    layer: 'surface',
    seed: initialPreset.curve.seed || 73104,
    deterministic: true,
    tempo: 124,
    linkTempo: true,
    snap: '1/16',
    fluidEnabled: true,
    lfos: [
      { enabled: true, rate: '1/4', depth: initialPreset.lfoDepth?.[0] ?? 0.68, phaseOffset: 0, shape: 'sine', phasePos: 0.17, out: 0 },
      { enabled: true, rate: '1/8', depth: initialPreset.lfoDepth?.[1] ?? 0.42, phaseOffset: 0.5, shape: 'triangle', phasePos: 0.58, out: 0 }
    ],
    seqs: [
      { enabled: true, steps: 16, depth: initialPreset.seqDepth?.[0] ?? 0.71, swing: 0.15, current: 0, lastGlobal: -1, pattern: [0.92, 0.48, 0.66, 0.24, 0.82, 0.38, 0.58, 0.18, 0.88, 0.44, 0.72, 0.32, 0.78, 0.52, 0.62, 0.26] },
      { enabled: true, steps: 16, depth: initialPreset.seqDepth?.[1] ?? 0.38, swing: 0, current: 0, lastGlobal: -1, pattern: [0.3, 0.74, 0.42, 0.88, 0.24, 0.62, 0.36, 0.8, 0.28, 0.68, 0.46, 0.94, 0.2, 0.56, 0.34, 0.86] }
    ],
    env: {
      enabled: true, attack: 12, release: 240, amount: initialPreset.envAmount ?? 0.56,
      sensitivity: 0.62, value: 0, level: 0, history: new Float32Array(96)
    },
    routes: {
      fluid: { gain: 1, res: 0.55, depth: 1, disturb: 1, flow: 1, turb: 1, stereo: 0.2, out: 0 },
      lfo1: { gain: 0.9, res: 0, depth: 0, disturb: 0, flow: 0, turb: 0, stereo: 0.2, out: 0 },
      lfo2: { gain: 0.8, res: 0, depth: 0, disturb: 0, flow: 0, turb: 0, stereo: 0.5, out: 0 },
      seq1: { gain: 0.65, res: 0, depth: 0, disturb: 1, flow: 0, turb: 0, stereo: 0.25, out: 0 },
      seq2: { gain: 0.42, res: 0, depth: 0, disturb: 0.8, flow: 0, turb: 0, stereo: 0.4, out: 0 },
      env: { gain: 0.6, res: 0, depth: 0, disturb: 0, flow: 0, turb: 0, stereo: 0, out: 0.3 },
      transient: { gain: 0, res: 0, depth: 0, disturb: 1, flow: 0, turb: 0, stereo: 0, out: 0 },
      midi: { gain: 0, res: 0, depth: 0, disturb: 1, flow: 0, turb: 0, stereo: 0, out: 0 }
    },
    globalBeat: 0,
    simTime: 0,
    audioStarted: false,
    playing: false,
    handles: []
  };

  if (initialPreset.lfoOn === false) {
    state.lfos.forEach(l => l.enabled = false);
  }
  if (initialPreset.seqOn === false) {
    state.seqs.forEach(s => s.enabled = false);
  }
  for (let i = 0; i < state.effectiveGains.length; i++) state.effectiveGains[i] = state.bandGains[i];

  /* ───────────────────────── shared UI references ───────────────────────── */

  const ui = {
    app: $('#app'),
    visualPanel: $('#visualPanel'),
    visual: $('#visual'),
    knobRow: $('#knobRow'),
    bandBank: $('#bandBank'),
    bandSegments: $('#bandSegments'),
    modeButtons: $('#modeButtons'),
    headerModeIcon: $('#headerModeIcon'),
    headerModeName: $('#headerModeName'),
    modeDrop: $('#modeDrop'),
    modePopover: $('#modePopover'),
    presetDisplay: $('#presetDisplay'),
    presetName: $('#presetName'),
    dirtyDot: $('#dirtyDot'),
    presetPopover: $('#presetPopover'),
    presetGroups: $('#presetGroups'),
    resSlider: $('#resSlider'),
    amountSlider: $('#amountSlider'),
    resValue: $('#resValue'),
    amountValue: $('#amountValue'),
    selectedBandLabel: $('#selectedBandLabel'),
    bandSolo: $('#bandSolo'),
    modGrid: $('#modGrid'),
    routingTable: $('#routingTable'),
    envCanvas: $('#envCanvas'),
    envControls: $('#envControls'),
    meters: { l: $('#meterL'), r: $('#meterR'), lt: $('#meterLText'), rt: $('#meterRText') },
    statusText: $('#statusText'),
    statusLight: $('#statusLight'),
    statusSpecs: $('#statusSpecs'),
    sourceName: $('#sourceName'),
    audioState: $('#audioState'),
    fieldStatus: $('#fieldStatus'),
    visualHint: $('#visualHint'),
    pauseBtn: $('#pauseBtn'),
    transportIcon: $('#transportIcon'),
    demoTransport: $('#demoTransport'),
    settingsBands: $('#settingsBands'),
    seedValue: $('#seedValue'),
    toast: $('#toast')
  };

  let ctx2d = null;
  let visualW = 0, visualH = 0, visualDpr = 1;
  let visualGeom = null;
  let dragHandle = null;
  let surfacePointer = null;
  let hoverHandle = -1;
  let toastTimer = 0;
  let knobTimer = 0;
  let meterTimer = 0;
  let audioTimer = 0;
  let envTimer = 0;
  let previewTimer = 0;
  let lastVisualDraw = 0;
  let lastFrame = performance.now();

  const bigKnobs = [];
  const miniKnobs = [];
  const uiRefs = {
    lfoWaves: [],
    lfoCards: [],
    seqSteps: [],
    seqCards: [],
    envWave: null,
    fluidPreview: null
  };

  /* ───────────────────────── fluid simulation ───────────────────────── */

  class FluidEngine {
    constructor(cols, rows, seed) {
      this.cols = cols;
      this.rows = rows;
      this.seed = seed;
      this.events = [];
      this.time = 0;
      this.nextRipple = 0.2;
      this.mod = new Float32Array(32);
      this.prevScale = 20;
      this.reset(seed);
    }

    reset(seed = this.seed) {
      this.seed = seed;
      this.rng = mulberry32(seed);
      const size = this.cols * this.rows;
      this.h = new Float32Array(size);
      this.vel = new Float32Array(size);
      this.tmp = new Float32Array(size);
      this.events.length = 0;
      this.time = 0;
      this.nextRipple = 0.18;
      this.mod.fill(0);
      this.prevScale = 20;
    }

    idx(x, y) {
      return y * this.cols + x;
    }

    addDisturbance(nx, ny, strength = 1, radius = 1.2) {
      const cx = clamp(nx, 0.03, 0.97) * (this.cols - 1);
      const cy = clamp(ny, 0.03, 0.97) * (this.rows - 1);
      const r = Math.max(0.8, radius);
      const amp = strength * (0.055 + state.params.pressure * 0.05);
      for (let y = Math.max(1, Math.floor(cy - r * 4)); y <= Math.min(this.rows - 2, Math.ceil(cy + r * 4)); y++) {
        for (let x = Math.max(1, Math.floor(cx - r * 4)); x <= Math.min(this.cols - 2, Math.ceil(cx + r * 4)); x++) {
          const dx = x - cx, dy = y - cy;
          const d2 = dx * dx + dy * dy;
          const fall = Math.exp(-d2 / (2 * r * r));
          const i = this.idx(x, y);
          this.h[i] += amp * fall;
          this.vel[i] += amp * fall * 0.6;
        }
      }
      this.events.push({
        x: clamp(nx, 0.02, 0.98), y: clamp(ny, 0.02, 0.98),
        age: 0, strength: clamp(strength, 0.1, 1.5),
        drift: (this.rng() - 0.5) * 0.04
      });
      if (this.events.length > 18) this.events.shift();
    }

    triggerRing(nx, ny, strength = 0.7) {
      this.addDisturbance(nx, ny, strength, 0.55 + this.rng() * 0.7);
    }

    substep(dt, p) {
      const cols = this.cols, rows = this.rows;
      const h = this.h, v = this.vel;
      const c2 = clamp(0.036 + p.pressure * 0.052, 0.018, 0.115);
      const damping = clamp(1 - (0.0018 + p.viscosity * 0.0135 + p.depth * 0.006), 0.97, 0.9994);

      // small noise energy from turbulence
      const injections = 1 + Math.floor(p.turbulence * 10);
      for (let n = 0; n < injections; n++) {
        const x = 2 + Math.floor(this.rng() * (cols - 4));
        const y = 2 + Math.floor(this.rng() * (rows - 4));
        const i = this.idx(x, y);
        const force = (this.rng() * 2 - 1) * p.turbulence * 0.002;
        v[i] += force;
        h[i] += force * 0.3;
      }

      const windPhase = this.time * (0.55 + p.flow * 1.9);
      const windDrive = p.flow * (0.00055 + p.pressure * 0.0007);
      for (let y = 1; y < rows - 1; y++) {
        for (let x = 1; x < cols - 1; x++) {
          const i = this.idx(x, y);
          const lap = h[i - 1] + h[i + 1] + h[i - cols] + h[i + cols] - 4 * h[i];
          v[i] += lap * c2;
          if (windDrive > 0.00001) {
            const wind = Math.sin(x * 0.19 + y * 0.062 - windPhase) * 0.64
              + Math.sin(x * 0.083 - y * 0.104 + windPhase * 0.63) * 0.36;
            v[i] += wind * windDrive;
          }
          v[i] *= damping;
          h[i] += v[i];
          h[i] = clamp(h[i], -1.2, 1.2);
          v[i] = clamp(v[i], -0.45, 0.45);
        }
      }

      // surface tension and diffusion: constrained, energy-preserving smoothing
      const smooth = clamp(p.tension * 0.012 + p.diffusion * 0.014, 0, 0.026);
      if (smooth > 0.001) {
        const tmp = this.tmp;
        for (let y = 1; y < rows - 1; y++) {
          for (let x = 1; x < cols - 1; x++) {
            const i = this.idx(x, y);
            tmp[i] = h[i] * (1 - smooth) + (h[i - 1] + h[i + 1] + h[i - cols] + h[i + cols]) * (smooth * 0.25);
          }
        }
        for (let y = 1; y < rows - 1; y++) {
          for (let x = 1; x < cols - 1; x++) {
            const i = this.idx(x, y);
            h[i] = tmp[i];
          }
        }
      }

      // Remove the DC component so the field behaves as displacement around a
      // rest surface instead of accumulating a positive offset.
      let mean = 0;
      for (let i = 0; i < h.length; i++) mean += h[i];
      mean /= h.length;
      for (let i = 0; i < h.length; i++) h[i] -= mean;

      // Keep the musical field inside a stable energy envelope. The controller
      // scales the whole surface rather than clipping individual samples, which
      // preserves interference patterns and prevents saturated wave plateaus.
      let sq = 0;
      for (let i = 0; i < h.length; i++) sq += h[i] * h[i];
      const rms = Math.sqrt(sq / h.length);
      const targetRms = 0.085 + p.pressure * 0.052;
      if (rms > targetRms && rms > 0.00001) {
        const scale = targetRms / rms;
        for (let i = 0; i < h.length; i++) {
          h[i] *= scale;
          v[i] *= scale;
        }
      }

      // directional drift of disturbances
      for (const e of this.events) {
        e.age += dt;
        e.x += (p.flow - 0.5) * dt * 0.03 + e.drift * dt;
        if (e.x < 0.02 || e.x > 0.98) e.drift *= -1;
        e.x = clamp(e.x, 0.02, 0.98);
      }
      this.events = this.events.filter(e => e.age < 6.4);
    }

    step(dt, p) {
      if (!state.fluidEnabled) return;
      this.time += dt;
      if (p.ripple > 0.02) {
        const rate = 0.32 + p.ripple * 4.5;
        if (this.time > this.nextRipple) {
          const x = 0.12 + this.rng() * 0.76;
          const y = 0.2 + this.rng() * 0.65;
          const strength = (0.18 + p.ripple * 0.55) * (0.7 + this.rng() * 0.6);
          this.triggerRing(x, y, strength);
          this.nextRipple = this.time + (1 / rate) * (0.58 + this.rng() * 0.85);
        }
      }
      // two fixed-ish substeps give an effective 120 Hz field at 60 fps
      this.substep(dt / 2, p);
      this.substep(dt / 2, p);
    }

    getEnergy() {
      let e = 0;
      const h = this.h;
      for (let i = 0; i < h.length; i += 7) e += h[i] * h[i];
      return Math.sqrt(e / Math.ceil(h.length / 7));
    }

    getMaxAbs() {
      let m = 0;
      const h = this.h;
      for (let i = 0; i < h.length; i += 2) {
        const v = Math.abs(h[i]);
        if (v > m) m = v;
      }
      return m;
    }

    getModulation(n) {
      if (this.mod.length !== n) this.mod = new Float32Array(n);
      const out = new Float32Array(n);
      if (!state.fluidEnabled) return out;
      const p = state.params;
      const cols = this.cols, rows = this.rows;
      const flowPhase = (this.time * (0.02 + p.flow * 0.06)) % 1;

      for (let b = 0; b < n; b++) {
        let cx = ((b + 0.5) / n + (flowPhase - 0.5) * 0.035 * p.flow) * (cols - 1);
        cx = clamp(cx, 0, cols - 1);
        const x0 = Math.floor(cx), x1 = Math.min(cols - 1, x0 + 1);
        const fx = cx - x0;
        let sum = 0, sq = 0;
        for (let y = 1; y < rows - 1; y += 2) {
          const i0 = this.idx(x0, y), i1 = this.idx(x1, y);
          const val = this.h[i0] * (1 - fx) + this.h[i1] * fx;
          sum += val;
          sq += val * val;
        }
        const count = Math.ceil((rows - 2) / 2);
        const sign = sum >= 0 ? 1 : -1;
        let val = Math.tanh(Math.sqrt(sq / count) * (5.5 + p.pressure * 5.0)) * sign;
        const smear = clamp(0.16 + (1 - p.viscosity) * 0.52, 0.08, 0.82);
        this.mod[b] = lerp(this.mod[b] || 0, val, smear);
        out[b] = this.mod[b];
      }

      // diffusion between adjacent bands
      const spread = clamp(p.diffusion * 1.7, 0, 1.5);
      if (spread > 0.02) {
        const temp = new Float32Array(n);
        for (let b = 0; b < n; b++) {
          const l = out[Math.max(0, b - 1)], r = out[Math.min(n - 1, b + 1)];
          temp[b] = out[b] * (1 - spread * 0.42) + (l + r) * spread * 0.21;
        }
        out.set(temp);
      }

      // Emphasise travelling structure over the slow basin-wide mode. A broad
      // standing wave would otherwise read as a static spectral tilt.
      const broad = new Float32Array(n);
      const radius = Math.max(2, Math.round(n / 8));
      for (let b = 0; b < n; b++) {
        let sum = 0, count = 0;
        for (let k = -radius; k <= radius; k++) {
          const j = b + k;
          if (j >= 0 && j < n) { sum += out[j]; count++; }
        }
        broad[b] = sum / Math.max(1, count);
      }
      for (let b = 0; b < n; b++) out[b] = lerp(out[b], out[b] - broad[b], 0.72);

      // gravity biases the field toward low or high bands
      if (Math.abs(p.gravity) > 0.005) {
        for (let b = 0; b < n; b++) {
          const x = n === 1 ? 0.5 : b / (n - 1);
          out[b] += p.gravity * (x - 0.5) * 0.4;
        }
      }

      const scale = 0.34 + p.depth * 1.0;
      for (let b = 0; b < n; b++) out[b] = clamp(out[b] * scale, -1.15, 1.15);
      return out;
    }
  }

  const fluid = new FluidEngine(64, 40, state.seed);

  /* ───────────────────────── audio engine ───────────────────────── */

  function buildDemoBuffer(context) {
    const sr = 22050;
    const duration = 12;
    const len = Math.floor(sr * duration);
    const buffer = context.createBuffer(2, len, sr);
    const L = buffer.getChannelData(0);
    const R = buffer.getChannelData(1);
    const chords = [
      [55, 82.41, 110, 164.81, 220, 329.63],
      [43.65, 65.41, 87.31, 130.81, 174.61, 261.63],
      [49, 73.42, 98, 146.83, 196, 293.66]
    ];
    const chordDur = duration / chords.length;
    const phases = chords.map(ch => ch.map(() => Math.random() * TAU));
    const padFade = 0.34;

    for (let s = 0; s < len; s++) {
      const t = s / sr;
      const seg = Math.floor(t / chordDur);
      const local = t - seg * chordDur;
      const next = (seg + 1) % chords.length;
      let cross = 0;
      if (local > chordDur - padFade) {
        cross = ease((local - (chordDur - padFade)) / padFade);
      }
      let l = 0, r = 0;
      for (let c = 0; c < 2; c++) {
        const ci = c === 0 ? seg : next;
        const ch = chords[ci];
        const gain = c === 0 ? (1 - cross) : cross;
        if (gain <= 0) continue;
        for (let ni = 0; ni < ch.length; ni++) {
          const f = ch[ni];
          const ph = phases[ci][ni];
          const drift = Math.sin(t * (0.07 + ni * 0.013) + ni) * 0.0018;
          const p1 = t * TAU * (f + drift) + ph;
          const p2 = p1 * 2.002;
          const p3 = p1 * 3.006;
          const note = Math.sin(p1) + Math.sin(p2) * 0.28 + Math.sin(p3) * 0.13;
          const env = 0.042 / (1 + ni * 0.5) * gain;
          const pan = ni % 2 === 0 ? 0.66 : 0.34;
          l += note * env * (0.35 + pan * 0.9);
          r += note * env * (0.35 + (1 - pan) * 0.9);
        }
      }
      // slow liquid noise
      const noise = (Math.random() * 2 - 1) * 0.0024;
      l += noise;
      r += noise * 0.84;
      const breathe = 0.72 + Math.sin(t * 0.22) * 0.16 + Math.sin(t * 0.083 + 1.4) * 0.08;
      L[s] = l * breathe;
      R[s] = r * breathe;
    }

    // sparse plucks excite the upper bands
    const plucks = [0.8, 2.7, 4.35, 6.15, 7.6, 9.8, 11.15];
    plucks.forEach((pt, index) => {
      const base = [440, 523.25, 659.25, 392, 587.33, 783.99, 493.88][index % 7];
      const start = Math.floor(pt * sr);
      const life = Math.floor(sr * 1.4);
      for (let n = 0; n < life && start + n < len; n++) {
        const tt = n / sr;
        const env = Math.exp(-tt * (3.8 + index * 0.35)) * 0.065;
        const tone = Math.sin(TAU * base * tt) + Math.sin(TAU * base * 2.01 * tt) * 0.36 + Math.sin(TAU * base * 3.99 * tt) * 0.12;
        const pan = index % 2 ? 0.7 : 0.3;
        L[start + n] += tone * env * (1.15 - pan);
        R[start + n] += tone * env * pan;
      }
    });

    // normalise and apply short fades at loop edges
    let peak = 0;
    for (let i = 0; i < len; i++) peak = Math.max(peak, Math.abs(L[i]), Math.abs(R[i]));
    const norm = peak > 0 ? 0.62 / peak : 1;
    const fadeLen = Math.floor(sr * 0.22);
    for (let i = 0; i < len; i++) {
      let fade = norm;
      if (i < fadeLen) fade *= i / fadeLen;
      if (i > len - fadeLen) fade *= (len - i) / fadeLen;
      L[i] *= fade;
      R[i] *= fade;
    }
    return buffer;
  }

  class AudioEngine {
    constructor() {
      this.ctx = null;
      this.started = false;
      this.playing = false;
      this.bandCount = state.bands;
      this.bandNodes = [];
      this.bandCenters = [];
      this.centers = [];
      this.demoBuffer = null;
      this.currentSource = null;
      this.currentKind = 'none';
      this.sourceLabel = 'BUILT-IN DEMO';
      this.fileBuffer = null;
      this.sourceGain = null;
      this.bypass = false;
      this.bufL = null;
      this.bufR = null;
      this.envBuf = null;
      this.lastLevels = [-100, -100];
      this.smoothL = -80;
      this.smoothR = -80;
    }

    async ensure() {
      if (this.ctx) {
        if (this.ctx.state === 'suspended') await this.ctx.resume();
        this.started = true;
        state.audioStarted = true;
        updateAudioStatus();
        return;
      }
      const Ctx = window.AudioContext || window.webkitAudioContext;
      if (!Ctx) throw new Error('Web Audio is not supported in this browser.');
      const ctx = new Ctx({ latencyHint: 'interactive' });
      this.ctx = ctx;

      this.inputGain = ctx.createGain();
      this.inputGain.gain.value = 0.74;
      this.bankIn = ctx.createGain();
      this.dry = ctx.createGain();
      this.wet = ctx.createGain();
      this.out = ctx.createGain();
      this.masterFilter = ctx.createBiquadFilter();
      this.masterFilter.type = 'peaking';
      this.masterFilter.frequency.value = 1100;
      this.masterFilter.Q.value = 0.9;
      this.masterFilter.gain.value = 0;

      this.combDelay = ctx.createDelay(0.08);
      this.combDelay.delayTime.value = 0.0046;
      this.combFB = ctx.createGain();
      this.combFB.gain.value = 0.42;
      this.combReturn = ctx.createGain();
      this.combReturn.gain.value = 0;

      this.comp = ctx.createDynamicsCompressor();
      this.comp.threshold.value = -5;
      this.comp.knee.value = 6;
      this.comp.ratio.value = 5;
      this.comp.attack.value = 0.004;
      this.comp.release.value = 0.17;

      this.master = ctx.createGain();
      this.master.gain.value = 0.7;

      this.splitter = ctx.createChannelSplitter(2);
      this.analyserL = ctx.createAnalyser();
      this.analyserR = ctx.createAnalyser();
      this.analyserL.fftSize = 1024;
      this.analyserR.fftSize = 1024;
      this.analyserL.smoothingTimeConstant = 0.7;
      this.analyserR.smoothingTimeConstant = 0.7;
      this.bufL = new Float32Array(this.analyserL.fftSize);
      this.bufR = new Float32Array(this.analyserR.fftSize);
      this.envBuf = new Float32Array(this.analyserL.fftSize);

      this.sourceGain = ctx.createGain();
      this.sourceGain.gain.value = 0;

      // Build the bank after the graph anchors exist.
      this.inputGain.connect(this.dry).connect(this.out);
      this.inputGain.connect(this.bankIn);
      this.masterFilter.connect(this.wet).connect(this.out);
      this.masterFilter.connect(this.combDelay);
      this.combDelay.connect(this.combReturn).connect(this.wet);
      this.combDelay.connect(this.combFB).connect(this.combDelay);

      this.out.connect(this.comp);
      this.comp.connect(this.master);
      this.master.connect(ctx.destination);
      this.master.connect(this.splitter);
      this.splitter.connect(this.analyserL, 0);
      this.splitter.connect(this.analyserR, 1);

      this.sourceGain.connect(this.inputGain);

      this.buildBands(state.bands);
      this.setMix(state.params.mix);
      this.setResonance(state.resonance);
      this.setMode(state.mode);
      this.demoBuffer = buildDemoBuffer(ctx);
      this.started = true;
      state.audioStarted = true;
      updateAudioStatus();
      if (ctx.state === 'suspended') await ctx.resume();
      if (ctx.state === 'running') {
        updateAudioStatus();
        toast('Audio engine online · fluid field running');
      }
    }

    buildBands(n) {
      this.bandCount = n;
      if (!this.ctx) return;
      this.bankIn.disconnect();
      for (const node of this.bandNodes) node.disconnect();
      this.bandNodes = [];
      this.bandCenters = [];
      const q = 0.76 + state.resonance * 3.8;
      for (let i = 0; i < n; i++) {
        const node = this.ctx.createBiquadFilter();
        node.type = 'peaking';
        node.frequency.value = bandCenter(i, n);
        node.Q.value = q;
        node.gain.value = 0;
        this.bandNodes.push(node);
        this.bandCenters.push(node.frequency.value);
      }
      let prev = this.bankIn;
      for (const node of this.bandNodes) {
        prev.connect(node);
        prev = node;
      }
      prev.connect(this.masterFilter);
    }

    setBandCount(n) {
      this.buildBands(n);
    }

    setBands(gains) {
      if (!this.ctx || !this.bandNodes.length) return;
      const now = this.ctx.currentTime;
      const count = Math.min(gains.length, this.bandNodes.length);
      for (let i = 0; i < count; i++) {
        const g = clamp(Number.isFinite(gains[i]) ? gains[i] : 0, -36, 24);
        this.bandNodes[i].gain.setTargetAtTime(g, now, 0.022);
      }
    }

    setResonance(res) {
      this.resonance = res;
      if (!this.ctx) return;
      const q = 0.76 + res * 3.8;
      const now = this.ctx.currentTime;
      for (const node of this.bandNodes) node.Q.setTargetAtTime(q, now, 0.04);
    }

    setMix(mix) {
      if (!this.ctx) return;
      const m = clamp(mix, 0, 1);
      const now = this.ctx.currentTime;
      let dryTarget = 1, wetTarget = 0;
      if (!this.bypass) {
        dryTarget = Math.cos(m * Math.PI * 0.5);
        wetTarget = Math.sin(m * Math.PI * 0.5);
      }
      this.dry.gain.cancelScheduledValues(now);
      this.wet.gain.cancelScheduledValues(now);
      this.dry.gain.setValueAtTime(this.dry.gain.value, now);
      this.wet.gain.setValueAtTime(this.wet.gain.value, now);
      this.dry.gain.linearRampToValueAtTime(dryTarget, now + 0.035);
      this.wet.gain.linearRampToValueAtTime(wetTarget, now + 0.035);
    }

    setBypass(bypass) {
      this.bypass = bypass;
      this.setMix(state.params.mix);
    }

    setMode(mode) {
      if (!this.ctx) return;
      const now = this.ctx.currentTime;
      this.masterFilter.gain.setTargetAtTime(0, now, 0.03);
      if (mode === 'lowpass') {
        this.masterFilter.type = 'lowpass';
        this.masterFilter.frequency.setTargetAtTime(17200, now, 0.04);
        this.masterFilter.Q.setTargetAtTime(0.55, now, 0.04);
      } else if (mode === 'highpass') {
        this.masterFilter.type = 'highpass';
        this.masterFilter.frequency.setTargetAtTime(36, now, 0.04);
        this.masterFilter.Q.setTargetAtTime(0.55, now, 0.04);
      } else if (mode === 'bandpass') {
        this.masterFilter.type = 'bandpass';
        this.masterFilter.frequency.setTargetAtTime(1250, now, 0.04);
        this.masterFilter.Q.setTargetAtTime(0.62, now, 0.04);
      } else if (mode === 'notch') {
        this.masterFilter.type = 'notch';
        this.masterFilter.frequency.setTargetAtTime(1350, now, 0.04);
        this.masterFilter.Q.setTargetAtTime(2.4, now, 0.04);
      } else if (mode === 'comb') {
        this.masterFilter.type = 'allpass';
        this.masterFilter.frequency.setTargetAtTime(1200, now, 0.04);
        this.masterFilter.Q.setTargetAtTime(0.7, now, 0.04);
      } else {
        this.masterFilter.type = 'peaking';
        this.masterFilter.frequency.setTargetAtTime(1100, now, 0.04);
        this.masterFilter.Q.setTargetAtTime(0.9, now, 0.04);
      }
      this.combReturn.gain.setTargetAtTime(mode === 'comb' ? 0.38 : 0, now, 0.04);
    }

    async playDemo() {
      await this.ensure();
      if (this.currentKind !== 'demo' || !this.currentSource) {
        this.startBuffer(this.demoBuffer, true, 'BUILT-IN DEMO', 'demo');
      }
      this.setPlaying(true);
    }

    async playFile(file) {
      await this.ensure();
      const data = await file.arrayBuffer();
      const decoded = await this.ctx.decodeAudioData(data);
      this.fileBuffer = decoded;
      this.startBuffer(decoded, true, file.name, 'file');
      this.setPlaying(true);
      toast(`Loaded ${file.name}`);
    }

    startBuffer(buffer, loop, label, kind) {
      if (!this.ctx || !buffer) return;
      const now = this.ctx.currentTime;
      if (this.currentSource) {
        this.sourceGain.gain.cancelScheduledValues(now);
        this.sourceGain.gain.setTargetAtTime(0, now, 0.03);
        const old = this.currentSource;
        setTimeout(() => { try { old.stop(); } catch (e) {} }, 140);
      }
      const src = this.ctx.createBufferSource();
      src.buffer = buffer;
      src.loop = loop;
      src.connect(this.sourceGain);
      src.start(now + 0.04);
      this.currentSource = src;
      this.currentKind = kind;
      this.sourceLabel = label;
      state.sourceName = label;
      if (ui.sourceName) ui.sourceName.textContent = label.toUpperCase();
    }

    setPlaying(on) {
      this.playing = on;
      state.playing = on;
      if (!this.ctx) return;
      const now = this.ctx.currentTime;
      this.sourceGain.gain.setTargetAtTime(on ? 0.92 : 0, now, 0.065);
      updateTransportUI();
    }

    suspend() {
      if (this.ctx && this.ctx.state === 'running') this.ctx.suspend();
      updateAudioStatus();
    }

    resume() {
      if (this.ctx && this.ctx.state === 'suspended') this.ctx.resume().then(updateAudioStatus);
    }

    getLevels() {
      if (!this.ctx || !this.analyserL) return [-100, -100];
      this.analyserL.getFloatTimeDomainData(this.bufL);
      this.analyserR.getFloatTimeDomainData(this.bufR);
      const rms = arr => {
        let sum = 0;
        for (let i = 0; i < arr.length; i++) sum += arr[i] * arr[i];
        return Math.sqrt(sum / arr.length);
      };
      const db = x => x > 0.000012 ? 20 * Math.log10(x) : -100;
      return [db(rms(this.bufL)), db(rms(this.bufR))];
    }

    getMonoLevel() {
      const [l, r] = this.lastLevels;
      return Math.max(l, r);
    }

    getWaveform() {
      if (!this.ctx || !this.analyserL) return null;
      this.analyserL.getFloatTimeDomainData(this.envBuf);
      return this.envBuf;
    }
  }

  const audio = new AudioEngine();

  /* ───────────────────────── waveform helpers ───────────────────────── */

  function lfoValue(shape, phase) {
    const p = ((phase % 1) + 1) % 1;
    if (shape === 'triangle') return 1 - 4 * Math.abs(p - 0.5);
    if (shape === 'saw') return p * 2 - 1;
    if (shape === 'square') return p < 0.5 ? 1 : -1;
    return Math.sin(p * TAU);
  }

  function beatsPerCycle(rate) {
    const map = { '1/1': 4, '1/2': 2, '1/4': 1, '1/8': 0.5, '1/16': 0.25, '1/32': 0.125 };
    return map[rate] || 1;
  }

  function drawWaveformCanvas(canvas, lfo, time) {
    if (!canvas) return;
    const r = canvas.getBoundingClientRect();
    if (r.width < 4 || r.height < 4) return;
    const dpr = Math.min(window.devicePixelRatio || 1, 2);
    if (canvas.width !== Math.round(r.width * dpr) || canvas.height !== Math.round(r.height * dpr)) {
      canvas.width = Math.round(r.width * dpr);
      canvas.height = Math.round(r.height * dpr);
    }
    const c = canvas.getContext('2d');
    c.setTransform(dpr, 0, 0, dpr, 0, 0);
    const w = r.width, h = r.height;
    c.clearRect(0, 0, w, h);

    c.strokeStyle = 'rgba(71, 101, 114, .22)';
    c.lineWidth = 1;
    c.beginPath(); c.moveTo(0, h * 0.5); c.lineTo(w, h * 0.5); c.stroke();
    c.strokeStyle = 'rgba(70, 100, 114, .12)';
    for (let i = 1; i < 4; i++) { c.beginPath(); c.moveTo(w * i / 4, 0); c.lineTo(w * i / 4, h); c.stroke(); }

    const shape = lfo.shape;
    const ph = lfo.phasePos + lfo.phaseOffset;
    const dim = lfo.enabled ? 1 : 0.26;
    c.beginPath();
    const cycles = 2;
    for (let x = 0; x <= w; x += 1.5) {
      const v = lfoValue(shape, (x / w) * cycles + ph) * lfo.depth;
      const y = h * 0.5 - v * h * 0.36;
      x === 0 ? c.moveTo(x, y) : c.lineTo(x, y);
    }
    c.strokeStyle = `rgba(151, 224, 243, ${0.9 * dim})`;
    c.lineWidth = 1.15;
    c.shadowColor = 'rgba(111, 228, 255, .7)';
    c.shadowBlur = 5;
    c.stroke();
    c.shadowBlur = 0;
    const grad = c.createLinearGradient(0, 0, w, 0);
    grad.addColorStop(0, 'rgba(140, 220, 239, 0)');
    grad.addColorStop(0.5, 'rgba(190, 244, 255, .28)');
    grad.addColorStop(1, 'rgba(140, 220, 239, 0)');
    c.fillStyle = grad;
    c.lineTo(w, h); c.lineTo(0, h); c.closePath();
    c.fill();
  }

  function drawEnvWave(canvas, large = false) {
    if (!canvas) return;
    const r = canvas.getBoundingClientRect();
    if (r.width < 4 || r.height < 4) return;
    const dpr = Math.min(window.devicePixelRatio || 1, 2);
    if (canvas.width !== Math.round(r.width * dpr) || canvas.height !== Math.round(r.height * dpr)) {
      canvas.width = Math.round(r.width * dpr);
      canvas.height = Math.round(r.height * dpr);
    }
    const c = canvas.getContext('2d');
    c.setTransform(dpr, 0, 0, dpr, 0, 0);
    const w = r.width, h = r.height;
    c.clearRect(0, 0, w, h);

    c.strokeStyle = 'rgba(69, 100, 114, .14)';
    c.lineWidth = 1;
    for (let i = 1; i < (large ? 6 : 3); i++) {
      c.beginPath(); c.moveTo(0, h * i / (large ? 6 : 3)); c.lineTo(w, h * i / (large ? 6 : 3)); c.stroke();
    }

    const wave = audio.getWaveform();
    const count = wave ? wave.length : 0;
    const amp = large ? 0.29 : 0.33;
    c.beginPath();
    if (wave) {
      const stride = Math.max(1, Math.floor(count / Math.max(1, w)));
      for (let x = 0; x < w; x++) {
        const idx = Math.min(count - 1, Math.floor((x / w) * count));
        const val = wave[idx] || 0;
        const y = h * 0.52 - val * h * amp * 2.2;
        x === 0 ? c.moveTo(x, y) : c.lineTo(x, y);
      }
    } else {
      for (let x = 0; x <= w; x += 1) {
        const y = h * 0.52 + Math.sin(x * 0.14 + performance.now() * 0.002) * h * 0.03;
        x === 0 ? c.moveTo(x, y) : c.lineTo(x, y);
      }
    }
    c.strokeStyle = 'rgba(184, 229, 241, .62)';
    c.lineWidth = 0.9;
    c.stroke();

    if (large) {
      const env = clamp(state.env.value, 0, 1);
      const ey = h - h * 0.12 - env * h * 0.72;
      c.beginPath();
      c.moveTo(0, h * 0.88);
      c.lineTo(w * 0.12, h * 0.88);
      c.lineTo(w * 0.28, ey);
      c.lineTo(w * 0.7, ey);
      c.lineTo(w * 0.84, h * 0.88);
      c.lineTo(w, h * 0.88);
      c.strokeStyle = 'rgba(127, 231, 255, .72)';
      c.lineWidth = 1.2;
      c.shadowColor = 'rgba(111, 228, 255, .6)';
      c.shadowBlur = 7;
      c.stroke();
      c.shadowBlur = 0;
      c.fillStyle = 'rgba(112, 217, 242, .07)';
      c.lineTo(w, h); c.lineTo(0, h); c.closePath(); c.fill();
    }
  }

  /* ───────────────────────── spectral drawing ───────────────────────── */

  function computeGeom(w, h) {
    const left = Math.max(112, w * 0.075);
    const right = w - Math.max(26, w * 0.02);
    const top = 36;
    const bottom = h - 36;
    const horizon = top + 14;
    const waterBottom = bottom - 8;
    const baseY = top + (bottom - top) * 0.42;
    return {
      left, right, top, bottom, horizon, waterBottom, baseY,
      plotW: right - left,
      plotH: bottom - top,
      center: (left + right) / 2,
      dbScale: (bottom - top) * 0.024
    };
  }

  function freqToX(f, g) {
    const t = Math.log10(f / 20) / Math.log10(1000);
    return g.left + clamp(t, 0, 1) * g.plotW;
  }
  function xToFreq(x, g) {
    const t = clamp((x - g.left) / g.plotW, 0, 1);
    return 20 * Math.pow(1000, t);
  }

  function evaluateResponse(freq, gains) {
    const n = gains.length;
    if (!n) return 0;
    const logf = Math.log10(freq);
    const spacing = Math.log10(1000) / Math.max(1, n - 1);
    const sigma = Math.max(0.04, spacing * 0.53);
    let sum = 0;
    for (let i = 0; i < n; i++) {
      const logc = Math.log10(bandCenter(i, n));
      const d = (logf - logc) / sigma;
      sum += gains[i] * Math.exp(-0.5 * d * d);
    }
    return clamp(sum, -15, 15);
  }

  function visualResponseY(f, gains, g) {
    const db = evaluateResponse(f, gains);
    return clamp(g.baseY - db * g.dbScale, g.top + 8, g.bottom - 18);
  }

  function setupVisualCanvas() {
    const canvas = ui.visual;
    if (!canvas) return;
    const r = canvas.getBoundingClientRect();
    if (r.width < 4 || r.height < 4) return;
    const dpr = Math.min(window.devicePixelRatio || 1, 2);
    if (canvas.width !== Math.round(r.width * dpr) || canvas.height !== Math.round(r.height * dpr)) {
      canvas.width = Math.round(r.width * dpr);
      canvas.height = Math.round(r.height * dpr);
    }
    visualDpr = dpr;
    visualW = r.width;
    visualH = r.height;
    ctx2d = canvas.getContext('2d');
    ctx2d.setTransform(dpr, 0, 0, dpr, 0, 0);
    visualGeom = computeGeom(visualW, visualH);
  }

  function drawVisual(time) {
    if (!ctx2d || visualW < 4) return;
    const c = ctx2d;
    const w = visualW, h = visualH;
    const g = visualGeom;
    const gains = state.effectiveGains;
    const p = state.params;
    const layer = state.layer;

    c.clearRect(0, 0, w, h);

    // deep water atmosphere
    const bg = c.createRadialGradient(w * 0.5, h * 0.38, h * 0.02, w * 0.5, h * 0.48, Math.max(w, h) * 0.8);
    bg.addColorStop(0, '#0a1b23');
    bg.addColorStop(0.42, '#061117');
    bg.addColorStop(0.75, '#040a0e');
    bg.addColorStop(1, '#03070a');
    c.fillStyle = bg;
    c.fillRect(0, 0, w, h);

    const wash = c.createRadialGradient(w * 0.52, h * 0.4, 0, w * 0.52, h * 0.4, w * 0.48);
    wash.addColorStop(0, 'rgba(48, 113, 134, .08)');
    wash.addColorStop(0.55, 'rgba(22, 63, 78, .035)');
    wash.addColorStop(1, 'rgba(0,0,0,0)');
    c.fillStyle = wash;
    c.fillRect(0, 0, w, h);

    drawGrid(c, g);
    drawWater(c, g, time);
    if (layer === 'bands') drawBandGuides(c, g);
    if (layer === 'flow') drawFlowParticles(c, g, time);
    drawCurve(c, g);
    drawFrequencyLabels(c, g);
  }

  function drawGrid(c, g) {
    const freqs = [20, 50, 100, 250, 500, 1000, 2000, 5000, 10000, 20000];
    c.save();
    c.beginPath();
    c.strokeStyle = 'rgba(97, 145, 163, .21)';
    c.lineWidth = 0.7;
    c.setLineDash([2, 5]);
    for (const f of freqs) {
      const x = freqToX(f, g);
      c.moveTo(x, g.top + 12);
      c.lineTo(x, g.bottom - 4);
    }
    c.stroke();
    c.setLineDash([]);

    c.strokeStyle = 'rgba(102, 150, 167, .11)';
    c.beginPath();
    c.moveTo(g.left, g.baseY);
    c.lineTo(g.right, g.baseY);
    c.stroke();
    c.restore();
  }

  function drawWater(c, g, time) {
    const layer = state.layer;
    if (layer === 'spectrum') return;
    const cols = fluid.cols, rows = fluid.rows;
    const peak = Math.max(0.035, fluid.getMaxAbs());
    const amplitudeTarget = 30 + state.params.depth * 44 + state.params.pressure * 18;
    fluid.prevScale = lerp(fluid.prevScale, amplitudeTarget, 0.075);
    const invPeak = 1 / peak;
    const p = state.params;
    const center = g.center;
    const waterW = g.plotW;
    const layerAlpha = layer === 'surface' ? 1 : (layer === 'bands' ? 0.78 : 0.56);

    c.save();
    c.beginPath();
    c.rect(g.left - 4, g.horizon - 4, waterW + 8, g.waterBottom - g.horizon + 9);
    c.clip();

    // water body atmosphere
    const body = c.createLinearGradient(0, g.horizon, 0, g.waterBottom);
    body.addColorStop(0, 'rgba(45, 120, 143, .035)');
    body.addColorStop(0.52, 'rgba(26, 89, 109, .095)');
    body.addColorStop(1, 'rgba(9, 35, 45, .17)');
    c.fillStyle = body;
    c.fillRect(g.left - 4, g.horizon - 4, waterW + 8, g.waterBottom - g.horizon + 9);

    const pool = c.createRadialGradient(g.center, g.waterBottom - 6, 0, g.center, g.waterBottom - 6, waterW * 0.55);
    pool.addColorStop(0, 'rgba(37, 112, 135, .11)');
    pool.addColorStop(0.5, 'rgba(19, 65, 81, .045)');
    pool.addColorStop(1, 'rgba(0, 0, 0, 0)');
    c.fillStyle = pool;
    c.fillRect(g.left - 4, g.horizon - 4, waterW + 8, g.waterBottom - g.horizon + 9);

    c.globalCompositeOperation = 'lighter';

    // horizontal depth ribbons
    for (let r = 0; r < rows; r += 1) {
      const v = r / (rows - 1);
      const scale = 0.68 + v * 0.52;
      const py = g.horizon + Math.pow(v, 1.48) * (g.waterBottom - g.horizon);
      const pts = new Array(cols);
      const dispArr = new Float32Array(cols);
      for (let x = 0; x < cols; x++) {
        const nx = x / (cols - 1);
        const sx = center + (nx - 0.5) * waterW * scale;
        const hv = fluid.h[r * cols + x] || 0;
        const wn = hv * invPeak;
        const disp = Math.sign(wn) * Math.pow(Math.abs(wn), 0.66);
        dispArr[x] = wn;
        const tilt = p.gravity * (nx - 0.5) * 4.8;
        const detail = (
          Math.sin(x * 0.46 + r * 0.19 + time * 0.0017) * 0.56 +
          Math.sin(x * 0.93 - r * 0.11 - time * 0.0012) * 0.28 +
          Math.sin(x * 0.21 + r * 0.37 + time * 0.0008) * 0.18
        ) * (0.12 + Math.abs(wn) * 0.7) * (0.3 + v);
        const swell = (
          Math.sin(x * 0.085 + r * 0.024 + time * 0.00115) * 9.5 +
          Math.sin(x * 0.041 - r * 0.018 - time * 0.00082) * 6.5
        ) * (0.32 + v * 0.9) * (0.35 + p.flow * 0.8);
        const sy = py - (disp * fluid.prevScale * (0.38 + v * 0.96)) - detail * fluid.prevScale * 0.24 - swell + tilt;
        pts[x] = [sx, sy];
      }

      const edgeFade = Math.min(1, v * 8, (1 - v) * 7);
      const glowPass = r % 8 === 0;
      c.beginPath();
      for (let x = 0; x < cols; x++) {
        x === 0 ? c.moveTo(pts[x][0], pts[x][1]) : c.lineTo(pts[x][0], pts[x][1]);
      }
      const a = (0.115 + v * 0.35) * layerAlpha * edgeFade * (glowPass ? 1.55 : 1);
      c.strokeStyle = `rgba(${132 + Math.round(v * 24)}, ${207 + Math.round(v * 20)}, ${227 + Math.round(v * 17)}, ${a})`;
      c.lineWidth = glowPass ? 1.25 : 0.58;
      c.stroke();

      // Bright wave crests are the visual signature of the surface.
      if (r % 4 === 0) {
        let drawing = false;
        c.beginPath();
        for (let x = 0; x < cols; x++) {
          const crest = Math.abs(dispArr[x]) > 0.32;
          if (crest) {
            if (!drawing) { c.moveTo(pts[x][0], pts[x][1]); drawing = true; }
            else c.lineTo(pts[x][0], pts[x][1]);
          } else {
            drawing = false;
          }
        }
        c.strokeStyle = `rgba(210, 245, 252, ${(0.24 + v * 0.3) * layerAlpha * edgeFade})`;
        c.lineWidth = 1.35;
        c.stroke();
      }
    }

    // vertical flow threads
    c.globalAlpha = 0.6 * layerAlpha;
    for (let x = 4; x < cols - 2; x += 4) {
      c.beginPath();
      for (let r = 0; r < rows; r += 2) {
        const v = r / (rows - 1);
        const scale = 0.68 + v * 0.52;
        const py = g.horizon + Math.pow(v, 1.48) * (g.waterBottom - g.horizon);
        const sx = center + ((x / (cols - 1)) - 0.5) * waterW * scale;
        const hv = fluid.h[r * cols + x] || 0;
        const wn = hv * invPeak;
        const disp = Math.sign(wn) * Math.pow(Math.abs(wn), 0.72);
        const swell = (
          Math.sin(x * 0.085 + r * 0.024 + time * 0.00115) * 9.5 +
          Math.sin(x * 0.041 - r * 0.018 - time * 0.00082) * 6.5
        ) * (0.32 + v * 0.9) * (0.35 + state.params.flow * 0.8);
        const sy = py - disp * fluid.prevScale * (0.38 + v * 0.96) - swell;
        r === 0 ? c.moveTo(sx, sy) : c.lineTo(sx, sy);
      }
      c.strokeStyle = 'rgba(116, 198, 219, .3)';
      c.lineWidth = 0.5;
      c.stroke();
    }
    c.globalAlpha = 1;
    c.globalCompositeOperation = 'source-over';

    // distant waterline light
    const horizonGrad = c.createLinearGradient(g.left, 0, g.right, 0);
    horizonGrad.addColorStop(0, 'rgba(98, 165, 184, 0)');
    horizonGrad.addColorStop(0.22, 'rgba(133, 203, 219, .14)');
    horizonGrad.addColorStop(0.5, 'rgba(167, 228, 241, .24)');
    horizonGrad.addColorStop(0.78, 'rgba(133, 203, 219, .12)');
    horizonGrad.addColorStop(1, 'rgba(98, 165, 184, 0)');
    c.strokeStyle = horizonGrad;
    c.lineWidth = 0.8;
    c.beginPath();
    c.moveTo(g.left + 4, g.horizon + 0.5);
    c.lineTo(g.right - 4, g.horizon + 0.5);
    c.stroke();

    // disturbance rings
    for (const e of fluid.events) {
      const v = e.y;
      const scale = 0.68 + v * 0.52;
      const px = g.center + (e.x - 0.5) * g.plotW * scale;
      const py = g.horizon + Math.pow(v, 1.48) * (g.waterBottom - g.horizon);
      const fade = clamp(1 - e.age / 5.8, 0, 1);
      const radius = (e.age * (0.018 + e.strength * 0.013)) * g.plotW * (0.5 + v * 0.7);
      c.save();
      c.globalCompositeOperation = 'lighter';
      const glow = c.createRadialGradient(px, py, 0, px, py, Math.max(12, radius * 1.35));
      glow.addColorStop(0, `rgba(126, 217, 239, ${fade * e.strength * 0.12})`);
      glow.addColorStop(0.45, `rgba(82, 169, 194, ${fade * e.strength * 0.04})`);
      glow.addColorStop(1, 'rgba(82, 169, 194, 0)');
      c.fillStyle = glow;
      c.fillRect(px - radius * 1.4, py - radius * 0.9, radius * 2.8, radius * 1.8);
      for (let k = 0; k < 3; k++) {
        const rr = radius * (1 - k * 0.22);
        if (rr < 1) continue;
        c.beginPath();
        c.ellipse(px, py, rr, Math.max(1.2, rr * 0.32), 0, 0, TAU);
        c.strokeStyle = `rgba(157, 234, 250, ${fade * e.strength * (0.52 - k * 0.09)})`;
        c.lineWidth = 1.05;
        c.shadowColor = 'rgba(129, 225, 247, .45)';
        c.shadowBlur = 7;
        c.stroke();
      }
      c.restore();
    }

    // suspended crest foam
    c.save();
    c.globalCompositeOperation = 'lighter';
    for (let r = 3; r < rows - 1; r += 3) {
      const v = r / (rows - 1);
      const scale = 0.68 + v * 0.52;
      const py = g.horizon + Math.pow(v, 1.48) * (g.waterBottom - g.horizon);
      for (let x = 1; x < cols - 1; x += 3) {
        const wn = (fluid.h[r * cols + x] || 0) * invPeak;
        if (Math.abs(wn) < 0.48) continue;
        const hash = Math.sin(x * 12.9898 + r * 78.233) * 43758.5453;
        if (hash - Math.floor(hash) < 0.62) continue;
        const sx = center + ((x / (cols - 1)) - 0.5) * waterW * scale;
        const disp = Math.sign(wn) * Math.pow(Math.abs(wn), 0.66);
        const sy = py - disp * fluid.prevScale * (0.38 + v * 0.96);
        const radius = 0.5 + Math.abs(wn) * 1.4;
        c.beginPath();
        c.arc(sx, sy, radius, 0, TAU);
        c.fillStyle = `rgba(218, 248, 255, ${(0.12 + Math.abs(wn) * 0.3) * layerAlpha})`;
        c.fill();
      }
    }
    c.restore();

    // central caustic bloom
    c.save();
    c.globalCompositeOperation = 'lighter';
    for (let k = 0; k < 4; k++) {
      const phase = time * 0.00045 + k * 0.9;
      const rx = g.plotW * (0.055 + k * 0.033) * (1 + Math.sin(phase) * 0.08);
      c.beginPath();
      c.ellipse(g.center, g.baseY + 30, rx, rx * 0.3, 0, 0, TAU);
      c.strokeStyle = `rgba(161, 235, 250, ${0.23 - k * 0.035})`;
      c.lineWidth = 1.25;
      c.shadowColor = 'rgba(126, 225, 247, .5)';
      c.shadowBlur = 6;
      c.stroke();
    }
    c.restore();

    // rippling caustic highlight in the centre
    c.save();
    c.globalCompositeOperation = 'lighter';
    const pulse = 0.5 + Math.sin(time * 0.0007) * 0.5;
    const rg = c.createRadialGradient(g.center, g.waterBottom - 5, 0, g.center, g.waterBottom - 5, g.plotW * 0.25);
    rg.addColorStop(0, `rgba(94, 188, 216, ${0.08 + pulse * 0.03})`);
    rg.addColorStop(1, 'rgba(94, 188, 216, 0)');
    c.fillStyle = rg;
    c.fillRect(g.left, g.horizon, g.plotW, g.waterBottom - g.horizon);
    c.restore();

    c.restore();
  }

  function drawBandGuides(c, g) {
    const n = state.bands;
    c.save();
    c.strokeStyle = 'rgba(105, 188, 211, .12)';
    c.lineWidth = 0.6;
    c.setLineDash([1, 4]);
    for (let i = 0; i < n; i++) {
      const x = freqToX(bandCenter(i, n), g);
      c.beginPath();
      c.moveTo(x, g.top + 20);
      c.lineTo(x, g.bottom - 6);
      c.stroke();
    }
    c.setLineDash([]);
    c.restore();
  }

  function drawFlowParticles(c, g, time) {
    const count = 34;
    c.save();
    c.globalCompositeOperation = 'lighter';
    for (let i = 0; i < count; i++) {
      const t = (time * 0.00003 * (0.4 + state.params.flow * 2.6) + i * 0.173) % 1;
      const depth = 0.2 + ((i * 0.371) % 1) * 0.76;
      const scale = 0.68 + depth * 0.52;
      const baseX = ((i * 0.618) % 1);
      const px = g.center + (baseX - 0.5) * g.plotW * scale + Math.sin(time * 0.0002 + i) * 8;
      const py = g.horizon + Math.pow(depth, 1.48) * (g.waterBottom - g.horizon);
      const len = 5 + (state.params.flow * 11) * (0.4 + depth);
      const grad = c.createLinearGradient(px - len, py, px + len, py);
      grad.addColorStop(0, 'rgba(120, 214, 237, 0)');
      grad.addColorStop(0.5, `rgba(140, 228, 248, ${0.15 + 0.2 * (1 - depth)})`);
      grad.addColorStop(1, 'rgba(120, 214, 237, 0)');
      c.strokeStyle = grad;
      c.lineWidth = 0.8;
      c.beginPath();
      c.moveTo(px - len, py + Math.sin(t * 8 + i) * 2);
      c.lineTo(px + len, py + Math.sin(t * 8 + i) * 2);
      c.stroke();
    }
    c.restore();
  }

  function drawCurve(c, g) {
    if (state.layer === 'flow') return;
    const gains = state.effectiveGains;
    const points = 210;
    const path = [];
    for (let i = 0; i <= points; i++) {
      const f = 20 * Math.pow(1000, i / points);
      const x = g.left + (i / points) * g.plotW;
      const y = visualResponseY(f, gains, g);
      path.push([x, y]);
    }

    c.save();
    c.beginPath();
    path.forEach(([x, y], i) => i === 0 ? c.moveTo(x, y) : c.lineTo(x, y));
    c.lineTo(g.right, g.bottom - 8);
    c.lineTo(g.left, g.bottom - 8);
    c.closePath();
    const fill = c.createLinearGradient(0, g.top, 0, g.bottom);
    fill.addColorStop(0, 'rgba(205, 236, 247, .075)');
    fill.addColorStop(0.55, 'rgba(156, 208, 224, .022)');
    fill.addColorStop(1, 'rgba(120, 180, 198, .0)');
    c.fillStyle = fill;
    c.fill();

    c.beginPath();
    path.forEach(([x, y], i) => i === 0 ? c.moveTo(x, y) : c.lineTo(x, y));
    const stroke = c.createLinearGradient(g.left, 0, g.right, 0);
    stroke.addColorStop(0, 'rgba(163, 181, 190, .7)');
    stroke.addColorStop(0.26, 'rgba(222, 241, 247, .95)');
    stroke.addColorStop(0.57, 'rgba(247, 253, 255, 1)');
    stroke.addColorStop(0.82, 'rgba(207, 229, 237, .9)');
    stroke.addColorStop(1, 'rgba(157, 181, 191, .65)');
    c.strokeStyle = stroke;
    c.lineWidth = 1.45;
    c.shadowColor = 'rgba(198, 239, 252, .45)';
    c.shadowBlur = 11;
    c.stroke();
    c.shadowBlur = 0;

    // selected band indicator
    const selX = freqToX(bandCenter(state.selectedBand, state.bands), g);
    c.strokeStyle = 'rgba(115, 218, 245, .2)';
    c.lineWidth = 1;
    c.setLineDash([2, 5]);
    c.beginPath(); c.moveTo(selX, g.top + 20); c.lineTo(selX, g.bottom - 4); c.stroke();
    c.setLineDash([]);

    // handles: eight evenly spaced control points across the bank
    const handleCount = 8;
    const handles = [];
    for (let i = 0; i < handleCount; i++) {
      const band = Math.round((i / (handleCount - 1)) * (state.bands - 1));
      const f = bandCenter(band, state.bands);
      const x = freqToX(f, g);
      const y = visualResponseY(f, gains, g);
      handles.push({ band, x, y, f });
      const hov = hoverHandle === i || dragHandle?.handle === i;
      const selected = band === state.selectedBand;
      c.beginPath();
      c.arc(x, y, selected ? 4.1 : 3.4, 0, TAU);
      c.fillStyle = hov || selected ? '#e7fcff' : 'rgba(13, 24, 30, .88)';
      c.strokeStyle = hov || selected ? '#bff6ff' : 'rgba(226, 244, 250, .92)';
      c.lineWidth = 1.25;
      if (hov || selected) {
        c.shadowColor = 'rgba(126, 233, 255, .75)';
        c.shadowBlur = 10;
      }
      c.fill();
      c.stroke();
      c.shadowBlur = 0;
    }
    state.handles = handles;

    // central field lock
    const cx = g.center + Math.sin(performance.now() * 0.0003) * 2;
    const cy = g.baseY + 22;
    c.strokeStyle = 'rgba(152, 220, 238, .34)';
    c.lineWidth = 0.7;
    c.beginPath(); c.arc(cx, cy, 18, 0, TAU); c.stroke();
    c.beginPath(); c.arc(cx, cy, 2.6, 0, TAU); c.stroke();
    c.beginPath();
    c.moveTo(cx - 27, cy); c.lineTo(cx - 12, cy);
    c.moveTo(cx + 12, cy); c.lineTo(cx + 27, cy);
    c.moveTo(cx, cy - 27); c.lineTo(cx, cy - 12);
    c.moveTo(cx, cy + 12); c.lineTo(cx, cy + 27);
    c.stroke();
    c.fillStyle = 'rgba(145, 211, 229, .35)';
    c.font = '6px "Cascadia Mono", Consolas, monospace';
    c.textAlign = 'center';
    c.fillText('FIELD LOCK', cx, cy + 38);
    c.restore();
  }

  function drawFrequencyLabels(c, g) {
    const freqs = [20, 50, 100, 250, 500, 1000, 2000, 5000, 10000, 20000];
    c.save();
    c.fillStyle = 'rgba(139, 163, 174, .88)';
    c.font = '8px "Cascadia Mono", Consolas, monospace';
    c.textAlign = 'center';
    for (const f of freqs) {
      const x = freqToX(f, g);
      c.fillText(f >= 1000 ? `${f / 1000}k` : String(f), x, g.bottom + 14);
    }
    c.restore();
  }

  /* ───────────────────────── knobs ───────────────────────── */

  class Knob {
    constructor({ canvas, labelEl, valueEl, def, get, set, big = true, pattern, seed, onChange }) {
      this.canvas = canvas;
      this.ctx = canvas.getContext('2d');
      this.labelEl = labelEl;
      this.valueEl = valueEl;
      this.def = def;
      this.get = get;
      this.set = set;
      this.big = big;
      this.pattern = pattern || def.pattern || 'flow';
      this.seed = seed ?? 1;
      this.onChange = onChange || (() => {});
      this.dragging = false;
      this.startY = 0;
      this.startNorm = 0;
      this.size = 0;
      this.lastDraw = 0;
      this.shell = canvas.closest('.knob-shell, .small-knob') || canvas;
      this.bind();
      this.resize();
      this.sync();
    }

    value() {
      const v = this.get();
      return Number.isFinite(v) ? v : this.def.def ?? 0;
    }

    norm() {
      const v = this.value();
      if (this.def.log) {
        const min = Math.max(0.001, this.def.min);
        return clamp(Math.log(Math.max(min, v) / min) / Math.log(this.def.max / min), 0, 1);
      }
      return clamp((v - this.def.min) / (this.def.max - this.def.min), 0, 1);
    }

    valueFromNorm(n) {
      n = clamp(n, 0, 1);
      if (this.def.log) {
        const min = Math.max(0.001, this.def.min);
        return min * Math.pow(this.def.max / min, n);
      }
      return this.def.min + n * (this.def.max - this.def.min);
    }

    setNorm(n) {
      const value = this.valueFromNorm(n);
      const stepped = this.def.step ? Math.round(value / this.def.step) * this.def.step : value;
      this.set(clamp(stepped, this.def.min, this.def.max));
      this.sync();
      this.onChange();
    }

    reset() {
      this.setNorm(this.def.def !== undefined ? (this.def.log
        ? Math.log(Math.max(0.001, this.def.def) / Math.max(0.001, this.def.min)) / Math.log(this.def.max / Math.max(0.001, this.def.min))
        : (this.def.def - this.def.min) / (this.def.max - this.def.min)) : 0.5);
    }

    sync() {
      if (this.valueEl) {
        const v = this.value();
        this.valueEl.textContent = this.def.format ? this.def.format(v) : pct(v);
        if (this.big && this.def.id === 'gravity') this.valueEl.classList.toggle('negative', v < 0);
      }
      if (this.canvas && this.canvas.setAttribute) {
        this.canvas.setAttribute('aria-valuenow', String(Math.round(this.value() * 100)));
        this.canvas.setAttribute('aria-valuetext', this.def.format ? this.def.format(this.value()) : pct(this.value()));
      }
    }

    bind() {
      const el = this.canvas;
      el.style.touchAction = 'none';
      el.tabIndex = 0;
      el.setAttribute('role', 'slider');
      el.setAttribute('aria-label', this.def.label || '');
      el.setAttribute('aria-valuemin', String(this.def.min));
      el.setAttribute('aria-valuemax', String(this.def.max));

      el.addEventListener('pointerdown', e => {
        e.preventDefault();
        this.dragging = true;
        this.startY = e.clientY;
        this.startNorm = this.norm();
        try { el.setPointerCapture(e.pointerId); } catch (err) {}
        this.shell.classList.add('active');
      });
      el.addEventListener('pointermove', e => {
        if (!this.dragging) return;
        const sens = this.big ? 170 : 92;
        const scale = e.shiftKey ? 0.16 : 1;
        this.setNorm(this.startNorm + ((this.startY - e.clientY) / sens) * scale);
      });
      const end = e => {
        if (!this.dragging) return;
        this.dragging = false;
        this.shell.classList.remove('active');
        try { el.releasePointerCapture(e.pointerId); } catch (err) {}
      };
      el.addEventListener('pointerup', end);
      el.addEventListener('pointercancel', end);
      el.addEventListener('dblclick', () => this.reset());
      el.addEventListener('wheel', e => {
        e.preventDefault();
        this.setNorm(this.norm() - Math.sign(e.deltaY) * (e.shiftKey ? 0.005 : 0.018));
      }, { passive: false });
      el.addEventListener('keydown', e => {
        let d = 0;
        if (e.key === 'ArrowUp' || e.key === 'ArrowRight') d = e.shiftKey ? 0.005 : 0.02;
        if (e.key === 'ArrowDown' || e.key === 'ArrowLeft') d = e.shiftKey ? -0.005 : -0.02;
        if (d) { e.preventDefault(); this.setNorm(this.norm() + d); }
        if (e.key === 'Home') { e.preventDefault(); this.setNorm(0); }
        if (e.key === 'End') { e.preventDefault(); this.setNorm(1); }
      });
    }

    resize() {
      const r = this.canvas.getBoundingClientRect();
      if (r.width < 2 || r.height < 2) return;
      const dpr = Math.min(window.devicePixelRatio || 1, 2);
      if (this.canvas.width !== Math.round(r.width * dpr) || this.canvas.height !== Math.round(r.height * dpr)) {
        this.canvas.width = Math.round(r.width * dpr);
        this.canvas.height = Math.round(r.height * dpr);
      }
      this.size = Math.min(r.width, r.height);
      this.ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    }

    draw(time) {
      if (!this.size) this.resize();
      if (!(this.size > 2)) return;
      const size = this.size;
      const c = this.ctx;
      const cx = size / 2, cy = size / 2;
      const R = Math.max(1, size * 0.468);
      const norm = this.norm();
      const start = -Math.PI * 0.75;
      const sweep = Math.PI * 1.5;
      const angle = start + norm * sweep;

      c.clearRect(0, 0, size, size);

      // outer metal ring
      const ringGrad = c.createLinearGradient(0, 0, size, size);
      ringGrad.addColorStop(0, '#84929a');
      ringGrad.addColorStop(0.18, '#39474e');
      ringGrad.addColorStop(0.46, '#131c21');
      ringGrad.addColorStop(0.7, '#57666e');
      ringGrad.addColorStop(0.88, '#2e3b42');
      ringGrad.addColorStop(1, '#1a2328');
      c.beginPath();
      c.arc(cx, cy, R, 0, TAU);
      c.fillStyle = ringGrad;
      c.fill();

      // bevel rings
      c.beginPath();
      c.arc(cx, cy, R * 0.965, 0, TAU);
      c.strokeStyle = 'rgba(208, 228, 235, .15)';
      c.lineWidth = size * 0.008;
      c.stroke();
      c.beginPath();
      c.arc(cx, cy, R * 0.92, 0, TAU);
      c.strokeStyle = 'rgba(0, 0, 0, .58)';
      c.lineWidth = size * 0.018;
      c.stroke();

      // tick marks
      for (let i = 0; i <= 28; i++) {
        const a = start + (i / 28) * sweep;
        const active = i / 28 <= norm;
        const r1 = R * 0.845;
        const r2 = R * 0.885;
        c.beginPath();
        c.moveTo(cx + Math.cos(a) * r1, cy + Math.sin(a) * r1);
        c.lineTo(cx + Math.cos(a) * r2, cy + Math.sin(a) * r2);
        c.strokeStyle = active ? 'rgba(210, 246, 255, .55)' : 'rgba(133, 158, 169, .24)';
        c.lineWidth = i % 7 === 0 ? size * 0.013 : size * 0.006;
        c.stroke();
      }

      // value arc
      c.beginPath();
      c.arc(cx, cy, R * 0.905, start, angle);
      const arcGrad = c.createLinearGradient(0, size, size, 0);
      arcGrad.addColorStop(0, 'rgba(85, 145, 162, .4)');
      arcGrad.addColorStop(0.55, 'rgba(185, 237, 250, .9)');
      arcGrad.addColorStop(1, 'rgba(239, 254, 255, 1)');
      c.strokeStyle = arcGrad;
      c.lineWidth = size * (this.big ? 0.012 : 0.014);
      c.shadowColor = 'rgba(112, 225, 252, .45)';
      c.shadowBlur = size * 0.045;
      c.stroke();
      c.shadowBlur = 0;

      // interior disc
      const discR = Math.max(1, R * 0.775);
      const discGrad = c.createRadialGradient(cx - discR * 0.35, cy - discR * 0.4, Math.max(0.1, discR * 0.08), cx, cy, discR);
      discGrad.addColorStop(0, '#1a3039');
      discGrad.addColorStop(0.38, '#0c1b22');
      discGrad.addColorStop(0.78, '#071116');
      discGrad.addColorStop(1, '#03080b');
      c.beginPath();
      c.arc(cx, cy, discR, 0, TAU);
      c.fillStyle = discGrad;
      c.fill();

      // water pattern
      c.save();
      c.beginPath();
      c.arc(cx, cy, discR * 0.985, 0, TAU);
      c.clip();
      const phase = time * 0.00012 + this.seed * 0.73;
      c.globalCompositeOperation = 'lighter';
      c.shadowColor = 'rgba(108, 213, 238, .4)';
      c.shadowBlur = this.big ? 4 : 2;
      if (this.pattern === 'ripple') {
        for (let i = 0; i < (this.big ? 9 : 5); i++) {
          const rr = discR * (0.12 + i * 0.085) + Math.sin(phase * 1.4 + i) * 2;
          c.beginPath();
          c.arc(cx, cy, rr, phase + i * 0.6, phase + i * 0.6 + 2.4);
          c.strokeStyle = `rgba(137, 220, 242, ${0.34 - i * 0.018})`;
          c.lineWidth = this.big ? 0.9 : 0.7;
          c.stroke();
        }
      } else if (this.pattern === 'turbulence') {
        for (let i = 0; i < (this.big ? 12 : 7); i++) {
          const a0 = phase * (0.7 + i * 0.03) + i * 1.7;
          const rr = discR * (0.15 + (i % 5) * 0.13);
          c.beginPath();
          c.arc(cx + Math.sin(a0) * discR * 0.12, cy + Math.cos(a0 * 0.8) * discR * 0.1, rr, a0, a0 + 1.5 + (i % 3) * 0.5);
          c.strokeStyle = `rgba(${112 + i * 3}, ${201 + (i % 4) * 8}, ${228 + (i % 3) * 9}, ${0.25 + (i % 4) * 0.036})`;
          c.lineWidth = 0.75;
          c.stroke();
        }
      } else if (this.pattern === 'pressure') {
        for (let i = 0; i < (this.big ? 14 : 8); i++) {
          const a = phase * 0.8 + i * 2.4;
          const rr = discR * (0.08 + ((i * 0.13) % 0.58));
          const px = cx + Math.cos(a) * discR * 0.3;
          const py = cy + Math.sin(a * 1.2) * discR * 0.3;
          c.beginPath();
          c.arc(px, py, 1.2 + (i % 3) * 0.9, 0, TAU);
          c.strokeStyle = `rgba(158, 227, 244, ${0.26 + (i % 3) * 0.05})`;
          c.lineWidth = 0.7;
          c.stroke();
        }
      } else if (this.pattern === 'gravity') {
        for (let i = 0; i < 5; i++) {
          const yy = cy - discR * 0.32 + i * discR * 0.16;
          c.beginPath();
          c.moveTo(cx - discR * 0.72, yy + Math.sin(phase + i) * 2);
          c.bezierCurveTo(cx - discR * 0.25, yy - 5 + i * 1.2, cx + discR * 0.22, yy + 7 - i, cx + discR * 0.72, yy);
          c.strokeStyle = `rgba(140, 210, 231, ${0.25 + i * 0.035})`;
          c.lineWidth = 0.8;
          c.stroke();
        }
      } else if (this.pattern === 'depth') {
        const dg = c.createLinearGradient(cx, cy - discR, cx, cy + discR);
        dg.addColorStop(0, 'rgba(104, 198, 224, .2)');
        dg.addColorStop(0.4, 'rgba(44, 101, 120, .1)');
        dg.addColorStop(1, 'rgba(0, 0, 0, .28)');
        c.fillStyle = dg;
        c.fillRect(cx - discR, cy - discR, discR * 2, discR * 2);
        for (let i = 0; i < 5; i++) {
          c.beginPath();
          c.arc(cx, cy + discR * 0.2, discR * (0.15 + i * 0.13), Math.PI * 1.15, Math.PI * 1.85);
          c.strokeStyle = `rgba(139, 216, 236, ${0.21 - i * 0.015})`;
          c.stroke();
        }
      } else if (this.pattern === 'diffusion') {
        for (let i = 0; i < 8; i++) {
          const a = phase * 0.45 + i * 0.8;
          const rr = discR * (0.2 + (i % 4) * 0.12);
          c.beginPath();
          c.arc(cx + Math.cos(a) * discR * 0.1, cy + Math.sin(a * 0.7) * discR * 0.1, rr, a, a + 2.2);
          c.strokeStyle = `rgba(151, 212, 228, ${0.14 + (i % 3) * 0.045})`;
          c.lineWidth = 1.2;
          c.stroke();
        }
      } else if (this.pattern === 'tension') {
        for (let i = 0; i < 6; i++) {
          c.beginPath();
          c.ellipse(cx, cy, discR * (0.2 + i * 0.1), discR * (0.1 + i * 0.045), Math.sin(phase + i) * 0.12, 0, TAU);
          c.strokeStyle = `rgba(166, 225, 240, ${0.24 - i * 0.018})`;
          c.lineWidth = 0.75;
          c.stroke();
        }
      } else if (this.pattern === 'mix') {
        const mg = c.createLinearGradient(cx - discR, cy, cx + discR, cy);
        mg.addColorStop(0, 'rgba(107, 209, 236, .03)');
        mg.addColorStop(0.5, 'rgba(166, 235, 250, .16)');
        mg.addColorStop(1, 'rgba(107, 209, 236, .03)');
        c.fillStyle = mg;
        c.fillRect(cx - discR, cy - discR, discR * 2, discR * 2);
        for (let i = 0; i < 6; i++) {
          c.beginPath();
          c.arc(cx + Math.cos(phase + i) * discR * 0.22, cy + Math.sin(phase * 0.8 + i) * discR * 0.2, discR * (0.2 + (i % 3) * 0.12), 0, TAU);
          c.strokeStyle = `rgba(151, 224, 242, ${0.18 - i * 0.01})`;
          c.stroke();
        }
      } else {
        // flow and viscosity: smooth directional currents
        for (let i = 0; i < (this.big ? 10 : 6); i++) {
          const off = (i - 4.5) * discR * 0.13;
          c.beginPath();
          c.moveTo(cx - discR * 0.72, cy + off + Math.sin(phase + i) * 3);
          c.bezierCurveTo(cx - discR * 0.22, cy + off - 14 + Math.sin(phase * 0.7 + i) * 5, cx + discR * 0.24, cy + off + 13 + Math.cos(phase + i) * 5, cx + discR * 0.72, cy + off);
          c.strokeStyle = `rgba(${115 + i * 2}, ${197 + i * 3}, ${226 + (i % 3) * 7}, ${0.21 + (i % 4) * 0.038})`;
          c.lineWidth = i % 3 === 0 ? 1.15 : 0.7;
          c.stroke();
        }
      }

      // centre luminosity and glass sheen
      const glow = c.createRadialGradient(cx - discR * 0.15, cy - discR * 0.18, 0, cx, cy, discR * 0.95);
      glow.addColorStop(0, 'rgba(126, 215, 238, .085)');
      glow.addColorStop(0.48, 'rgba(80, 167, 190, .025)');
      glow.addColorStop(1, 'rgba(0, 0, 0, .18)');
      c.fillStyle = glow;
      c.fillRect(cx - discR, cy - discR, discR * 2, discR * 2);

      const sheen = c.createLinearGradient(cx - discR, cy - discR, cx + discR * 0.5, cy + discR * 0.8);
      sheen.addColorStop(0, 'rgba(225, 249, 255, .15)');
      sheen.addColorStop(0.3, 'rgba(218, 245, 252, .03)');
      sheen.addColorStop(1, 'rgba(0, 0, 0, .34)');
      c.fillStyle = sheen;
      c.fillRect(cx - discR, cy - discR, discR * 2, discR * 2);
      c.globalCompositeOperation = 'source-over';
      c.restore();

      // inner bevel
      c.beginPath();
      c.arc(cx, cy, discR, 0, TAU);
      c.strokeStyle = 'rgba(194, 225, 236, .16)';
      c.lineWidth = 0.8;
      c.stroke();
      c.beginPath();
      c.arc(cx, cy, discR * 0.94, 0, TAU);
      c.strokeStyle = 'rgba(0, 0, 0, .5)';
      c.lineWidth = size * 0.014;
      c.stroke();

      // specular crescent
      c.beginPath();
      c.arc(cx, cy, discR * 0.965, Math.PI * 1.08, Math.PI * 1.68);
      c.strokeStyle = 'rgba(224, 247, 253, .26)';
      c.lineWidth = Math.max(0.7, size * 0.009);
      c.shadowColor = 'rgba(169, 235, 250, .28)';
      c.shadowBlur = size * 0.035;
      c.stroke();
      c.shadowBlur = 0;

      // pointer
      const pr1 = discR * 0.2;
      const pr2 = discR * 0.88;
      c.beginPath();
      c.moveTo(cx + Math.cos(angle) * pr1, cy + Math.sin(angle) * pr1);
      c.lineTo(cx + Math.cos(angle) * pr2, cy + Math.sin(angle) * pr2);
      c.strokeStyle = 'rgba(242, 254, 255, .98)';
      c.lineWidth = size * (this.big ? 0.014 : 0.019);
      c.shadowColor = 'rgba(130, 231, 255, .8)';
      c.shadowBlur = size * 0.05;
      c.stroke();
      c.shadowBlur = 0;

      // centre pivot
      c.beginPath();
      c.arc(cx, cy, size * (this.big ? 0.027 : 0.036), 0, TAU);
      c.fillStyle = '#0b1419';
      c.fill();
      c.strokeStyle = 'rgba(211, 240, 248, .6)';
      c.lineWidth = 0.8;
      c.stroke();

      // bottom shadow arc
      c.beginPath();
      c.arc(cx, cy, R * 0.975, Math.PI * 0.15, Math.PI * 0.85);
      c.strokeStyle = 'rgba(0, 0, 0, .48)';
      c.lineWidth = size * 0.02;
      c.stroke();
    }
  }

  function buildKnobs() {
    ui.knobRow.innerHTML = PARAM_DEFS.map(def => `
      <div class="knob-slot" data-knob="${def.id}">
        <div class="knob-name">${def.label}</div>
        <div class="knob-shell">
          <canvas role="slider" aria-label="${def.label}"></canvas>
        </div>
        <div class="knob-value"></div>
      </div>`).join('');

    PARAM_DEFS.forEach((def, index) => {
      const slot = $(`[data-knob="${def.id}"]`, ui.knobRow);
      const canvas = $('canvas', slot);
      const valueEl = $('.knob-value', slot);
      const knob = new Knob({
        canvas,
        valueEl,
        def,
        get: () => state.params[def.id],
        set: v => {
          state.params[def.id] = v;
          if (def.id === 'mix') audio.setMix(v);
          markDirty();
        },
        big: true,
        pattern: def.pattern,
        seed: 1.7 + index * 2.13,
        onChange: () => {}
      });
      bigKnobs.push(knob);
    });
  }

  function createMiniKnob(container, config) {
    container.classList.add('small-knob');
    container.innerHTML = `<canvas role="slider" aria-label="${config.label}"></canvas><label>${config.label}</label><b></b>`;
    const canvas = $('canvas', container);
    const valueEl = $('b', container);
    const def = {
      id: config.id,
      label: config.label,
      min: config.min,
      max: config.max,
      step: config.step ?? 0.01,
      def: config.def ?? config.min,
      format: config.format,
      log: !!config.log,
      pattern: config.pattern || 'flow'
    };
    const knob = new Knob({
      canvas,
      valueEl,
      def,
      get: config.get,
      set: config.set,
      big: false,
      pattern: def.pattern,
      seed: config.seed || Math.random() * 10,
      onChange: config.onChange || (() => markDirty())
    });
    miniKnobs.push(knob);
    return knob;
  }

  /* ───────────────────────── band faders ───────────────────────── */

  function resampleBands(oldGains, newCount) {
    const out = new Float32Array(newCount);
    const oldCount = oldGains.length;
    if (!oldCount) return out;
    for (let i = 0; i < newCount; i++) {
      const pos = newCount === 1 ? 0 : (i / (newCount - 1)) * (oldCount - 1);
      const i0 = Math.floor(pos), i1 = Math.min(oldCount - 1, i0 + 1);
      out[i] = lerp(oldGains[i0], oldGains[i1], pos - i0);
    }
    return out;
  }

  function setBandGain(index, gain) {
    if (index < 0 || index >= state.bandGains.length) return;
    state.bandGains[index] = clamp(gain, -12, 12);
    renderFader(index);
    markDirty();
  }

  function renderFader(index) {
    const fader = ui.bandBank.querySelector(`[data-band="${index}"]`);
    if (!fader) return;
    const gain = state.bandGains[index] || 0;
    const p = ((12 - gain) / 24) * 100;
    const handle = $('.band-handle', fader);
    const fill = $('.band-fill', fader);
    handle.style.top = `${p}%`;
    if (gain >= 0) {
      fill.style.top = `${p}%`;
      fill.style.height = `${50 - p}%`;
      fill.classList.remove('negative');
    } else {
      fill.style.top = '50%';
      fill.style.height = `${p - 50}%`;
      fill.classList.add('negative');
    }
    fader.classList.toggle('selected', index === state.selectedBand);
    fader.setAttribute('aria-valuenow', gain.toFixed(1));
    fader.setAttribute('aria-valuetext', `${gain.toFixed(1)} dB`);
  }

  function renderAllFaders() {
    for (let i = 0; i < state.bands; i++) renderFader(i);
  }

  function buildBandBank() {
    const n = state.bands;
    ui.bandBank.innerHTML = '';
    const labelBands = n <= 8 ? null : n === 16 ? [0, 3, 7, 11, 15] : [0, 7, 15, 23, 31];
    for (let i = 0; i < n; i++) {
      const el = document.createElement('div');
      el.className = 'band-fader';
      el.dataset.band = String(i);
      el.tabIndex = 0;
      el.setAttribute('role', 'slider');
      el.setAttribute('aria-label', `Band ${i + 1}`);
      el.setAttribute('aria-valuemin', '-12');
      el.setAttribute('aria-valuemax', '12');
      const showNum = !labelBands || labelBands.includes(i);
      el.innerHTML = `
        <div class="band-track">
          <div class="band-stem"></div>
          <div class="band-fill"></div>
          <div class="band-handle"></div>
        </div>
        <span class="band-num">${showNum ? i + 1 : ''}</span>`;

      let dragging = false;
      const updateFromEvent = e => {
        const rect = el.getBoundingClientRect();
        const rel = clamp((e.clientY - rect.top) / rect.height, 0, 1);
        const gain = clamp((0.5 - rel) * 24, -12, 12);
        setBandGain(i, gain);
      };
      el.addEventListener('pointerdown', e => {
        e.preventDefault();
        selectBand(i);
        dragging = true;
        el.classList.add('active');
        try { el.setPointerCapture(e.pointerId); } catch (err) {}
        updateFromEvent(e);
      });
      el.addEventListener('pointermove', e => {
        if (!dragging) return;
        updateFromEvent(e);
      });
      const end = e => {
        if (!dragging) return;
        dragging = false;
        el.classList.remove('active');
        try { el.releasePointerCapture(e.pointerId); } catch (err) {}
      };
      el.addEventListener('pointerup', end);
      el.addEventListener('pointercancel', end);
      el.addEventListener('dblclick', () => { setBandGain(i, 0); });
      el.addEventListener('wheel', e => {
        e.preventDefault();
        setBandGain(i, state.bandGains[i] - Math.sign(e.deltaY) * 0.2);
      }, { passive: false });
      el.addEventListener('keydown', e => {
        let d = 0;
        if (e.key === 'ArrowUp') d = e.shiftKey ? 0.1 : 0.5;
        if (e.key === 'ArrowDown') d = e.shiftKey ? -0.1 : -0.5;
        if (d) { e.preventDefault(); selectBand(i); setBandGain(i, state.bandGains[i] + d); }
      });
      ui.bandBank.appendChild(el);
    }
    renderAllFaders();
  }

  function selectBand(index) {
    state.selectedBand = clamp(index, 0, state.bands - 1);
    $$('.band-fader', ui.bandBank).forEach((el, i) => el.classList.toggle('selected', i === state.selectedBand));
    const f = bandCenter(state.selectedBand, state.bands);
    ui.selectedBandLabel.textContent = `BAND ${state.selectedBand + 1} · ${formatFreq(f)}`;
  }

  /* ───────────────────────── modulation dock ───────────────────────── */

  function buildModGrid() {
    const lfoCard = (index) => {
      const l = state.lfos[index];
      return `
      <div class="mod-card wave-card" data-card="lfo${index}">
        <div class="mod-card-head">
          <span class="card-icon">${index === 0 ? lfoIcon() : lfo2Icon()}</span>
          <span class="card-title">LFO ${index + 1}</span>
          <button class="card-power ${l.enabled ? 'active' : ''}" data-power="lfo${index}" title="Enable LFO ${index + 1}" aria-pressed="${l.enabled}">
            <svg viewBox="0 0 24 24"><path d="M12 3v8"/><path d="M6.2 5.8a8 8 0 1 0 11.6 0"/></svg>
          </button>
        </div>
        <div class="wave-card-body">
          <div class="wave-strip"><canvas data-lfo-wave="${index}" title="Click to change waveform"></canvas></div>
          <div class="card-row">
            <select class="mini-select" data-lfo-rate="${index}" aria-label="LFO ${index + 1} rate">
              ${['1/1', '1/2', '1/4', '1/8', '1/16', '1/32'].map(r => `<option ${r === l.rate ? 'selected' : ''}>${r}</option>`).join('')}
            </select>
            <span class="sync-tag"><svg viewBox="0 0 24 24"><path d="M9 15l6-6"/><path d="M7 17l-1 1a3 3 0 0 1-4-4l3-3a3 3 0 0 1 4 0"/><path d="M17 7l1-1a3 3 0 0 1 4 4l-3 3a3 3 0 0 1-4 0"/></svg>TEMPO</span>
          </div>
          <div class="small-knob-row">
            <div class="small-knob" data-mini="lfo${index}-depth"></div>
            <div class="small-knob" data-mini="lfo${index}-phase"></div>
          </div>
        </div>
      </div>`;
    };

    const seqCard = (index) => {
      const s = state.seqs[index];
      const steps = s.pattern.slice(0, s.steps).map((v, i) => `<button class="seq-step ${v > 0.1 ? 'on' : ''}" data-seq-step="${index}-${i}" style="height:${Math.round(16 + v * 84)}%" title="Step ${i + 1}"></button>`).join('');
      return `
      <div class="mod-card seq-card" data-card="seq${index}">
        <div class="mod-card-head">
          <span class="card-icon">${seqIcon()}</span>
          <span class="card-title">SEQ ${index + 1}</span>
          <button class="card-power ${s.enabled ? 'active' : ''}" data-power="seq${index}" title="Enable sequencer ${index + 1}" aria-pressed="${s.enabled}">
            <svg viewBox="0 0 24 24"><path d="M12 3v8"/><path d="M6.2 5.8a8 8 0 1 0 11.6 0"/></svg>
          </button>
        </div>
        <div class="mod-card-body">
          <div class="seq-steps" data-seq-steps="${index}">${steps}</div>
          <div class="seq-toolbar">
            <button class="seq-play ${s.enabled ? 'active' : ''}" data-seq-play="${index}" title="Run / stop sequencer">
              <svg viewBox="0 0 24 24">${s.enabled ? '<path d="M8 5l11 7-11 7z"/>' : '<path d="M8 5l11 7-11 7z"/>'}</svg>
            </button>
            <select class="mini-select" data-seq-count="${index}" aria-label="Steps">
              ${[8, 16, 32].map(n => `<option ${n === s.steps ? 'selected' : ''}>${n}</option>`).join('')}
            </select>
            <span class="sync-tag"><svg viewBox="0 0 24 24"><path d="M9 15l6-6"/><path d="M7 17l-1 1a3 3 0 0 1-4-4l3-3a3 3 0 0 1 4 0"/><path d="M17 7l1-1a3 3 0 0 1 4 4l-3 3a3 3 0 0 1-4 0"/></svg>1/16</span>
          </div>
          <div class="small-knob-row">
            <div class="small-knob" data-mini="seq${index}-depth"></div>
            <div class="small-knob" data-mini="seq${index}-swing"></div>
          </div>
        </div>
      </div>`;
    };

    ui.modGrid.innerHTML = `
      <div class="mod-card fluid-card" data-card="fluid">
        <div class="mod-card-head fluid-card-head">
          <span class="card-icon"><svg viewBox="0 0 24 24"><ellipse cx="12" cy="12" rx="9" ry="4"/><ellipse cx="12" cy="12" rx="4.5" ry="2"/></svg></span>
          <span class="card-title">FLUID</span><span class="card-sub">(ENGINE)</span>
          <button class="card-power ${state.fluidEnabled ? 'active' : ''}" data-power="fluid" title="Enable fluid engine" aria-pressed="${state.fluidEnabled}">
            <svg viewBox="0 0 24 24"><path d="M12 3v8"/><path d="M6.2 5.8a8 8 0 1 0 11.6 0"/></svg>
          </button>
        </div>
        <div class="fluid-card-body">
          <div class="fluid-preview"><canvas id="fluidPreview" aria-label="Fluid simulation preview"></canvas></div>
          <div class="fluid-routes">
            <div class="fluid-route"><em></em>Flow</div>
            <div class="fluid-route"><em></em>Ripple</div>
            <div class="fluid-route"><em></em>Turbulence</div>
          </div>
        </div>
      </div>
      ${lfoCard(0)}
      ${lfoCard(1)}
      ${seqCard(0)}
      ${seqCard(1)}
      <div class="mod-card env-card" data-card="env">
        <div class="mod-card-head">
          <span class="card-icon"><svg viewBox="0 0 24 24"><path d="M2 18c3 0 3-9 6-9s3 9 6 9 3-5 6-5"/></svg></span>
          <span class="card-title">ENV FOLLOW</span>
          <button class="card-power ${state.env.enabled ? 'active' : ''}" data-power="env" title="Enable envelope follower" aria-pressed="${state.env.enabled}">
            <svg viewBox="0 0 24 24"><path d="M12 3v8"/><path d="M6.2 5.8a8 8 0 1 0 11.6 0"/></svg>
          </button>
        </div>
        <div class="mod-card-body">
          <div class="wave-strip"><canvas id="envMiniWave" aria-label="Envelope follower waveform"></canvas></div>
          <div class="small-knob-row env-knobs">
            <div class="small-knob" data-mini="env-attack"></div>
            <div class="small-knob" data-mini="env-release"></div>
            <div class="small-knob" data-mini="env-amount"></div>
          </div>
        </div>
      </div>`;

    uiRefs.lfoWaves = [0, 1].map(i => $(`[data-lfo-wave="${i}"]`, ui.modGrid));
    uiRefs.seqSteps = [0, 1].map(i => $(`[data-seq-steps="${i}"]`, ui.modGrid));
    uiRefs.envWave = $('#envMiniWave', ui.modGrid);
    uiRefs.fluidPreview = $('#fluidPreview', ui.modGrid);

    // card power buttons
    $$('[data-power]', ui.modGrid).forEach(btn => {
      btn.addEventListener('click', () => {
        const target = btn.dataset.power;
        if (target === 'fluid') {
          state.fluidEnabled = !state.fluidEnabled;
          btn.classList.toggle('active', state.fluidEnabled);
          btn.setAttribute('aria-pressed', String(state.fluidEnabled));
          if (state.fluidEnabled) fluid.triggerRing(0.5, 0.5, 0.7);
          markDirty();
          toast(state.fluidEnabled ? 'Fluid engine engaged' : 'Fluid engine suspended');
          return;
        }
        if (target.startsWith('lfo')) {
          const i = Number(target.slice(3));
          state.lfos[i].enabled = !state.lfos[i].enabled;
          btn.classList.toggle('active', state.lfos[i].enabled);
          btn.setAttribute('aria-pressed', String(state.lfos[i].enabled));
          markDirty();
          return;
        }
        if (target.startsWith('seq')) {
          const i = Number(target.slice(3));
          state.seqs[i].enabled = !state.seqs[i].enabled;
          btn.classList.toggle('active', state.seqs[i].enabled);
          btn.setAttribute('aria-pressed', String(state.seqs[i].enabled));
          const powerBtn = $(`[data-seq-play="${i}"]`, ui.modGrid);
          powerBtn.classList.toggle('active', state.seqs[i].enabled);
          markDirty();
          return;
        }
        if (target === 'env') {
          state.env.enabled = !state.env.enabled;
          btn.classList.toggle('active', state.env.enabled);
          btn.setAttribute('aria-pressed', String(state.env.enabled));
          markDirty();
        }
      });
    });

    // LFO rate selects
    $$('[data-lfo-rate]', ui.modGrid).forEach(sel => {
      sel.addEventListener('change', () => {
        state.lfos[Number(sel.dataset.lfoRate)].rate = sel.value;
        markDirty();
      });
    });

    // LFO waveform click
    uiRefs.lfoWaves.forEach((canvas, i) => {
      canvas.addEventListener('click', () => {
        const shapes = ['sine', 'triangle', 'saw', 'square'];
        const idx = shapes.indexOf(state.lfos[i].shape);
        state.lfos[i].shape = shapes[(idx + 1) % shapes.length];
        markDirty();
        toast(`LFO ${i + 1} · ${state.lfos[i].shape.toUpperCase()}`);
      });
    });

    // sequencer step editing
    uiRefs.seqSteps.forEach((container, index) => {
      container.addEventListener('click', e => {
        const bar = e.target.closest('.seq-step');
        if (!bar) return;
        const parts = bar.dataset.seqStep.split('-');
        const step = Number(parts[1]);
        const seq = state.seqs[index];
        seq.pattern[step] = seq.pattern[step] > 0.1 ? 0.04 : 0.55 + Math.random() * 0.45;
        bar.style.height = `${Math.round(16 + seq.pattern[step] * 84)}%`;
        bar.classList.toggle('on', seq.pattern[step] > 0.1);
        markDirty();
      });
    });

    // sequencer play / length controls
    $$('[data-seq-play]', ui.modGrid).forEach(btn => {
      btn.addEventListener('click', () => {
        const i = Number(btn.dataset.seqPlay);
        state.seqs[i].enabled = !state.seqs[i].enabled;
        btn.classList.toggle('active', state.seqs[i].enabled);
        const powerBtn = $(`[data-power="seq${i}"]`, ui.modGrid);
        powerBtn.classList.toggle('active', state.seqs[i].enabled);
        powerBtn.setAttribute('aria-pressed', String(state.seqs[i].enabled));
        markDirty();
      });
    });
    $$('[data-seq-count]', ui.modGrid).forEach(sel => {
      sel.addEventListener('change', () => {
        const i = Number(sel.dataset.seqCount);
        state.seqs[i].steps = Number(sel.value);
        rebuildSeqSteps(i);
        markDirty();
      });
    });

    // mini knobs
    for (let i = 0; i < 2; i++) {
      createMiniKnob($(`[data-mini="lfo${i}-depth"]`, ui.modGrid), {
        id: `lfo${i}-depth`, label: 'DEPTH', min: 0, max: 1, step: 0.01, def: 0.5,
        format: pct, get: () => state.lfos[i].depth, set: v => { state.lfos[i].depth = v; },
        pattern: 'flow', seed: 2.2 + i
      });
      createMiniKnob($(`[data-mini="lfo${i}-phase"]`, ui.modGrid), {
        id: `lfo${i}-phase`, label: 'PHASE', min: 0, max: 360, step: 1, def: 0,
        format: v => `${Math.round(v)}°`, get: () => state.lfos[i].phaseOffset * 360,
        set: v => { state.lfos[i].phaseOffset = v / 360; }, pattern: 'ripple', seed: 4.5 + i
      });
      createMiniKnob($(`[data-mini="seq${i}-depth"]`, ui.modGrid), {
        id: `seq${i}-depth`, label: 'DEPTH', min: 0, max: 1, step: 0.01, def: 0.5,
        format: pct, get: () => state.seqs[i].depth, set: v => { state.seqs[i].depth = v; },
        pattern: 'turbulence', seed: 6.1 + i
      });
      createMiniKnob($(`[data-mini="seq${i}-swing"]`, ui.modGrid), {
        id: `seq${i}-swing`, label: 'SWING', min: 0, max: 1, step: 0.01, def: 0,
        format: pct, get: () => state.seqs[i].swing, set: v => { state.seqs[i].swing = v; },
        pattern: 'tension', seed: 8.7 + i
      });
    }
    createMiniKnob($('[data-mini="env-attack"]', ui.modGrid), {
      id: 'env-attack', label: 'ATTACK', min: 1, max: 600, step: 1, def: 12,
      format: v => `${Math.round(v)} ms`, log: true, get: () => state.env.attack,
      set: v => { state.env.attack = v; }, pattern: 'pressure', seed: 11.2
    });
    createMiniKnob($('[data-mini="env-release"]', ui.modGrid), {
      id: 'env-release', label: 'RELEASE', min: 20, max: 3000, step: 1, def: 240,
      format: v => `${Math.round(v)} ms`, log: true, get: () => state.env.release,
      set: v => { state.env.release = v; }, pattern: 'viscosity', seed: 12.4
    });
    createMiniKnob($('[data-mini="env-amount"]', ui.modGrid), {
      id: 'env-amount', label: 'AMOUNT', min: 0, max: 1, step: 0.01, def: 0.5,
      format: pct, get: () => state.env.amount, set: v => { state.env.amount = v; },
      pattern: 'diffusion', seed: 13.6
    });

    uiRefs.fluidPreview.addEventListener('pointerdown', e => {
      const r = uiRefs.fluidPreview.getBoundingClientRect();
      fluid.triggerRing(clamp((e.clientX - r.left) / r.width, 0.02, 0.98), clamp((e.clientY - r.top) / r.height, 0.02, 0.98), 0.9);
    });
  }

  function lfoIcon() {
    return '<svg viewBox="0 0 24 24"><path d="M2 12c3 0 3-7 6-7s3 7 6 7 3-4 6-4"/></svg>';
  }
  function lfo2Icon() {
    return '<svg viewBox="0 0 24 24"><path d="M2 14c2.4 0 2.6-6 5-6s2.6 8 5 8 2.8-7 5-7 3 3 5 3"/></svg>';
  }
  function seqIcon() {
    return '<svg viewBox="0 0 24 24"><path d="M3 19V8M7 19V4M11 19V12M15 19V6M19 19V10M23 19V13"/></svg>';
  }

  function rebuildSeqSteps(index) {
    const seq = state.seqs[index];
    const container = uiRefs.seqSteps[index];
    container.innerHTML = seq.pattern.slice(0, seq.steps).map((v, i) =>
      `<button class="seq-step ${v > 0.1 ? 'on' : ''}" data-seq-step="${index}-${i}" style="height:${Math.round(16 + v * 84)}%" title="Step ${i + 1}"></button>`
    ).join('');
  }

  function buildEnvelopeView() {
    ui.envControls.innerHTML = `
      <div class="small-knob" data-env-large="attack"></div>
      <div class="small-knob" data-env-large="release"></div>
      <div class="small-knob" data-env-large="amount"></div>
      <div class="small-knob" data-env-large="sensitivity"></div>`;
    createMiniKnob($('[data-env-large="attack"]', ui.envControls), {
      id: 'env-attack-large', label: 'ATTACK', min: 1, max: 600, step: 1, def: 12,
      format: v => `${Math.round(v)} ms`, log: true, get: () => state.env.attack,
      set: v => { state.env.attack = v; }, pattern: 'pressure', seed: 21.1
    });
    createMiniKnob($('[data-env-large="release"]', ui.envControls), {
      id: 'env-release-large', label: 'RELEASE', min: 20, max: 3000, step: 1, def: 240,
      format: v => `${Math.round(v)} ms`, log: true, get: () => state.env.release,
      set: v => { state.env.release = v; }, pattern: 'viscosity', seed: 22.4
    });
    createMiniKnob($('[data-env-large="amount"]', ui.envControls), {
      id: 'env-amount-large', label: 'AMOUNT', min: 0, max: 1, step: 0.01, def: 0.5,
      format: pct, get: () => state.env.amount, set: v => { state.env.amount = v; },
      pattern: 'diffusion', seed: 23.8
    });
    createMiniKnob($('[data-env-large="sensitivity"]', ui.envControls), {
      id: 'env-sens-large', label: 'SENSITIVITY', min: 0.05, max: 1, step: 0.01, def: 0.6,
      format: pct, get: () => state.env.sensitivity, set: v => { state.env.sensitivity = v; },
      pattern: 'mix', seed: 24.2
    });
  }

  /* ───────────────────────── routing ───────────────────────── */

  const ROUTE_SOURCES = [
    ['fluid', 'FLUID'], ['lfo1', 'LFO 1'], ['lfo2', 'LFO 2'], ['seq1', 'SEQ 1'],
    ['seq2', 'SEQ 2'], ['env', 'ENV'], ['transient', 'TRANSIENT'], ['midi', 'MIDI']
  ];
  const ROUTE_DESTS = [
    ['gain', 'GAIN'], ['res', 'RES'], ['depth', 'DEPTH'], ['disturb', 'DISTURB'],
    ['flow', 'FLOW'], ['turb', 'TURB'], ['stereo', 'STEREO'], ['out', 'OUT']
  ];

  function buildRouting() {
    let html = '<thead><tr><th>SOURCE</th>';
    for (const [, label] of ROUTE_DESTS) html += `<th>${label}</th>`;
    html += '</tr></thead><tbody>';
    for (const [src, label] of ROUTE_SOURCES) {
      html += `<tr><td>${label}</td>`;
      for (const [dest] of ROUTE_DESTS) {
        const amount = state.routes[src]?.[dest] ?? 0;
        const cls = amount === 0 ? '' : amount < 0 ? 'negative' : amount >= 0.95 ? 'full' : 'half';
        html += `<td><button class="routing-cell ${cls}" data-route="${src}:${dest}" title="${label} → ${dest}" aria-label="${label} to ${dest}"></button></td>`;
      }
      html += '</tr>';
    }
    html += '</tbody>';
    ui.routingTable.innerHTML = html;

    $$('.routing-cell', ui.routingTable).forEach(cell => {
      cell.addEventListener('click', () => {
        const [src, dest] = cell.dataset.route.split(':');
        const cur = state.routes[src][dest] || 0;
        let next;
        if (cur === 0) next = 0.5;
        else if (cur === 0.5) next = 1;
        else if (cur === 1) next = -1;
        else next = 0;
        state.routes[src][dest] = next;
        cell.className = 'routing-cell ' + (next === 0 ? '' : next < 0 ? 'negative' : next >= 0.95 ? 'full' : 'half');
        markDirty();
      });
    });
  }

  function routeAmount(src, dest) {
    return state.routes[src]?.[dest] ?? 0;
  }

  /* ───────────────────────── preset browser / UI sync ───────────────────────── */

  function markDirty() {
    if (!state.dirty) {
      state.dirty = true;
      ui.dirtyDot.classList.add('visible');
    }
  }

  function clearDirty() {
    state.dirty = false;
    ui.dirtyDot.classList.remove('visible');
  }

  function applyPreset(preset, silent = false) {
    state.presetName = preset.name;
    state.presetFamily = preset.family;
    state.presetIndex = PRESET_INDEX.get(preset.name) ?? 0;
    state.params = { ...DEFAULT_PARAMS, ...preset.params };
    state.bandGains = generateCurve(state.bands, preset.curve);
    state.effectiveGains = new Float32Array(state.bands);
    state.effectiveGains.set(state.bandGains);
    state.mode = preset.mode || 'bell';
    state.resonance = preset.resonance ?? 0.42;
    state.effectiveResonance = state.resonance;
    state.bandAmount = preset.amount ?? 0.76;
    state.seed = preset.curve.seed || 73104;
    state.fluidEnabled = true;
    state.lfos[0].depth = preset.lfoDepth?.[0] ?? 0.68;
    state.lfos[1].depth = preset.lfoDepth?.[1] ?? 0.42;
    state.lfos[0].enabled = preset.lfoOn !== false;
    state.lfos[1].enabled = preset.lfoOn !== false;
    state.seqs[0].depth = preset.seqDepth?.[0] ?? 0.71;
    state.seqs[1].depth = preset.seqDepth?.[1] ?? 0.38;
    state.seqs[0].enabled = preset.seqOn !== false;
    state.seqs[1].enabled = preset.seqOn !== false;
    state.env.amount = preset.envAmount ?? 0.56;
    state.env.enabled = preset.envAmount !== 0;
    if (state.selectedBand >= state.bands) state.selectedBand = Math.max(0, state.bands - 1);

    fluid.seed = state.seed;
    fluid.reset(state.seed);
    fluid.triggerRing(0.5, 0.46, 0.65);

    syncAllUI();
    audio.setBandCount(state.bands);
    audio.setMode(state.mode);
    audio.setResonance(state.resonance);
    audio.setMix(state.params.mix);
    clearDirty();
    if (!silent) toast(`Preset · ${preset.name}`);
  }

  function syncModeUI() {
    const name = MODE_NAMES[state.mode] || 'BELL';
    ui.headerModeName.textContent = name;
    ui.headerModeIcon.innerHTML = `<path d="${MODE_PATHS[state.mode] || MODE_PATHS.bell}"/>`;
    $$('.mode-buttons button', ui.modeButtons).forEach(btn => btn.classList.toggle('active', btn.dataset.mode === state.mode));
    $$('.mode-item', ui.modePopover).forEach(btn => btn.classList.toggle('active', btn.dataset.mode === state.mode));
  }

  function syncAllUI() {
    ui.presetName.textContent = state.presetName;
    ui.presetFamily = state.presetFamily;
    ui.resValue.textContent = pct(state.resonance);
    ui.amountValue.textContent = pct(state.bandAmount);
    setHSliderVisual(ui.resSlider, state.resonance);
    setHSliderVisual(ui.amountSlider, state.bandAmount);
    ui.settingsBands.textContent = `${state.bands} BANDS`;
    ui.seedValue.textContent = String(state.seed);
    ui.statusSpecs.textContent = `${audio.ctx ? Math.round(audio.ctx.sampleRate / 1000) : 48} kHz · ${state.bands} BANDS · 120 Hz SIM`;
    ui.bandSolo.classList.toggle('active', state.soloBand);
    $$('.segmented button', ui.bandSegments).forEach(b => b.classList.toggle('active', Number(b.dataset.bands) === state.bands));
    syncModeUI();
    bigKnobs.forEach(k => k.sync());
    miniKnobs.forEach(k => k.sync());
    renderAllFaders();
    selectBand(state.selectedBand);
    updateTransportUI();
    updateDockPowerButtons();
    updateAudioStatus();
  }

  function updateDockPowerButtons() {
    if (!ui.modGrid) return;
    state.lfos.forEach((l, i) => {
      const btn = $(`[data-power="lfo${i}"]`, ui.modGrid);
      if (btn) { btn.classList.toggle('active', l.enabled); btn.setAttribute('aria-pressed', String(l.enabled)); }
    });
    state.seqs.forEach((s, i) => {
      const btn = $(`[data-power="seq${i}"]`, ui.modGrid);
      if (btn) { btn.classList.toggle('active', s.enabled); btn.setAttribute('aria-pressed', String(s.enabled)); }
      const play = $(`[data-seq-play="${i}"]`, ui.modGrid);
      if (play) play.classList.toggle('active', s.enabled);
    });
    const fluidBtn = $('[data-power="fluid"]', ui.modGrid);
    if (fluidBtn) { fluidBtn.classList.toggle('active', state.fluidEnabled); fluidBtn.setAttribute('aria-pressed', String(state.fluidEnabled)); }
    const envBtn = $('[data-power="env"]', ui.modGrid);
    if (envBtn) { envBtn.classList.toggle('active', state.env.enabled); envBtn.setAttribute('aria-pressed', String(state.env.enabled)); }
  }

  function updateTransportUI() {
    if (!ui.demoTransport) return;
    const playing = state.playing;
    ui.demoTransport.classList.toggle('playing', playing);
    ui.demoTransport.setAttribute('aria-pressed', String(playing));
    ui.transportIcon.innerHTML = playing ? '<path d="M9 6v12M15 6v12"/>' : '<path d="M8 5l11 7-11 7z"/>';
  }

  function updateAudioStatus() {
    const started = state.audioStarted && audio.ctx;
    const ctxState = audio.ctx ? audio.ctx.state : 'suspended';
    ui.audioState.textContent = !started ? 'AUDIO SUSPENDED' : ctxState === 'running' ? 'AUDIO RUNNING' : 'AUDIO SUSPENDED';
    if (audio.ctx) ui.statusSpecs.textContent = `${Math.round(audio.ctx.sampleRate / 1000)} kHz · ${state.bands} BANDS · 120 Hz SIM`;
    if (started && ctxState === 'running') {
      ui.statusLight.classList.remove('off');
      if (!state.playing) ui.statusText.textContent = 'ENGINE ONLINE · TRANSPORT PAUSED · PRESS SPACE TO AUDITION';
      else if (!state.powered) ui.statusText.textContent = 'ENGINE ONLINE · PROCESSING BYPASSED · PRESS B TO RESTORE';
      else ui.statusText.textContent = 'ENGINE ONLINE · DRAG THE WATER TO DISTURB THE SPECTRUM';
    } else {
      ui.statusLight.classList.add('off');
      ui.statusText.textContent = 'ENGINE READY · CLICK POWER OR PRESS SPACE TO AUDITION';
    }
  }

  function buildPresetBrowser() {
    const order = ['still', 'currents', 'ripple', 'vortex', 'storms', 'abyss', 'init'];
    let html = '';
    for (const family of order) {
      const items = PRESETS.filter(p => p.family === family);
      if (!items.length) continue;
      html += `<div class="preset-group"><h4>${FAMILIES[family].title}<span>${items.length} STATES</span></h4>`;
      for (const p of items) {
        html += `<button class="preset-item ${p.name === state.presetName ? 'active' : ''}" data-preset="${p.name}">
          ${p.name}<small>${FAMILIES[family].note}</small></button>`;
      }
      html += '</div>';
    }
    ui.presetGroups.innerHTML = html;
    $$('.preset-item', ui.presetGroups).forEach(btn => {
      btn.addEventListener('click', () => {
        const preset = PRESETS.find(p => p.name === btn.dataset.preset);
        if (preset) {
          applyPreset(preset);
          closePopovers();
        }
      });
    });
  }

  function buildModePopover() {
    ui.modePopover.innerHTML = `<div class="popover-head"><span class="micro-label">FILTER TOPOLOGY</span></div>` +
      Object.keys(MODE_NAMES).map(mode => `<button class="mode-item ${mode === state.mode ? 'active' : ''}" data-mode="${mode}">${MODE_NAMES[mode]}</button>`).join('');
    $$('.mode-item', ui.modePopover).forEach(btn => {
      btn.addEventListener('click', () => {
        setMode(btn.dataset.mode);
        closePopovers();
      });
    });
  }

  function setMode(mode, dirty = true) {
    state.mode = mode;
    syncModeUI();
    audio.setMode(mode);
    if (dirty) markDirty();
  }

  function setResonance(value, dirty = true) {
    state.resonance = clamp(value, 0, 1);
    ui.resValue.textContent = pct(state.resonance);
    setHSliderVisual(ui.resSlider, state.resonance);
    audio.setResonance(state.resonance);
    if (dirty) markDirty();
  }

  function setBandAmount(value, dirty = true) {
    state.bandAmount = clamp(value, 0, 1);
    ui.amountValue.textContent = pct(state.bandAmount);
    setHSliderVisual(ui.amountSlider, state.bandAmount);
    if (dirty) markDirty();
  }

  function setHSliderVisual(el, value) {
    const fill = $('.h-fill', el);
    const thumb = $('.h-thumb', el);
    const p = clamp(value, 0, 1) * 100;
    fill.style.width = `${p}%`;
    thumb.style.left = `${p}%`;
    el.setAttribute('aria-valuenow', String(Math.round(value * 100)));
  }

  function bindHSlider(el, onChange) {
    let dragging = false;
    const set = e => {
      const rect = el.getBoundingClientRect();
      const value = clamp((e.clientX - rect.left) / rect.width, 0, 1);
      onChange(value);
      setHSliderVisual(el, value);
    };
    el.addEventListener('pointerdown', e => {
      e.preventDefault();
      dragging = true;
      try { el.setPointerCapture(e.pointerId); } catch (err) {}
      set(e);
    });
    el.addEventListener('pointermove', e => { if (dragging) set(e); });
    const end = e => {
      if (!dragging) return;
      dragging = false;
      try { el.releasePointerCapture(e.pointerId); } catch (err) {}
    };
    el.addEventListener('pointerup', end);
    el.addEventListener('pointercancel', end);
    el.addEventListener('keydown', e => {
      let d = 0;
      if (e.key === 'ArrowRight' || e.key === 'ArrowUp') d = 0.02;
      if (e.key === 'ArrowLeft' || e.key === 'ArrowDown') d = -0.02;
      if (d) {
        e.preventDefault();
        const cur = Number(el.getAttribute('aria-valuenow')) / 100;
        onChange(clamp(cur + d, 0, 1));
      }
    });
  }

  function setBandCount(n) {
    if (n === state.bands) return;
    const old = state.bandGains;
    state.bandGains = resampleBands(old, n);
    state.bands = n;
    state.effectiveGains = new Float32Array(n);
    state.effectiveGains.set(state.bandGains);
    state.selectedBand = clamp(Math.round((state.selectedBand / Math.max(1, old.length - 1)) * (n - 1)), 0, n - 1);
    audio.setBandCount(n);
    buildBandBank();
    $$('.segmented button', ui.bandSegments).forEach(b => b.classList.toggle('active', Number(b.dataset.bands) === n));
    ui.settingsBands.textContent = `${n} BANDS`;
    ui.statusSpecs.textContent = `${audio.ctx ? Math.round(audio.ctx.sampleRate / 1000) : 48} kHz · ${n} BANDS · 120 Hz SIM`;
    selectBand(state.selectedBand);
    markDirty();
    toast(`${n}-band spectral bank`);
  }

  /* ───────────────────────── modulation computation ───────────────────────── */

  function updateModulation(dt, now) {
    // Phase / LFO
    for (const lfo of state.lfos) {
      const freq = state.linkTempo
        ? (state.tempo / 60) / beatsPerCycle(lfo.rate)
        : (lfo.rate === '1/4' ? 0.8 : lfo.rate === '1/8' ? 1.6 : 0.4);
      if (lfo.enabled) lfo.phasePos = (lfo.phasePos + freq * dt) % 1;
      lfo.out = lfo.enabled ? lfoValue(lfo.shape, lfo.phasePos + lfo.phaseOffset) : 0;
    }

    // Beat clock / sequencers
    state.globalBeat += dt * state.tempo / 60;
    for (let i = 0; i < state.seqs.length; i++) {
      const seq = state.seqs[i];
      if (!seq.enabled) continue;
      const gs = Math.floor(state.globalBeat * 4);
      if (gs !== seq.lastGlobal) {
        seq.lastGlobal = gs;
        seq.current = gs % seq.steps;
        if (gs % 4 === 0 && state.fluidEnabled) {
          const strength = (0.22 + seq.pattern[seq.current] * 0.6) * seq.depth * routeAmount(`seq${i + 1}`, 'disturb');
          if (strength > 0.02) {
            fluid.triggerRing(0.1 + (seq.current / seq.steps) * 0.8, 0.34 + (i * 0.28), strength);
          }
        }
      }
    }

    // envelope follower
    const level = audio.getMonoLevel();
    state.env.level = level;
    const target = state.env.enabled ? clamp((level + 58) / 58 * state.env.sensitivity, 0, 1) : 0;
    const ms = target > state.env.value ? state.env.attack : state.env.release;
    const coeff = 1 - Math.exp(-dt * 1000 / Math.max(1, ms));
    state.env.value = lerp(state.env.value, target, coeff);

    const fluidMod = fluid.getModulation(state.bands);
    const n = state.bands;
    const amount = state.bandAmount;
    const effective = state.effectiveGains;
    const fluidGain = routeAmount('fluid', 'gain');
    const fluidDepth = routeAmount('fluid', 'depth');
    const lfo1Gain = routeAmount('lfo1', 'gain');
    const lfo2Gain = routeAmount('lfo2', 'gain');
    const seq1Gain = routeAmount('seq1', 'gain');
    const seq2Gain = routeAmount('seq2', 'gain');
    const envGain = routeAmount('env', 'gain');
    const lfo1 = state.lfos[0].out * state.lfos[0].depth;
    const lfo2 = state.lfos[1].out * state.lfos[1].depth;
    const env = state.env.value * state.env.amount;
    const seq1 = state.seqs[0];
    const seq2 = state.seqs[1];
    const seq1v = (seq1.pattern[seq1.current] - 0.5) * 2 * seq1.depth;
    const seq2v = (seq2.pattern[seq2.current] - 0.5) * 2 * seq2.depth;
    const seq1Pos = seq1.current / Math.max(1, seq1.steps - 1);
    const seq2Pos = seq2.current / Math.max(1, seq2.steps - 1);

    for (let i = 0; i < n; i++) {
      const x = n === 1 ? 0.5 : i / (n - 1);
      let g = state.bandGains[i] || 0;
      const fm = fluidMod[i] * 10.5 * amount * fluidGain * (0.55 + fluidDepth * 0.45);
      g += fm;
      // LFOs move across the spectrum rather than merely riding the whole bank
      g += lfo1 * 3.4 * amount * lfo1Gain * Math.sin(x * Math.PI * 2.2 + state.lfos[0].phasePos * TAU);
      g += lfo2 * 3.1 * amount * lfo2Gain * Math.cos(x * Math.PI * 3.1 - state.lfos[1].phasePos * TAU);
      // sequencer: a moving, constrained band emphasis
      if (seq1.enabled) {
        const d = (x - seq1Pos) / 0.075;
        g += seq1v * 2.8 * seq1Gain * Math.exp(-0.5 * d * d);
      }
      if (seq2.enabled) {
        const d = (x - seq2Pos) / 0.11;
        g += seq2v * 2.4 * seq2Gain * Math.exp(-0.5 * d * d);
      }
      if (state.env.enabled) {
        g += env * 2.8 * envGain * (x - 0.5) * 2;
      }
      if (state.soloBand && i !== state.selectedBand) g = -46;
      effective[i] = lerp(effective[i], clamp(g, -46, 20), 0.28);
    }

    const fluidMean = fluid.getEnergy();
    state.effectiveResonance = clamp(
      state.resonance + fluidMean * 0.18 * routeAmount('fluid', 'res') + state.lfos[0].out * 0.04 * state.lfos[0].depth,
      0, 1
    );

    // LFO / seq visual phases
    if (uiRefs.seqSteps[0]) {
      state.seqs.forEach((seq, si) => {
        const container = uiRefs.seqSteps[si];
        if (!container) return;
        const bars = container.children;
        for (let i = 0; i < bars.length; i++) bars[i].classList.toggle('current', i === seq.current && seq.enabled);
      });
    }
  }

  function pushAudio(now) {
    if (!audio.ctx) return;
    if (now - audioTimer < 32) return;
    audioTimer = now;
    audio.setBands(state.effectiveGains);
    audio.setResonance(state.effectiveResonance);
  }

  /* ───────────────────────── meters / status ───────────────────────── */

  function buildMeters() {
    for (const meter of [ui.meters.l, ui.meters.r]) {
      meter.innerHTML = '';
      for (let i = 0; i < 30; i++) {
        const seg = document.createElement('div');
        seg.className = 'meter-seg';
        meter.appendChild(seg);
      }
    }
  }

  function updateMeters(now) {
    if (now - meterTimer < 48) return;
    meterTimer = now;
    const [l, r] = audio.getLevels();
    audio.lastLevels = [l, r];
    const smooth = (prev, next) => next > prev ? next : lerp(prev, next, 0.18);
    audio.smoothL = smooth(audio.smoothL, l);
    audio.smoothR = smooth(audio.smoothR, r);
    const render = (meter, db, text) => {
      const segs = meter.children;
      const active = Math.round(clamp((db + 60) / 60, 0, 1) * segs.length);
      for (let i = 0; i < segs.length; i++) {
        const on = i < active;
        segs[i].classList.toggle('on', on);
        segs[i].classList.toggle('hot', on && i >= segs.length - 3);
      }
      text.textContent = db <= -59.5 ? '−∞' : `${db.toFixed(1)} dB`;
    };
    render(ui.meters.l, audio.smoothL, ui.meters.lt);
    render(ui.meters.r, audio.smoothR, ui.meters.rt);
  }

  /* ───────────────────────── visual pointer interaction ───────────────────────── */

  function canvasPoint(e) {
    const r = ui.visual.getBoundingClientRect();
    return { x: e.clientX - r.left, y: e.clientY - r.top, r };
  }

  function findHandle(x, y) {
    let best = -1, dist = 18;
    state.handles.forEach((h, i) => {
      const d = Math.hypot(x - h.x, y - h.y);
      if (d < dist) { dist = d; best = i; }
    });
    return best;
  }

  function pointerToGrid(x, y) {
    const g = visualGeom;
    const nx = clamp((x - g.left) / g.plotW, 0.02, 0.98);
    const v = clamp((y - g.horizon) / (g.waterBottom - g.horizon), 0, 1);
    return { nx, ny: clamp(Math.pow(v, 1 / 1.48), 0.02, 0.98) };
  }

  function bindVisualInteraction() {
    const canvas = ui.visual;
    canvas.style.touchAction = 'none';

    canvas.addEventListener('pointerdown', e => {
      const pt = canvasPoint(e);
      const hi = findHandle(pt.x, pt.y);
      if (hi >= 0) {
        const h = state.handles[hi];
        dragHandle = { handle: hi, band: h.band, startY: pt.y, startGain: state.bandGains[h.band] };
        selectBand(h.band);
        try { canvas.setPointerCapture(e.pointerId); } catch (err) {}
        return;
      }
      // create a disturbance and move the selected spectral band to the pointer
      const { nx, ny } = pointerToGrid(pt.x, pt.y);
      const strength = clamp(0.35 + (1 - ny) * 0.7 + state.params.pressure * 0.3, 0.2, 1.5);
      fluid.triggerRing(nx, ny, strength);
      const band = clamp(Math.round(((nx) * (state.bands - 1))), 0, state.bands - 1);
      selectBand(band);
      surfacePointer = { lastX: pt.x, lastY: pt.y, lastTime: performance.now() };
      try { canvas.setPointerCapture(e.pointerId); } catch (err) {}
      ui.visualHint.style.opacity = '0';
    });

    canvas.addEventListener('pointermove', e => {
      const pt = canvasPoint(e);
      if (dragHandle) {
        const deltaDb = -(pt.y - dragHandle.startY) / Math.max(60, visualH * 0.32) * 12;
        setBandGain(dragHandle.band, dragHandle.startGain + deltaDb);
        return;
      }
      if (surfacePointer) {
        const now = performance.now();
        if (now - surfacePointer.lastTime > 52) {
          const { nx, ny } = pointerToGrid(pt.x, pt.y);
          const dx = pt.x - surfacePointer.lastX;
          const speed = Math.abs(dx);
          const strength = clamp(0.16 + speed / 130 + state.params.pressure * 0.2, 0.1, 0.85);
          fluid.triggerRing(nx, ny, strength);
          surfacePointer.lastX = pt.x;
          surfacePointer.lastY = pt.y;
          surfacePointer.lastTime = now;
        }
        return;
      }
      hoverHandle = findHandle(pt.x, pt.y);
      canvas.style.cursor = hoverHandle >= 0 ? 'ns-resize' : 'crosshair';
    });

    const end = e => {
      if (dragHandle) dragHandle = null;
      if (surfacePointer) surfacePointer = null;
      try { canvas.releasePointerCapture(e.pointerId); } catch (err) {}
    };
    canvas.addEventListener('pointerup', end);
    canvas.addEventListener('pointercancel', end);
    canvas.addEventListener('pointerleave', () => { if (!surfacePointer && !dragHandle) hoverHandle = -1; });
  }

  /* ───────────────────────── fluid mini preview ───────────────────────── */

  function drawFluidPreview(time) {
    const canvas = uiRefs.fluidPreview;
    if (!canvas) return;
    const r = canvas.getBoundingClientRect();
    if (r.width < 4 || r.height < 4) return;
    const dpr = Math.min(window.devicePixelRatio || 1, 2);
    if (canvas.width !== Math.round(r.width * dpr) || canvas.height !== Math.round(r.height * dpr)) {
      canvas.width = Math.round(r.width * dpr);
      canvas.height = Math.round(r.height * dpr);
    }
    const c = canvas.getContext('2d');
    c.setTransform(dpr, 0, 0, dpr, 0, 0);
    const w = r.width, h = r.height;
    c.clearRect(0, 0, w, h);
    const bg = c.createRadialGradient(w * 0.5, h * 0.4, 1, w * 0.5, h * 0.5, w * 0.7);
    bg.addColorStop(0, 'rgba(25, 60, 74, .92)');
    bg.addColorStop(0.6, 'rgba(7, 19, 25, .92)');
    bg.addColorStop(1, 'rgba(3, 7, 9, .97)');
    c.fillStyle = bg;
    c.fillRect(0, 0, w, h);

    c.save();
    c.globalCompositeOperation = 'lighter';
    const glow = c.createRadialGradient(w * 0.5, h * 0.48, 0, w * 0.5, h * 0.48, w * 0.45);
    glow.addColorStop(0, 'rgba(123, 216, 239, .18)');
    glow.addColorStop(0.5, 'rgba(73, 160, 187, .055)');
    glow.addColorStop(1, 'rgba(73, 160, 187, 0)');
    c.fillStyle = glow;
    c.fillRect(0, 0, w, h);

    for (let i = 0; i < 6; i++) {
      const ph = time * 0.0011 + i * 1.05;
      const rr = (w * 0.05 + i * w * 0.036) * (0.8 + Math.sin(ph) * 0.14);
      c.beginPath();
      c.ellipse(w * 0.5, h * 0.5, rr, rr * 0.29, 0, 0, TAU);
      c.strokeStyle = `rgba(150, 228, 248, ${0.48 - i * 0.055})`;
      c.lineWidth = i % 2 ? 0.6 : 1.0;
      c.shadowColor = 'rgba(114, 220, 245, .4)';
      c.shadowBlur = 5;
      c.stroke();
    }
    c.shadowBlur = 0;
    for (const e of fluid.events.slice(-6)) {
      const x = e.x * w;
      const y = e.y * h;
      const rr = Math.min(w, h) * (0.02 + e.age * 0.02) * e.strength;
      const fade = clamp(1 - e.age / 5.8, 0, 1);
      for (let k = 0; k < 2; k++) {
        c.beginPath();
        c.ellipse(x, y, rr * (1 - k * 0.25), rr * 0.36 * (1 - k * 0.25), 0, 0, TAU);
        c.strokeStyle = `rgba(173, 240, 253, ${fade * 0.55 * (1 - k * 0.25)})`;
        c.lineWidth = 0.8;
        c.stroke();
      }
    }
    c.restore();
    const vign = c.createRadialGradient(w * 0.5, h * 0.5, 0, w * 0.5, h * 0.5, w * 0.65);
    vign.addColorStop(0, 'rgba(0,0,0,0)');
    vign.addColorStop(1, 'rgba(0,0,0,.55)');
    c.fillStyle = vign;
    c.fillRect(0, 0, w, h);
  }

  /* ───────────────────────── animation loop ───────────────────────── */

  function frame(now) {
    requestAnimationFrame(frame);
    const dtRaw = (now - lastFrame) / 1000;
    lastFrame = now;
    const dt = clamp(dtRaw, 0.001, 0.045);

    if (!state.simPaused) {
      fluid.step(dt, state.params);
      state.simTime += dt;
    }
    updateModulation(dt, now);
    pushAudio(now);
    updateMeters(now);

    if (now - lastVisualDraw > 22) {
      lastVisualDraw = now;
      if (!ui.visualPanel.matches(':fullscreen')) {
        // regular size; setupVisualCanvas is cheap when unchanged
        if (!visualW || !visualH) setupVisualCanvas();
        if (visualGeom) {
          visualGeom = computeGeom(visualW, visualH);
          drawVisual(now);
        }
      } else {
        const r = ui.visual.getBoundingClientRect();
        if (Math.abs(r.width - visualW) > 1 || Math.abs(r.height - visualH) > 1) {
          setupVisualCanvas();
        }
        if (visualGeom) drawVisual(now);
      }
    }

    if (now - previewTimer > 66) {
      previewTimer = now;
      drawFluidPreview(now);
      uiRefs.lfoWaves.forEach((canvas, i) => drawWaveformCanvas(canvas, state.lfos[i], now));
      if (uiRefs.envWave) drawEnvWave(uiRefs.envWave, false);
      if (ui.envCanvas && $('.dock-view[data-view="envelope"]').classList.contains('active')) {
        drawEnvWave(ui.envCanvas, true);
      }
    }

    if (now - knobTimer > 66) {
      knobTimer = now;
      bigKnobs.forEach(k => k.draw(now));
      miniKnobs.forEach(k => k.draw(now));
    }

    // Live spectral curve update independent of audio render rate
    if (visualGeom) {
      // no-op: drawVisual already consumed effectiveGains
    }
  }

  /* ───────────────────────── audio controls ───────────────────────── */

  async function startDemo(force = false) {
    try {
      await audio.playDemo();
      state.audioStarted = true;
      state.playing = true;
      if (!state.powered) {
        state.powered = true;
        $('#powerBtn').classList.add('on');
        audio.setBypass(false);
      }
      updateTransportUI();
      updateAudioStatus();
      if (force) toast('Demo loop playing · drag the water');
    } catch (err) {
      console.error(err);
      toast(err.message || 'Could not start audio');
    }
  }

  function toggleDemo() {
    if (!state.audioStarted || !audio.ctx) {
      startDemo(true);
      return;
    }
    if (state.playing) {
      audio.setPlaying(false);
      state.playing = false;
      updateTransportUI();
      updateAudioStatus();
    } else {
      if (!audio.currentSource) startDemo(true);
      else { audio.setPlaying(true); state.playing = true; updateTransportUI(); updateAudioStatus(); }
    }
  }

  async function startAudioIfNeeded() {
    if (state.audioStarted) return;
    try {
      await audio.ensure();
      state.audioStarted = true;
      updateAudioStatus();
    } catch (err) {
      console.error(err);
      toast(err.message || 'Audio engine could not start');
    }
  }

  function setPowered(on) {
    state.powered = on;
    $('#powerBtn').classList.toggle('on', on);
    audio.setBypass(!on);
    updateAudioStatus();
    if (!on) toast('Processing bypassed');
  }

  /* ───────────────────────── popovers / toast ───────────────────────── */

  function openPresetPopover() {
    const rect = ui.presetDisplay.getBoundingClientRect();
    ui.presetPopover.style.top = `${Math.round(rect.bottom + 7)}px`;
    ui.presetPopover.style.left = `${Math.round(Math.min(window.innerWidth - 400, Math.max(20, rect.left + rect.width / 2 - 380)))}px`;
    ui.presetPopover.classList.add('open');
  }

  function openModePopover() {
    const rect = ui.modeDrop.getBoundingClientRect();
    ui.modePopover.style.top = `${Math.round(rect.bottom + 6)}px`;
    ui.modePopover.style.left = `${Math.round(rect.right - 210)}px`;
    ui.modePopover.classList.add('open');
  }

  function closePopovers() {
    ui.presetPopover.classList.remove('open');
    ui.modePopover.classList.remove('open');
  }

  function toast(message) {
    ui.toast.textContent = message;
    ui.toast.classList.add('show');
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => ui.toast.classList.remove('show'), 2400);
  }

  /* ───────────────────────── serialization ───────────────────────── */

  function serializeState() {
    return {
      format: 'hydra-state',
      version: 1,
      presetName: state.presetName,
      presetFamily: state.presetFamily,
      params: { ...state.params },
      bands: state.bands,
      bandGains: Array.from(state.bandGains),
      mode: state.mode,
      resonance: state.resonance,
      bandAmount: state.bandAmount,
      selectedBand: state.selectedBand,
      soloBand: state.soloBand,
      fluidEnabled: state.fluidEnabled,
      seed: state.seed,
      tempo: state.tempo,
      linkTempo: state.linkTempo,
      lfos: state.lfos.map(l => ({ enabled: l.enabled, rate: l.rate, depth: l.depth, phaseOffset: l.phaseOffset, shape: l.shape })),
      seqs: state.seqs.map(s => ({ enabled: s.enabled, steps: s.steps, depth: s.depth, swing: s.swing, pattern: s.pattern.slice(0, s.steps) })),
      env: { enabled: state.env.enabled, attack: state.env.attack, release: state.env.release, amount: state.env.amount, sensitivity: state.env.sensitivity },
      routes: JSON.parse(JSON.stringify(state.routes))
    };
  }

  function storeState() {
    try {
      localStorage.setItem('hydra.state.v1', JSON.stringify(serializeState()));
      toast('State stored in this browser · Shift-click save for JSON');
      clearDirty();
    } catch (err) {
      toast('Could not store state');
    }
  }

  function downloadState() {
    const data = JSON.stringify(serializeState(), null, 2);
    const blob = new Blob([data], { type: 'application/json' });
    const url = URL.createObjectURL(blob);
    const safeName = state.presetName.replace(/[^a-z0-9]+/gi, '-').replace(/^-+|-+$/g, '').toLowerCase() || 'hydra-state';
    const a = document.createElement('a');
    a.href = url;
    a.download = `${safeName}.hydra.json`;
    document.body.appendChild(a);
    a.click();
    a.remove();
    setTimeout(() => URL.revokeObjectURL(url), 1000);
    toast('State exported as JSON');
  }

  function applyState(data) {
    if (!data || data.format !== 'hydra-state' && !data.params) {
      toast('Unrecognised state file');
      return;
    }
    state.presetName = data.presetName || 'Custom State';
    state.presetFamily = data.presetFamily || 'init';
    state.params = { ...DEFAULT_PARAMS, ...(data.params || {}) };
    state.bands = [8, 16, 32].includes(data.bands) ? data.bands : 32;
    state.bandGains = new Float32Array(state.bands);
    if (Array.isArray(data.bandGains)) {
      const source = data.bandGains.map(Number).filter(Number.isFinite);
      for (let i = 0; i < state.bands; i++) {
        const pos = source.length > 1 ? (i / (state.bands - 1)) * (source.length - 1) : 0;
        const i0 = Math.floor(pos), i1 = Math.min(source.length - 1, i0 + 1);
        state.bandGains[i] = clamp(lerp(source[i0] || 0, source[i1] || 0, pos - i0), -12, 12);
      }
    }
    state.effectiveGains = new Float32Array(state.bands);
    state.effectiveGains.set(state.bandGains);
    state.mode = MODE_NAMES[data.mode] ? data.mode : 'bell';
    state.resonance = clamp(Number(data.resonance) || 0.4, 0, 1);
    state.effectiveResonance = state.resonance;
    state.bandAmount = clamp(Number(data.bandAmount) || 0, 0, 1);
    state.selectedBand = clamp(Number(data.selectedBand) || 0, 0, state.bands - 1);
    state.soloBand = !!data.soloBand;
    state.fluidEnabled = data.fluidEnabled !== false;
    state.seed = Number(data.seed) || 73104;
    state.tempo = clamp(Number(data.tempo) || 124, 40, 220);
    state.linkTempo = data.linkTempo !== false;
    if (Array.isArray(data.lfos)) {
      data.lfos.slice(0, 2).forEach((l, i) => {
        if (!l) return;
        state.lfos[i].enabled = l.enabled !== false;
        state.lfos[i].rate = l.rate || state.lfos[i].rate;
        state.lfos[i].depth = clamp(Number(l.depth) || 0, 0, 1);
        state.lfos[i].phaseOffset = Number(l.phaseOffset) || 0;
        state.lfos[i].shape = l.shape || 'sine';
      });
    }
    if (Array.isArray(data.seqs)) {
      data.seqs.slice(0, 2).forEach((s, i) => {
        if (!s) return;
        state.seqs[i].enabled = s.enabled !== false;
        state.seqs[i].steps = [8, 16, 32].includes(s.steps) ? s.steps : 16;
        state.seqs[i].depth = clamp(Number(s.depth) || 0, 0, 1);
        state.seqs[i].swing = clamp(Number(s.swing) || 0, 0, 1);
        if (Array.isArray(s.pattern)) {
          for (let k = 0; k < 32; k++) state.seqs[i].pattern[k] = clamp(Number(s.pattern[k]) || 0, 0, 1);
        }
      });
    }
    if (data.env) {
      state.env.enabled = data.env.enabled !== false;
      state.env.attack = clamp(Number(data.env.attack) || 12, 1, 600);
      state.env.release = clamp(Number(data.env.release) || 240, 20, 3000);
      state.env.amount = clamp(Number(data.env.amount) || 0, 0, 1);
      state.env.sensitivity = clamp(Number(data.env.sensitivity) || 0.6, 0.05, 1);
    }
    if (data.routes) {
      for (const [src, dests] of Object.entries(data.routes)) {
        if (!state.routes[src]) state.routes[src] = {};
        for (const [dest, val] of Object.entries(dests)) {
          state.routes[src][dest] = clamp(Number(val) || 0, -1, 1);
        }
      }
    }
    fluid.seed = state.seed;
    fluid.reset(state.seed);
    buildBandBank();
    buildRouting();
    refreshModControls();
    syncAllUI();
    audio.setBandCount(state.bands);
    audio.setMode(state.mode);
    audio.setResonance(state.resonance);
    audio.setMix(state.params.mix);
    clearDirty();
    toast(`State loaded · ${state.presetName}`);
  }

  function refreshModControls() {
    // Rebuild the small modulation controls against the new state values.
    const lfoDepthTargets = [$(`[data-mini="lfo0-depth"]`, ui.modGrid), $(`[data-mini="lfo1-depth"]`, ui.modGrid)];
    const lfoPhaseTargets = [$(`[data-mini="lfo0-phase"]`, ui.modGrid), $(`[data-mini="lfo1-phase"]`, ui.modGrid)];
    const seqDepthTargets = [$(`[data-mini="seq0-depth"]`, ui.modGrid), $(`[data-mini="seq1-depth"]`, ui.modGrid)];
    const seqSwingTargets = [$(`[data-mini="seq0-swing"]`, ui.modGrid), $(`[data-mini="seq1-swing"]`, ui.modGrid)];
    // The knobs themselves remain bound to state; just refresh their visual values.
    miniKnobs.forEach(k => k.sync());
    // Refresh selects and label toggles that are not bound by getter.
    $$('[data-lfo-rate]', ui.modGrid).forEach(sel => {
      sel.value = state.lfos[Number(sel.dataset.lfoRate)].rate;
    });
    $$('[data-seq-count]', ui.modGrid).forEach(sel => {
      sel.value = String(state.seqs[Number(sel.dataset.seqCount)].steps);
    });
    [0, 1].forEach(i => rebuildSeqSteps(i));
    updateDockPowerButtons();
    updateTransportUI();
    if ($('#tempoInput')) $('#tempoInput').value = state.tempo.toFixed(2);
  }

  /* ───────────────────────── settings / buttons ───────────────────────── */

  function bindHeader() {
    $('#powerBtn').addEventListener('click', () => {
      if (!state.audioStarted) {
        startAudioIfNeeded().then(() => { setPowered(true); startDemo(false); });
        return;
      }
      setPowered(!state.powered);
    });

    $('#presetDisplay').addEventListener('click', e => {
      e.stopPropagation();
      if (ui.presetPopover.classList.contains('open')) closePopovers();
      else { closePopovers(); openPresetPopover(); }
    });
    $('#presetPrev').addEventListener('click', () => stepPreset(-1));
    $('#presetNext').addEventListener('click', () => stepPreset(1));
    $('#presetClose').addEventListener('click', closePopovers);

    $('#savePreset').addEventListener('click', e => {
      if (e.shiftKey) { downloadState(); return; }
      storeState();
    });
    $('#loadState').addEventListener('click', () => $('#stateFile').click());
    $('#stateFile').addEventListener('change', async e => {
      const file = e.target.files?.[0];
      if (!file) return;
      try {
        const text = await file.text();
        applyState(JSON.parse(text));
      } catch (err) {
        toast('State file is not valid JSON');
      }
      e.target.value = '';
    });
    $('#randomize').addEventListener('click', randomizeField);

    ui.modeDrop.addEventListener('click', e => {
      e.stopPropagation();
      if (ui.modePopover.classList.contains('open')) closePopovers();
      else { closePopovers(); openModePopover(); }
    });

    $$('.segmented button', ui.bandSegments).forEach(btn => {
      btn.addEventListener('click', () => setBandCount(Number(btn.dataset.bands)));
    });
    $$('.mode-buttons button', ui.modeButtons).forEach(btn => {
      btn.addEventListener('click', () => setMode(btn.dataset.mode));
    });

    bindHSlider(ui.resSlider, v => setResonance(v));
    bindHSlider(ui.amountSlider, v => setBandAmount(v));

    ui.bandSolo.addEventListener('click', () => {
      state.soloBand = !state.soloBand;
      ui.bandSolo.classList.toggle('active', state.soloBand);
      toast(state.soloBand ? 'Band isolation audition' : 'Full spectral bank restored');
      markDirty();
    });

    document.addEventListener('pointerdown', e => {
      if (ui.presetPopover.classList.contains('open') && !ui.presetPopover.contains(e.target) && !ui.presetDisplay.contains(e.target)) ui.presetPopover.classList.remove('open');
      if (ui.modePopover.classList.contains('open') && !ui.modePopover.contains(e.target) && !ui.modeDrop.contains(e.target)) ui.modePopover.classList.remove('open');
    });
  }

  function stepPreset(direction) {
    const family = state.presetFamily;
    const pool = PRESETS.filter(p => p.family === family);
    const idx = pool.findIndex(p => p.name === state.presetName);
    const next = pool[(idx + direction + pool.length) % pool.length] || pool[0];
    if (next) applyPreset(next);
  }

  function randomizeField() {
    state.seed = Math.floor(Math.random() * 900000) + 10000;
    fluid.seed = state.seed;
    fluid.reset(state.seed);
    state.params.ripple = clamp(state.params.ripple + (Math.random() - 0.5) * 0.2, 0, 1);
    state.params.turbulence = clamp(state.params.turbulence + (Math.random() - 0.5) * 0.2, 0, 1);
    state.params.pressure = clamp(state.params.pressure + (Math.random() - 0.5) * 0.18, 0, 1);
    for (let i = 0; i < 4; i++) {
      fluid.triggerRing(0.15 + Math.random() * 0.7, 0.2 + Math.random() * 0.6, 0.4 + Math.random() * 0.8);
    }
    ui.seedValue.textContent = String(state.seed);
    bigKnobs.forEach(k => k.sync());
    markDirty();
    toast('Fluid field disturbed');
  }

  function randomizeModulators() {
    state.lfos.forEach(l => {
      const shapes = ['sine', 'triangle', 'saw', 'square'];
      l.shape = shapes[Math.floor(Math.random() * shapes.length)];
      l.depth = 0.24 + Math.random() * 0.7;
      l.phaseOffset = Math.random();
    });
    state.seqs.forEach(s => {
      s.depth = 0.24 + Math.random() * 0.7;
      s.swing = Math.random() * 0.55;
      for (let i = 0; i < 32; i++) s.pattern[i] = 0.08 + Math.random() * 0.9;
      rebuildSeqSteps(state.seqs.indexOf(s));
    });
    miniKnobs.forEach(k => k.sync());
    markDirty();
    toast('Modulator patterns re-seeded');
  }

  function bindDock() {
    $$('.dock-tabs button').forEach(btn => {
      btn.addEventListener('click', () => {
        $$('.dock-tabs button').forEach(b => b.classList.toggle('active', b === btn));
        $$('.dock-view').forEach(view => view.classList.toggle('active', view.dataset.view === btn.dataset.tab));
      });
    });

    $('#snapSelect').addEventListener('change', e => {
      state.snap = e.target.value;
      toast(`Snap · ${state.snap}`);
    });
    $('#linkTempo').addEventListener('click', e => {
      state.linkTempo = !state.linkTempo;
      e.currentTarget.classList.toggle('active', state.linkTempo);
      e.currentTarget.setAttribute('aria-pressed', String(state.linkTempo));
      toast(state.linkTempo ? 'Tempo sync engaged' : 'Tempo sync released');
    });
    $('#demoTransport').addEventListener('click', toggleDemo);
    $('#tempoInput').addEventListener('change', e => {
      state.tempo = clamp(Number(e.target.value) || 124, 40, 220);
      e.target.value = state.tempo.toFixed(2);
    });
    $('#moreBtn').addEventListener('click', randomizeModulators);

    $('#demoBtn').addEventListener('click', () => startDemo(true));
    $('#loadAudioBtn').addEventListener('click', () => $('#audioFile').click());
    $('#loadFooterAudio').addEventListener('click', () => $('#audioFile').click());
    $('#audioFile').addEventListener('change', async e => {
      const file = e.target.files?.[0];
      if (!file) return;
      try {
        await audio.playFile(file);
        state.audioStarted = true;
        state.playing = true;
        updateTransportUI();
        updateAudioStatus();
      } catch (err) {
        console.error(err);
        toast('Could not decode that audio file');
      }
      e.target.value = '';
    });

    $('#deterministicSwitch').addEventListener('click', e => {
      state.deterministic = !state.deterministic;
      e.currentTarget.classList.toggle('on', state.deterministic);
      e.currentTarget.setAttribute('aria-pressed', String(state.deterministic));
      if (state.deterministic) { fluid.seed = state.seed; fluid.reset(state.seed); }
      toast(state.deterministic ? 'Deterministic simulation enabled' : 'Deterministic simulation disabled');
    });
    $('#oversampleSwitch').addEventListener('click', e => {
      e.currentTarget.classList.toggle('on');
      toast('Oversampling is not active in this browser prototype');
    });
    $('#resetSimBtn').addEventListener('click', resetSimulation);
    $('#factoryBtn').addEventListener('click', () => {
      const p = PRESETS.find(x => x.name === 'Init Fluid');
      if (p) applyPreset(p);
    });
    $('#saveStateBtn').addEventListener('click', e => {
      if (e.shiftKey) downloadState();
      else storeState();
    });
  }

  function bindVisualButtons() {
    $$('.visual-mode').forEach(btn => {
      btn.addEventListener('click', () => {
        state.layer = btn.dataset.layer;
        $$('.visual-mode').forEach(b => b.classList.toggle('active', b === btn));
      });
    });
    ui.pauseBtn.addEventListener('click', () => {
      state.simPaused = !state.simPaused;
      ui.pauseBtn.innerHTML = state.simPaused
        ? '<svg viewBox="0 0 24 24"><path d="M8 5l11 7-11 7z"/></svg>'
        : '<svg viewBox="0 0 24 24"><path d="M9 6v12M15 6v12"/></svg>';
      ui.fieldStatus.textContent = state.simPaused ? 'SIMULATION HELD' : 'SIMULATION LIVE · 120 HZ';
    });
    $('#fullscreenBtn').addEventListener('click', () => {
      if (!document.fullscreenElement) {
        ui.visualPanel.requestFullscreen?.().then(() => setTimeout(setupVisualCanvas, 180)).catch(() => {});
      } else {
        document.exitFullscreen?.();
      }
    });
    $('#resetBtn').addEventListener('click', resetSimulation);
  }

  function resetSimulation() {
    fluid.seed = state.seed;
    fluid.reset(state.seed);
    fluid.triggerRing(0.5, 0.48, 0.7);
    toast('Fluid state reset');
  }

  function bindKeyboard() {
    document.addEventListener('keydown', e => {
      const tag = (e.target.tagName || '').toLowerCase();
      if (tag === 'input' || tag === 'select' || tag === 'textarea') return;
      if (e.code === 'Space') {
        e.preventDefault();
        toggleDemo();
      } else if (e.key.toLowerCase() === 'b') {
        e.preventDefault();
        if (!state.audioStarted) startAudioIfNeeded().then(() => { setPowered(true); startDemo(false); });
        else setPowered(!state.powered);
      } else if (e.key === '1') setBandCount(8);
      else if (e.key === '2') setBandCount(16);
      else if (e.key === '3') setBandCount(32);
      else if (e.key.toLowerCase() === 'f') $('#fullscreenBtn').click();
      else if (e.key === 'Escape') closePopovers();
    });
  }

  function bindWindow() {
    window.addEventListener('resize', () => {
      visualW = 0; visualH = 0;
      setupVisualCanvas();
      bigKnobs.forEach(k => k.resize());
      miniKnobs.forEach(k => k.resize());
    });
    document.addEventListener('fullscreenchange', () => setTimeout(setupVisualCanvas, 180));
    const ro = new ResizeObserver(() => {
      visualW = 0; visualH = 0;
      setupVisualCanvas();
    });
    ro.observe(ui.visualPanel);
  }

  /* ───────────────────────── init ───────────────────────── */

  function init() {
    buildMeters();
    buildKnobs();
    buildBandBank();
    buildModGrid();
    buildRouting();
    buildEnvelopeView();
    buildPresetBrowser();
    buildModePopover();
    bindHeader();
    bindDock();
    bindVisualButtons();
    bindVisualInteraction();
    bindKeyboard();
    bindWindow();

    syncAllUI();
    setupVisualCanvas();
    fluid.triggerRing(0.5, 0.46, 0.65);
    updateAudioStatus();
    updateTransportUI();
    clearDirty();

    // seed a small visual field so the first frame is alive
    setTimeout(() => { fluid.triggerRing(0.42, 0.5, 0.5); }, 400);
    setTimeout(() => { fluid.triggerRing(0.64, 0.44, 0.45); }, 1100);

    requestAnimationFrame(frame);
  }

  // expose a tiny debug surface for manual testing
  window.HYDRA = {
    state,
    fluid,
    audio,
    presets: PRESETS,
    applyPreset,
    applyState,
    serializeState,
    setBandCount,
    startDemo,
    toggleDemo
  };

  if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', init);
  else init();
})();
