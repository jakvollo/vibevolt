import type { Mvs20PatchCable } from '../dsp/synths/mvs20.ts';
import type { ModSourceId } from './studioState.ts';

export type PresetCategory =
  | 'Init'
  | 'Bass'
  | 'Lead'
  | 'Pad'
  | 'Brass & Poly'
  | 'Keys & Bells'
  | 'Arp & Seq'
  | 'SFX & Perc'
  | 'Drum Kits'
  | 'Workshop'
  | 'User';

export interface PresetModRouteSpec {
  source: ModSourceId;
  target: string;
  min: number;
  max: number;
  depth: number;
  bipolar?: boolean;
}

export interface PresetMacroSpec {
  id: number;
  name: string;
  value: number;
  visible?: boolean;
  enabled?: boolean;
}

export interface PresetSlotSpec {
  label?: string;
  populated?: boolean;
  drumPattern?: Record<string, boolean[]>;
  drumAccents?: boolean[];
  shlolNotes?: number[];
}

export interface SynthPreset {
  name: string;
  category: PresetCategory;
  filename?: string;
  author?: string;
  params: Record<string, number | string | boolean>;
  mvs20Cables?: Mvs20PatchCable[];
  shlolNotes?: number[];
  drumPattern?: Record<string, boolean[]>;
  drumAccents?: boolean[];
  patternSlots?: PresetSlotSpec[];
  patternChainEnabled?: boolean;
  patternRepeatCounts?: number[];
  channelFx?: Record<string, number | string | boolean>;
  masterLevel?: number;
  macros?: PresetMacroSpec[];
  modRoutes?: PresetModRouteSpec[];
  modWheelEnabled?: boolean;
  velocityEnabled?: boolean;
  velocityCurve?: number;
  velocityDeadMin?: number;
  velocityDeadMax?: number;
  tags?: number[];
}

function grid(s: string): boolean[] {
  const clean = s.replace(/\s+/g, '');
  return Array.from({ length: 16 }, (_, i) => clean[i] === 'x' || clean[i] === 'X' || clean[i] === '1');
}

type DxOpSpec = {
  on?: boolean;
  ratio: number;
  level: number;
  detune?: number;
  velSens?: number;
  r: [number, number, number, number];
  l: [number, number, number, number];
};

function xdPreset(
  name: string,
  category: PresetCategory,
  revision: 'mk1_12bit' | 'mk2_16bit',
  algorithm: number,
  feedback: number,
  lfo: { speed: number; pmd: number; amd: number },
  ops: [DxOpSpec, DxOpSpec, DxOpSpec, DxOpSpec, DxOpSpec, DxOpSpec]
): SynthPreset {
  const params: Record<string, number | string | boolean> = {
    revision,
    algorithm,
    feedback,
    lfoSpeed: lfo.speed,
    lfoPmd: lfo.pmd,
    lfoAmd: lfo.amd,
  };
  ops.forEach((op, idx) => {
    const k = `op${idx + 1}`;
    params[`${k}.on`] = op.on ?? true;
    params[`${k}.ratio`] = op.ratio;
    params[`${k}.level`] = op.level;
    params[`${k}.detune`] = op.detune ?? 0;
    params[`${k}.velSens`] = op.velSens ?? 0;
    params[`${k}.r1`] = op.r[0];
    params[`${k}.r2`] = op.r[1];
    params[`${k}.r3`] = op.r[2];
    params[`${k}.r4`] = op.r[3];
    params[`${k}.l1`] = op.l[0];
    params[`${k}.l2`] = op.l[1];
    params[`${k}.l3`] = op.l[2];
    params[`${k}.l4`] = op.l[3];
  });
  return { name, category, author: 'Factory', params };
}

type VdsVWorkshopPad = {
  name: string;
  color: string;
  Pitch: number;
  Bend?: number;
  Decay: number;
  Tone: number;
  Balance: number;
  Click: number;
  Level?: number;
  ExtWave: number;
  ExtHarm: number;
  ExtShimmer: number;
  ExtFmDepth?: number;
  ExtFmRatio?: number;
  ExtFmDecay?: number;
  ExtNoiseType?: 'white' | 'pink' | 'banded' | 'grain' | 'metal';
  ExtNoiseDecay?: number;
  ExtNoiseHpf?: number;
  ExtNoiseLpf?: number;
  ExtTransMode?: 'click' | 'stick' | 'beater' | 'rim' | 'bell' | 'clap';
  ExtTransTone?: number;
  ExtTransDecay?: number;
  ExtFltMode?: 'lpf' | 'bpf' | 'hpf' | 'notch';
  ExtRes?: number;
  ExtFltEnv?: number;
  ExtFltDecay?: number;
  ExtLowEq?: number;
  ExtHighEq?: number;
  ExtDrive?: number;
  ExtBias?: number;
  ExtPunch?: number;
  ExtBitClk?: number;
  ExtWidth?: number;
  ExtAttack?: number;
  ExtDecCurve?: 'exp' | 'punch' | 'gated';
  ExtVelTimbre?: number;
  ExtHuman?: number;
};

const VDSV_ALL_PAD_IDS = [
  'bd', 'sd', 'lt', 'mt', 'ht', 'hh', 'cy',
  'p8', 'p9', 'p10', 'p11', 'p12', 'p13', 'p14', 'p15', 'p16',
] as const;

function vdsvWorkshopPreset(name: string, pads: VdsVWorkshopPad[]): SynthPreset {
  const params: Record<string, number | string | boolean> = {
    revision: 'vds7_mod',
    bpm: 100,
    shuffle: 0.0,
    masterVol: 0.975,
  };
  const drumPattern: Record<string, boolean[]> = {};
  for (let i = 0; i < 16; i++) {
    const id = VDSV_ALL_PAD_IDS[i];
    const p = pads[i];
    params[`${id}Active`] = true;
    params[`${id}IsMetal`] = true;
    params[`${id}MidiNote`] = 36 + i;
    params[`${id}Name`] = p.name;
    params[`${id}Color`] = p.color;
    params[`${id}Pitch`] = p.Pitch;
    params[`${id}Bend`] = p.Bend ?? -0.02;
    params[`${id}Decay`] = p.Decay;
    params[`${id}Tone`] = p.Tone;
    params[`${id}Balance`] = p.Balance;
    params[`${id}Click`] = p.Click;
    params[`${id}Level`] = p.Level ?? 0.84;
    params[`pan_${id}`] = 0.0;
    params[`${id}ExtOn`] = true;
    params[`${id}ExtWave`] = p.ExtWave;
    params[`${id}ExtHarm`] = p.ExtHarm;
    params[`${id}ExtShimmer`] = p.ExtShimmer;
    params[`${id}ExtFmDepth`] = p.ExtFmDepth ?? 0.10;
    params[`${id}ExtFmRatio`] = p.ExtFmRatio ?? 0.28;
    params[`${id}ExtFmDecay`] = p.ExtFmDecay ?? 0.18;
    params[`${id}ExtNoiseType`] = p.ExtNoiseType ?? 'white';
    params[`${id}ExtNoiseDecay`] = p.ExtNoiseDecay ?? Math.max(0.14, p.Decay * 0.90);
    params[`${id}ExtNoiseHpf`] = p.ExtNoiseHpf ?? 0.70;
    params[`${id}ExtNoiseLpf`] = p.ExtNoiseLpf ?? 0.95;
    params[`${id}ExtTransMode`] = p.ExtTransMode ?? 'stick';
    params[`${id}ExtTransTone`] = p.ExtTransTone ?? 0.72;
    params[`${id}ExtTransDecay`] = p.ExtTransDecay ?? 0.22;
    params[`${id}ExtFltMode`] = p.ExtFltMode ?? 'lpf';
    params[`${id}ExtRes`] = p.ExtRes ?? 0.08;
    params[`${id}ExtFltEnv`] = p.ExtFltEnv ?? 0.20;
    params[`${id}ExtFltDecay`] = p.ExtFltDecay ?? 0.30;
    params[`${id}ExtLowEq`] = p.ExtLowEq ?? 0.0;
    params[`${id}ExtHighEq`] = p.ExtHighEq ?? 0.16;
    params[`${id}ExtDrive`] = p.ExtDrive ?? 0.0;
    params[`${id}ExtBias`] = p.ExtBias ?? 0.0;
    params[`${id}ExtPunch`] = p.ExtPunch ?? 0.0;
    params[`${id}ExtBitClk`] = p.ExtBitClk ?? 0.0;
    params[`${id}ExtWidth`] = p.ExtWidth ?? 0.45;
    params[`${id}ExtChoke`] = 'g1';
    params[`${id}ExtAttack`] = p.ExtAttack ?? 0.0;
    params[`${id}ExtDecCurve`] = p.ExtDecCurve ?? 'exp';
    params[`${id}ExtVelTimbre`] = p.ExtVelTimbre ?? 0.45;
    params[`${id}ExtHuman`] = p.ExtHuman ?? 0.16;
    const steps = Array.from({ length: 16 }, (_, s) => s === i);
    drumPattern[id] = steps;
  }
  return { name, category: 'Workshop', author: 'VibeVolt Workshop', params, drumPattern };
}

export const SYNTH_PRESETS: Record<string, SynthPreset[]> = {
  // =========================================================================
  // 1. Minimooo Model V (14 presets)
  // =========================================================================
  modelv: [
    {
      name: 'Prog Glide Saw Lead',
      category: 'Lead',
      params: {
        revision: 'rev1_discrete', osc1Range: '8', osc1Wave: 2, osc1On: true, osc1Vol: 0.9,
        osc2Range: '8', osc2Detune: 0.14, osc2Wave: 2, osc2On: true, osc2Vol: 0.85,
        osc3Range: '8', osc3Detune: -0.14, osc3Wave: 2, osc3On: true, osc3Vol: 0.85,
        noiseOn: false, cutoff: 0.62, emphasis: 0.25, contourAmt: 0.45, glide: 0.22, glideOn: true,
        fltAttack: 0.02, fltDecay: 0.45, fltSustain: 0.55, ampAttack: 0.01, ampDecay: 0.4, ampSustain: 0.85,
      },
      macros: [{ id: 1, name: 'CHARACTER', value: 0.5, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'modelv.cutoff', min: 0.35, max: 0.90, depth: 0.32, bipolar: true },
        { source: 'macro1', target: 'modelv.emphasis', min: 0.10, max: 0.52, depth: 0.22, bipolar: true },
      ],
    },
    {
      name: 'Funky Rubber Bass',
      category: 'Bass',
      params: {
        revision: 'rev1_discrete', osc1Range: '16', osc1Wave: 2, osc1On: true, osc1Vol: 0.95,
        osc2Range: '16', osc2Detune: 0.06, osc2Wave: 3, osc2On: true, osc2Vol: 0.78,
        osc3Range: '32', osc3Detune: 0.0, osc3Wave: 0, osc3On: true, osc3Vol: 0.55,
        noiseOn: false, cutoff: 0.24, emphasis: 0.62, contourAmt: 0.85, glide: 0.04, glideOn: false,
        fltAttack: 0.0, fltDecay: 0.28, fltSustain: 0.12, ampAttack: 0.0, ampDecay: 0.34, ampSustain: 0.6,
      },
      macros: [{ id: 1, name: 'CHARACTER', value: 0.5, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'modelv.cutoff', min: 0.18, max: 0.68, depth: 0.34, bipolar: true },
        { source: 'macro1', target: 'modelv.contourAmt', min: 0.35, max: 0.95, depth: 0.28, bipolar: true },
      ],
    },
    {
      name: 'Sub-Earth Mooo Bass',
      category: 'Bass',
      params: {
        revision: 'rev2_ua726', osc1Range: '32', osc1Wave: 0, osc1On: true, osc1Vol: 0.95,
        osc2Range: '16', osc2Detune: 0.08, osc2Wave: 1, osc2On: true, osc2Vol: 0.85,
        osc3Range: '16', osc3Detune: -0.06, osc3Wave: 2, osc3On: true, osc3Vol: 0.75,
        noiseOn: false, cutoff: 0.22, emphasis: 0.32, contourAmt: 0.52, glide: 0.08, glideOn: true,
        fltAttack: 0.002, fltDecay: 0.35, fltSustain: 0.2, ampAttack: 0.002, ampDecay: 0.38, ampSustain: 0.78,
      },
    },
    {
      name: 'Vaurus Monster Pedal',
      category: 'Bass',
      params: {
        revision: 'rev1_discrete', osc1Range: '32', osc1Wave: 2, osc1On: true, osc1Vol: 0.95,
        osc2Range: '32', osc2Detune: 0.18, osc2Wave: 2, osc2On: true, osc2Vol: 0.9,
        osc3Range: '16', osc3Detune: -0.1, osc3Wave: 4, osc3On: true, osc3Vol: 0.6,
        cutoff: 0.2, emphasis: 0.22, contourAmt: 0.65, glide: 0.06, glideOn: true,
        fltAttack: 0.01, fltDecay: 0.58, fltSustain: 0.25, ampAttack: 0.01, ampDecay: 0.65, ampSustain: 0.8, decaySwitch: true,
      },
    },
    {
      name: 'Funky Octave Ladder Bass',
      category: 'Bass',
      params: {
        revision: 'rev1_discrete', osc1Range: '16', osc1Wave: 4, osc1On: true, osc1Vol: 0.92,
        osc2Range: '16', osc2Detune: 0.05, osc2Wave: 2, osc2On: true, osc2Vol: 0.82,
        osc3Range: '8', osc3Detune: -0.05, osc3Wave: 5, osc3On: true, osc3Vol: 0.45,
        cutoff: 0.28, emphasis: 0.48, contourAmt: 0.76, glide: 0.02, glideOn: false,
        fltAttack: 0.0, fltDecay: 0.22, fltSustain: 0.1, ampAttack: 0.0, ampDecay: 0.26, ampSustain: 0.52, decaySwitch: false,
      },
    },
    {
      name: 'G-Funk Worm Whistle',
      category: 'Lead',
      params: {
        revision: 'rev2_ua726', osc1Range: '4', osc1Wave: 0, osc1On: true, osc1Vol: 0.95,
        osc2Range: '4', osc2Detune: 0.04, osc2Wave: 0, osc2On: true, osc2Vol: 0.7,
        osc3Range: 'LO', osc3Detune: 0.0, osc3Wave: 0, osc3On: false, osc3Control: false,
        oscModOn: true, modMix: 0.0, cutoff: 0.58, emphasis: 0.35, contourAmt: 0.15,
        glide: 0.32, glideOn: true, fltAttack: 0.01, fltDecay: 0.3, fltSustain: 0.7,
        ampAttack: 0.015, ampDecay: 0.3, ampSustain: 0.9, decaySwitch: true,
      },
    },
    {
      name: 'Singing Dual-Saw Brass Solo',
      category: 'Brass & Poly',
      params: {
        revision: 'rev1_discrete', osc1Range: '8', osc1Wave: 2, osc1On: true, osc1Vol: 0.88,
        osc2Range: '8', osc2Detune: 0.11, osc2Wave: 2, osc2On: true, osc2Vol: 0.85,
        osc3Range: '16', osc3Detune: -0.08, osc3Wave: 2, osc3On: true, osc3Vol: 0.72,
        cutoff: 0.44, emphasis: 0.28, contourAmt: 0.58, glide: 0.14, glideOn: true,
        fltAttack: 0.07, fltDecay: 0.45, fltSustain: 0.52, ampAttack: 0.05, ampDecay: 0.4, ampSustain: 0.85, decaySwitch: true,
      },
    },
    {
      name: 'Fusion Saw/Pulse Solo Lead',
      category: 'Lead',
      params: {
        revision: 'rev2_ua726', osc1Range: '8', osc1Wave: 4, osc1On: true, osc1Vol: 0.88,
        osc2Range: '4', osc2Detune: 0.06, osc2Wave: 2, osc2On: true, osc2Vol: 0.8,
        osc3Range: '8', osc3Detune: -0.06, osc3Wave: 4, osc3On: true, osc3Vol: 0.7,
        cutoff: 0.52, emphasis: 0.48, contourAmt: 0.62, glide: 0.08, glideOn: true,
        fltAttack: 0.004, fltDecay: 0.32, fltSustain: 0.45, ampAttack: 0.002, ampDecay: 0.3, ampSustain: 0.8,
      },
    },
    {
      name: 'Warm Clarinet / Flute',
      category: 'Lead',
      params: {
        revision: 'rev2_ua726', osc1Range: '8', osc1Wave: 4, osc1On: true, osc1Vol: 0.85,
        osc2Range: '8', osc2Detune: 0.03, osc2Wave: 0, osc2On: true, osc2Vol: 0.5,
        osc3Range: '8', osc3Detune: 0, osc3Wave: 0, osc3On: false,
        noiseOn: true, noiseVol: 0.1, noiseType: 'pink',
        cutoff: 0.38, emphasis: 0.18, contourAmt: 0.32, glide: 0.06, glideOn: false,
        fltAttack: 0.08, fltDecay: 0.35, fltSustain: 0.72, ampAttack: 0.07, ampDecay: 0.35, ampSustain: 0.85,
      },
    },
    {
      name: 'Baroque Harpsichord',
      category: 'Keys & Bells',
      params: {
        revision: 'rev2_ua726', osc1Range: '8', osc1Wave: 5, osc1On: true, osc1Vol: 0.85,
        osc2Range: '4', osc2Detune: 0.03, osc2Wave: 2, osc2On: true, osc2Vol: 0.72,
        osc3Range: '8', osc3Detune: -0.03, osc3Wave: 5, osc3On: true, osc3Vol: 0.68,
        cutoff: 0.48, emphasis: 0.25, contourAmt: 0.62,
        fltAttack: 0.0, fltDecay: 0.24, fltSustain: 0.05, ampAttack: 0.0, ampDecay: 0.36, ampSustain: 0.08, decaySwitch: true,
      },
    },
    {
      name: 'Ladder Overdrive Acid Bass',
      category: 'Bass',
      params: {
        revision: 'rev1_discrete', osc1Range: '16', osc1Wave: 2, osc1On: true, osc1Vol: 1.0,
        osc2Range: '16', osc2Detune: 0.02, osc2Wave: 4, osc2On: true, osc2Vol: 0.95,
        osc3Range: '8', osc3Detune: 0.0, osc3Wave: 2, osc3On: true, osc3Vol: 0.8,
        cutoff: 0.26, emphasis: 0.82, contourAmt: 0.9, fltAttack: 0.0, fltDecay: 0.22, fltSustain: 0.08,
        ampAttack: 0.0, ampDecay: 0.26, ampSustain: 0.45,
      },
    },
    {
      name: 'Soft Analog Pad Mono',
      category: 'Pad',
      params: {
        revision: 'rev1_discrete', osc1Range: '8', osc1Wave: 2, osc1On: true, osc1Vol: 0.78,
        osc2Range: '8', osc2Detune: 0.18, osc2Wave: 1, osc2On: true, osc2Vol: 0.8,
        osc3Range: '16', osc3Detune: -0.15, osc3Wave: 0, osc3On: true, osc3Vol: 0.7,
        cutoff: 0.32, emphasis: 0.18, contourAmt: 0.38, fltAttack: 0.45, fltDecay: 0.68, fltSustain: 0.55,
        ampAttack: 0.38, ampDecay: 0.55, ampSustain: 0.85, decaySwitch: true,
      },
    },
    {
      name: 'Sci-Fi Wobble Osc3',
      category: 'SFX & Perc',
      params: {
        revision: 'rev1_discrete', osc1Range: '8', osc1Wave: 4, osc1On: true, osc1Vol: 0.85,
        osc2Range: '4', osc2Detune: 0.0, osc2Wave: 2, osc2On: true, osc2Vol: 0.65,
        osc3Range: 'LO', osc3Detune: -0.35, osc3Wave: 0, osc3On: false, osc3Control: false,
        oscModOn: true, filterModOn: true, modMix: 0.0, cutoff: 0.38, emphasis: 0.78, contourAmt: 0.4,
        fltAttack: 0.08, fltDecay: 0.6, fltSustain: 0.4, ampAttack: 0.05, ampDecay: 0.5, ampSustain: 0.8,
      },
    },
    {
      name: 'Analog Kick / Tom Perc',
      category: 'SFX & Perc',
      params: {
        revision: 'rev1_discrete', osc1Range: '32', osc1Wave: 0, osc1On: true, osc1Vol: 0.98,
        osc2Range: '32', osc2Detune: 0.0, osc2Wave: 0, osc2On: false,
        osc3Range: '32', osc3Detune: 0.0, osc3Wave: 0, osc3On: false,
        noiseOn: true, noiseVol: 0.25, noiseType: 'white',
        cutoff: 0.14, emphasis: 0.9, contourAmt: 0.95,
        fltAttack: 0.0, fltDecay: 0.14, fltSustain: 0.0, ampAttack: 0.0, ampDecay: 0.22, ampSustain: 0.0, decaySwitch: false,
      },
    },
    {
      name: 'Subwoofer 808 Mooo Slide',
      category: 'Bass',
      params: {
        revision: 'rev1_discrete', osc1Range: '32', osc1Wave: 0, osc1On: true, osc1Vol: 0.98,
        osc2Range: '16', osc2Detune: 0.04, osc2Wave: 1, osc2On: true, osc2Vol: 0.72,
        osc3Range: '32', osc3Detune: -0.04, osc3Wave: 2, osc3On: true, osc3Vol: 0.52,
        cutoff: 0.22, emphasis: 0.4, contourAmt: 0.68, glide: 0.26, glideOn: true,
        fltAttack: 0.0, fltDecay: 0.34, fltSustain: 0.16, ampAttack: 0.0, ampDecay: 0.44, ampSustain: 0.72, decaySwitch: true,
      },
      modRoutes: [
        { source: 'velocity', target: 'modelv.cutoff', min: 0.12, max: 0.85, depth: 0.32 },
        { source: 'velocity', target: 'modelv.contourAmt', min: 0.3, max: 1.0, depth: 0.24 },
      ],
    },
    {
      name: 'Berlin School Filter Seq',
      category: 'Arp & Seq',
      params: {
        revision: 'rev1_discrete', osc1Range: '8', osc1Wave: 2, osc1On: true, osc1Vol: 0.88,
        osc2Range: '8', osc2Detune: 0.12, osc2Wave: 4, osc2On: true, osc2Vol: 0.82,
        osc3Range: '16', osc3Detune: -0.1, osc3Wave: 2, osc3On: true, osc3Vol: 0.75,
        cutoff: 0.26, emphasis: 0.66, contourAmt: 0.82, glide: 0.04, glideOn: false,
        fltAttack: 0.0, fltDecay: 0.2, fltSustain: 0.08, ampAttack: 0.0, ampDecay: 0.24, ampSustain: 0.18, decaySwitch: false,
      },
      modRoutes: [{ source: 'velocity', target: 'modelv.cutoff', min: 0.12, max: 0.92, depth: 0.38 }],
    },
    {
      name: '70s Prog Sync Scream',
      category: 'Lead',
      params: {
        revision: 'rev2_ua726', osc1Range: '8', osc1Wave: 2, osc1On: true, osc1Vol: 0.9,
        osc2Range: '4', osc2Detune: 0.16, osc2Wave: 4, osc2On: true, osc2Vol: 0.84,
        osc3Range: 'LO', osc3Detune: 0.0, osc3Wave: 0, osc3On: false, osc3Control: false,
        oscModOn: true, filterModOn: false, modMix: 0.15,
        cutoff: 0.56, emphasis: 0.52, contourAmt: 0.54, glide: 0.16, glideOn: true,
        fltAttack: 0.008, fltDecay: 0.38, fltSustain: 0.58, ampAttack: 0.004, ampDecay: 0.35, ampSustain: 0.88, decaySwitch: true,
      },
      modRoutes: [{ source: 'velocity', target: 'modelv.cutoff', min: 0.22, max: 0.95, depth: 0.3 }],
    },
    {
      name: 'Warm Tape Mono Brass',
      category: 'Brass & Poly',
      params: {
        revision: 'rev1_discrete', osc1Range: '8', osc1Wave: 2, osc1On: true, osc1Vol: 0.88,
        osc2Range: '8', osc2Detune: 0.14, osc2Wave: 2, osc2On: true, osc2Vol: 0.86,
        osc3Range: '16', osc3Detune: -0.1, osc3Wave: 1, osc3On: true, osc3Vol: 0.72,
        cutoff: 0.36, emphasis: 0.28, contourAmt: 0.64, glide: 0.08, glideOn: true,
        fltAttack: 0.055, fltDecay: 0.42, fltSustain: 0.48, ampAttack: 0.035, ampDecay: 0.4, ampSustain: 0.84, decaySwitch: true,
      },
      modRoutes: [
        { source: 'velocity', target: 'modelv.cutoff', min: 0.16, max: 0.9, depth: 0.34 },
        { source: 'velocity', target: 'modelv.contourAmt', min: 0.25, max: 0.95, depth: 0.26 },
      ],
    },
    {
      name: 'Overdriven CP3 Fang Bass',
      category: 'Bass',
      params: {
        revision: 'rev1_discrete',
        osc1Range: '16', osc1Wave: 2, osc1On: true, osc1Vol: 0.96,
        osc2Range: '16', osc2Detune: 0.12, osc2Wave: 2, osc2On: true, osc2Vol: 0.92,
        osc3Range: '32', osc3Detune: -0.08, osc3Wave: 3, osc3On: true, osc3Vol: 0.88,
        noiseOn: false, cutoff: 0.22, emphasis: 0.48, contourAmt: 0.82, glide: 0.06, glideOn: false,
        fltAttack: 0.0, fltDecay: 0.22, fltSustain: 0.16, ampAttack: 0.0, ampDecay: 0.26, ampSustain: 0.72, decaySwitch: false,
      },
      macros: [{ id: 1, name: 'CHARACTER', value: 0.5, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'modelv.cutoff', min: 0.12, max: 0.78, depth: 0.36, bipolar: true },
        { source: 'macro1', target: 'modelv.emphasis', min: 0.24, max: 0.82, depth: 0.30, bipolar: true },
      ],
    },
    {
      "name": "Liquid 1073 Solo",
      "category": "Lead",
      "params": {
        "osc1On": true,
        "osc1Wave": 2,
        "osc1Range": "8",
        "osc1Vol": 0.82,
        "osc2On": true,
        "osc2Wave": 2,
        "osc2Range": "8",
        "osc2Detune": 0.14,
        "osc2Vol": 0.76,
        "osc3On": true,
        "osc3Wave": 0,
        "osc3Range": "16",
        "osc3Vol": 0.48,
        "cutoff": 0.56,
        "emphasis": 0.38,
        "contourAmt": 0.58,
        "kbdCtrl1": true,
        "kbdCtrl2": true,
        "glideOn": true,
        "glide": 0.24,
        "fltAttack": 0.01,
        "fltDecay": 0.42,
        "fltSustain": 0.48,
        "ampAttack": 0.008,
        "ampDecay": 0.45,
        "ampSustain": 0.76,
        "decaySwitch": true,
        "masterVol": 0.65
      },
      "channelFx": {
        "chainOrder": "drive,delay,reverb,mod,eq,comp",
        "driveEnabled": true,
        "driveModel": "tape_1073",
        "driveAmount": 0.46,
        "driveTone": 0.62,
        "driveMix": 0.82,
        "delayEnabled": true,
        "delayModel": "space_vibe_201",
        "delayTimeL": 0.36,
        "delayTimeR": 0.54,
        "delayFeedback": 0.4,
        "delayMix": 0.28,
        "reverbEnabled": true,
        "reverbModel": "plate_140",
        "reverbSize": 0.58,
        "reverbMix": 0.22
      }
    },
    {
      "name": "Sub-Zero Drone",
      "category": "Bass",
      "params": {
        "osc1On": true,
        "osc1Wave": 2,
        "osc1Range": "16",
        "osc1Vol": 0.86,
        "osc2On": true,
        "osc2Wave": 3,
        "osc2Range": "32",
        "osc2Detune": 0.08,
        "osc2Vol": 0.72,
        "osc3On": false,
        "cutoff": 0.24,
        "emphasis": 0.52,
        "contourAmt": 0.34,
        "glideOn": true,
        "glide": 0.35,
        "fltAttack": 0.08,
        "fltDecay": 0.68,
        "fltSustain": 0.55,
        "ampAttack": 0.08,
        "ampDecay": 0.75,
        "ampSustain": 0.9,
        "decaySwitch": true,
        "masterVol": 0.65
      },
      "channelFx": {
        "chainOrder": "eq,drive,mod,delay,reverb,comp",
        "eqLowDb": 3,
        "driveEnabled": true,
        "driveModel": "tube_amp",
        "driveAmount": 0.36,
        "driveMix": 0.65,
        "modEnabled": true,
        "modMode": "chorus",
        "modRate": 0.22,
        "modDepth": 0.4,
        "modMix": 0.32
      }
    },
  ],

  // =========================================================================
  // 2. VP-8000 / VP-8080 (14 presets: HyperSaw, Feedback, Tri-Mod, X-Mod)
  // =========================================================================
  vp8000: [
    {
      name: 'Trance HyperSaw Anthem',
      category: 'Lead',
      params: {
        revision: 'vp8000_1997', osc1Wave: 'hypersaw', osc1Ctrl1: 0.62, osc1Ctrl2: 0.78,
        osc2Wave: 'saw', osc2Range: 0, osc2Fine: 0.08, oscBalance: 0.18, xmod: 0.0,
        filterType: 'lpf', slope24: true, cutoff: 0.72, resonance: 0.22, keyFollow: 0.55, fltEnvAmt: 0.42,
        fltAttack: 0.005, fltDecay: 0.48, fltSustain: 0.48, fltRelease: 0.42,
        ampAttack: 0.004, ampDecay: 0.4, ampSustain: 0.85, ampRelease: 0.46,
        unison: true, unisonMode: 'poly', unisonDetune: 0.34,
        toneBass: 0.54, toneTreble: 0.62, chorusMix: 0.32, delayTime: 0.36, delayFeedback: 0.36, delayMix: 0.24, masterVol: 0.65,
      },
      macros: [{ id: 1, name: 'CHARACTER', value: 0.5, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'vp8000.cutoff', min: 0.42, max: 0.95, depth: 0.34, bipolar: true },
        { source: 'macro1', target: 'vp8000.osc1Ctrl1', min: 0.32, max: 0.92, depth: 0.30, bipolar: true },
      ],
    },
    {
      name: 'Ibiza Euphoria SuperPad',
      category: 'Pad',
      params: {
        revision: 'vp8080_1998', osc1Wave: 'hypersaw', osc1Ctrl1: 0.78, osc1Ctrl2: 0.86,
        osc2Wave: 'saw', osc2Range: 12, osc2Fine: -0.1, oscBalance: 0.26,
        filterType: 'lpf', slope24: false, cutoff: 0.48, resonance: 0.18, keyFollow: 0.65, fltEnvAmt: 0.38,
        fltAttack: 0.36, fltDecay: 0.72, fltSustain: 0.62, fltRelease: 0.72,
        ampAttack: 0.32, ampDecay: 0.55, ampSustain: 0.88, ampRelease: 0.74,
        lfo2Rate: 0.22, lfo2CtrlAmt: 0.12, unison: true, unisonMode: 'poly', unisonDetune: 0.42,
        toneBass: 0.56, toneTreble: 0.58, chorusMix: 0.48, delayTime: 0.46, delayFeedback: 0.44, delayMix: 0.28, masterVol: 0.63,
      },
    },
    {
      name: 'Feedback Guitar Solo',
      category: 'Lead',
      params: {
        revision: 'vp8000_1997', osc1Wave: 'feedback', osc1Ctrl1: 0.82, osc1Ctrl2: 0.46,
        osc2Wave: 'saw', osc2Range: 0, osc2Fine: 0.04, oscBalance: 0.22,
        filterType: 'lpf', slope24: true, cutoff: 0.62, resonance: 0.36, keyFollow: 0.7, fltEnvAmt: 0.44,
        fltAttack: 0.012, fltDecay: 0.55, fltSustain: 0.58, fltRelease: 0.35,
        ampAttack: 0.01, ampDecay: 0.45, ampSustain: 0.82, ampRelease: 0.38,
        lfo1Rate: 0.42, lfo1Shape: 'sine', lfo1PitchAmt: 0.06, portamento: 0.14,
        unison: false, toneBass: 0.6, toneTreble: 0.54, chorusMix: 0.22, delayTime: 0.34, delayFeedback: 0.38, delayMix: 0.26, masterVol: 0.65,
      },
    },
    {
      name: 'HyperSaw Sharp Trance Pluck',
      category: 'Lead',
      params: {
        revision: 'vp8000_1997', osc1Wave: 'hypersaw', osc1Ctrl1: 0.48, osc1Ctrl2: 0.64,
        osc2Wave: 'pulse', osc2Range: 12, osc2Fine: 0.05, osc2Pw: 0.32, oscBalance: 0.32,
        pitchEnvDepth: 0.08, pitchEnvDecay: 0.05,
        filterType: 'lpf', slope24: true, cutoff: 0.32, resonance: 0.46, keyFollow: 0.6, fltEnvAmt: 0.78,
        fltAttack: 0.0, fltDecay: 0.16, fltSustain: 0.08, fltRelease: 0.16,
        ampAttack: 0.0, ampDecay: 0.18, ampSustain: 0.12, ampRelease: 0.18,
        unison: true, unisonMode: 'mono', unisonDetune: 0.28,
        toneBass: 0.52, toneTreble: 0.66, chorusMix: 0.16, delayTime: 0.28, delayFeedback: 0.32, delayMix: 0.24, masterVol: 0.67,
      },
    },
    {
      name: '90s Rave Hoover Stack',
      category: 'Bass',
      params: {
        revision: 'vp8000_1997', osc1Wave: 'hypersaw', osc1Ctrl1: 0.88, osc1Ctrl2: 0.9,
        osc2Wave: 'pulse', osc2Range: -12, osc2Fine: 0.18, osc2Pw: 0.28, oscBalance: 0.38,
        pitchEnvDepth: 0.42, pitchEnvDecay: 0.18, lfo2Rate: 0.46, lfo2CtrlAmt: 0.34,
        filterType: 'lpf', slope24: false, cutoff: 0.58, resonance: 0.4, fltEnvAmt: 0.5,
        fltAttack: 0.02, fltDecay: 0.5, fltSustain: 0.6, fltRelease: 0.32,
        ampAttack: 0.01, ampDecay: 0.45, ampSustain: 0.88, ampRelease: 0.32,
        unison: true, unisonMode: 'poly', unisonDetune: 0.55,
        toneBass: 0.64, toneTreble: 0.58, chorusMix: 0.45, delayMix: 0.08, masterVol: 0.65,
      },
    },
    {
      name: 'Tri-Mod Wavefolder Brass',
      category: 'Brass & Poly',
      params: {
        revision: 'vp8080_1998', osc1Wave: 'tri_mod', osc1Ctrl1: 0.68, osc1Ctrl2: 0.45,
        osc2Wave: 'saw', osc2Range: 0, osc2Fine: 0.09, oscBalance: 0.35,
        filterType: 'lpf', slope24: true, cutoff: 0.38, resonance: 0.28, fltEnvAmt: 0.64,
        fltAttack: 0.025, fltDecay: 0.34, fltSustain: 0.45, fltRelease: 0.28,
        ampAttack: 0.015, ampDecay: 0.32, ampSustain: 0.84, ampRelease: 0.3,
        unison: false, chorusMix: 0.26, delayMix: 0.12, masterVol: 0.65,
      },
    },
    {
      name: 'Donk & Acid Resonance Bass',
      category: 'Bass',
      params: {
        revision: 'vp8000_1997', osc1Wave: 'saw', osc1Ctrl1: 0.3, osc1Ctrl2: 0.5,
        osc2Wave: 'pulse', osc2Range: -12, osc2Fine: 0.04, osc2Pw: 0.42, oscBalance: 0.45, xmod: 0.18,
        filterType: 'lpf', slope24: true, cutoff: 0.18, resonance: 0.72, fltEnvAmt: 0.82,
        fltAttack: 0.0, fltDecay: 0.22, fltSustain: 0.08, fltRelease: 0.16,
        ampAttack: 0.0, ampDecay: 0.26, ampSustain: 0.55, ampRelease: 0.18,
        unison: false, toneBass: 0.68, toneTreble: 0.54, chorusMix: 0.0, delayMix: 0.0, masterVol: 0.67,
      },
    },
    {
      name: 'VP Hard Sync Screamer',
      category: 'Lead',
      params: {
        revision: 'vp8000_1997', osc1Wave: 'saw', osc1Ctrl1: 0.2, osc1Ctrl2: 0.5,
        osc2Wave: 'saw', osc2Range: 14, osc2Fine: 0.22, osc2Sync: true, oscBalance: 0.65,
        pitchEnvDepth: 0.28, pitchEnvDecay: 0.22,
        filterType: 'lpf', slope24: true, cutoff: 0.64, resonance: 0.34, fltEnvAmt: 0.48,
        fltAttack: 0.01, fltDecay: 0.38, fltSustain: 0.55, fltRelease: 0.26,
        ampAttack: 0.005, ampDecay: 0.3, ampSustain: 0.88, ampRelease: 0.24,
        portamento: 0.12, unison: true, unisonMode: 'mono', unisonDetune: 0.26,
        chorusMix: 0.15, delayTime: 0.32, delayFeedback: 0.34, delayMix: 0.22, masterVol: 0.63,
      },
    },
    {
      name: 'HyperSaw Trance Bassline',
      category: 'Bass',
      params: {
        revision: 'vp8080_1998', osc1Wave: 'hypersaw', osc1Ctrl1: 0.26, osc1Ctrl2: 0.52,
        osc2Wave: 'saw', osc2Range: -12, osc2Fine: 0.02, oscBalance: 0.52,
        filterType: 'lpf', slope24: true, cutoff: 0.2, resonance: 0.3, keyFollow: 0.45, fltEnvAmt: 0.72,
        fltAttack: 0.0, fltDecay: 0.22, fltSustain: 0.12, fltRelease: 0.14,
        ampAttack: 0.0, ampDecay: 0.24, ampSustain: 0.65, ampRelease: 0.16,
        unison: false, toneBass: 0.65, toneTreble: 0.52, chorusMix: 0.05, delayMix: 0.04, masterVol: 0.67,
      },
    },
    {
      name: 'BPF Ambient Air Choir',
      category: 'Pad',
      params: {
        revision: 'vp8080_1998', osc1Wave: 'hypersaw', osc1Ctrl1: 0.54, osc1Ctrl2: 0.76,
        osc2Wave: 'noise', osc2Range: 0, oscBalance: 0.14,
        filterType: 'bpf', slope24: false, cutoff: 0.48, resonance: 0.54, fltEnvAmt: 0.36, fltLfoAmt: 0.16,
        fltAttack: 0.42, fltDecay: 0.68, fltSustain: 0.58, fltRelease: 0.68,
        ampAttack: 0.38, ampDecay: 0.6, ampSustain: 0.86, ampRelease: 0.7,
        lfo1Rate: 0.22, unison: true, unisonMode: 'poly', unisonDetune: 0.32,
        chorusMix: 0.52, delayTime: 0.48, delayFeedback: 0.46, delayMix: 0.32, masterVol: 0.67,
      },
    },
    {
      name: 'Cross-Mod FM Glass Bell',
      category: 'Keys & Bells',
      params: {
        revision: 'vp8080_1998', osc1Wave: 'tri', osc1Ctrl1: 0.4, osc1Ctrl2: 0.5,
        osc2Wave: 'tri', osc2Range: 19, osc2Fine: 0.12, oscBalance: 0.38, xmod: 0.66, ringMod: true,
        filterType: 'lpf', slope24: false, cutoff: 0.56, resonance: 0.24, fltEnvAmt: 0.54,
        fltAttack: 0.0, fltDecay: 0.52, fltSustain: 0.12, fltRelease: 0.56,
        ampAttack: 0.0, ampDecay: 0.58, ampSustain: 0.08, ampRelease: 0.6,
        chorusMix: 0.34, delayTime: 0.38, delayFeedback: 0.42, delayMix: 0.28, masterVol: 0.65,
      },
    },
    {
      name: 'HPF Eurodance Arp Stabs',
      category: 'Arp & Seq',
      params: {
        revision: 'vp8000_1997', osc1Wave: 'hypersaw', osc1Ctrl1: 0.58, osc1Ctrl2: 0.72,
        osc2Wave: 'saw', osc2Range: 12, osc2Fine: 0.06, oscBalance: 0.25,
        filterType: 'lpf', slope24: true, cutoff: 0.36, resonance: 0.34, fltEnvAmt: 0.66,
        fltAttack: 0.0, fltDecay: 0.2, fltSustain: 0.12, fltRelease: 0.18,
        ampAttack: 0.0, ampDecay: 0.22, ampSustain: 0.2, ampRelease: 0.2,
        unison: true, unisonMode: 'poly', unisonDetune: 0.3,
        toneBass: 0.44, toneTreble: 0.66, chorusMix: 0.28, delayTime: 0.28, delayFeedback: 0.35, delayMix: 0.26, masterVol: 0.65,
      },
    },
    {
      name: 'Feedback Comb Sitar Harp',
      category: 'Keys & Bells',
      params: {
        revision: 'vp8080_1998', osc1Wave: 'feedback', osc1Ctrl1: 0.68, osc1Ctrl2: 0.78,
        osc2Wave: 'tri', osc2Range: 12, oscBalance: 0.18,
        filterType: 'lpf', slope24: false, cutoff: 0.62, resonance: 0.28, fltEnvAmt: 0.42,
        fltAttack: 0.002, fltDecay: 0.48, fltSustain: 0.18, fltRelease: 0.42,
        ampAttack: 0.002, ampDecay: 0.54, ampSustain: 0.14, ampRelease: 0.48,
        chorusMix: 0.24, delayTime: 0.36, delayFeedback: 0.36, delayMix: 0.24, masterVol: 0.65,
      },
    },
    {
      name: 'Ring-Mod Cyber Sci-Fi FX',
      category: 'SFX & Perc',
      params: {
        revision: 'vp8000_1997', osc1Wave: 'tri_mod', osc1Ctrl1: 0.86, osc1Ctrl2: 0.7,
        osc2Wave: 'saw', osc2Range: -7, osc2Fine: 0.42, oscBalance: 0.5, xmod: 0.52, ringMod: true,
        pitchEnvDepth: -0.65, pitchEnvDecay: 0.36,
        filterType: 'bpf', slope24: true, cutoff: 0.46, resonance: 0.74, fltEnvAmt: 0.55, fltLfoAmt: 0.38,
        lfo1Rate: 0.62, lfo2Rate: 0.48, lfo2CtrlAmt: 0.42,
        fltAttack: 0.04, fltDecay: 0.62, fltSustain: 0.35, fltRelease: 0.52,
        ampAttack: 0.02, ampDecay: 0.58, ampSustain: 0.65, ampRelease: 0.56,
        chorusMix: 0.4, delayTime: 0.42, delayFeedback: 0.52, delayMix: 0.34, masterVol: 0.63,
      },
    },
    {
      name: 'Future Trance Plucked Arp',
      category: 'Arp & Seq',
      params: {
        revision: 'vp8080_1998', osc1Wave: 'hypersaw', osc1Ctrl1: 0.56, osc1Ctrl2: 0.72,
        osc2Wave: 'pulse', osc2Range: 12, osc2Fine: 0.06, osc2Pw: 0.38, oscBalance: 0.3,
        filterType: 'lpf', slope24: true, cutoff: 0.26, resonance: 0.42, keyFollow: 0.65, fltEnvAmt: 0.76,
        fltAttack: 0.0, fltDecay: 0.18, fltSustain: 0.06, fltRelease: 0.18,
        ampAttack: 0.0, ampDecay: 0.2, ampSustain: 0.1, ampRelease: 0.2,
        unison: true, unisonMode: 'poly', unisonDetune: 0.3,
        chorusMix: 0.24, delayTime: 0.3, delayFeedback: 0.38, delayMix: 0.26, masterVol: 0.65,
      },
      modRoutes: [
        { source: 'velocity', target: 'vp8000.cutoff', min: 0.14, max: 0.9, depth: 0.38 },
        { source: 'velocity', target: 'vp8000.fltEnvAmt', min: 0.3, max: 1.0, depth: 0.26 },
      ],
    },
    {
      name: 'VP-8080 Vocoder Choir Pad',
      category: 'Pad',
      params: {
        revision: 'vp8080_1998', osc1Wave: 'hypersaw', osc1Ctrl1: 0.64, osc1Ctrl2: 0.82,
        osc2Wave: 'tri_mod', osc2Range: 0, osc2Fine: -0.06, oscBalance: 0.35,
        filterType: 'bpf', slope24: false, cutoff: 0.44, resonance: 0.52, keyFollow: 0.6, fltEnvAmt: 0.38,
        fltAttack: 0.34, fltDecay: 0.66, fltSustain: 0.64, fltRelease: 0.64,
        ampAttack: 0.3, ampDecay: 0.58, ampSustain: 0.88, ampRelease: 0.68,
        unison: true, unisonMode: 'poly', unisonDetune: 0.36,
        chorusMix: 0.46, delayTime: 0.42, delayFeedback: 0.42, delayMix: 0.28, masterVol: 0.67,
      },
      modRoutes: [{ source: 'velocity', target: 'vp8000.cutoff', min: 0.2, max: 0.9, depth: 0.24 }],
    },
    {
      name: 'Hyper-Unison Reese Sub',
      category: 'Bass',
      params: {
        revision: 'vp8000_1997', osc1Wave: 'hypersaw', osc1Ctrl1: 0.74, osc1Ctrl2: 0.82,
        osc2Wave: 'saw', osc2Range: -12, osc2Fine: 0.12, oscBalance: 0.44,
        filterType: 'lpf', slope24: true, cutoff: 0.24, resonance: 0.38, keyFollow: 0.4, fltEnvAmt: 0.54,
        fltAttack: 0.002, fltDecay: 0.34, fltSustain: 0.32, fltRelease: 0.22,
        ampAttack: 0.002, ampDecay: 0.3, ampSustain: 0.82, ampRelease: 0.24,
        unison: true, unisonMode: 'mono', unisonDetune: 0.48,
        toneBass: 0.7, toneTreble: 0.48, chorusMix: 0.18, delayMix: 0.0, masterVol: 0.67,
      },
      modRoutes: [{ source: 'velocity', target: 'vp8000.cutoff', min: 0.1, max: 0.82, depth: 0.32 }],
    },
    {
      name: 'Digital Crystal Tine Keys',
      category: 'Keys & Bells',
      params: {
        revision: 'vp8080_1998', osc1Wave: 'tri', osc1Ctrl1: 0.5, osc1Ctrl2: 0.5,
        osc2Wave: 'tri', osc2Range: 12, osc2Fine: 0.06, oscBalance: 0.4, xmod: 0.42,
        filterType: 'lpf', slope24: false, cutoff: 0.48, resonance: 0.2, keyFollow: 0.7, fltEnvAmt: 0.52,
        fltAttack: 0.0, fltDecay: 0.44, fltSustain: 0.14, fltRelease: 0.42,
        ampAttack: 0.0, ampDecay: 0.52, ampSustain: 0.18, ampRelease: 0.46,
        chorusMix: 0.32, delayTime: 0.36, delayFeedback: 0.36, delayMix: 0.22, masterVol: 0.65,
      },
      modRoutes: [
        { source: 'velocity', target: 'vp8000.cutoff', min: 0.18, max: 0.92, depth: 0.34 },
        { source: 'velocity', target: 'vp8000.xmod', min: 0.15, max: 0.75, depth: 0.28 },
      ],
    },
    {
      "name": "HyperSaw Euro Lead",
      "category": "Lead",
      "params": {
        "revision": "vp8000_1997",
        "osc1Wave": "hypersaw",
        "osc1Ctrl1": 0.68,
        "osc1Ctrl2": 0.78,
        "oscBalance": 0.16,
        "osc2Wave": "saw",
        "osc2Fine": 0.1,
        "filterType": "lpf",
        "slope24": true,
        "cutoff": 0.74,
        "resonance": 0.26,
        "fltEnvAmt": 0.32,
        "keyFollow": 0.62,
        "ampAttack": 0.008,
        "ampDecay": 0.45,
        "ampSustain": 0.85,
        "ampRelease": 0.42,
        "masterVol": 0.64
      },
      "channelFx": {
        "chainOrder": "eq,drive,delay,reverb,comp,mod",
        "eqHighDb": 2.8,
        "driveEnabled": true,
        "driveModel": "tape_1073",
        "driveAmount": 0.32,
        "driveMix": 0.65,
        "delayEnabled": true,
        "delayModel": "duck_2290",
        "delayTimeL": 0.375,
        "delayTimeR": 0.5,
        "delayFeedback": 0.46,
        "delayMix": 0.32,
        "reverbEnabled": true,
        "reverbModel": "hall_224",
        "reverbSize": 0.76,
        "reverbMix": 0.3
      }
    },
  ],

  // =========================================================================
  // 3. MVS20 (14 presets with real Patchbay routing)
  // =========================================================================
  mvs20: [
    {
      name: 'V35 Screaming Lead',
      category: 'Lead',
      params: {
        revision: 'rev1_v35', vco1Wave: 1, vco1Scale: '8', vco2Wave: 0, vco2Scale: '8', vco2Pitch: 0.08,
        vco1Level: 0.82, vco2Level: 0.78, hpfCutoff: 0.14, hpfPeak: 0.42, hpfMgAmt: 0.0, hpfEg2Amt: 0.0,
        lpfCutoff: 0.48, lpfPeak: 0.78, mgRate: 0.35, mgPitchAmt: 0.0, mgFilterAmt: 0.06, eg1PitchAmt: 0.0,
        eg2FilterAmt: 0.65, modAmt: 1.0, eg2Attack: 0.01, eg2Decay: 0.35, eg2Sustain: 0.5, eg2Release: 0.25, portamento: 0.12,
      },
      macros: [{ id: 1, name: 'CHARACTER', value: 0.5, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'mvs20.lpfCutoff', min: 0.32, max: 0.92, depth: 0.36, bipolar: true },
        { source: 'macro1', target: 'mvs20.lpfPeak', min: 0.30, max: 0.84, depth: 0.28, bipolar: true },
      ],
      mvs20Cables: [{ from: 'mg_tri', to: 'lpf_cut' }],
    },
    {
      name: 'Dirty Sallen-Key Electro Bass',
      category: 'Bass',
      params: {
        revision: 'rev1_v35', vco1Wave: 1, vco1Scale: '16', vco2Wave: 1, vco2Scale: '16', vco2Pitch: 0.0,
        vco1Level: 0.85, vco2Level: 0.75, hpfCutoff: 0.2, hpfPeak: 0.62, hpfMgAmt: 0.0, hpfEg2Amt: 0.18,
        lpfCutoff: 0.34, lpfPeak: 0.68, mgFilterAmt: 0.0, eg2FilterAmt: 0.72, modAmt: 1.0,
        eg2Attack: 0.0, eg2Decay: 0.26, eg2Sustain: 0.25, eg2Release: 0.18, portamento: 0.04,
      },
      mvs20Cables: [{ from: 'kbd_cv', to: 'lpf_cut' }],
    },
    {
      name: 'Dual Sallen-Key Hoover',
      category: 'Bass',
      params: {
        revision: 'rev1_v35', vco1Wave: 2, vco1Scale: '16', vco1Pw: 0.25, vco2Wave: 0, vco2Scale: '8', vco2Pitch: 0.15,
        vco1Level: 0.85, vco2Level: 0.8, hpfCutoff: 0.28, hpfPeak: 0.72, hpfMgAmt: 0.28, hpfEg2Amt: 0.2,
        lpfCutoff: 0.42, lpfPeak: 0.75, mgRate: 0.48, mgPitchAmt: 0.15, mgFilterAmt: 0.22, eg2FilterAmt: 0.58, modAmt: 1.0,
        eg1PitchAmt: 0.18, eg1Attack: 0.08, eg1Release: 0.3, eg2Attack: 0.02, eg2Decay: 0.45, eg2Sustain: 0.6, eg2Release: 0.35,
      },
      mvs20Cables: [{ from: 'mg_tri', to: 'total' }],
    },
    {
      name: 'Sub Punchy Synth Bass',
      category: 'Bass',
      params: {
        revision: 'rev2_ota', vco1Wave: 1, vco1Scale: '16', vco2Wave: 1, vco2Scale: '16', vco2Pitch: -12,
        vco1Level: 0.88, vco2Level: 0.75, hpfCutoff: 0.1, hpfPeak: 0.48, hpfMgAmt: 0, hpfEg2Amt: 0,
        lpfCutoff: 0.24, lpfPeak: 0.42, mgFilterAmt: 0, eg2FilterAmt: 0.68, modAmt: 1.0,
        eg2Attack: 0.0, eg2Decay: 0.24, eg2Sustain: 0.12, eg2Release: 0.15,
      },
      mvs20Cables: [],
    },
    {
      name: 'Grit Resonant Beat Bass',
      category: 'Bass',
      params: {
        revision: 'rev1_v35', vco1Wave: 2, vco1Scale: '16', vco1Pw: 0.48, vco2Wave: 1, vco2Scale: '16', vco2Pitch: 0.0,
        vco1Level: 0.9, vco2Level: 0.82, hpfCutoff: 0.24, hpfPeak: 0.84, hpfEg2Amt: 0.25,
        lpfCutoff: 0.32, lpfPeak: 0.78, eg2FilterAmt: 0.62, modAmt: 1.0,
        eg2Attack: 0.0, eg2Decay: 0.18, eg2Sustain: 0.15, eg2Release: 0.12,
      },
      mvs20Cables: [{ from: 'eg2', to: 'lpf_cut' }],
    },
    {
      name: 'OTA Bright Synth Lead',
      category: 'Lead',
      params: {
        revision: 'rev2_ota', vco1Wave: 1, vco1Scale: '8', vco2Wave: 2, vco2Scale: '4', vco2Pitch: 0.06,
        vco1Level: 0.8, vco2Level: 0.72, hpfCutoff: 0.12, hpfPeak: 0.25,
        lpfCutoff: 0.62, lpfPeak: 0.55, mgRate: 0.38, mgPitchAmt: 0.04, mgFilterAmt: 0.12, eg2FilterAmt: 0.5, modAmt: 1.0,
        eg2Attack: 0.01, eg2Decay: 0.35, eg2Sustain: 0.65, eg2Release: 0.3, portamento: 0.1,
      },
      mvs20Cables: [{ from: 'wheel', to: 'vco_freq' }],
    },
    {
      name: 'EG1 Pitch-Glide Solo',
      category: 'Lead',
      params: {
        revision: 'rev1_v35', vco1Wave: 0, vco1Scale: '8', vco2Wave: 1, vco2Scale: '8', vco2Pitch: 7.0,
        vco1Level: 0.78, vco2Level: 0.75, hpfCutoff: 0.16, hpfPeak: 0.35,
        lpfCutoff: 0.54, lpfPeak: 0.48, eg1Attack: 0.12, eg1Release: 0.35, eg1PitchAmt: 0.16, eg2FilterAmt: 0.45, modAmt: 1.0,
        eg2Attack: 0.01, eg2Decay: 0.4, eg2Sustain: 0.75, eg2Release: 0.3, portamento: 0.18,
      },
      mvs20Cables: [],
    },
    {
      name: 'RingMod Sci-Fi Bell',
      category: 'Keys & Bells',
      params: {
        revision: 'rev2_ota', vco1Wave: 0, vco1Scale: '8', vco2Wave: 3, vco2Scale: '4', vco2Pitch: 7.0,
        vco1Level: 0.4, vco2Level: 0.9, hpfCutoff: 0.26, hpfPeak: 0.35, hpfMgAmt: 0.25, hpfEg2Amt: 0.0,
        lpfCutoff: 0.65, lpfPeak: 0.55, mgFilterAmt: 0.15, eg2FilterAmt: 0.5, modAmt: 1.0,
        eg2Attack: 0.0, eg2Decay: 0.6, eg2Sustain: 0.15, eg2Release: 0.55,
      },
      mvs20Cables: [{ from: 'eg1', to: 'vco2_freq' }, { from: 'mg_sq', to: 'hpf_cut' }],
    },
    {
      name: 'Snappy Pluck Sequence',
      category: 'Arp & Seq',
      params: {
        revision: 'rev2_ota', vco1Wave: 1, vco1Scale: '8', vco2Wave: 2, vco2Scale: '8', vco2Pitch: 12.0,
        vco1Level: 0.85, vco2Level: 0.6, hpfCutoff: 0.18, hpfPeak: 0.38,
        lpfCutoff: 0.22, lpfPeak: 0.62, eg2FilterAmt: 0.78, modAmt: 1.0,
        eg2Attack: 0.0, eg2Decay: 0.16, eg2Sustain: 0.02, eg2Release: 0.14,
      },
      mvs20Cables: [{ from: 'kbd_cv', to: 'lpf_cut' }],
    },
    {
      name: 'MVS Brass Pad',
      category: 'Brass & Poly',
      params: {
        revision: 'rev2_ota', vco1Wave: 1, vco1Scale: '8', vco2Wave: 0, vco2Scale: '8', vco2Pitch: 0.12,
        vco1Level: 0.8, vco2Level: 0.8, hpfCutoff: 0.12, hpfPeak: 0.2,
        lpfCutoff: 0.36, lpfPeak: 0.38, eg2FilterAmt: 0.55, modAmt: 1.0,
        eg2Attack: 0.12, eg2Decay: 0.45, eg2Sustain: 0.58, eg2Release: 0.4,
      },
      mvs20Cables: [],
    },
    {
      name: 'Soft Hollow Flute',
      category: 'Pad',
      params: {
        revision: 'rev2_ota', vco1Wave: 0, vco1Scale: '8', vco2Wave: 1, vco2Scale: '8', vco2Pitch: 0.02,
        vco1Level: 0.88, vco2Level: 0.25, hpfCutoff: 0.08, hpfPeak: 0.15,
        lpfCutoff: 0.42, lpfPeak: 0.22, mgRate: 0.36, mgPitchAmt: 0.03, eg2FilterAmt: 0.22, modAmt: 1.0,
        eg2Attack: 0.16, eg2Decay: 0.4, eg2Sustain: 0.78, eg2Release: 0.45,
      },
      mvs20Cables: [],
    },
    {
      name: 'Industrial Noise Sweep',
      category: 'SFX & Perc',
      params: {
        revision: 'rev1_v35', vco1Wave: 3, vco1Scale: '8', vco2Wave: 2, vco2Scale: '16', vco2Pitch: -12.0,
        vco1Level: 0.82, vco2Level: 0.65, hpfCutoff: 0.32, hpfPeak: 0.52, hpfMgAmt: 0.16, hpfEg2Amt: 0.22,
        lpfCutoff: 0.55, lpfPeak: 0.58, mgRate: 0.38, mgFilterAmt: 0.22, eg2FilterAmt: 0.36, modAmt: 0.42,
        eg2Attack: 0.25, eg2Decay: 0.7, eg2Sustain: 0.55, eg2Release: 0.6,
      },
      mvs20Cables: [{ from: 'mg_tri', to: 'hpf_cut' }],
    },
    {
      name: 'Analog Laser / Zap',
      category: 'SFX & Perc',
      params: {
        revision: 'rev1_v35', vco1Wave: 1, vco1Scale: '4', vco2Wave: 3, vco2Scale: '4', vco2Pitch: 5.0,
        vco1Level: 0.85, vco2Level: 0.45, hpfCutoff: 0.2, hpfPeak: 0.45,
        lpfCutoff: 0.55, lpfPeak: 0.62, eg1Attack: 0.0, eg1Release: 0.14, eg1PitchAmt: 0.38,
        eg2FilterAmt: 0.52, modAmt: 0.55, eg2Attack: 0.0, eg2Decay: 0.18, eg2Sustain: 0.0, eg2Release: 0.14,
      },
      mvs20Cables: [{ from: 'eg1', to: 'vco_freq' }],
    },
    {
      name: 'MG Square Chopper',
      category: 'Arp & Seq',
      params: {
        revision: 'rev1_v35', vco1Wave: 1, vco1Scale: '16', vco2Wave: 2, vco2Scale: '8', vco2Pitch: 0.08,
        vco1Level: 0.82, vco2Level: 0.78, hpfCutoff: 0.2, hpfPeak: 0.38, hpfMgAmt: 0.18,
        lpfCutoff: 0.42, lpfPeak: 0.48, mgRate: 0.48, mgShape: 0.5, mgFilterAmt: 0.24, eg2FilterAmt: 0.35, modAmt: 0.45,
        eg2Attack: 0.01, eg2Decay: 0.4, eg2Sustain: 0.7, eg2Release: 0.3,
      },
      mvs20Cables: [{ from: 'mg_sq', to: 'vca_gain' }, { from: 'mg_sq', to: 'lpf_cut' }],
    },
    {
      name: 'Dual Peak Acid Squelch',
      category: 'Bass',
      params: {
        revision: 'rev1_v35', vco1Wave: 1, vco1Scale: '16', vco2Wave: 2, vco2Scale: '16', vco2Pitch: 0.04,
        vco1Level: 0.9, vco2Level: 0.75, hpfCutoff: 0.22, hpfPeak: 0.78, hpfEg2Amt: 0.26,
        lpfCutoff: 0.28, lpfPeak: 0.84, eg2FilterAmt: 0.76, modAmt: 1.0,
        eg2Attack: 0.0, eg2Decay: 0.22, eg2Sustain: 0.12, eg2Release: 0.14, portamento: 0.05,
      },
      mvs20Cables: [{ from: 'eg2', to: 'lpf_cut' }],
      modRoutes: [
        { source: 'velocity', target: 'mvs20.lpfCutoff', min: 0.14, max: 0.88, depth: 0.36 },
        { source: 'velocity', target: 'mvs20.hpfPeak', min: 0.35, max: 0.96, depth: 0.24 },
      ],
    },
    {
      name: 'S&H Patchbay Droid',
      category: 'SFX & Perc',
      params: {
        revision: 'rev1_v35', vco1Wave: 1, vco1Scale: '8', vco2Wave: 3, vco2Scale: '4', vco2Pitch: 7.0,
        vco1Level: 0.8, vco2Level: 0.65, hpfCutoff: 0.32, hpfPeak: 0.62,
        lpfCutoff: 0.46, lpfPeak: 0.82, mgRate: 0.72, mgFilterAmt: 0.42, eg2FilterAmt: 0.55, modAmt: 1.0,
        eg2Attack: 0.01, eg2Decay: 0.36, eg2Sustain: 0.25, eg2Release: 0.32,
      },
      mvs20Cables: [{ from: 'mg_sq', to: 'vco2_freq' }, { from: 'noise', to: 'hpf_cut' }],
    },
    {
      name: 'Gothic Darkwave Strings',
      category: 'Pad',
      params: {
        revision: 'rev2_ota', vco1Wave: 1, vco1Scale: '8', vco2Wave: 2, vco2Scale: '8', vco2Pitch: 0.16,
        vco1Level: 0.82, vco2Level: 0.78, hpfCutoff: 0.16, hpfPeak: 0.3,
        lpfCutoff: 0.44, lpfPeak: 0.32, mgRate: 0.3, mgPitchAmt: 0.04, eg2FilterAmt: 0.44, modAmt: 1.0,
        eg2Attack: 0.32, eg2Decay: 0.6, eg2Sustain: 0.72, eg2Release: 0.52,
      },
      mvs20Cables: [],
      modRoutes: [{ source: 'velocity', target: 'mvs20.lpfCutoff', min: 0.2, max: 0.9, depth: 0.28 }],
    },
    {
      name: 'Electro-Industrial Clank',
      category: 'Keys & Bells',
      params: {
        revision: 'rev1_v35', vco1Wave: 2, vco1Scale: '8', vco1Pw: 0.22, vco2Wave: 3, vco2Scale: '4', vco2Pitch: 7.0,
        vco1Level: 0.75, vco2Level: 0.85, hpfCutoff: 0.28, hpfPeak: 0.56,
        lpfCutoff: 0.4, lpfPeak: 0.72, eg2FilterAmt: 0.68, modAmt: 1.0,
        eg2Attack: 0.0, eg2Decay: 0.24, eg2Sustain: 0.06, eg2Release: 0.2,
      },
      mvs20Cables: [{ from: 'eg1', to: 'vco2_freq' }],
      modRoutes: [
        { source: 'velocity', target: 'mvs20.lpfCutoff', min: 0.14, max: 0.92, depth: 0.4 },
        { source: 'velocity', target: 'mvs20.eg2FilterAmt', min: 0.28, max: 1.0, depth: 0.26 },
      ],
    },
    {
      name: 'Screaming K35 Saw Bite',
      category: 'Bass',
      params: {
        revision: 'k35_rev1', vco1Wave: 'saw', vco1Octave: '16', vco2Wave: 'saw', vco2Octave: '16', vco2Pitch: 0.12,
        vco1Level: 0.96, vco2Level: 0.94, hpfCutoff: 0.20, hpfPeak: 0.64,
        lpfCutoff: 0.34, lpfPeak: 0.58, eg2FilterAmt: 0.78, modAmt: 1.0,
        eg2Attack: 0.0, eg2Decay: 0.22, eg2Sustain: 0.24, eg2Release: 0.16,
      },
      macros: [{ id: 1, name: 'CHARACTER', value: 0.5, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'mvs20.lpfCutoff', min: 0.16, max: 0.84, depth: 0.38, bipolar: true },
        { source: 'macro1', target: 'mvs20.hpfPeak', min: 0.30, max: 0.86, depth: 0.30, bipolar: true },
      ],
    },
    {
      "name": "Industrial Sallen Lead",
      "category": "Lead",
      "params": {
        "revision": "rev1_v35",
        "vco1Wave": 1,
        "vco2Wave": 2,
        "vco2Pitch": 0.08,
        "vco1Level": 0.85,
        "vco2Level": 0.75,
        "hpfCutoff": 0.24,
        "hpfPeak": 0.55,
        "lpfCutoff": 0.62,
        "lpfPeak": 0.64,
        "eg2FilterAmt": 0.58,
        "portamento": 0.14,
        "eg2Attack": 0.008,
        "eg2Decay": 0.42,
        "eg2Sustain": 0.74,
        "eg2Release": 0.28,
        "masterVol": 0.64
      },
      "channelFx": {
        "chainOrder": "drive,delay,reverb,eq,comp,mod",
        "driveEnabled": true,
        "driveModel": "gross_dsv",
        "driveAmount": 0.48,
        "driveTone": 0.55,
        "driveMix": 0.65,
        "delayEnabled": true,
        "delayModel": "oil_container",
        "delayTimeL": 0.28,
        "delayTimeR": 0.42,
        "delayFeedback": 0.44,
        "delayMix": 0.26,
        "reverbEnabled": true,
        "reverbModel": "spring_tank_3",
        "reverbSize": 0.54,
        "reverbMix": 0.22
      }
    },
  ],

  // =========================================================================
  // 4. Profit-5 (14 presets)
  // =========================================================================
  profit5: [
    {
      name: 'Rev2 Poly Brass (80s)',
      category: 'Brass & Poly',
      params: {
        revision: 'rev2_ssm2040', oscAFreq: 0, oscASaw: true, oscAPulse: false, oscASync: false,
        oscBFreq: 0, oscBFine: 0.1, oscBSaw: true, oscBTri: false, oscBPulse: false,
        oscALevel: 0.8, oscBLevel: 0.8, cutoff: 0.36, resonance: 0.32, fltEnvAmt: 0.62,
        fltAttack: 0.06, fltDecay: 0.45, fltSustain: 0.45, fltRelease: 0.35,
        ampAttack: 0.03, ampDecay: 0.4, ampSustain: 0.8, ampRelease: 0.35, unison: false,
      },
      macros: [{ id: 1, name: 'CHARACTER', value: 0.5, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'profit5.cutoff', min: 0.34, max: 0.86, depth: 0.34, bipolar: true },
        { source: 'macro1', target: 'profit5.fltEnvAmt', min: 0.30, max: 0.85, depth: 0.25, bipolar: true },
      ],
    },
    {
      name: 'Rev3 Hard Sync Lead',
      category: 'Lead',
      params: {
        revision: 'rev3_cem3320', oscAFreq: 7, oscASaw: true, oscAPulse: true, oscASync: true,
        oscBFreq: 0, oscBFine: 0.0, oscBSaw: true, oscBTri: false, oscBPulse: false,
        polyFltEnvAmt: 0.55, polyDestFreqA: true, polyDestFilter: false,
        cutoff: 0.75, resonance: 0.22, fltEnvAmt: 0.35, unison: false,
        fltAttack: 0.01, fltDecay: 0.38, fltSustain: 0.3, ampAttack: 0.004, ampDecay: 0.3, ampSustain: 0.85, ampRelease: 0.25,
      },
      macros: [{ id: 1, name: 'CHARACTER', value: 0.5, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'profit5.polyFltEnvAmt', min: 0.20, max: 0.95, depth: 0.42, bipolar: true },
        { source: 'macro1', target: 'profit5.cutoff', min: 0.42, max: 0.92, depth: 0.28, bipolar: true },
      ],
    },
    {
      name: 'Cinematic Warm SSM Pad',
      category: 'Pad',
      params: {
        revision: 'rev2_ssm2040', oscAFreq: 0, oscASaw: true, oscAPulse: true, oscAPw: 0.35, oscASync: false,
        oscBFreq: -12, oscBFine: 0.14, oscBSaw: true, oscBTri: true, oscBPulse: false,
        cutoff: 0.34, resonance: 0.28, fltEnvAmt: 0.42, kbdTrack: true,
        fltAttack: 0.42, fltDecay: 0.75, fltSustain: 0.55, fltRelease: 0.68,
        ampAttack: 0.38, ampDecay: 0.6, ampSustain: 0.82, ampRelease: 0.72, lfoInitialAmt: 0.14, wheelDestPw: true,
      },
    },
    {
      name: 'Poly-Mod Metallic Bell',
      category: 'Keys & Bells',
      params: {
        revision: 'rev3_cem3320', oscAFreq: 12, oscASaw: true, oscAPulse: false, oscASync: false,
        oscBFreq: 7, oscBFine: 0.18, oscBSaw: false, oscBTri: true,
        polyFltEnvAmt: 0.45, polyOscBAmt: 0.62, polyDestFreqA: true, polyDestFilter: true,
        cutoff: 0.48, resonance: 0.45, fltEnvAmt: 0.5,
        fltAttack: 0.0, fltDecay: 0.52, fltSustain: 0.05, fltRelease: 0.45,
        ampAttack: 0.0, ampDecay: 0.58, ampSustain: 0.0, ampRelease: 0.5,
      },
    },
    {
      name: 'Dark Moody Swell Pad',
      category: 'Pad',
      params: {
        revision: 'rev2_ssm2040', oscAFreq: 0, oscASaw: true, oscAPulse: true, oscAPw: 0.5,
        oscBFreq: 0, oscBFine: 0.12, oscBSaw: false, oscBTri: true, oscBPulse: true, oscBPw: 0.35,
        cutoff: 0.26, resonance: 0.22, fltEnvAmt: 0.32, kbdTrack: true,
        fltAttack: 0.22, fltDecay: 0.65, fltSustain: 0.55, fltRelease: 0.6,
        ampAttack: 0.18, ampDecay: 0.5, ampSustain: 0.85, ampRelease: 0.65,
      },
    },
    {
      name: 'Profit 5th Power Brass',
      category: 'Brass & Poly',
      params: {
        revision: 'rev3_cem3320', oscAFreq: 0, oscASaw: true, oscAPulse: false,
        oscBFreq: 7, oscBFine: 0.04, oscBSaw: true, oscBTri: false, oscBPulse: false,
        cutoff: 0.42, resonance: 0.28, fltEnvAmt: 0.68, kbdTrack: true,
        fltAttack: 0.02, fltDecay: 0.36, fltSustain: 0.42, fltRelease: 0.3,
        ampAttack: 0.01, ampDecay: 0.32, ampSustain: 0.85, ampRelease: 0.3,
      },
    },
    {
      name: 'Lush SSM Analog Strings',
      category: 'Pad',
      params: {
        revision: 'rev2_ssm2040', oscAFreq: 0, oscASaw: true, oscAPulse: true, oscAPw: 0.28,
        oscBFreq: 0, oscBFine: 0.18, oscBSaw: true, oscBTri: false, oscBPulse: false,
        cutoff: 0.55, resonance: 0.18, fltEnvAmt: 0.25, kbdTrack: true,
        fltAttack: 0.35, fltDecay: 0.6, fltSustain: 0.72, fltRelease: 0.58,
        ampAttack: 0.32, ampDecay: 0.5, ampSustain: 0.88, ampRelease: 0.62, lfoRate: 0.32, lfoInitialAmt: 0.08, wheelDestPw: true,
      },
    },
    {
      name: 'Unison Hard Sync Screamer',
      category: 'Lead',
      params: {
        revision: 'rev3_cem3320', oscAFreq: 12, oscASaw: true, oscAPulse: true, oscASync: true,
        oscBFreq: 0, oscBFine: 0.05, oscBSaw: true,
        polyFltEnvAmt: 0.72, polyDestFreqA: true, cutoff: 0.68, resonance: 0.35, fltEnvAmt: 0.45, unison: true, glide: 0.12,
        fltAttack: 0.01, fltDecay: 0.42, fltSustain: 0.35, ampAttack: 0.005, ampDecay: 0.3, ampSustain: 0.88, ampRelease: 0.24,
      },
    },
    {
      name: 'Fat Unison Profit Bass',
      category: 'Bass',
      params: {
        revision: 'rev2_ssm2040', oscAFreq: -12, oscASaw: true, oscAPulse: false,
        oscBFreq: -12, oscBFine: 0.14, oscBSaw: true, oscBTri: false, oscBPulse: true, oscBPw: 0.5,
        cutoff: 0.24, resonance: 0.38, fltEnvAmt: 0.72, unison: true,
        fltAttack: 0.0, fltDecay: 0.26, fltSustain: 0.15, fltRelease: 0.2,
        ampAttack: 0.0, ampDecay: 0.32, ampSustain: 0.72, ampRelease: 0.2,
      },
    },
    {
      name: 'Tight Funk Poly Bass',
      category: 'Bass',
      params: {
        revision: 'rev3_cem3320', oscAFreq: -12, oscASaw: true, oscAPulse: true, oscAPw: 0.4,
        oscBFreq: 0, oscBFine: 0.04, oscBSaw: false, oscBPulse: true, oscBPw: 0.5,
        cutoff: 0.22, resonance: 0.45, fltEnvAmt: 0.78, unison: false,
        fltAttack: 0.0, fltDecay: 0.2, fltSustain: 0.1, fltRelease: 0.16,
        ampAttack: 0.0, ampDecay: 0.24, ampSustain: 0.6, ampRelease: 0.18,
      },
    },
    {
      name: 'Profit Reed Clav',
      category: 'Keys & Bells',
      params: {
        revision: 'rev3_cem3320', oscAFreq: 0, oscASaw: true, oscAPulse: true, oscAPw: 0.18,
        oscBFreq: 12, oscBFine: 0.04, oscBSaw: false, oscBPulse: true, oscBPw: 0.22,
        cutoff: 0.4, resonance: 0.42, fltEnvAmt: 0.65,
        fltAttack: 0.0, fltDecay: 0.22, fltSustain: 0.06, fltRelease: 0.15,
        ampAttack: 0.0, ampDecay: 0.28, ampSustain: 0.12, ampRelease: 0.18,
      },
    },
    {
      name: 'Soft Analog Polysynth',
      category: 'Brass & Poly',
      params: {
        revision: 'rev2_ssm2040', oscAFreq: 0, oscASaw: true, oscAPulse: true, oscAPw: 0.5,
        oscBFreq: 0, oscBFine: -0.09, oscBSaw: true, oscBTri: true,
        cutoff: 0.38, resonance: 0.2, fltEnvAmt: 0.45, kbdTrack: true,
        fltAttack: 0.02, fltDecay: 0.42, fltSustain: 0.48, fltRelease: 0.4,
        ampAttack: 0.01, ampDecay: 0.45, ampSustain: 0.75, ampRelease: 0.42,
      },
    },
    {
      name: 'Arp Plucked Sequence',
      category: 'Arp & Seq',
      params: {
        revision: 'rev3_cem3320', oscAFreq: 0, oscASaw: true,
        oscBFreq: 12, oscBFine: 0.08, oscBSaw: true,
        cutoff: 0.24, resonance: 0.52, fltEnvAmt: 0.74,
        fltAttack: 0.0, fltDecay: 0.18, fltSustain: 0.05, fltRelease: 0.14,
        ampAttack: 0.0, ampDecay: 0.22, ampSustain: 0.08, ampRelease: 0.14,
      },
    },
    {
      name: 'FM Poly-Mod Crossfade FX',
      category: 'SFX & Perc',
      params: {
        revision: 'rev2_ssm2040', oscAFreq: 0, oscASaw: true,
        oscBFreq: -24, oscBLowFreq: true, oscBKbd: false, oscBSaw: false, oscBTri: true,
        polyOscBAmt: 0.78, polyDestFreqA: true, polyDestFilter: true,
        cutoff: 0.45, resonance: 0.65, fltEnvAmt: 0.4, lfoRate: 0.25, lfoInitialAmt: 0.2, wheelDestFilter: true,
        fltAttack: 0.2, fltDecay: 0.7, fltSustain: 0.5, fltRelease: 0.6,
        ampAttack: 0.15, ampDecay: 0.6, ampSustain: 0.8, ampRelease: 0.6,
      },
    },
    {
      name: 'Polymod Funk Clavi',
      category: 'Keys & Bells',
      params: {
        revision: 'rev3_cem3320', oscAFreq: 0, oscASaw: true, oscAPulse: true, oscAPw: 0.2,
        oscBFreq: 12, oscBFine: 0.05, oscBSaw: false, oscBPulse: true, oscBPw: 0.25,
        cutoff: 0.34, resonance: 0.44, fltEnvAmt: 0.7, kbdTrack: true,
        fltAttack: 0.0, fltDecay: 0.2, fltSustain: 0.08, fltRelease: 0.14,
        ampAttack: 0.0, ampDecay: 0.24, ampSustain: 0.16, ampRelease: 0.16,
      },
      modRoutes: [
        { source: 'velocity', target: 'profit5.cutoff', min: 0.14, max: 0.9, depth: 0.4 },
        { source: 'velocity', target: 'profit5.fltEnvAmt', min: 0.3, max: 1.0, depth: 0.26 },
      ],
    },
    {
      name: 'SSM2040 Velvet Choir',
      category: 'Pad',
      params: {
        revision: 'rev2_ssm2040', oscAFreq: 0, oscASaw: true, oscAPulse: true, oscAPw: 0.46,
        oscBFreq: 0, oscBFine: 0.15, oscBSaw: false, oscBTri: true, oscBPulse: true, oscBPw: 0.36,
        cutoff: 0.36, resonance: 0.26, fltEnvAmt: 0.36, kbdTrack: true,
        fltAttack: 0.44, fltDecay: 0.72, fltSustain: 0.62, fltRelease: 0.66,
        ampAttack: 0.36, ampDecay: 0.58, ampSustain: 0.86, ampRelease: 0.7,
        lfoRate: 0.3, lfoInitialAmt: 0.12, wheelDestPw: true,
      },
      modRoutes: [{ source: 'velocity', target: 'profit5.cutoff', min: 0.16, max: 0.88, depth: 0.25 }],
    },
    {
      name: '80s Cinema Noir Arpeggio',
      category: 'Arp & Seq',
      params: {
        revision: 'rev2_ssm2040', oscAFreq: 0, oscASaw: true, oscAPulse: false,
        oscBFreq: 12, oscBFine: 0.1, oscBSaw: true,
        cutoff: 0.26, resonance: 0.46, fltEnvAmt: 0.72, kbdTrack: true,
        fltAttack: 0.0, fltDecay: 0.22, fltSustain: 0.08, fltRelease: 0.18,
        ampAttack: 0.0, ampDecay: 0.26, ampSustain: 0.14, ampRelease: 0.2,
      },
      modRoutes: [{ source: 'velocity', target: 'profit5.cutoff', min: 0.12, max: 0.88, depth: 0.38 }],
    },
    {
      name: 'Detroit Techno Chord Stab',
      category: 'Brass & Poly',
      params: {
        revision: 'rev3_cem3320', oscAFreq: 0, oscASaw: true, oscAPulse: true, oscAPw: 0.3,
        oscBFreq: 7, oscBFine: 0.06, oscBSaw: true,
        cutoff: 0.28, resonance: 0.48, fltEnvAmt: 0.76, kbdTrack: true,
        fltAttack: 0.002, fltDecay: 0.24, fltSustain: 0.18, fltRelease: 0.22,
        ampAttack: 0.002, ampDecay: 0.28, ampSustain: 0.24, ampRelease: 0.24,
      },
      modRoutes: [
        { source: 'velocity', target: 'profit5.cutoff', min: 0.12, max: 0.9, depth: 0.38 },
        { source: 'velocity', target: 'profit5.fltEnvAmt', min: 0.3, max: 1.0, depth: 0.26 },
      ],
    },
    {
      name: 'Poly-Mod Grinder Bass',
      category: 'Bass',
      params: {
        revision: 'rev2_ssm', oscAFreq: -12, oscASaw: true, oscAPulse: true, oscAPw: 0.24, oscASync: true,
        oscBFreq: -5, oscBFine: 0.08, oscBSaw: true, oscBTri: false,
        polyFltEnvAmt: 0.42, polyOscBAmt: 0.34, polyDestFreqA: true, polyDestFilter: true,
        cutoff: 0.24, resonance: 0.54, fltEnvAmt: 0.82, kbdTrack: true,
        unison: true, unisonMode: 'mono', unisonDetune: 0.28,
        fltAttack: 0.0, fltDecay: 0.22, fltSustain: 0.14, fltRelease: 0.16,
        ampAttack: 0.0, ampDecay: 0.26, ampSustain: 0.68, ampRelease: 0.16,
      },
      macros: [{ id: 1, name: 'CHARACTER', value: 0.5, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'profit5.cutoff', min: 0.12, max: 0.80, depth: 0.36, bipolar: true },
        { source: 'macro1', target: 'profit5.polyOscBAmt', min: 0.10, max: 0.68, depth: 0.30, bipolar: true },
      ],
    },
    {
      "name": "Blade Brass Lead",
      "category": "Lead",
      "params": {
        "oscASaw": true,
        "oscAPulse": false,
        "oscBSaw": true,
        "oscBTri": false,
        "oscBFine": 0.18,
        "oscALevel": 0.82,
        "oscBLevel": 0.78,
        "cutoff": 0.48,
        "resonance": 0.36,
        "fltEnvAmt": 0.56,
        "kbdTrack": 0.65,
        "fltAttack": 0.045,
        "fltDecay": 0.55,
        "fltSustain": 0.55,
        "fltRelease": 0.44,
        "ampAttack": 0.03,
        "ampDecay": 0.45,
        "ampSustain": 0.82,
        "ampRelease": 0.48,
        "glide": 0.14,
        "masterVol": 0.65
      },
      "channelFx": {
        "chainOrder": "mod,delay,reverb,drive,eq,comp",
        "modEnabled": true,
        "modMode": "dimension_v",
        "modDepth": 0.58,
        "modMix": 0.45,
        "reverbEnabled": true,
        "reverbModel": "hall_224",
        "reverbSize": 0.78,
        "reverbMix": 0.36
      }
    },
    {
      "name": "Poly-Mod Bell Keys",
      "category": "Keys & Bells",
      "params": {
        "oscASaw": false,
        "oscAPulse": true,
        "oscAPw": 0.36,
        "oscBSaw": false,
        "oscBTri": true,
        "oscBFreq": 12,
        "polyOscBAmt": 0.34,
        "polyDestFreqA": true,
        "polyDestFilter": true,
        "cutoff": 0.66,
        "resonance": 0.28,
        "fltEnvAmt": 0.42,
        "fltAttack": 0.005,
        "fltDecay": 0.52,
        "fltSustain": 0.22,
        "ampAttack": 0.005,
        "ampDecay": 0.65,
        "ampSustain": 0.18,
        "ampRelease": 0.55,
        "masterVol": 0.65
      },
      "channelFx": {
        "chainOrder": "delay,reverb,eq,comp,drive,mod",
        "delayEnabled": true,
        "delayModel": "p3_evoplex",
        "delayTimeL": 0.33,
        "delayTimeR": 0.5,
        "delayFeedback": 0.38,
        "delayMix": 0.28,
        "reverbEnabled": true,
        "reverbModel": "plate_140",
        "reverbSize": 0.62,
        "reverbMix": 0.26
      }
    },
  ],

  // =========================================================================
  // 5. Vuno-106 / Vuno-60 (14 presets)
  // =========================================================================
  vuno106: [
    {
      name: 'Vuno Macro Pad',
      category: 'Pad',
      params: {
        revision: 'vuno106', range: '8', sawOn: true, pulseOn: true, subLevel: 0.42, pwmMode: 'lfo', pwmAmt: 0.55,
        lfoRate: 0.30, lfoDelay: 0.15, hpfMode: 1, cutoff: 0.44, resonance: 0.26, envAmt: 0.42, kbdTrack: 0.68,
        attack: 0.40, decay: 0.62, sustain: 0.74, release: 0.62, chorusMode: 3,
      },
      macros: [
        { id: 1, name: 'TONE & AIR', value: 0.5, visible: true, enabled: true },
        { id: 2, name: 'MOTION', value: 0.5, visible: true, enabled: true },
        { id: 3, name: 'SWELL', value: 0.5, visible: true, enabled: true },
      ],
      modRoutes: [
        { source: 'macro1', target: 'vuno106.cutoff', min: 0.20, max: 0.88, depth: 0.38, bipolar: true },
        { source: 'macro1', target: 'vuno106.resonance', min: 0.14, max: 0.52, depth: 0.26, bipolar: true },
        { source: 'macro1', target: 'vuno106.envAmt', min: 0.18, max: 0.72, depth: 0.28, bipolar: true },
        { source: 'macro1', target: 'vuno106.subLevel', min: 0.15, max: 0.65, depth: -0.22, bipolar: true },
        { source: 'macro2', target: 'vuno106.pwmAmt', min: 0.15, max: 0.90, depth: 0.42, bipolar: true },
        { source: 'macro2', target: 'vuno106.lfoRate', min: 0.14, max: 0.58, depth: 0.32, bipolar: true },
        { source: 'macro3', target: 'vuno106.attack', min: 0.08, max: 0.68, depth: 0.40, bipolar: true },
        { source: 'macro3', target: 'vuno106.release', min: 0.26, max: 0.88, depth: 0.38, bipolar: true },
      ],
    },
    {
      name: 'Synthwave Pluck Bass',
      category: 'Bass',
      params: {
        revision: 'vuno60', range: '16', sawOn: true, pulseOn: true, subLevel: 0.72, pwmMode: 'man', pwmAmt: 0.25,
        hpfMode: 0, cutoff: 0.24, resonance: 0.38, envAmt: 0.72, kbdTrack: 0.5,
        attack: 0.0, decay: 0.28, sustain: 0.18, release: 0.2, chorusMode: 1,
      },
    },
    {
      name: 'Classic Vuno Strings',
      category: 'Pad',
      params: {
        revision: 'vuno106', range: '8', sawOn: true, pulseOn: true, subLevel: 0.2, pwmMode: 'lfo', pwmAmt: 0.55,
        lfoRate: 0.38, hpfMode: 2, cutoff: 0.58, resonance: 0.15, envAmt: 0.3,
        attack: 0.45, decay: 0.5, sustain: 0.85, release: 0.6, chorusMode: 2,
      },
    },
    {
      name: 'Electro Brass Stabs',
      category: 'Brass & Poly',
      params: {
        revision: 'vuno60', range: '8', sawOn: true, pulseOn: false, subLevel: 0.55,
        hpfMode: 1, cutoff: 0.32, resonance: 0.42, envAmt: 0.68,
        attack: 0.02, decay: 0.32, sustain: 0.45, release: 0.25, chorusMode: 1,
      },
    },
    {
      name: 'Vuno-106 Deep House Sub',
      category: 'Bass',
      params: {
        revision: 'vuno106', range: '16', sawOn: false, pulseOn: true, subLevel: 0.9, pwmMode: 'man', pwmAmt: 0.5,
        hpfMode: 0, cutoff: 0.18, resonance: 0.22, envAmt: 0.58,
        attack: 0.0, decay: 0.25, sustain: 0.25, release: 0.22, chorusMode: 0,
      },
    },
    {
      name: '80s Pop Funk Bass',
      category: 'Bass',
      params: {
        revision: 'vuno60', range: '16', sawOn: true, pulseOn: true, subLevel: 0.82, pwmMode: 'man', pwmAmt: 0.35,
        hpfMode: 0, cutoff: 0.28, resonance: 0.48, envAmt: 0.78,
        attack: 0.0, decay: 0.22, sustain: 0.1, release: 0.14, chorusMode: 1,
      },
    },
    {
      name: 'BBD Chorus Funk Organ',
      category: 'Keys & Bells',
      params: {
        revision: 'vuno106', range: '8', sawOn: false, pulseOn: true, subLevel: 0.75, pwmMode: 'man', pwmAmt: 0.48,
        hpfMode: 1, cutoff: 0.48, resonance: 0.22, envAmt: 0.22,
        attack: 0.005, decay: 0.35, sustain: 0.78, release: 0.22, chorusMode: 2,
      },
    },
    {
      name: 'Chorus Poly Keys',
      category: 'Keys & Bells',
      params: {
        revision: 'vuno60', range: '8', sawOn: true, pulseOn: true, subLevel: 0.3, pwmMode: 'env', pwmAmt: 0.4,
        hpfMode: 1, cutoff: 0.44, resonance: 0.32, envAmt: 0.52,
        attack: 0.002, decay: 0.34, sustain: 0.38, release: 0.32, chorusMode: 1,
      },
    },
    {
      name: 'Glass Bell Arpeggio',
      category: 'Arp & Seq',
      params: {
        revision: 'vuno60', range: '4', sawOn: false, pulseOn: true, subLevel: 0.25, pwmMode: 'man', pwmAmt: 0.15,
        hpfMode: 2, cutoff: 0.36, resonance: 0.62, envAmt: 0.74,
        attack: 0.0, decay: 0.26, sustain: 0.08, release: 0.28, chorusMode: 3,
      },
    },
    {
      name: 'Warm Vuno Glide Lead',
      category: 'Lead',
      params: {
        revision: 'vuno106', range: '8', sawOn: true, pulseOn: false, subLevel: 0.6,
        lfoRate: 0.48, lfoDelay: 0.3, lfoPitchAmt: 0.12, hpfMode: 1, cutoff: 0.62, resonance: 0.28, envAmt: 0.4,
        attack: 0.02, decay: 0.4, sustain: 0.78, release: 0.35, chorusMode: 1,
      },
    },
    {
      name: 'Space Vibe Noise Sweep',
      category: 'SFX & Perc',
      params: {
        revision: 'vuno106', range: '8', sawOn: false, pulseOn: false, subLevel: 0.0, noiseLevel: 0.9,
        hpfMode: 2, cutoff: 0.35, resonance: 0.78, envAmt: 0.75, lfoFilterAmt: 0.45, lfoRate: 0.35,
        attack: 0.35, decay: 0.75, sustain: 0.3, release: 0.6, chorusMode: 3,
      },
    },
    {
      name: 'Self-Oscillating Zap',
      category: 'SFX & Perc',
      params: {
        revision: 'vuno60', range: '8', sawOn: false, pulseOn: false, subLevel: 0.0, noiseLevel: 0.12,
        hpfMode: 0, cutoff: 0.22, resonance: 0.96, envAmt: 0.92, kbdTrack: 1.0,
        attack: 0.0, decay: 0.16, sustain: 0.0, release: 0.14, chorusMode: 0,
      },
    },
    {
      name: 'Italo Midnight Arpeggio',
      category: 'Arp & Seq',
      params: {
        revision: 'vuno60', range: '8', sawOn: true, pulseOn: true, subLevel: 0.56,
        pwmMode: 'man', pwmAmt: 0.28, hpfMode: 1, cutoff: 0.28, resonance: 0.44,
        envAmt: 0.72, kbdTrack: 0.6, attack: 0.0, decay: 0.2, sustain: 0.12,
        release: 0.16, chorusMode: 1,
      },
      modRoutes: [{ source: 'velocity', target: 'vuno106.cutoff', min: 0.12, max: 0.88, depth: 0.38 }],
    },
    {
      name: 'Neon Sunset Slow Strings',
      category: 'Pad',
      params: {
        revision: 'vuno106', range: '8', sawOn: true, pulseOn: true, subLevel: 0.3,
        pwmMode: 'lfo', pwmAmt: 0.62, lfoRate: 0.28, hpfMode: 1, cutoff: 0.46, resonance: 0.2,
        envAmt: 0.34, kbdTrack: 0.7, attack: 0.42, decay: 0.64, sustain: 0.82,
        release: 0.68, chorusMode: 3,
      },
      modRoutes: [{ source: 'velocity', target: 'vuno106.cutoff', min: 0.2, max: 0.9, depth: 0.24 }],
    },
    {
      name: 'Deep Chorus Reese',
      category: 'Bass',
      params: {
        revision: 'vuno106', range: '16', sawOn: true, pulseOn: true, subLevel: 0.88,
        pwmMode: 'lfo', pwmAmt: 0.48, lfoRate: 0.34, hpfMode: 0, cutoff: 0.24, resonance: 0.36,
        envAmt: 0.56, kbdTrack: 0.45, attack: 0.002, decay: 0.32, sustain: 0.54,
        release: 0.22, chorusMode: 3,
      },
      modRoutes: [{ source: 'velocity', target: 'vuno106.cutoff', min: 0.1, max: 0.82, depth: 0.32 }],
    },
    {
      name: 'Raw 106 Punch Synth Bass',
      category: 'Bass',
      params: {
        revision: 'vuno106', range: '16', sawOn: true, pulseOn: true, subLevel: 0.96, noiseLevel: 0.04,
        pwmMode: 'man', pwmAmt: 0.32, hpfMode: 0, cutoff: 0.18, resonance: 0.46, envAmt: 0.86,
        kbdTrack: 0.45, vcaMode: 'env', vcaLevel: 0.65,
        attack: 0.0, decay: 0.23, sustain: 0.16, release: 0.15,
        chorusMode: 0, unison: true, unisonMode: 'mono', unisonDetune: 0.22,
      },
      macros: [{ id: 1, name: 'CHARACTER', value: 0.5, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'vuno106.cutoff', min: 0.10, max: 0.72, depth: 0.36, bipolar: true },
        { source: 'macro1', target: 'vuno106.resonance', min: 0.22, max: 0.80, depth: 0.30, bipolar: true },
        { source: 'macro1', target: 'vuno106.envAmt', min: 0.50, max: 1.0, depth: 0.25, bipolar: true },
      ],
    },
    {
      name: 'Acid Sub Growl 106',
      category: 'Bass',
      params: {
        revision: 'vuno106', range: '16', sawOn: true, pulseOn: false, subLevel: 0.92, noiseLevel: 0.03,
        pwmMode: 'man', pwmAmt: 0.2, hpfMode: 0, cutoff: 0.22, resonance: 0.68, envAmt: 0.90,
        kbdTrack: 0.5, vcaMode: 'env', vcaLevel: 0.65,
        attack: 0.0, decay: 0.20, sustain: 0.10, release: 0.14,
        chorusMode: 0, unison: true, unisonMode: 'mono', unisonDetune: 0.16,
      },
      macros: [{ id: 1, name: 'CHARACTER', value: 0.5, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'vuno106.cutoff', min: 0.10, max: 0.76, depth: 0.38, bipolar: true },
        { source: 'macro1', target: 'vuno106.resonance', min: 0.38, max: 0.90, depth: 0.28, bipolar: true },
      ],
    },
    {
      name: 'Razor BBD Synth Lead',
      category: 'Lead',
      params: {
        revision: 'vuno106', range: '8', sawOn: true, pulseOn: true, subLevel: 0.68, noiseLevel: 0.06,
        pwmMode: 'env', pwmAmt: 0.65, hpfMode: 0, cutoff: 0.34, resonance: 0.52, envAmt: 0.74,
        kbdTrack: 0.75, vcaMode: 'env', vcaLevel: 0.65,
        attack: 0.0, decay: 0.28, sustain: 0.58, release: 0.22,
        chorusMode: 1, unison: true, unisonMode: 'mono', unisonDetune: 0.34,
      },
      macros: [{ id: 1, name: 'CHARACTER', value: 0.5, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'vuno106.cutoff', min: 0.18, max: 0.88, depth: 0.36, bipolar: true },
        { source: 'macro1', target: 'vuno106.pwmAmt', min: 0.25, max: 0.92, depth: 0.32, bipolar: true },
      ],
    },
    {
      name: 'Buzzing Saw Harmonics Bass',
      category: 'Bass',
      params: {
        revision: 'vuno106', range: '16', sawOn: true, pulseOn: true, subLevel: 0.32, noiseLevel: 0.08,
        pwmMode: 'man', pwmAmt: 0.18, hpfMode: 1, cutoff: 0.56, resonance: 0.44, envAmt: 0.62,
        kbdTrack: 0.72, vcaMode: 'env', vcaLevel: 0.65,
        attack: 0.0, decay: 0.32, sustain: 0.68, release: 0.14,
        chorusMode: 0, unison: true, unisonMode: 'mono', unisonDetune: 0.30,
      },
      macros: [
        { id: 1, name: 'BITE & GRIT', value: 0.5, visible: true, enabled: true },
        { id: 2, name: 'DETUNE BUZZ', value: 0.5, visible: true, enabled: true },
      ],
      modRoutes: [
        { source: 'macro1', target: 'vuno106.cutoff', min: 0.30, max: 0.95, depth: 0.38, bipolar: true },
        { source: 'macro1', target: 'vuno106.resonance', min: 0.24, max: 0.78, depth: 0.30, bipolar: true },
        { source: 'macro1', target: 'vuno106.pwmAmt', min: 0.08, max: 0.48, depth: 0.26, bipolar: true },
        { source: 'macro2', target: 'vuno106.unisonDetune', min: 0.10, max: 0.62, depth: 0.35, bipolar: true },
        { source: 'macro2', target: 'vuno106.noiseLevel', min: 0.0, max: 0.28, depth: 0.22, bipolar: true },
      ],
    },
    {
      "name": "Midnight Tape Pluck",
      "category": "Keys & Bells",
      "params": {
        "sawOn": true,
        "pulseOn": true,
        "pwmMode": "env",
        "pwmAmt": 0.38,
        "subLevel": 0.35,
        "hpfMode": 1,
        "cutoff": 0.36,
        "resonance": 0.32,
        "envAmt": 0.68,
        "kbdTrack": 0.62,
        "attack": 0.004,
        "decay": 0.32,
        "sustain": 0.12,
        "release": 0.28,
        "chorusMode": 1,
        "vcaLevel": 0.65
      },
      "channelFx": {
        "chainOrder": "delay,reverb,drive,mod,eq,comp",
        "delayEnabled": true,
        "delayModel": "memory_van_vvd",
        "delayTimeL": 0.375,
        "delayTimeR": 0.5,
        "delayFeedback": 0.46,
        "delayFlutter": 0.32,
        "delayMix": 0.34,
        "reverbEnabled": true,
        "reverbModel": "vrs_room",
        "reverbSize": 0.52,
        "reverbMix": 0.24
      }
    },
    {
      "name": "Glass Shimmer Pad",
      "category": "Pad",
      "params": {
        "sawOn": true,
        "pulseOn": false,
        "subLevel": 0.2,
        "hpfMode": 2,
        "cutoff": 0.58,
        "resonance": 0.24,
        "envAmt": 0.35,
        "kbdTrack": 0.7,
        "attack": 0.45,
        "decay": 0.78,
        "sustain": 0.82,
        "release": 0.84,
        "chorusMode": 3,
        "vcaLevel": 0.63
      },
      "channelFx": {
        "chainOrder": "mod,reverb,delay,eq,comp,drive",
        "reverbEnabled": true,
        "reverbModel": "shimmer_verb",
        "reverbSize": 0.82,
        "reverbMix": 0.44,
        "delayEnabled": true,
        "delayModel": "duck_2290",
        "delayTimeL": 0.48,
        "delayTimeR": 0.72,
        "delayFeedback": 0.42,
        "delayMix": 0.22
      }
    },
  ],

  // =========================================================================
  // 6. OV-Xa / SVF (14 presets)
  // =========================================================================
  ovxa: [
    {
      name: 'Vump! 1984 OV Brass',
      category: 'Brass & Poly',
      params: {
        revision: 'ovxa_12', osc1Pitch: 0, osc1Saw: true, osc1Pulse: false,
        osc2Pitch: 0, osc2Saw: true, osc2Pulse: false, osc2Detune: 0.21,
        cutoff: 0.74, resonance: 0.08, fltEnvAmt: 0.26, kbdTrack: true,
        panSpread: 0.88, lfoRate: 0.32, lfoOscAmt: 0.012,
        fltAttack: 0.004, fltDecay: 0.22, fltSustain: 0.78, fltRelease: 0.20,
        ampAttack: 0.003, ampDecay: 0.18, ampSustain: 0.92, ampRelease: 0.16,
        unison: false, masterVol: 0.65,
      },
      macros: [{ id: 1, name: 'CHARACTER', value: 0.5, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'ovxa.cutoff', min: 0.56, max: 0.92, depth: 0.36, bipolar: true },
        { source: 'macro1', target: 'ovxa.osc2Detune', min: 0.12, max: 0.34, depth: 0.22, bipolar: true },
        { source: 'macro1', target: 'ovxa.panSpread', min: 0.65, max: 1.0, depth: 0.24, bipolar: true },
      ],
    },
    {
      name: '24dB Fat Analog Pad',
      category: 'Pad',
      params: {
        revision: 'ovxa_24', osc1Saw: true, osc1Pulse: true, osc2Saw: true, osc2Pulse: false, osc2Detune: 0.22,
        pw: 0.35, lfoPwmAmt: 0.3, cutoff: 0.38, resonance: 0.32, fltEnvAmt: 0.45, panSpread: 0.88,
        unison: true, unisonMode: 'poly', unisonDetune: 0.28,
        fltAttack: 0.38, fltDecay: 0.7, fltSustain: 0.55, fltRelease: 0.65,
        ampAttack: 0.32, ampDecay: 0.5, ampSustain: 0.82, ampRelease: 0.65,
      },
    },
    {
      name: 'Notch Sweep',
      category: 'Pad',
      params: {
        revision: 'svf_12', svfMorph: 0.5, svfBandpass: false, osc1Saw: true, osc2Saw: true, osc2Detune: 0.14,
        cutoff: 0.48, resonance: 0.68, fltEnvAmt: 0.45, lfoFltAmt: 0.35, lfoRate: 0.28, panSpread: 0.8,
        fltAttack: 0.15, fltDecay: 0.6, fltSustain: 0.45, fltRelease: 0.5,
        ampAttack: 0.12, ampDecay: 0.5, ampSustain: 0.8, ampRelease: 0.5,
      },
    },
    {
      name: 'Unison Monster Bass',
      category: 'Bass',
      params: {
        revision: 'ovxa_24', osc1Pitch: -12, osc2Pitch: -12, osc1Saw: true, osc2Saw: true, osc2Detune: 0.25,
        cutoff: 0.3, resonance: 0.42, fltEnvAmt: 0.65, panSpread: 0.9, unison: true, unisonMode: 'mono', unisonDetune: 0.46,
        fltAttack: 0.0, fltDecay: 0.32, fltSustain: 0.22, fltRelease: 0.22,
        ampAttack: 0.0, ampDecay: 0.35, ampSustain: 0.75, ampRelease: 0.22,
      },
    },
    {
      name: 'Wide Stereo OV Strings',
      category: 'Pad',
      params: {
        revision: 'ovxa_12', osc1Saw: true, osc1Pulse: true, osc2Saw: true, osc2Detune: 0.2, pw: 0.4, lfoPwmAmt: 0.38,
        cutoff: 0.58, resonance: 0.18, fltEnvAmt: 0.32, panSpread: 0.95,
        fltAttack: 0.36, fltDecay: 0.65, fltSustain: 0.72, fltRelease: 0.62,
        ampAttack: 0.3, ampDecay: 0.5, ampSustain: 0.88, ampRelease: 0.62,
      },
    },
    {
      name: 'Warm 80s Poly Synth Brass',
      category: 'Brass & Poly',
      params: {
        revision: 'ovxa_12', osc1Saw: true, osc2Saw: true, osc2Detune: 0.12,
        cutoff: 0.46, resonance: 0.24, fltEnvAmt: 0.55, panSpread: 0.7,
        fltAttack: 0.025, fltDecay: 0.34, fltSustain: 0.52, fltRelease: 0.28,
        ampAttack: 0.015, ampDecay: 0.35, ampSustain: 0.82, ampRelease: 0.28,
      },
    },
    {
      name: 'Funky 12dB Detuned Stab',
      category: 'Brass & Poly',
      params: {
        revision: 'ovxa_24', osc1Saw: true, osc1Pulse: true, osc2Saw: true, osc2Detune: 0.15, pw: 0.3,
        cutoff: 0.36, resonance: 0.36, fltEnvAmt: 0.72, panSpread: 0.82,
        fltAttack: 0.005, fltDecay: 0.26, fltSustain: 0.32, fltRelease: 0.22,
        ampAttack: 0.004, ampDecay: 0.28, ampSustain: 0.68, ampRelease: 0.22,
      },
    },
    {
      name: 'CEM3320 Dark Cinematic Pad',
      category: 'Pad',
      params: {
        revision: 'ovxa_24', osc1Pitch: -12, osc2Pitch: 0, osc1Saw: true, osc2Saw: true, osc2Detune: 0.18,
        cutoff: 0.28, resonance: 0.3, fltEnvAmt: 0.42, panSpread: 0.92,
        fltAttack: 0.48, fltDecay: 0.75, fltSustain: 0.5, fltRelease: 0.75,
        ampAttack: 0.42, ampDecay: 0.6, ampSustain: 0.85, ampRelease: 0.75,
      },
    },
    {
      name: 'Tight 24dB OV Sub Bass',
      category: 'Bass',
      params: {
        revision: 'ovxa_24', osc1Pitch: -12, osc2Pitch: -12, osc1Saw: true, osc2Pulse: true, osc2Saw: false, osc2Detune: 0.08, pw: 0.5,
        cutoff: 0.2, resonance: 0.35, fltEnvAmt: 0.68, panSpread: 0.15,
        fltAttack: 0.0, fltDecay: 0.24, fltSustain: 0.12, fltRelease: 0.16,
        ampAttack: 0.0, ampDecay: 0.28, ampSustain: 0.68, ampRelease: 0.18,
      },
    },
    {
      name: 'Bandpass Vocal Formant',
      category: 'Keys & Bells',
      params: {
        revision: 'svf_12', svfMorph: 0.5, svfBandpass: true, osc1Saw: true, osc2Saw: true, osc2Detune: 0.12,
        cutoff: 0.44, resonance: 0.72, fltEnvAmt: 0.45, panSpread: 0.8,
        fltAttack: 0.08, fltDecay: 0.45, fltSustain: 0.4, fltRelease: 0.4,
        ampAttack: 0.05, ampDecay: 0.45, ampSustain: 0.78, ampRelease: 0.42,
      },
    },
    {
      name: 'Unison Saw Arena Lead',
      category: 'Lead',
      params: {
        revision: 'ovxa_24', osc1Saw: true, osc2Saw: true, osc2Detune: 0.22, osc2Sync: true,
        cutoff: 0.62, resonance: 0.28, fltEnvAmt: 0.48, unison: true, unisonMode: 'mono', unisonDetune: 0.36, panSpread: 0.6,
        fltAttack: 0.01, fltDecay: 0.38, fltSustain: 0.52, fltRelease: 0.28,
        ampAttack: 0.005, ampDecay: 0.32, ampSustain: 0.85, ampRelease: 0.26,
      },
    },
    {
      name: 'X-Mod Metallic Arp',
      category: 'Arp & Seq',
      params: {
        revision: 'ovxa_12', osc1Pitch: 12, osc2Pitch: 7, osc1Saw: true, osc2Pulse: true, xmod: 0.55,
        cutoff: 0.34, resonance: 0.52, fltEnvAmt: 0.68, panSpread: 0.85,
        fltAttack: 0.0, fltDecay: 0.22, fltSustain: 0.08, fltRelease: 0.2,
        ampAttack: 0.0, ampDecay: 0.26, ampSustain: 0.1, ampRelease: 0.22,
      },
    },
    {
      name: 'High-Pass Shimmer Keys',
      category: 'Keys & Bells',
      params: {
        revision: 'svf_12', svfMorph: 0.82, svfBandpass: false, osc1Pulse: true, osc2Saw: true, osc2Detune: 0.1, pw: 0.25,
        cutoff: 0.38, resonance: 0.42, fltEnvAmt: 0.55, panSpread: 0.88,
        fltAttack: 0.0, fltDecay: 0.35, fltSustain: 0.15, fltRelease: 0.35,
        ampAttack: 0.0, ampDecay: 0.4, ampSustain: 0.22, ampRelease: 0.35,
      },
    },
    {
      name: 'Analog Jet Flanger Sweep',
      category: 'SFX & Perc',
      params: {
        revision: 'svf_12', svfMorph: 0.5, svfBandpass: false, osc1Saw: true, osc2Saw: true, noiseLevel: 0.65,
        cutoff: 0.46, resonance: 0.82, lfoFltAmt: 0.65, lfoRate: 0.18, panSpread: 0.95,
        fltAttack: 0.25, fltDecay: 0.75, fltSustain: 0.5, fltRelease: 0.65,
        ampAttack: 0.2, ampDecay: 0.6, ampSustain: 0.8, ampRelease: 0.65,
      },
    },
    {
      name: 'Creamy OV Lead',
      category: 'Lead',
      params: {
        revision: 'svf_12', svfMorph: 0.0, svfBandpass: false, osc1Saw: true, osc2Saw: true, osc2Detune: 0.12,
        cutoff: 0.54, resonance: 0.34, fltEnvAmt: 0.48, panSpread: 0.55,
        unison: true, unisonMode: 'mono', unisonDetune: 0.24,
        fltAttack: 0.008, fltDecay: 0.36, fltSustain: 0.56, fltRelease: 0.26,
        ampAttack: 0.004, ampDecay: 0.3, ampSustain: 0.86, ampRelease: 0.26,
      },
      modRoutes: [{ source: 'velocity', target: 'ovxa.cutoff', min: 0.2, max: 0.94, depth: 0.32 }],
    },
    {
      name: 'Wide Stereo Power Chords',
      category: 'Brass & Poly',
      params: {
        revision: 'ovxa_12', osc1Saw: true, osc1Pulse: false, osc2Saw: true, osc2Detune: 0.18,
        cutoff: 0.44, resonance: 0.26, fltEnvAmt: 0.62, panSpread: 0.84,
        fltAttack: 0.006, fltDecay: 0.32, fltSustain: 0.52, fltRelease: 0.28,
        ampAttack: 0.004, ampDecay: 0.28, ampSustain: 0.82, ampRelease: 0.28, unison: false,
      },
      modRoutes: [
        { source: 'velocity', target: 'ovxa.cutoff', min: 0.18, max: 0.9, depth: 0.34 },
        { source: 'velocity', target: 'ovxa.fltEnvAmt', min: 0.3, max: 0.95, depth: 0.24 },
      ],
    },
    {
      name: 'Warm Tape OV Poly Keys',
      category: 'Keys & Bells',
      params: {
        revision: 'ovxa_24', osc1Saw: false, osc1Pulse: true, osc2Saw: true, osc2Detune: 0.09, pw: 0.32,
        cutoff: 0.38, resonance: 0.24, fltEnvAmt: 0.52, panSpread: 0.72,
        fltAttack: 0.002, fltDecay: 0.3, fltSustain: 0.24, fltRelease: 0.28,
        ampAttack: 0.002, ampDecay: 0.36, ampSustain: 0.34, ampRelease: 0.3,
      },
      modRoutes: [{ source: 'velocity', target: 'ovxa.cutoff', min: 0.14, max: 0.88, depth: 0.36 }],
    },
    {
      name: 'Detroit Electro Chord Seq',
      category: 'Arp & Seq',
      params: {
        revision: 'ovxa_24', osc1Saw: true, osc1Pulse: true, osc2Pitch: 7, osc2Saw: true, osc2Detune: 0.1, pw: 0.28,
        cutoff: 0.26, resonance: 0.48, fltEnvAmt: 0.74, panSpread: 0.8,
        fltAttack: 0.0, fltDecay: 0.2, fltSustain: 0.1, fltRelease: 0.18,
        ampAttack: 0.0, ampDecay: 0.24, ampSustain: 0.16, ampRelease: 0.2,
      },
      modRoutes: [{ source: 'velocity', target: 'ovxa.cutoff', min: 0.1, max: 0.86, depth: 0.4 }],
    },
    {
      name: 'CEM3320 Unison Fang Bass',
      category: 'Bass',
      params: {
        revision: 'ovxa_24', osc1Pitch: -12, osc1Saw: true, osc1Pulse: true,
        osc2Pitch: -12, osc2Saw: true, osc2Pulse: false, osc2Detune: 0.14, pw: 0.26,
        cutoff: 0.22, resonance: 0.48, fltEnvAmt: 0.84, kbdTrack: true,
        unison: true, unisonMode: 'mono', unisonDetune: 0.32, panSpread: 0.28,
        fltAttack: 0.0, fltDecay: 0.22, fltSustain: 0.16, fltRelease: 0.16,
        ampAttack: 0.0, ampDecay: 0.26, ampSustain: 0.72, ampRelease: 0.18,
      },
      macros: [{ id: 1, name: 'CHARACTER', value: 0.5, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'ovxa.cutoff', min: 0.12, max: 0.78, depth: 0.36, bipolar: true },
        { source: 'macro1', target: 'ovxa.resonance', min: 0.24, max: 0.82, depth: 0.28, bipolar: true },
      ],
    },
    {
      "name": "Arena Detune Lead",
      "category": "Lead",
      "params": {
        "osc1Saw": true,
        "osc1Pulse": false,
        "osc2Saw": true,
        "osc2Pulse": false,
        "osc2Detune": 0.24,
        "panSpread": 0.72,
        "cutoff": 0.62,
        "resonance": 0.32,
        "fltEnvAmt": 0.52,
        "kbdTrack": 0.65,
        "fltAttack": 0.01,
        "fltDecay": 0.48,
        "fltSustain": 0.54,
        "ampAttack": 0.008,
        "ampDecay": 0.38,
        "ampSustain": 0.82,
        "ampRelease": 0.36,
        "masterVol": 0.65
      },
      "channelFx": {
        "chainOrder": "drive,delay,reverb,mod,eq,comp",
        "driveEnabled": true,
        "driveModel": "alone_ventaur",
        "driveAmount": 0.42,
        "driveTone": 0.62,
        "driveMix": 0.68,
        "delayEnabled": true,
        "delayModel": "duck_2290",
        "delayTimeL": 0.34,
        "delayTimeR": 0.51,
        "delayFeedback": 0.4,
        "delayMix": 0.28,
        "reverbEnabled": true,
        "reverbModel": "hall_224",
        "reverbSize": 0.68,
        "reverbMix": 0.26
      }
    },
  ],

  // =========================================================================
  // 7. SH LOL (14 presets with built-in sequences)
  // =========================================================================
  shlol: [
    {
      name: 'Classic Electro Bass',
      category: 'Bass',
      params: {
        revision: 'stock_gray', range: '16', sawLevel: 0.85, pulseLevel: 0.5, subLevel: 0.78, subMode: '1oct',
        cutoff: 0.28, resonance: 0.48, envAmt: 0.74, attack: 0.0, decay: 0.28, sustain: 0.2, release: 0.18,
      },
      macros: [{ id: 1, name: 'CHARACTER', value: 0.5, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'shlol.cutoff', min: 0.22, max: 0.78, depth: 0.36, bipolar: true },
        { source: 'macro1', target: 'shlol.resonance', min: 0.18, max: 0.72, depth: 0.28, bipolar: true },
      ],
      shlolNotes: [36,48,36,43,48,39,43,48,36,48,46,43,39,43,41,39],
    },
    {
      name: 'Warm PWM Tape Lead',
      category: 'Lead',
      params: {
        revision: 'stock_gray', range: '8', sawLevel: 0.35, pulseLevel: 0.9, subLevel: 0.45, subMode: '2oct_pulse',
        pwmSource: 'lfo', pwmAmt: 0.6, lfoRate: 0.25, vcoMod: 0.04, cutoff: 0.48, resonance: 0.35, envAmt: 0.45,
        attack: 0.04, decay: 0.42, sustain: 0.6, release: 0.45, portamento: 0.16,
      },
    },
    {
      name: 'NovaMod FM Growl',
      category: 'SFX & Perc',
      params: {
        revision: 'nova_mod', range: '16', sawLevel: 0.75, pulseLevel: 0.65, subLevel: 0.9, subMode: '1oct',
        cutoff: 0.36, resonance: 0.72, envAmt: 0.68, attack: 0.0, decay: 0.32, sustain: 0.25, release: 0.2,
      },
    },
    {
      name: 'Acid Arp Pluck',
      category: 'Arp & Seq',
      params: {
        revision: 'stock_gray', range: '8', sawLevel: 0.9, pulseLevel: 0.3, subLevel: 0.5,
        cutoff: 0.25, resonance: 0.68, envAmt: 0.8, attack: 0.0, decay: 0.22, sustain: 0.08, release: 0.15,
      },
      shlolNotes: [36,39,43,48,51,48,43,39,36,41,44,48,53,48,44,41],
    },
    {
      name: 'Sub-Octave Garage Bass',
      category: 'Bass',
      params: {
        revision: 'stock_gray', range: '16', sawLevel: 0.2, pulseLevel: 0.7, subLevel: 0.95, subMode: '1oct',
        cutoff: 0.2, resonance: 0.28, envAmt: 0.55, attack: 0.0, decay: 0.26, sustain: 0.22, release: 0.16,
      },
    },
    {
      name: '2-Octave Deep Dub Sub',
      category: 'Bass',
      params: {
        revision: 'stock_gray', range: '8', sawLevel: 0.3, pulseLevel: 0.35, subLevel: 0.95, subMode: '2oct_sq',
        cutoff: 0.22, resonance: 0.34, envAmt: 0.58, attack: 0.005, decay: 0.34, sustain: 0.35, release: 0.24,
      },
    },
    {
      name: 'Resonant Acid 101 Lead',
      category: 'Lead',
      params: {
        revision: 'stock_gray', range: '8', sawLevel: 0.88, pulseLevel: 0.55, subLevel: 0.65, subMode: '1oct',
        cutoff: 0.38, resonance: 0.78, envAmt: 0.65, attack: 0.01, decay: 0.32, sustain: 0.42, release: 0.22, portamento: 0.12,
      },
    },
    {
      name: '80s Synth-Pop Sequence Hook',
      category: 'Arp & Seq',
      params: {
        revision: 'stock_gray', range: '8', sawLevel: 0.72, pulseLevel: 0.75, subLevel: 0.6, subMode: '1oct',
        pwmSource: 'lfo', pwmAmt: 0.4, lfoRate: 0.32, cutoff: 0.36, resonance: 0.35, envAmt: 0.62,
        attack: 0.0, decay: 0.2, sustain: 0.15, release: 0.16,
      },
      shlolNotes: [48,48,55,48,51,55,48,53,48,48,55,48,58,55,51,48],
    },
    {
      name: 'Soft Square Flute Lead',
      category: 'Lead',
      params: {
        revision: 'stock_gray', range: '4', sawLevel: 0.0, pulseLevel: 0.9, subLevel: 0.2,
        pwmSource: 'man', pwmAmt: 0.5, lfoRate: 0.42, vcoMod: 0.05, cutoff: 0.52, resonance: 0.18, envAmt: 0.25,
        attack: 0.06, decay: 0.35, sustain: 0.82, release: 0.32, portamento: 0.1,
      },
    },
    {
      name: 'Resonant Bassline Sequence',
      category: 'Arp & Seq',
      params: {
        revision: 'nova_mod', range: '16', sawLevel: 0.92, pulseLevel: 0.4, subLevel: 0.82, subMode: '1oct',
        cutoff: 0.22, resonance: 0.76, envAmt: 0.84, attack: 0.0, decay: 0.24, sustain: 0.1, release: 0.14,
      },
      shlolNotes: [36,36,48,36,39,36,43,36,36,48,46,43,39,43,36,48],
    },
    {
      name: 'Hollow PWM Organ',
      category: 'Keys & Bells',
      params: {
        revision: 'stock_gray', range: '8', sawLevel: 0.0, pulseLevel: 0.85, subLevel: 0.65, subMode: '1oct',
        pwmSource: 'lfo', pwmAmt: 0.5, lfoRate: 0.35, cutoff: 0.56, resonance: 0.22, envAmt: 0.2,
        attack: 0.005, decay: 0.3, sustain: 0.85, release: 0.22,
      },
    },
    {
      name: 'Synth Tom / Percussion',
      category: 'SFX & Perc',
      params: {
        revision: 'stock_gray', range: '16', sawLevel: 0.3, pulseLevel: 0.3, subLevel: 0.5, noiseLevel: 0.35,
        cutoff: 0.18, resonance: 0.92, envAmt: 0.88, kbdTrack: 0.9,
        attack: 0.0, decay: 0.16, sustain: 0.0, release: 0.12,
      },
    },
    {
      name: 'IR3109 Acid Squelch Bass',
      category: 'Bass',
      params: {
        revision: 'nova_mod', range: '16', sawLevel: 0.85, pulseLevel: 0.85, subLevel: 0.75, subMode: '2oct_pulse',
        cutoff: 0.24, resonance: 0.84, envAmt: 0.92, attack: 0.0, decay: 0.28, sustain: 0.12, release: 0.16, portamento: 0.08,
      },
    },
    {
      name: 'Sci-Fi Sample & Hold Noise',
      category: 'SFX & Perc',
      params: {
        revision: 'stock_gray', range: '8', sawLevel: 0.4, pulseLevel: 0.2, noiseLevel: 0.85,
        lfoRate: 0.68, lfoShape: 'sh', modAmt: 0.85, cutoff: 0.42, resonance: 0.8, envAmt: 0.45,
        attack: 0.1, decay: 0.65, sustain: 0.4, release: 0.5,
      },
    },
    {
      name: 'Tokyo Electro-Funk Line',
      category: 'Bass',
      params: {
        revision: 'stock_gray', range: '16', sawLevel: 0.88, pulseLevel: 0.62, subLevel: 0.82, subMode: '1oct',
        cutoff: 0.26, resonance: 0.54, envAmt: 0.78, attack: 0.0, decay: 0.24, sustain: 0.14, release: 0.14,
      },
      shlolNotes: [36,36,48,36,39,43,46,48,36,36,43,39,41,43,46,43],
      modRoutes: [
        { source: 'velocity', target: 'shlol.cutoff', min: 0.12, max: 0.88, depth: 0.36 },
        { source: 'velocity', target: 'shlol.envAmt', min: 0.35, max: 1.0, depth: 0.24 },
      ],
    },
    {
      name: 'Acid Filter Squelch Seq',
      category: 'Arp & Seq',
      params: {
        revision: 'stock_gray', range: '16', sawLevel: 1.0, pulseLevel: 0.0, subLevel: 0.0, noiseLevel: 0.0,
        vcaMode: 'gate', cutoff: 0.24, resonance: 0.88, envAmt: 0.96, kbdTrack: 0.35,
        attack: 0.0, decay: 0.22, sustain: 0.0, release: 0.14, portamento: 0.14, bpm: 132,
      },
      shlolNotes: [36, 48, 36, 39, 43, -1, 51, 48, 36, 48, 46, 43, 36, 41, 44, 48],
      modRoutes: [
        { source: 'velocity', target: 'shlol.cutoff', min: 0.14, max: 0.88, depth: 0.42 },
      ],
    },
    {
      name: 'Lo-Fi Analog Pluck Keys',
      category: 'Keys & Bells',
      params: {
        revision: 'stock_gray', range: '8', sawLevel: 0.25, pulseLevel: 0.85, subLevel: 0.42, subMode: '2oct_pulse',
        pwmSource: 'lfo', pwmAmt: 0.45, lfoRate: 0.22, cutoff: 0.38, resonance: 0.36, envAmt: 0.52,
        attack: 0.008, decay: 0.36, sustain: 0.22, release: 0.34,
      },
      modRoutes: [{ source: 'velocity', target: 'shlol.cutoff', min: 0.18, max: 0.86, depth: 0.28 }],
    },
    {
      name: 'SH LOL Sub Techno Pulse',
      category: 'Bass',
      params: {
        revision: 'stock_gray', range: '16', sawLevel: 0.45, pulseLevel: 0.78, subLevel: 0.96, subMode: '1oct',
        cutoff: 0.22, resonance: 0.42, envAmt: 0.68, attack: 0.0, decay: 0.26, sustain: 0.18, release: 0.16,
      },
      shlolNotes: [36,36,36,48,36,36,43,36,36,36,46,36,39,43,36,41],
      modRoutes: [{ source: 'velocity', target: 'shlol.cutoff', min: 0.12, max: 0.8, depth: 0.32 }],
    },
    {
      name: 'Sub-Bite Acid Ripper',
      category: 'Bass',
      params: {
        revision: 'stock_gray', range: '16', sawLevel: 0.92, pulseLevel: 0.76, pw: 0.24, subLevel: 1.0, subMode: '1oct',
        cutoff: 0.24, resonance: 0.64, envAmt: 0.88, kbdTrack: 0.45,
        attack: 0.0, decay: 0.22, sustain: 0.14, release: 0.14,
      },
      macros: [{ id: 1, name: 'CHARACTER', value: 0.5, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'shlol.cutoff', min: 0.12, max: 0.78, depth: 0.38, bipolar: true },
        { source: 'macro1', target: 'shlol.resonance', min: 0.32, max: 0.86, depth: 0.30, bipolar: true },
      ],
    },
    {
      "name": "Berlin Dub Chord Lead",
      "category": "Lead",
      "params": {
        "sawLevel": 0.78,
        "pulseLevel": 0.45,
        "subLevel": 0.4,
        "subMode": "1oct",
        "cutoff": 0.42,
        "resonance": 0.48,
        "envAmt": 0.62,
        "kbdTrack": 0.65,
        "attack": 0.006,
        "decay": 0.28,
        "sustain": 0.24,
        "release": 0.26,
        "masterVol": 0.65
      },
      "channelFx": {
        "chainOrder": "delay,reverb,drive,mod,eq,comp",
        "delayEnabled": true,
        "delayModel": "space_vibe_201",
        "delayTimeL": 0.375,
        "delayTimeR": 0.5,
        "delayFeedback": 0.58,
        "delayMix": 0.4,
        "reverbEnabled": true,
        "reverbModel": "spring_tank_3",
        "reverbSize": 0.64,
        "reverbMix": 0.28
      }
    },
  ],

  // =========================================================================
  // 8. Yahaha XD7 (14 classic 6-operator FM presets)
  // =========================================================================
  xd7: [
    {
      ...xdPreset('E.PIANO 1 (1983 Ballad)', 'Keys & Bells', 'mk1_12bit', 5, 6, { speed: 34, pmd: 4, amd: 0 }, [
        { ratio: 1, level: 99, velSens: 0, r: [96, 25, 25, 67], l: [99, 75, 0, 0] },
        { ratio: 14, level: 58, velSens: 5, r: [95, 50, 35, 78], l: [99, 75, 0, 0] },
        { ratio: 1, level: 99, velSens: 0, r: [95, 20, 20, 50], l: [99, 95, 0, 0] },
        { ratio: 1, level: 88, velSens: 3, r: [95, 29, 20, 50], l: [99, 95, 0, 0] },
        { ratio: 1, level: 99, detune: 2, velSens: 0, r: [95, 20, 20, 50], l: [99, 95, 0, 0] },
        { ratio: 1, level: 79, detune: -2, velSens: 3, r: [95, 29, 20, 50], l: [99, 95, 0, 0] },
      ]),
      modRoutes: [
        { source: 'velocity', target: 'xd7.op2.level', min: 0.35, max: 0.9, depth: 0.36 },
        { source: 'velocity', target: 'xd7.op4.level', min: 0.45, max: 1.0, depth: 0.28 },
      ],
    },
    {
      ...xdPreset('E.PIANO 2 (MKII Bright Tines)', 'Keys & Bells', 'mk2_16bit', 5, 3, { speed: 30, pmd: 3, amd: 0 }, [
        { ratio: 1, level: 99, velSens: 0, r: [98, 30, 26, 68], l: [99, 78, 12, 0] },
        { ratio: 12, level: 56, velSens: 4, r: [98, 56, 38, 58], l: [99, 60, 0, 0] },
        { ratio: 1, level: 96, velSens: 0, r: [97, 24, 20, 56], l: [99, 88, 10, 0] },
        { ratio: 3, level: 74, velSens: 3, r: [96, 42, 28, 60], l: [99, 72, 0, 0] },
        { ratio: 1, level: 98, detune: 3, velSens: 0, r: [97, 24, 20, 56], l: [99, 90, 15, 0] },
        { ratio: 7, level: 50, detune: -3, velSens: 3, r: [98, 60, 40, 56], l: [99, 44, 0, 0] },
      ]),
      modRoutes: [
        { source: 'velocity', target: 'xd7.op2.level', min: 0.4, max: 0.95, depth: 0.34 },
      ],
    },
    xdPreset('SOLID FM BASS 1 (House)', 'Bass', 'mk1_12bit', 16, 4, { speed: 28, pmd: 0, amd: 0 }, [
      { ratio: 1, level: 99, velSens: 0, r: [94, 45, 35, 75], l: [99, 82, 60, 0] },
      { ratio: 1, level: 84, velSens: 3, r: [94, 58, 38, 70], l: [99, 65, 20, 0] },
      { ratio: 2, level: 78, velSens: 3, r: [94, 62, 40, 70], l: [99, 50, 10, 0] },
      { ratio: 1, level: 72, velSens: 0, r: [94, 70, 45, 70], l: [99, 45, 0, 0] },
      { ratio: 0.5, level: 82, velSens: 0, r: [94, 50, 35, 70], l: [99, 75, 30, 0] },
      { ratio: 1, level: 76, velSens: 0, r: [94, 65, 40, 70], l: [99, 60, 20, 0] },
    ]),
    {
      ...xdPreset('SLAP FM BASS (80s Pop)', 'Bass', 'mk2_16bit', 5, 4, { speed: 20, pmd: 0, amd: 0 }, [
        { ratio: 1, level: 99, velSens: 0, r: [99, 46, 32, 74], l: [99, 82, 42, 0] },
        { ratio: 1, level: 78, velSens: 4, r: [99, 68, 48, 76], l: [99, 48, 8, 0] },
        { ratio: 1, level: 94, detune: 1, velSens: 0, r: [99, 54, 38, 76], l: [99, 72, 24, 0] },
        { ratio: 2, level: 80, velSens: 5, r: [99, 78, 56, 78], l: [99, 32, 0, 0] },
        { ratio: 2, level: 72, detune: -1, velSens: 0, r: [99, 70, 50, 76], l: [99, 38, 0, 0] },
        { ratio: 3, level: 68, velSens: 5, r: [99, 86, 66, 82], l: [99, 18, 0, 0] },
      ]),
      params: {
        ...xdPreset('SLAP FM BASS (80s Pop)', 'Bass', 'mk2_16bit', 5, 4, { speed: 20, pmd: 0, amd: 0 }, [
          { ratio: 1, level: 99, velSens: 0, r: [99, 46, 32, 74], l: [99, 82, 42, 0] },
          { ratio: 1, level: 78, velSens: 4, r: [99, 68, 48, 76], l: [99, 48, 8, 0] },
          { ratio: 1, level: 94, detune: 1, velSens: 0, r: [99, 54, 38, 76], l: [99, 72, 24, 0] },
          { ratio: 2, level: 80, velSens: 5, r: [99, 78, 56, 78], l: [99, 32, 0, 0] },
          { ratio: 2, level: 72, detune: -1, velSens: 0, r: [99, 70, 50, 76], l: [99, 38, 0, 0] },
          { ratio: 3, level: 68, velSens: 5, r: [99, 86, 66, 82], l: [99, 18, 0, 0] },
        ]).params,
        masterVol: 0.72,
      },
      modRoutes: [
        { source: 'velocity', target: 'xd7.op4.level', min: 0.48, max: 0.96, depth: 0.36 },
      ],
    },
    xdPreset('DEEP SUB DONK BASS', 'Bass', 'mk2_16bit', 5, 4, { speed: 20, pmd: 0, amd: 0 }, [
      { ratio: 0.5, level: 99, velSens: 0, r: [99, 40, 28, 72], l: [99, 88, 65, 0] },
      { ratio: 2, level: 78, velSens: 4, r: [99, 72, 48, 75], l: [99, 30, 0, 0] },
      { ratio: 1, level: 95, velSens: 0, r: [99, 44, 30, 72], l: [99, 82, 55, 0] },
      { ratio: 3, level: 68, velSens: 4, r: [99, 76, 50, 75], l: [99, 22, 0, 0] },
      { ratio: 1, level: 85, detune: 2, velSens: 0, r: [99, 52, 34, 72], l: [99, 70, 40, 0] },
      { ratio: 1, level: 65, detune: -2, velSens: 0, r: [99, 60, 40, 72], l: [99, 40, 0, 0] },
    ]),
    xdPreset('TUBULAR BELLS', 'Keys & Bells', 'mk1_12bit', 5, 5, { speed: 24, pmd: 2, amd: 0 }, [
      { ratio: 1, level: 99, velSens: 0, r: [98, 32, 22, 38], l: [99, 82, 0, 0] },
      { ratio: 3.5, level: 88, velSens: 4, r: [98, 38, 28, 42], l: [99, 65, 0, 0] },
      { ratio: 1, level: 92, velSens: 0, r: [98, 28, 20, 35], l: [99, 75, 0, 0] },
      { ratio: 7.07, level: 82, velSens: 4, r: [99, 55, 35, 45], l: [99, 35, 0, 0] },
      { ratio: 2, level: 86, velSens: 0, r: [98, 35, 22, 35], l: [99, 70, 0, 0] },
      { ratio: 11.3, level: 75, velSens: 5, r: [99, 65, 40, 50], l: [99, 20, 0, 0] },
    ]),
    xdPreset('MARIMBA / LOG DRUM', 'Keys & Bells', 'mk1_12bit', 5, 4, { speed: 20, pmd: 0, amd: 0 }, [
      { ratio: 1, level: 99, velSens: 0, r: [99, 55, 40, 62], l: [99, 60, 0, 0] },
      { ratio: 4, level: 82, velSens: 4, r: [99, 72, 55, 70], l: [99, 28, 0, 0] },
      { ratio: 1, level: 92, velSens: 0, r: [99, 52, 38, 60], l: [99, 55, 0, 0] },
      { ratio: 10, level: 68, velSens: 5, r: [99, 85, 65, 75], l: [99, 10, 0, 0] },
      { ratio: 2, level: 76, velSens: 0, r: [99, 62, 45, 65], l: [99, 35, 0, 0] },
      { ratio: 1, level: 55, velSens: 0, r: [99, 78, 55, 70], l: [99, 20, 0, 0] },
    ]),
    xdPreset('FUNK FM CLAVI 1', 'Keys & Bells', 'mk1_12bit', 1, 7, { speed: 25, pmd: 0, amd: 0 }, [
      { ratio: 1, level: 99, velSens: 0, r: [99, 48, 36, 76], l: [99, 72, 22, 0] },
      { ratio: 2, level: 86, velSens: 4, r: [99, 56, 40, 72], l: [99, 55, 10, 0] },
      { ratio: 1, level: 94, velSens: 0, r: [99, 46, 34, 74], l: [99, 70, 20, 0] },
      { ratio: 3, level: 82, velSens: 4, r: [99, 60, 42, 72], l: [99, 50, 8, 0] },
      { ratio: 5, level: 74, velSens: 4, r: [99, 68, 48, 72], l: [99, 32, 0, 0] },
      { ratio: 1, level: 78, velSens: 3, r: [99, 65, 45, 72], l: [99, 45, 0, 0] },
    ]),
    {
      ...xdPreset('CHURCH ORGAN 16+8+4', 'Keys & Bells', 'mk2_16bit', 32, 3, { speed: 42, pmd: 4, amd: 3 }, [
        { ratio: 0.5, level: 96, velSens: 0, r: [88, 60, 50, 62], l: [99, 95, 93, 0] },
        { ratio: 1, level: 99, velSens: 0, r: [88, 60, 50, 62], l: [99, 97, 95, 0] },
        { ratio: 2, level: 92, velSens: 0, r: [88, 60, 50, 62], l: [99, 93, 91, 0] },
        { ratio: 3, level: 86, velSens: 0, r: [88, 60, 50, 62], l: [99, 89, 87, 0] },
        { ratio: 4, level: 82, velSens: 0, r: [88, 60, 50, 62], l: [99, 87, 85, 0] },
        { ratio: 8, level: 74, velSens: 0, r: [88, 60, 50, 62], l: [99, 82, 80, 0] },
      ]),
      params: {
        ...xdPreset('CHURCH ORGAN 16+8+4', 'Keys & Bells', 'mk2_16bit', 32, 2, { speed: 42, pmd: 4, amd: 2 }, [
          { ratio: 0.5, level: 90, velSens: 0, r: [88, 60, 50, 62], l: [99, 90, 88, 0] },
          { ratio: 1, level: 94, velSens: 0, r: [88, 60, 50, 62], l: [99, 92, 90, 0] },
          { ratio: 2, level: 86, velSens: 0, r: [88, 60, 50, 62], l: [99, 88, 86, 0] },
          { ratio: 3, level: 80, velSens: 0, r: [88, 60, 50, 62], l: [99, 84, 82, 0] },
          { ratio: 4, level: 76, velSens: 0, r: [88, 60, 50, 62], l: [99, 82, 80, 0] },
          { ratio: 8, level: 68, velSens: 0, r: [88, 60, 50, 62], l: [99, 77, 75, 0] },
        ]).params,
        masterVol: 0.82,
      },
    },
    xdPreset('BRASS 1 (80s Fanfare)', 'Brass & Poly', 'mk2_16bit', 22, 7, { speed: 38, pmd: 6, amd: 0 }, [
      { ratio: 1, level: 99, velSens: 0, r: [72, 55, 35, 68], l: [99, 90, 84, 0] },
      { ratio: 1, level: 86, velSens: 4, r: [68, 50, 35, 68], l: [99, 82, 70, 0] },
      { ratio: 1, level: 96, detune: 2, velSens: 0, r: [70, 52, 35, 65], l: [99, 88, 82, 0] },
      { ratio: 1, level: 95, detune: -2, velSens: 0, r: [70, 52, 35, 65], l: [99, 88, 82, 0] },
      { ratio: 1, level: 92, velSens: 0, r: [70, 52, 35, 65], l: [99, 86, 80, 0] },
      { ratio: 1, level: 84, velSens: 4, r: [65, 48, 35, 65], l: [99, 78, 68, 0] },
    ]),
    xdPreset('SYN-STRINGS ENSEMBLE', 'Pad', 'mk2_16bit', 5, 5, { speed: 32, pmd: 6, amd: 2 }, [
      { ratio: 1, level: 96, detune: 2, velSens: 0, r: [42, 35, 28, 40], l: [99, 92, 88, 0] },
      { ratio: 1, level: 74, detune: -2, velSens: 0, r: [48, 38, 30, 42], l: [99, 84, 72, 0] },
      { ratio: 1, level: 95, detune: -3, velSens: 0, r: [40, 35, 28, 38], l: [99, 92, 88, 0] },
      { ratio: 2, level: 68, detune: 3, velSens: 2, r: [46, 38, 30, 40], l: [99, 78, 66, 0] },
      { ratio: 2, level: 88, detune: 1, velSens: 0, r: [44, 35, 28, 40], l: [99, 88, 84, 0] },
      { ratio: 1, level: 72, detune: -1, velSens: 2, r: [45, 35, 28, 42], l: [99, 80, 68, 0] },
    ]),
    xdPreset('CRYSTAL AMBIENT PAD', 'Pad', 'mk2_16bit', 7, 4, { speed: 24, pmd: 5, amd: 4 }, [
      { ratio: 1, level: 96, velSens: 0, r: [35, 28, 22, 30], l: [99, 88, 82, 0] },
      { ratio: 2, level: 76, detune: 2, velSens: 0, r: [42, 32, 24, 34], l: [99, 78, 65, 0] },
      { ratio: 1, level: 92, detune: -2, velSens: 0, r: [38, 30, 22, 30], l: [99, 86, 80, 0] },
      { ratio: 5, level: 72, detune: 3, velSens: 2, r: [52, 38, 28, 36], l: [99, 64, 42, 0] },
      { ratio: 3, level: 64, velSens: 0, r: [48, 36, 26, 36], l: [99, 58, 38, 0] },
      { ratio: 7.07, level: 58, velSens: 3, r: [65, 42, 32, 42], l: [99, 40, 12, 0] },
    ]),
    xdPreset('HARMONICA / FM LEAD', 'Lead', 'mk1_12bit', 4, 7, { speed: 46, pmd: 8, amd: 0 }, [
      { ratio: 1, level: 99, velSens: 0, r: [78, 55, 42, 65], l: [99, 92, 86, 0] },
      { ratio: 1, level: 86, velSens: 3, r: [74, 52, 40, 62], l: [99, 82, 72, 0] },
      { ratio: 2, level: 76, velSens: 3, r: [72, 50, 38, 60], l: [99, 70, 52, 0] },
      { ratio: 1, level: 94, detune: 2, velSens: 0, r: [80, 56, 42, 65], l: [99, 90, 84, 0] },
      { ratio: 1, level: 82, detune: -2, velSens: 0, r: [76, 52, 40, 62], l: [99, 78, 68, 0] },
      { ratio: 3, level: 68, velSens: 3, r: [70, 48, 38, 60], l: [99, 62, 45, 0] },
    ]),
    xdPreset('FM LASER / METALLIC ZAP', 'SFX & Perc', 'mk1_12bit', 1, 7, { speed: 78, pmd: 42, amd: 0 }, [
      { ratio: 1, level: 99, velSens: 0, r: [99, 55, 42, 52], l: [99, 55, 0, 0] },
      { ratio: 5.4, level: 92, velSens: 0, r: [99, 62, 48, 55], l: [99, 38, 0, 0] },
      { ratio: 1, level: 88, velSens: 0, r: [99, 50, 38, 50], l: [99, 45, 0, 0] },
      { ratio: 9.1, level: 85, velSens: 0, r: [99, 68, 52, 58], l: [99, 25, 0, 0] },
      { ratio: 2.7, level: 78, velSens: 0, r: [99, 60, 45, 55], l: [99, 30, 0, 0] },
      { ratio: 14.3, level: 72, velSens: 0, r: [99, 75, 58, 60], l: [99, 15, 0, 0] },
    ]),
    {
      ...xdPreset('FANTASIA / DIGITAL BELLS', 'Keys & Bells', 'mk2_16bit', 5, 5, { speed: 28, pmd: 4, amd: 0 }, [
        { ratio: 1, level: 99, velSens: 0, r: [96, 36, 26, 52], l: [99, 78, 20, 0] },
        { ratio: 7, level: 68, velSens: 5, r: [98, 56, 40, 60], l: [99, 44, 0, 0] },
        { ratio: 1, level: 94, detune: 2, velSens: 0, r: [48, 30, 22, 46], l: [99, 86, 62, 0] },
        { ratio: 2, level: 72, detune: -2, velSens: 0, r: [56, 36, 28, 50], l: [99, 70, 30, 0] },
        { ratio: 1, level: 96, velSens: 0, r: [96, 34, 24, 52], l: [99, 80, 28, 0] },
        { ratio: 14, level: 58, velSens: 5, r: [98, 62, 44, 64], l: [99, 32, 0, 0] },
      ]),
      modRoutes: [
        { source: 'velocity', target: 'xd7.op2.level', min: 0.35, max: 1.0, depth: 0.36 },
      ],
    },
    {
      ...xdPreset('KOTO / FM PLUCK HARP', 'Keys & Bells', 'mk1_12bit', 7, 6, { speed: 20, pmd: 0, amd: 0 }, [
        { ratio: 1, level: 99, velSens: 0, r: [99, 50, 34, 62], l: [99, 64, 0, 0] },
        { ratio: 2, level: 82, velSens: 3, r: [99, 62, 44, 68], l: [99, 38, 0, 0] },
        { ratio: 1, level: 92, velSens: 0, r: [99, 46, 32, 58], l: [99, 58, 0, 0] },
        { ratio: 3, level: 84, velSens: 4, r: [99, 68, 48, 70], l: [99, 32, 0, 0] },
        { ratio: 5, level: 76, velSens: 4, r: [99, 74, 54, 72], l: [99, 22, 0, 0] },
        { ratio: 9, level: 68, velSens: 5, r: [99, 82, 60, 74], l: [99, 14, 0, 0] },
      ]),
      modRoutes: [
        { source: 'velocity', target: 'xd7.op4.level', min: 0.3, max: 1.0, depth: 0.4 },
        { source: 'velocity', target: 'xd7.op5.level', min: 0.25, max: 1.0, depth: 0.35 },
      ],
    },
    {
      ...xdPreset('SOLO BRASS ENSEMBLE', 'Brass & Poly', 'mk2_16bit', 18, 7, { speed: 36, pmd: 5, amd: 0 }, [
        { ratio: 1, level: 99, velSens: 0, r: [74, 52, 34, 66], l: [99, 90, 82, 0] },
        { ratio: 1, level: 84, velSens: 4, r: [68, 48, 32, 64], l: [99, 78, 56, 0] },
        { ratio: 1, level: 88, detune: 2, velSens: 0, r: [70, 50, 34, 64], l: [99, 82, 66, 0] },
        { ratio: 2, level: 74, detune: -2, velSens: 4, r: [66, 46, 32, 62], l: [99, 68, 40, 0] },
        { ratio: 1, level: 82, velSens: 0, r: [72, 50, 34, 64], l: [99, 76, 54, 0] },
        { ratio: 3, level: 68, velSens: 4, r: [64, 44, 30, 62], l: [99, 58, 28, 0] },
      ]),
      modRoutes: [
        { source: 'velocity', target: 'xd7.op2.level', min: 0.4, max: 1.0, depth: 0.34 },
      ],
    },
    {
      "name": "Crystal FM Lead",
      "category": "Lead",
      "params": {
        "revision": "mk2_16bit",
        "algorithm": 5,
        "feedback": 4,
        "op1.on": true,
        "op1.level": 92,
        "op1.ratio": 1,
        "op1.r1": 92,
        "op1.r4": 54,
        "op2.on": true,
        "op2.level": 74,
        "op2.ratio": 2,
        "op2.r1": 88,
        "op2.r2": 48,
        "op2.l2": 58,
        "op3.on": true,
        "op3.level": 86,
        "op3.ratio": 1,
        "op3.detune": 3,
        "op3.r1": 90,
        "op3.r4": 50,
        "op4.on": true,
        "op4.level": 68,
        "op4.ratio": 3,
        "op4.r1": 86,
        "op4.r2": 42,
        "op4.l2": 45,
        "op5.on": false,
        "op6.on": false,
        "masterVol": 0.74
      },
      "channelFx": {
        "chainOrder": "mod,delay,reverb,eq,comp,drive",
        "modEnabled": true,
        "modMode": "dimension_v",
        "modDepth": 0.52,
        "modMix": 0.38,
        "delayEnabled": true,
        "delayModel": "duck_2290",
        "delayTimeL": 0.3,
        "delayTimeR": 0.45,
        "delayFeedback": 0.4,
        "delayMix": 0.28,
        "reverbEnabled": true,
        "reverbModel": "shimmer_verb",
        "reverbSize": 0.72,
        "reverbMix": 0.20
      }
    },
    {
      "name": "Razor FM Saw",
      "category": "Lead",
      "params": {
        "revision": "mk1_12bit",
        "algorithm": 18,
        "feedback": 7,
        "op1.on": true,
        "op1.level": 99,
        "op1.ratio": 1,
        "op1.r1": 99,
        "op1.r2": 82,
        "op1.l2": 88,
        "op1.r4": 74,
        "op2.on": true,
        "op2.level": 86,
        "op2.ratio": 1,
        "op2.r1": 99,
        "op2.r2": 64,
        "op2.l2": 72,
        "op3.on": false,
        "op4.on": false,
        "op5.on": false,
        "op6.on": false,
        "masterVol": 0.64
      },
      "channelFx": {
        "chainOrder": "drive,eq,delay,reverb,mod,comp",
        "driveEnabled": true,
        "driveModel": "tar_dist",
        "driveAmount": 0.44,
        "driveTone": 0.58,
        "driveMix": 0.55,
        "eqHighDb": 2.5
      }
    },
    {
      "name": "Cyber Square Bite",
      "category": "Lead",
      "params": {
        "revision": "mk1_12bit",
        "algorithm": 5,
        "feedback": 6,
        "op1.on": true,
        "op1.level": 96,
        "op1.ratio": 1,
        "op1.r1": 99,
        "op1.r4": 78,
        "op2.on": true,
        "op2.level": 82,
        "op2.ratio": 2,
        "op2.r1": 99,
        "op2.r2": 68,
        "op2.l2": 58,
        "op3.on": true,
        "op3.level": 90,
        "op3.ratio": 1,
        "op3.detune": 4,
        "op3.r1": 99,
        "op3.r4": 76,
        "op4.on": true,
        "op4.level": 76,
        "op4.ratio": 3,
        "op4.r1": 99,
        "op4.r2": 62,
        "op4.l2": 48,
        "op5.on": false,
        "op6.on": false,
        "masterVol": 0.64
      },
      "channelFx": {
        "chainOrder": "drive,eq,comp,delay,mod,reverb",
        "driveEnabled": true,
        "driveModel": "ivanez_808",
        "driveAmount": 0.52,
        "driveTone": 0.68,
        "driveMix": 0.62,
        "eqMidDb": 2.0
      }
    },
    {
      "name": "Metal Shredder FM",
      "category": "Lead",
      "params": {
        "revision": "mk1_12bit",
        "algorithm": 1,
        "feedback": 7,
        "op1.on": true,
        "op1.level": 95,
        "op1.ratio": 1,
        "op1.r1": 99,
        "op1.r4": 70,
        "op2.on": true,
        "op2.level": 78,
        "op2.ratio": 1,
        "op2.r1": 99,
        "op2.r2": 54,
        "op2.l2": 62,
        "op3.on": true,
        "op3.level": 94,
        "op3.ratio": 1,
        "op3.detune": -3,
        "op3.r1": 99,
        "op3.r4": 68,
        "op4.on": true,
        "op4.level": 84,
        "op4.ratio": 2,
        "op4.r1": 99,
        "op4.r2": 58,
        "op4.l2": 66,
        "op5.on": true,
        "op5.level": 74,
        "op5.ratio": 3,
        "op5.r1": 99,
        "op5.r2": 66,
        "op5.l2": 44,
        "op6.on": true,
        "op6.level": 86,
        "op6.ratio": 1,
        "op6.r1": 99,
        "op6.r2": 52,
        "op6.l2": 70,
        "masterVol": 0.62
      },
      "channelFx": {
        "chainOrder": "drive,eq,delay,reverb,mod,comp",
        "driveEnabled": true,
        "driveModel": "gross_dsv",
        "driveAmount": 0.62,
        "driveTone": 0.56,
        "driveMix": 0.72,
        "eqMidDb": 3.0,
        "delayEnabled": true,
        "delayModel": "p3_evoplex",
        "delayTimeL": 0.18,
        "delayTimeR": 0.27,
        "delayFeedback": 0.28,
        "delayMix": 0.18
      }
    },
    {
      "name": "Neuro Glitch Lead",
      "category": "Lead",
      "params": {
        "revision": "mk2_16bit",
        "algorithm": 16,
        "feedback": 7,
        "op1.on": true,
        "op1.level": 98,
        "op1.ratio": 1,
        "op1.r1": 99,
        "op1.r4": 74,
        "op2.on": true,
        "op2.level": 82,
        "op2.ratio": 1.41,
        "op2.r1": 99,
        "op2.r2": 72,
        "op2.l2": 48,
        "op3.on": true,
        "op3.level": 78,
        "op3.ratio": 3.5,
        "op3.r1": 99,
        "op3.r2": 66,
        "op3.l2": 42,
        "op4.on": true,
        "op4.level": 72,
        "op4.ratio": 7,
        "op4.r1": 99,
        "op4.r2": 78,
        "op4.l2": 32,
        "op5.on": true,
        "op5.level": 80,
        "op5.ratio": 2,
        "op5.r1": 99,
        "op5.r2": 58,
        "op5.l2": 56,
        "op6.on": true,
        "op6.level": 84,
        "op6.ratio": 0.5,
        "op6.r1": 99,
        "op6.r2": 60,
        "op6.l2": 62,
        "masterVol": 0.62
      },
      "channelFx": {
        "chainOrder": "drive,mod,delay,eq,comp,reverb",
        "driveEnabled": true,
        "driveModel": "west_fold",
        "driveAmount": 0.48,
        "driveTone": 0.62,
        "driveMix": 0.58,
        "delayEnabled": true,
        "delayModel": "duck_2290",
        "delayTimeL": 0.22,
        "delayTimeR": 0.33,
        "delayFeedback": 0.34,
        "delayMix": 0.22
      }
    },
    {
      "name": "Plasma Screamer 6OP",
      "category": "Lead",
      "params": {
        "revision": "mk2_16bit",
        "algorithm": 3,
        "feedback": 7,
        "op1.on": true,
        "op1.level": 94,
        "op1.ratio": 1,
        "op1.detune": -5,
        "op1.r1": 98,
        "op1.r4": 66,
        "op2.on": true,
        "op2.level": 84,
        "op2.ratio": 2,
        "op2.r1": 98,
        "op2.r2": 56,
        "op2.l2": 68,
        "op3.on": true,
        "op3.level": 78,
        "op3.ratio": 4,
        "op3.r1": 99,
        "op3.r2": 68,
        "op3.l2": 46,
        "op4.on": true,
        "op4.level": 94,
        "op4.ratio": 1,
        "op4.detune": 5,
        "op4.r1": 98,
        "op4.r4": 66,
        "op5.on": true,
        "op5.level": 82,
        "op5.ratio": 1.5,
        "op5.r1": 98,
        "op5.r2": 58,
        "op5.l2": 62,
        "op6.on": true,
        "op6.level": 86,
        "op6.ratio": 3,
        "op6.r1": 99,
        "op6.r2": 62,
        "op6.l2": 54,
        "masterVol": 0.62
      },
      "channelFx": {
        "chainOrder": "drive,mod,delay,reverb,eq,comp",
        "driveEnabled": true,
        "driveModel": "tube_amp",
        "driveAmount": 0.56,
        "driveTone": 0.66,
        "driveMix": 0.65,
        "modEnabled": true,
        "modMode": "dimension_v",
        "modDepth": 0.45,
        "modMix": 0.32,
        "reverbEnabled": true,
        "reverbModel": "plate_140",
        "reverbSize": 0.48,
        "reverbMix": 0.2
      }
    },
    {
      "name": "Bit-Fury Mono Lead",
      "category": "Lead",
      "params": {
        "revision": "mk1_12bit",
        "algorithm": 7,
        "feedback": 6,
        "op1.on": true,
        "op1.level": 98,
        "op1.ratio": 1,
        "op1.r1": 99,
        "op1.r4": 82,
        "op2.on": true,
        "op2.level": 88,
        "op2.ratio": 4,
        "op2.r1": 99,
        "op2.r2": 70,
        "op2.l2": 52,
        "op3.on": true,
        "op3.level": 92,
        "op3.ratio": 2,
        "op3.r1": 99,
        "op3.r4": 80,
        "op4.on": true,
        "op4.level": 76,
        "op4.ratio": 1,
        "op4.r1": 99,
        "op5.on": false,
        "op6.on": false,
        "masterVol": 0.63
      },
      "channelFx": {
        "chainOrder": "drive,eq,comp,delay,mod,reverb",
        "driveEnabled": true,
        "driveModel": "bitcrusher",
        "driveAmount": 0.36,
        "driveTone": 0.32,
        "driveMix": 0.64,
        "eqHighDb": 2.0
      }
    },
  ],

  // =========================================================================
  // 9. CARP 2600 (14 presets)
  // =========================================================================
  carp2600: [
    {
      name: 'Screaming 4012 Duo-VCO Lead',
      category: 'Lead',
      params: {
        revision: 'rev1_4012', vco1Coarse: 0, vco1Fine: 0, vco1Wave: 0, vco1LfMode: false,
        vco2Coarse: 0, vco2Fine: 0.14, vco2Wave: 0, vco2Pw: 0.45, vco2Sync: false, vco2FmAmt: 0.0,
        vco3Coarse: -12, vco3Fine: -0.08, vco3Wave: 1, vco3LfMode: false,
        vco1Level: 0.78, vco2Level: 0.75, vco3Level: 0.62, ringModLevel: 0.0, noiseLevel: 0.0,
        cutoff: 0.64, resonance: 0.42, vcfAdsrAmt: 0.58, vcfVco2Fm: 0.0, kbdTrack: 0.85,
        adsrAttack: 0.01, adsrDecay: 0.35, adsrSustain: 0.62, adsrRelease: 0.28,
        arAttack: 0.008, arRelease: 0.32, vcaSource: 'adsr', portamento: 0.14, springMix: 0.24, masterVol: 0.65,
      },
      macros: [{ id: 1, name: 'CHARACTER', value: 0.5, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'carp2600.vcfCutoff', min: 0.30, max: 0.88, depth: 0.35, bipolar: true },
        { source: 'macro1', target: 'carp2600.vcfRes', min: 0.15, max: 0.70, depth: 0.25, bipolar: true },
      ],
    },
    {
      name: 'Spring S&H Droid Bleeps',
      category: 'SFX & Perc',
      params: {
        revision: 'rev1_4012', vco1Coarse: 12, vco1Fine: 0, vco1Wave: 2, vco1LfMode: false,
        vco2Coarse: 19, vco2Fine: 0, vco2Wave: 1, vco2Sync: true, vco2FmAmt: 0.48,
        vco3Coarse: 0, vco3Fine: 0, vco3Wave: 2, vco3LfMode: true,
        shRate: 0.62, shVcoMod: 0.55, shFilterMod: 0.72,
        vco1Level: 0.72, vco2Level: 0.65, vco3Level: 0.0, ringModLevel: 0.35, noiseLevel: 0.08,
        cutoff: 0.52, resonance: 0.72, vcfAdsrAmt: 0.45, kbdTrack: 0.4,
        adsrAttack: 0.004, adsrDecay: 0.22, adsrSustain: 0.3, adsrRelease: 0.25,
        arAttack: 0.005, arRelease: 0.28, vcaSource: 'ar', springMix: 0.38, masterVol: 0.63,
      },
    },
    {
      name: '4012 Fat Analog Bass',
      category: 'Bass',
      params: {
        revision: 'rev1_4012', vco1Coarse: -12, vco1Fine: 0, vco1Wave: 0, vco1LfMode: false,
        vco2Coarse: -12, vco2Fine: 0.08, vco2Wave: 3, vco2Sync: false, vco2FmAmt: 0.0,
        vco3Coarse: -24, vco3Fine: 0, vco3Wave: 1, vco3LfMode: false,
        vco1Level: 0.84, vco2Level: 0.72, vco3Level: 0.58, ringModLevel: 0.0, noiseLevel: 0.0,
        cutoff: 0.28, resonance: 0.34, vcfAdsrAmt: 0.78, kbdTrack: 0.65,
        adsrAttack: 0.002, adsrDecay: 0.28, adsrSustain: 0.16, adsrRelease: 0.18,
        arAttack: 0.002, arRelease: 0.22, vcaSource: 'adsr', portamento: 0.04, springMix: 0.08, masterVol: 0.65,
      },
    },
    {
      name: 'Ring Mod Sci-Fi (4072)',
      category: 'SFX & Perc',
      params: {
        revision: 'rev2_4072', vco1Coarse: 0, vco1Fine: 0, vco1Wave: 0, vco1LfMode: false,
        vco2Coarse: 7, vco2Fine: 0.25, vco2Wave: 1, vco2Sync: false, vco2FmAmt: 0.25,
        vco3Coarse: -12, vco3Fine: 0, vco3Wave: 2, vco3LfMode: true,
        shRate: 0.28, shVcoMod: 0.12, shFilterMod: 0.4,
        vco1Level: 0.3, vco2Level: 0.35, vco3Level: 0.0, ringModLevel: 0.85, noiseLevel: 0.18,
        cutoff: 0.58, resonance: 0.62, vcfAdsrAmt: 0.65, vcfVco2Fm: 0.32, kbdTrack: 0.5,
        adsrAttack: 0.12, adsrDecay: 0.65, adsrSustain: 0.4, adsrRelease: 0.55,
        arAttack: 0.08, arRelease: 0.65, vcaSource: 'adsr', springMix: 0.45, masterVol: 0.63,
      },
    },
    {
      name: 'Funky Pitch-Mod Mono Solo',
      category: 'Lead',
      params: {
        revision: 'rev1_4012', vco1Coarse: 0, vco1Fine: 0.0, vco1Wave: 2,
        vco2Coarse: 0, vco2Fine: 0.08, vco2Wave: 2, vco2Pw: 0.32,
        vco3Coarse: -12, vco3Wave: 1, vco3LfMode: false,
        vco1Level: 0.82, vco2Level: 0.78, vco3Level: 0.45,
        cutoff: 0.46, resonance: 0.48, vcfAdsrAmt: 0.68, kbdTrack: 0.8,
        adsrAttack: 0.005, adsrDecay: 0.28, adsrSustain: 0.52, adsrRelease: 0.22,
        vcaSource: 'adsr', portamento: 0.08, springMix: 0.18, masterVol: 0.65,
      },
    },
    {
      name: 'Snappy AR Acid Bass',
      category: 'Bass',
      params: {
        revision: 'rev2_4072', vco1Coarse: -12, vco1Wave: 0,
        vco2Coarse: -12, vco2Fine: 0.04, vco2Wave: 3,
        vco1Level: 0.88, vco2Level: 0.68, vco3Level: 0.0,
        cutoff: 0.2, resonance: 0.68, vcfAdsrAmt: 0.84, kbdTrack: 0.6,
        adsrAttack: 0.0, adsrDecay: 0.22, adsrSustain: 0.08, adsrRelease: 0.16,
        arAttack: 0.0, arRelease: 0.24, vcaSource: 'ar', springMix: 0.05, masterVol: 0.65,
      },
    },
    {
      name: 'Triple VCO Deep Sub',
      category: 'Bass',
      params: {
        revision: 'rev1_4012', vco1Coarse: -12, vco1Wave: 1,
        vco2Coarse: -12, vco2Fine: 0.1, vco2Wave: 0,
        vco3Coarse: -24, vco3Fine: -0.05, vco3Wave: 2, vco3LfMode: false,
        vco1Level: 0.82, vco2Level: 0.72, vco3Level: 0.7,
        cutoff: 0.24, resonance: 0.26, vcfAdsrAmt: 0.62, kbdTrack: 0.55,
        adsrAttack: 0.0, adsrDecay: 0.34, adsrSustain: 0.25, adsrRelease: 0.2,
        vcaSource: 'adsr', portamento: 0.06, springMix: 0.0, masterVol: 0.67,
      },
    },
    {
      name: 'Hard-Bite 4012 Sync Lead',
      category: 'Lead',
      params: {
        revision: 'rev2_4072', vco1Coarse: 0, vco1Wave: 0,
        vco2Coarse: 7, vco2Wave: 0, vco2Sync: true, vco2FmAmt: 0.52,
        vco1Level: 0.45, vco2Level: 0.92, vco3Level: 0.0,
        cutoff: 0.72, resonance: 0.35, vcfAdsrAmt: 0.45, kbdTrack: 0.9,
        adsrAttack: 0.005, adsrDecay: 0.42, adsrSustain: 0.58, adsrRelease: 0.26,
        vcaSource: 'adsr', portamento: 0.1, springMix: 0.26, masterVol: 0.63,
      },
    },
    {
      name: 'Spring Tank Dark Drone',
      category: 'Pad',
      params: {
        revision: 'rev1_4012', vco1Coarse: -12, vco1Wave: 0,
        vco2Coarse: 0, vco2Fine: 0.18, vco2Wave: 1,
        vco3Coarse: -5, vco3Fine: -0.15, vco3Wave: 2, vco3LfMode: false,
        vco1Level: 0.75, vco2Level: 0.68, vco3Level: 0.62, noiseLevel: 0.12, noiseColor: 'pink',
        cutoff: 0.3, resonance: 0.45, vcfAdsrAmt: 0.38, vcfVco2Fm: 0.12,
        adsrAttack: 0.45, adsrDecay: 0.7, adsrSustain: 0.68, adsrRelease: 0.75,
        arAttack: 0.38, arRelease: 0.78, vcaSource: 'ar', springMix: 0.65, masterVol: 0.63,
      },
    },
    {
      name: 'CARP 4072 Singing Flute',
      category: 'Lead',
      params: {
        revision: 'rev2_4072', vco1Coarse: 0, vco1Wave: 2,
        vco2Coarse: 0, vco2Wave: 1,
        vco1Level: 0.3, vco2Level: 0.85, noiseLevel: 0.08, noiseColor: 'pink',
        cutoff: 0.48, resonance: 0.24, vcfAdsrAmt: 0.28, kbdTrack: 0.8,
        adsrAttack: 0.08, adsrDecay: 0.35, adsrSustain: 0.82, adsrRelease: 0.4,
        vcaSource: 'adsr', springMix: 0.34, masterVol: 0.65,
      },
    },
    {
      name: 'S&H Clockwork Computer',
      category: 'Arp & Seq',
      params: {
        revision: 'rev2_4072', vco1Coarse: 0, vco1Wave: 1,
        vco2Coarse: 12, vco2Wave: 2, vco2Pw: 0.35,
        vco3Coarse: 0, vco3LfMode: true,
        shRate: 0.58, shVcoMod: 0.48, shFilterMod: 0.62,
        vco1Level: 0.75, vco2Level: 0.7, vco3Level: 0.0,
        cutoff: 0.44, resonance: 0.65, vcfAdsrAmt: 0.35,
        arAttack: 0.01, arRelease: 0.45, vcaSource: 'ar', springMix: 0.32, masterVol: 0.63,
      },
    },
    {
      name: 'Detuned Fifths Poly Brass',
      category: 'Brass & Poly',
      params: {
        revision: 'rev1_4012', vco1Coarse: 0, vco1Wave: 0,
        vco2Coarse: 7, vco2Fine: 0.08, vco2Wave: 0,
        vco3Coarse: -12, vco3Wave: 0, vco3LfMode: false,
        vco1Level: 0.8, vco2Level: 0.72, vco3Level: 0.65,
        cutoff: 0.42, resonance: 0.3, vcfAdsrAmt: 0.55,
        adsrAttack: 0.06, adsrDecay: 0.42, adsrSustain: 0.65, adsrRelease: 0.35,
        vcaSource: 'adsr', springMix: 0.25, masterVol: 0.63,
      },
    },
    {
      name: 'Modular Bell Xylophone',
      category: 'Keys & Bells',
      params: {
        revision: 'rev2_4072', vco1Coarse: 12, vco1Wave: 1,
        vco2Coarse: 19, vco2Fine: 0.12, vco2Wave: 1,
        vco1Level: 0.55, vco2Level: 0.45, ringModLevel: 0.62,
        cutoff: 0.58, resonance: 0.4, vcfAdsrAmt: 0.65,
        adsrAttack: 0.0, adsrDecay: 0.32, adsrSustain: 0.02, adsrRelease: 0.35,
        arAttack: 0.0, arRelease: 0.38, vcaSource: 'ar', springMix: 0.36, masterVol: 0.63,
      },
    },
    {
      name: 'Thunder & Ocean Noise Tank',
      category: 'SFX & Perc',
      params: {
        revision: 'rev1_4012', vco1Level: 0.0, vco2Level: 0.0, vco3Level: 0.0,
        noiseColor: 'pink', noiseLevel: 0.95,
        vco3LfMode: true, shRate: 0.22, shFilterMod: 0.42,
        cutoff: 0.28, resonance: 0.52, vcfAdsrAmt: 0.55,
        adsrAttack: 0.35, adsrDecay: 0.78, adsrSustain: 0.25, adsrRelease: 0.8,
        arAttack: 0.3, arRelease: 0.82, vcaSource: 'ar', springMix: 0.75, masterVol: 0.67,
      },
    },
    {
      name: 'Sci-Fi Modular Droid Chirps',
      category: 'SFX & Perc',
      params: {
        revision: 'rev2_4072', vco1Coarse: 12, vco1Wave: 1, vco1LfMode: false,
        vco2Coarse: 24, vco2Wave: 2, vco2Sync: true, vco2FmAmt: 0.62,
        vco3Coarse: 0, vco3Wave: 2, vco3LfMode: true, shRate: 0.74, shVcoMod: 0.68, shFilterMod: 0.58,
        vco1Level: 0.75, vco2Level: 0.65, ringModLevel: 0.45,
        cutoff: 0.56, resonance: 0.78, vcfAdsrAmt: 0.5, kbdTrack: 0.4,
        arAttack: 0.002, arRelease: 0.24, vcaSource: 'ar', springMix: 0.42, masterVol: 0.63,
      },
    },
    {
      name: 'Duophonic Prog Acid Lead',
      category: 'Lead',
      params: {
        revision: 'rev1_4012', vco1Coarse: 0, vco1Wave: 0,
        vco2Coarse: 7, vco2Fine: 0.06, vco2Wave: 0,
        vco3Coarse: -12, vco3Wave: 2, vco3LfMode: false,
        vco1Level: 0.84, vco2Level: 0.78, vco3Level: 0.5,
        cutoff: 0.38, resonance: 0.62, vcfAdsrAmt: 0.72, kbdTrack: 0.85,
        adsrAttack: 0.004, adsrDecay: 0.32, adsrSustain: 0.42, adsrRelease: 0.24,
        vcaSource: 'adsr', portamento: 0.1, springMix: 0.16, masterVol: 0.65,
      },
      modRoutes: [
        { source: 'velocity', target: 'carp2600.cutoff', min: 0.14, max: 0.92, depth: 0.34 },
      ],
    },
    {
      name: 'CARP String Ensemble Warmth',
      category: 'Pad',
      params: {
        revision: 'rev2_4072', vco1Coarse: 0, vco1Wave: 0,
        vco2Coarse: 0, vco2Fine: 0.16, vco2Wave: 0,
        vco3Coarse: -12, vco3Fine: -0.14, vco3Wave: 0, vco3LfMode: false,
        vco1Level: 0.76, vco2Level: 0.76, vco3Level: 0.68,
        cutoff: 0.48, resonance: 0.22, vcfAdsrAmt: 0.4, kbdTrack: 0.7,
        adsrAttack: 0.36, adsrDecay: 0.65, adsrSustain: 0.74, adsrRelease: 0.58,
        vcaSource: 'adsr', springMix: 0.42, masterVol: 0.63,
      },
      modRoutes: [{ source: 'velocity', target: 'carp2600.cutoff', min: 0.2, max: 0.85, depth: 0.24 }],
    },
    {
      name: 'Velocity Pluck CARP 2600',
      category: 'Arp & Seq',
      params: {
        revision: 'rev1_4012', vco1Coarse: 0, vco1Wave: 0,
        vco2Coarse: 12, vco2Fine: 0.05, vco2Wave: 3, vco2Pw: 0.32,
        vco1Level: 0.86, vco2Level: 0.7, vco3Level: 0.0,
        cutoff: 0.22, resonance: 0.54, vcfAdsrAmt: 0.82, kbdTrack: 0.75,
        adsrAttack: 0.001, adsrDecay: 0.2, adsrSustain: 0.06, adsrRelease: 0.18,
        vcaSource: 'adsr', springMix: 0.22, masterVol: 0.65,
      },
      modRoutes: [
        { source: 'velocity', target: 'carp2600.cutoff', min: 0.1, max: 0.9, depth: 0.42 },
        { source: 'velocity', target: 'carp2600.vcfAdsrAmt', min: 0.25, max: 1.0, depth: 0.26 },
      ],
    },
    {
      "name": "Sci-Fi Ring Lead",
      "category": "Lead",
      "params": {
        "vco1Wave": 1,
        "vco2Wave": 1,
        "vco2Coarse": 7,
        "vco1Level": 0.75,
        "vco2Level": 0.65,
        "ringModLevel": 0.45,
        "cutoff": 0.58,
        "resonance": 0.44,
        "vcfAdsrAmt": 0.48,
        "kbdTrack": 0.68,
        "adsrAttack": 0.01,
        "adsrDecay": 0.4,
        "adsrSustain": 0.68,
        "adsrRelease": 0.35,
        "portamento": 0.14,
        "masterVol": 0.64
      },
      "channelFx": {
        "chainOrder": "mod,delay,reverb,drive,eq,comp",
        "modEnabled": true,
        "modMode": "flanger",
        "modRate": 0.26,
        "modDepth": 0.55,
        "modFeedback": 0.45,
        "modMix": 0.4,
        "delayEnabled": true,
        "delayModel": "oil_container",
        "delayTimeL": 0.32,
        "delayTimeR": 0.46,
        "delayFeedback": 0.42,
        "delayMix": 0.28,
        "reverbEnabled": true,
        "reverbModel": "hall_224",
        "reverbSize": 0.66,
        "reverbMix": 0.24
      }
    },
  ],

  // =========================================================================
  // 10. 808 (12 complete kits & patterns)
  // =========================================================================
  d808: [
    {
      name: 'Electro-Funk 808 Classic',
      category: 'Drum Kits',
      params: { revision: 'stock_1980', bpm: 126, swing: 0, bdDecay: 0.65, bdTone: 0.45, sdSnappy: 0.72 },
      drumPattern: {
        bd: grid('x..x..x...x.....'), sd: grid('....x.......x...'), cp: grid('....x.......x...'),
        ch: grid('x.x.x.x.x.x.x.xx'), oh: grid('..x.......x.....'), cb: grid('.x.....x...x..x.'),
      },
    },
    {
      name: 'Miami Bass Boom',
      category: 'Drum Kits',
      params: { revision: 'boom_mod', bpm: 128, swing: 0.04, bdDecay: 0.88, bdTone: 0.35, sdSnappy: 0.68 },
      drumPattern: {
        bd: grid('x.....x..x..x...'), sd: grid('....x.......x...'), ch: grid('xxxxxxxxxxxxxxxx'),
        cp: grid('....x.......x..x'), cb: grid('x..x..x..x..x...'),
      },
    },
    {
      name: 'Minimal Trap Bounce',
      category: 'Drum Kits',
      params: { revision: 'boom_mod', bpm: 140, swing: 0, bdDecay: 0.92, bdTone: 0.28, sdSnappy: 0.8 },
      drumPattern: {
        bd: grid('x......x..x.....'), cp: grid('........x.......'), sd: grid('........x.......'),
        ch: grid('xxxxxxxxxxxxxxxx'), oh: grid('......x.......x.'),
      },
    },
    {
      name: 'Boom Bap Hip-Hop (92 BPM)',
      category: 'Drum Kits',
      params: { revision: 'stock_1980', bpm: 92, swing: 0.16, bdDecay: 0.48, bdTone: 0.4, sdTone: 0.42, sdSnappy: 0.65 },
      drumPattern: {
        bd: grid('x..x....x.x.....'), sd: grid('....x.......x...'), rs: grid('.......x.......x'),
        ch: grid('x.x.x.x.x.x.x.x.'), oh: grid('..............x.'),
      },
    },
    {
      name: 'Acid House 808',
      category: 'Drum Kits',
      params: { revision: 'stock_1980', bpm: 124, swing: 0.06, bdDecay: 0.56, bdTone: 0.5, cpLevel: 0.86 },
      drumPattern: {
        bd: grid('x...x...x...x...'), sd: grid('....x.......x...'), cp: grid('....x.......x...'),
        ch: grid('x.x.x.x.x.x.x.x.'), oh: grid('..x...x...x...x.'), rs: grid('.......x.....x..'),
      },
    },
    {
      name: 'Slow Groove 808 Soul',
      category: 'Drum Kits',
      params: { revision: 'stock_1980', bpm: 96, swing: 0.08, bdDecay: 0.44, bdTone: 0.35, sdSnappy: 0.55, rsClaves: true },
      drumPattern: {
        bd: grid('x..x..x...x..x..'), sd: grid('....x.......x...'), rs: grid('.x..x..x..x...x.'),
        ch: grid('x.x.x.x.x.x.x.x.'), oh: grid('......x.......x.'), cb: grid('x.....x...x.....'),
      },
    },
    {
      name: 'Italo Disco 808',
      category: 'Drum Kits',
      params: { revision: 'stock_1980', bpm: 120, swing: 0, bdDecay: 0.5, bdTone: 0.6, cyDecay: 0.65 },
      drumPattern: {
        bd: grid('x...x...x...x...'), sd: grid('....x.......x...'), cp: grid('....x.......x..x'),
        oh: grid('..x...x...x...x.'), ch: grid('x.x.x.x.x.x.x.x.'), cy: grid('x...............'),
      },
    },
    {
      name: 'Detroit Electro Breaks',
      category: 'Drum Kits',
      params: { revision: 'stock_1980', bpm: 132, swing: 0.05, bdDecay: 0.62, bdTone: 0.55, sdSnappy: 0.82 },
      drumPattern: {
        bd: grid('x.....x...x.....'), sd: grid('....x.......x...'), cp: grid('....x..x....x...'),
        ch: grid('x.xxx.x.x.xxx.x.'), oh: grid('..x.......x...x.'), cb: grid('x..x..x..x..x.x.'),
      },
    },
    {
      name: 'Latin Conga & Tom Groove',
      category: 'Drum Kits',
      params: { revision: 'stock_1980', bpm: 116, swing: 0.1, ltConga: true, mtConga: true, htConga: true, rsClaves: true },
      drumPattern: {
        bd: grid('x.....x.x.....x.'), rs: grid('x..x..x...x.x...'),
        ht: grid('..x...x...x...x.'), mt: grid('....x.......x...'), lt: grid('.......x.......x'),
        ch: grid('x.x.x.x.x.x.x.x.'),
      },
    },
    {
      name: 'Sub-Zero Halftime',
      category: 'Drum Kits',
      params: { revision: 'boom_mod', bpm: 140, swing: 0.04, bdDecay: 0.95, bdTone: 0.22, sdSnappy: 0.78 },
      drumPattern: {
        bd: grid('x.........x.....'), sd: grid('........x.......'), cp: grid('........x.......'),
        ch: grid('x.x.x.xxx.x.x.xx'), oh: grid('..x...........x.'),
      },
    },
    {
      name: 'Funky Cowbell Workout',
      category: 'Drum Kits',
      params: { revision: 'stock_1980', bpm: 112, swing: 0.14, bdDecay: 0.46, cbLevel: 0.9 },
      drumPattern: {
        bd: grid('x..x..x...x.....'), sd: grid('....x..x....x..x'),
        cb: grid('x.xx.xx.x.xx.xx.'), ch: grid('x.x.x.x.x.x.x.x.'), oh: grid('......x.......x.'),
      },
    },
    {
      name: 'Techno 808 Driving Beat',
      category: 'Drum Kits',
      params: { revision: 'boom_mod', bpm: 135, swing: 0, bdDecay: 0.7, bdTone: 0.62, htConga: false },
      drumPattern: {
        bd: grid('x...x...x...x...'), cp: grid('....x.......x...'),
        ch: grid('..x...x...x...x.'), oh: grid('..............x.'), ht: grid('..x..x....x..x..'),
      },
    },
    {
      name: 'Synth Pop 808 Cowbell',
      category: 'Drum Kits',
      params: { revision: 'stock_1980', bpm: 118, shuffle: 0.04, bdDecay: 0.5, bdTone: 0.48, cbLevel: 0.88 },
      drumPattern: {
        bd: grid('x...x...x...x...'), sd: grid('....x.......x...'),
        cb: grid('x..x..x.x..x..x.'), ch: grid('x.x.x.x.x.x.x.x.'), oh: grid('..............x.'),
      },
    },
    {
      name: 'UK Acid Rave 808',
      category: 'Drum Kits',
      params: { revision: 'boom_mod', bpm: 134, shuffle: 0.0, bdDecay: 0.68, bdTone: 0.52, cpLevel: 0.9 },
      drumPattern: {
        bd: grid('x...x...x...x...'), cp: grid('....x.......x...'), rs: grid('..x....x..x....x'),
        ch: grid('xxxxxxxxxxxxxxxx'), oh: grid('..x...x...x...x.'), cy: grid('x...............'),
      },
    },
    {
      name: 'G-Funk Laid Back 808 (94 BPM)',
      category: 'Drum Kits',
      params: { revision: 'boom_mod', bpm: 94, shuffle: 0.14, bdDecay: 0.78, bdTone: 0.34, sdSnappy: 0.7 },
      drumPattern: {
        bd: grid('x..x......x..x..'), sd: grid('....x.......x...'), cp: grid('....x.......x...'),
        ch: grid('x.x.x.x.x.x.x.x.'), oh: grid('..............x.'),
      },
    },
    {
      name: 'Techno Sub-Kick Rolling 808',
      category: 'Drum Kits',
      params: { revision: 'boom_mod', bpm: 136, shuffle: 0.0, bdDecay: 0.84, bdTone: 0.38, sdSnappy: 0.75 },
      drumPattern: {
        bd: grid('x..x..x.x..x..x.'), cp: grid('....x.......x...'),
        ch: grid('..x...x...x...x.'), oh: grid('........x.......'), rs: grid('x..x..x.....x...'),
      },
    },
  ],

  // =========================================================================
  // 11. 909 (12 complete kits & patterns)
  // =========================================================================
  d909: [
    {
      name: 'Chicago House 909',
      category: 'Drum Kits',
      params: { revision: 'stock_1983', bpm: 124, shuffle: 0.14, bdDecay: 0.52, bdAttack: 0.6 },
      drumPattern: {
        bd: grid('x...x...x...x...'), sd: grid('....x.......x...'), cp: grid('....x.......x...'),
        oh: grid('..x...x...x...x.'), ch: grid('xx.xxx.xxx.xxx.x'), rs: grid('.......x......x.'),
      },
    },
    {
      name: 'Berlin Warehouse Techno',
      category: 'Drum Kits',
      params: { revision: 'techno_clip', bpm: 138, shuffle: 0.0, bdDecay: 0.72, bdAttack: 0.78, chDecay: 0.25 },
      drumPattern: {
        bd: grid('x...x...x...x...'), ch: grid('..x...x...x...x.'), oh: grid('..............x.'),
        rd: grid('x.x.x.x.x.x.x.x.'), cp: grid('....x.......x...'), lt: grid('...x..x....x...x'),
      },
    },
    {
      name: '90s Rave Break',
      category: 'Drum Kits',
      params: { revision: 'stock_1983', bpm: 136, shuffle: 0.06, bdDecay: 0.55, sdSnappy: 0.85 },
      drumPattern: {
        bd: grid('x.....x...x.....'), sd: grid('....x..x.x..x...'), cr: grid('x...............'),
        ch: grid('x.x.x.x.x.x.x.x.'), oh: grid('..............x.'),
      },
    },
    {
      name: 'French Filter House',
      category: 'Drum Kits',
      params: { revision: 'stock_1983', bpm: 122, shuffle: 0.12, bdDecay: 0.46, bdAttack: 0.65, cpLevel: 0.85 },
      drumPattern: {
        bd: grid('x...x...x...x...'), cp: grid('....x.......x...'), sd: grid('....x.......x..x'),
        oh: grid('..x...x...x...x.'), ch: grid('xxxxxxxxxxxxxxxx'),
      },
    },
    {
      name: 'Detroit Hi-Tech Soul',
      category: 'Drum Kits',
      params: { revision: 'stock_1983', bpm: 128, shuffle: 0.08, bdDecay: 0.58, rdTune: 0.62, chDecay: 0.28 },
      drumPattern: {
        bd: grid('x...x...x...x...'), sd: grid('....x.......x...'), rs: grid('..x....x..x....x'),
        rd: grid('xx.xxx.xxx.xxx.x'), oh: grid('..x...x...x...x.'),
      },
    },
    {
      name: 'UK Garage 2-Step Shuffle',
      category: 'Drum Kits',
      params: { revision: 'stock_1983', bpm: 132, shuffle: 0.24, bdDecay: 0.5, sdSnappy: 0.8 },
      drumPattern: {
        bd: grid('x.........x.....'), sd: grid('....x.......x...'), rs: grid('.......x..x...x.'),
        ch: grid('..x...x...x...x.'), oh: grid('..............x.'),
      },
    },
    {
      name: 'Hard Acid Techno 142',
      category: 'Drum Kits',
      params: { revision: 'techno_clip', bpm: 142, shuffle: 0, bdDecay: 0.78, bdAttack: 0.88, bdTune: 0.4 },
      drumPattern: {
        bd: grid('x...x...x...x...'), cp: grid('....x.......x...'), sd: grid('....x..x....x.x.'),
        ch: grid('xxxxxxxxxxxxxxxx'), oh: grid('..x...x...x...x.'), cr: grid('x...............'),
      },
    },
    {
      name: 'Trance Euphoric 909',
      category: 'Drum Kits',
      params: { revision: 'stock_1983', bpm: 138, shuffle: 0, bdDecay: 0.48, bdAttack: 0.7, crDecay: 0.6 } as Record<string, number | string | boolean>,
      drumPattern: {
        bd: grid('x...x...x...x...'), cp: grid('....x.......x...'), oh: grid('..x...x...x...x.'),
        ch: grid('x.xxx.xxx.xxx.xx'), cr: grid('x...............'),
      },
    },
    {
      name: 'Minimal Jackin 909',
      category: 'Drum Kits',
      params: { revision: 'stock_1983', bpm: 126, shuffle: 0.16, bdDecay: 0.44, chDecay: 0.18 },
      drumPattern: {
        bd: grid('x...x...x...x...'), rs: grid('..x...x...x...x.'), cp: grid('....x.......x...'),
        ch: grid('x.x.x.x.x.x.x.x.'),
      },
    },
    {
      name: 'Tribal Tom Hardgroove',
      category: 'Drum Kits',
      params: { revision: 'techno_clip', bpm: 136, shuffle: 0.06, bdDecay: 0.6, ltDecay: 0.5, mtDecay: 0.48, htDecay: 0.42 },
      drumPattern: {
        bd: grid('x...x...x...x...'), lt: grid('..x....x..x.....'), mt: grid('....x.......x.x.'),
        ht: grid('......x......x..'), ch: grid('..x...x...x...x.'), rd: grid('x.x.x.x.x.x.x.x.'),
      },
    },
    {
      name: '90s Hip-House Crossover',
      category: 'Drum Kits',
      params: { revision: 'stock_1983', bpm: 118, shuffle: 0.1, bdDecay: 0.52, sdTone: 0.6 },
      drumPattern: {
        bd: grid('x...x..xx...x...'), sd: grid('....x.......x...'), cp: grid('....x.......x...'),
        ch: grid('x.x.x.x.x.x.x.x.'), oh: grid('..x.......x.....'),
      },
    },
    {
      name: 'Eurodance Piano Beat',
      category: 'Drum Kits',
      params: { revision: 'stock_1983', bpm: 134, shuffle: 0, bdDecay: 0.45, bdAttack: 0.72 },
      drumPattern: {
        bd: grid('x...x...x...x...'), sd: grid('....x.......x...'), cp: grid('....x.......x...'),
        oh: grid('..x...x...x...x.'), ch: grid('x.x.x.x.x.x.x.x.'), rd: grid('x.x.x.x.x.x.x.x.'),
      },
    },
    {
      name: 'Acid 909 Rim & Ride',
      category: 'Drum Kits',
      params: { revision: 'stock_1983', bpm: 130, shuffle: 0.06, bdDecay: 0.56, bdAttack: 0.68, chDecay: 0.22 },
      drumPattern: {
        bd: grid('x...x...x...x...'), cp: grid('....x.......x...'), rs: grid('..x..x....x..x..'),
        oh: grid('..x...x...x...x.'), rd: grid('x.x.x.x.x.x.x.x.'),
      },
    },
    {
      name: 'Ibiza Progressive 909',
      category: 'Drum Kits',
      params: { revision: 'stock_1983', bpm: 132, shuffle: 0.04, bdDecay: 0.5, bdAttack: 0.65, chDecay: 0.24 },
      drumPattern: {
        bd: grid('x...x...x...x...'), sd: grid('....x.......x...'), cp: grid('....x.......x...'),
        ch: grid('xx.xxx.xxx.xxx.x'), oh: grid('..x...x...x...x.'), cr: grid('x...............'),
      },
    },
    {
      name: 'Broken Techno Industrial',
      category: 'Drum Kits',
      params: { revision: 'techno_clip', bpm: 140, shuffle: 0.08, bdDecay: 0.74, bdAttack: 0.86, sdSnappy: 0.85 },
      drumPattern: {
        bd: grid('x..x..x...x..x..'), sd: grid('....x..x....x...'), cp: grid('........x......x'),
        ch: grid('x.x.x.x.x.x.x.x.'), oh: grid('..x.......x.....'), rd: grid('x...x...x...x...'),
      },
    },
    {
      name: 'Classic Jungle Break 909',
      category: 'Drum Kits',
      params: { revision: 'stock_1983', bpm: 162, shuffle: 0.06, bdDecay: 0.42, sdSnappy: 0.88, chDecay: 0.16 },
      drumPattern: {
        bd: grid('x..x......x.x...'), sd: grid('....x..x.x..x..x'),
        ch: grid('x.x.x.x.x.x.x.x.'), oh: grid('..............x.'), cr: grid('x...............'),
      },
    },
  ],

  // =========================================================================
  // 12. LeanDrum LM-V (12 complete kits & patterns)
  // =========================================================================
  leandrum: [
    {
      name: '80s Minneapolis Pop Groove',
      category: 'Drum Kits',
      params: { revision: 'lmv_35khz', bpm: 114, shuffle: 0.14, tuneBass: 0.0, tuneSnare: -0.05 },
      drumPattern: {
        bd: grid('x.....x.x.x.....'), sd: grid('....x.......x...'), cp: grid('....x.......x...'),
        ch: grid('x.x.x.x.x.x.x.x.'), tam: grid('.x.x.x.x.x.x.x.x'), cab: grid('xxxxxxxxxxxxxxxx'),
      },
    },
    {
      name: 'LM-V1 28kHz Crunch Funk',
      category: 'Drum Kits',
      params: { revision: 'lmv1_28khz', bpm: 108, shuffle: 0.2, tuneBass: -0.15, tuneSnare: 0.12 },
      drumPattern: {
        bd: grid('x..x..x...x.....'), sd: grid('....x.......x..x'), ss: grid('..x....x........'),
        ch: grid('x.x.x.x.x.x.x...'), oh: grid('..............x.'), cb: grid('x...x...x...x...'),
      },
    },
    {
      name: 'New Wave Tom Fill',
      category: 'Drum Kits',
      params: { revision: 'lmv_35khz', bpm: 122, shuffle: 0.04, tuneTom: 0.08 },
      drumPattern: {
        bd: grid('x...x...x...x...'), sd: grid('....x.......x...'),
        ht: grid('............xx..'), mt: grid('..............x.'), lt: grid('...............x'),
        ch: grid('x.x.x.x.x.x.....'), cr: grid('x...............'),
      },
    },
    {
      name: '80s Neon Synthwave Kit',
      category: 'Drum Kits',
      params: { revision: 'lmv_35khz', bpm: 116, shuffle: 0.0, tuneBass: -0.08, tuneSnare: -0.18 },
      drumPattern: {
        bd: grid('x...x...x...x...'), sd: grid('....x.......x...'), cp: grid('....x.......x...'),
        ch: grid('xxxxxxxxxxxxxxxx'), oh: grid('..x.......x.....'), tam: grid('....x.......x...'),
      },
    },
    {
      name: '80s Tight Studio Dance Funk',
      category: 'Drum Kits',
      params: { revision: 'lmv1_28khz', bpm: 118, shuffle: 0.08, tuneBass: 0.05, tuneSnare: 0.05 },
      drumPattern: {
        bd: grid('x...x...x...x...'), sd: grid('....x.......x...'), cp: grid('....x.......x...'),
        ch: grid('x.x.x.x.x.x.x.x.'), cab: grid('xxxxxxxxxxxxxxxx'),
      },
    },
    {
      name: 'Electro Boogie 112',
      category: 'Drum Kits',
      params: { revision: 'lmv_35khz', bpm: 112, shuffle: 0.16, tuneBass: -0.1, tuneSnare: 0.08 },
      drumPattern: {
        bd: grid('x..x..x...x..x..'), sd: grid('....x.......x...'), cp: grid('....x.......x..x'),
        cb: grid('x...x..x..x.....'), ch: grid('x.x.x.x.x.x.x.x.'),
      },
    },
    {
      name: '80s Halftime Power Ballad',
      category: 'Drum Kits',
      params: { revision: 'lmv_35khz', bpm: 84, shuffle: 0.04, tuneSnare: -0.22, tuneTom: -0.15 },
      drumPattern: {
        bd: grid('x..x......x.....'), sd: grid('........x.......'),
        ht: grid('............x...'), mt: grid('.............x..'), lt: grid('..............x.'),
        ch: grid('x.x.x.x.x.x.x.x.'), cr: grid('x...............'),
      },
    },
    {
      name: 'Italo Synth Pop LeanDrum',
      category: 'Drum Kits',
      params: { revision: 'lmv_35khz', bpm: 124, shuffle: 0.0, tuneBass: 0.0, tuneSnare: 0.0 },
      drumPattern: {
        bd: grid('x...x...x...x...'), sd: grid('....x.......x...'),
        oh: grid('..x...x...x...x.'), ch: grid('x.x.x.x.x.x.x.x.'), tam: grid('x.x.x.x.x.x.x.x.'),
      },
    },
    {
      name: 'Darkwave Industrial LeanDrum',
      category: 'Drum Kits',
      params: { revision: 'lmv1_28khz', bpm: 126, shuffle: 0.0, tuneBass: -0.25, tuneSnare: -0.25, tuneTom: -0.22 },
      drumPattern: {
        bd: grid('x..x..x...x.....'), sd: grid('....x.......x...'), cp: grid('....x.......x...'),
        ss: grid('..x.......x.....'), ch: grid('x.x.x.x.x.x.x.x.'),
      },
    },
    {
      name: 'Latin Conga & Cabasa LeanDrum',
      category: 'Drum Kits',
      params: { revision: 'lmv_35khz', bpm: 110, shuffle: 0.12, tuneConga: 0.05 },
      drumPattern: {
        bd: grid('x.....x.x.....x.'), ss: grid('..x....x..x...x.'),
        lc: grid('....x.......x...'), hc: grid('.x....x..x....x.'), cab: grid('xxxxxxxxxxxxxxxx'),
      },
    },
    {
      name: 'High-Tuning Funk Jam',
      category: 'Drum Kits',
      params: { revision: 'lmv1_28khz', bpm: 114, shuffle: 0.18, tuneBass: 0.15, tuneSnare: 0.22, tuneTom: 0.18 },
      drumPattern: {
        bd: grid('x..x....x.x.....'), sd: grid('....x..x....x...'),
        ht: grid('..x...........x.'), lt: grid('.......x.......x'), tam: grid('x.x.x.x.x.x.x.x.'),
      },
    },
    {
      name: 'AOR Studio Radio Beat',
      category: 'Drum Kits',
      params: { revision: 'lmv_35khz', bpm: 120, shuffle: 0.06, hiHatDecay: 0.45 },
      drumPattern: {
        bd: grid('x...x..x..x.....'), sd: grid('....x.......x...'),
        ch: grid('x.x.x.x.x.x.x.x.'), oh: grid('..............x.'), rd: grid('x.x.x.x.x.x.x.x.'),
      },
    },
    {
      name: 'Punchy 100 BPM Pop Groove',
      category: 'Drum Kits',
      params: { revision: 'lmv_35khz', bpm: 100, shuffle: 0.08, tuneBass: -0.06, tuneSnare: -0.14, hiHatDecay: 0.52 },
      drumPattern: {
        bd: grid('x..x......x..x..'), sd: grid('....x.......x...'),
        ch: grid('x.x.x.x.x.x.x.x.'), oh: grid('..............x.'), tam: grid('.x..x..x..x..x..'),
      },
    },
    {
      name: 'Minneapolis Synth Funk',
      category: 'Drum Kits',
      params: { revision: 'lmv1_28khz', bpm: 116, shuffle: 0.14, tuneBass: 0.04, tuneSnare: 0.1, hiHatDecay: 0.42 },
      drumPattern: {
        bd: grid('x..x..x...x..x..'), sd: grid('....x.......x...'), cp: grid('....x..x....x...'),
        ss: grid('.......x........'), cb: grid('x...x..x..x...x.'), ch: grid('x.x.x.x.x.x.x.x.'),
      },
    },
    {
      name: 'Hi-NRG 128 LeanDrum Disco',
      category: 'Drum Kits',
      params: { revision: 'lmv_35khz', bpm: 128, shuffle: 0.0, tuneBass: 0.0, tuneSnare: 0.04, hiHatDecay: 0.64 },
      drumPattern: {
        bd: grid('x...x...x...x...'), sd: grid('....x.......x...'), cp: grid('....x.......x..x'),
        ch: grid('x.xxx.xxx.xxx.xx'), oh: grid('..x...x...x...x.'), tam: grid('x.x.x.x.x.x.x.x.'),
      },
    },
    {
      name: 'Iron Thrash Assault (4-Bar)',
      category: 'Drum Kits',
      params: {
        revision: 'lmv_35khz', bpm: 156, shuffle: 0.0,
        tuneBass: -0.18, tuneSnare: 0.14, tuneTom: -0.12, hiHatDecay: 0.48,
      },
      drumPattern: {
        bd: grid('xxx.xxx.xxx.xxx.'), sd: grid('....x.......x...'),
        ch: grid('x.x.x.x.x.x.x.x.'), cr: grid('x...............'),
      },
      drumAccents: grid('x...x...x...x...'),
      patternChainEnabled: true,
      patternRepeatCounts: [1, 1, 1, 1],
      patternSlots: [
        {
          label: 'A',
          populated: true,
          drumPattern: {
            bd: grid('xxx.xxx.xxx.xxx.'), sd: grid('....x.......x...'),
            ch: grid('x.x.x.x.x.x.x.x.'), cr: grid('x...............'),
          },
          drumAccents: grid('x...x...x...x...'),
        },
        {
          label: 'B',
          populated: true,
          drumPattern: {
            bd: grid('xxxxxxxxxxxxxxxx'), sd: grid('....x.......x...'),
            oh: grid('x.x.x.x.x.x.x.x.'), cr: grid('x.......x.......'),
          },
          drumAccents: grid('x...x...x...x...'),
        },
        {
          label: 'C',
          populated: true,
          drumPattern: {
            bd: grid('x..xx...x..x.x..'), sd: grid('........x.......'),
            cr: grid('x...x...x...x...'), oh: grid('..x...x...x...x.'),
          },
          drumAccents: grid('x.......x.......'),
        },
        {
          label: 'D',
          populated: true,
          drumPattern: {
            bd: grid('xxxxxxxxx..x....'), sd: grid('.x.x.x.x........'),
            ht: grid('..........xx....'), mt: grid('............xx..'), lt: grid('..............xx'),
            cr: grid('x.......x.......'),
          },
          drumAccents: grid('x.x.x.x.x.x.x.x.'),
        },
      ],
      channelFx: {
        driveEnabled: true, driveMode: 'tape', driveAmount: 0.34,
        eqEnabled: true, eqLow: 3.2, eqMid: -2.0, eqHigh: 3.6,
        compEnabled: true, compThreshold: -14, compRatio: 4.5, compAttack: 0.008, compRelease: 0.09,
      },
    },
  ],

  // =========================================================================
  // 13. X-Panda (18 Matrix Modulation, Tracking Gen & 15-Mode Pole-Mix Presets)
  // =========================================================================
  xpanda: [
    {
      name: 'X-Panda Lush Brass LP4',
      category: 'Brass & Poly',
      params: {
        revision: 'xpanda_1984', polyMode: 'poly', panSpread: 0.78,
        vco1Pitch: 0, vco1Tri: true, vco1Saw: true, vco1Pulse: false, vco1Level: 0.76,
        vco2Pitch: 0, vco2Fine: 0.14, vco2Saw: true, vco2Pulse: false, vco2Level: 0.74,
        fmAmt: 0.0, filterMode: 'lp4', cutoff: 0.36, resonance: 0.32, fltEnvAmt: 0.62, kbdTrack: 0.7,
        env1Attack: 0.038, env1Decay: 0.46, env1Sustain: 0.45, env1Release: 0.38,
        env2Attack: 0.022, env2Decay: 0.35, env2Sustain: 0.86, env2Release: 0.36,
        trkSrc: 'kbd', trkShape: 's_curve', trkDepth: 0.55, ramp2Time: 0.48,
        mod1Src: 'lfo1', mod1Dst: 'vco12Pitch', mod1Amt: 0.04,
        mod4Src: 'vel', mod4Dst: 'cutoff', mod4Amt: 0.35,
        mod7Src: 'trk', mod7Dst: 'fltEnvAmt', mod7Amt: 0.22,
        masterVol: 0.65,
      },
      macros: [{ id: 1, name: 'CHARACTER', value: 0.5, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'xpanda.cutoff', min: 0.30, max: 0.88, depth: 0.34, bipolar: true },
        { source: 'macro1', target: 'xpanda.resonance', min: 0.12, max: 0.62, depth: 0.24, bipolar: true },
      ],
    },
    {
      name: 'Pole-Mix Phaser Vocal Choir',
      category: 'Pad',
      params: {
        revision: 'vatrix12_mod', polyMode: 'poly', panSpread: 0.88,
        vco1Pitch: 0, vco1Tri: false, vco1Saw: true, vco1Pulse: true, vco1Pw: 0.42, vco1Level: 0.74,
        vco2Pitch: -12, vco2Fine: 0.16, vco2Saw: true, vco2Tri: true, vco2Level: 0.68,
        filterMode: 'ph3_lp1', cutoff: 0.44, resonance: 0.68, fltEnvAmt: 0.32, kbdTrack: 0.65,
        env1Attack: 0.42, env1Decay: 0.68, env1Sustain: 0.62, env1Release: 0.65,
        env2Attack: 0.38, env2Decay: 0.55, env2Sustain: 0.88, env2Release: 0.7,
        lfo1Rate: 0.22, lfo1Shape: 'sine', lfo2Rate: 0.34, lfo2Shape: 'tri',
        trkSrc: 'kbd', trkShape: 'bell', trkDepth: 0.68,
        mod1Src: 'lfo1', mod1Dst: 'cutoff', mod1Amt: 0.42,
        mod2Src: 'lfo2', mod2Dst: 'vco1Pw', mod2Amt: 0.42,
        mod3Src: 'env3', mod3Dst: 'resonance', mod3Amt: 0.24,
        mod7Src: 'trk', mod7Dst: 'cutoff', mod7Amt: 0.26,
        masterVol: 0.64,
      },
    },
    {
      name: 'Linear FM Crystal Bells',
      category: 'Keys & Bells',
      params: {
        revision: 'xpanda_1984', polyMode: 'poly', panSpread: 0.68,
        vco1Pitch: 0, vco1Tri: true, vco1Saw: false, vco1Pulse: false, vco1Level: 0.9,
        vco2Pitch: 19, vco2Fine: 0.02, vco2Tri: true, vco2Saw: false, vco2Level: 0.18,
        fmAmt: 0.28, fmDest: 'vco1',
        filterMode: 'lp2', cutoff: 0.72, resonance: 0.22, fltEnvAmt: 0.4,
        env1Attack: 0.002, env1Decay: 0.52, env1Sustain: 0.15, env1Release: 0.58,
        env2Attack: 0.001, env2Decay: 0.62, env2Sustain: 0.12, env2Release: 0.65,
        env3Delay: 0.0, env3Attack: 0.001, env3Decay: 0.34, env3Sustain: 0.04, env3Release: 0.4,
        mod2Src: 'env3', mod2Dst: 'fmAmt', mod2Amt: 0.68,
        mod4Src: 'vel', mod4Dst: 'fmAmt', mod4Amt: 0.32,
        mod8Src: 'vel', mod8Dst: 'vco2Lvl', mod8Amt: 0.28,
        masterVol: 0.66,
      },
    },
    {
      name: 'BP4 Resonance Pluck Harp',
      category: 'Keys & Bells',
      params: {
        revision: 'xpanda_1984', polyMode: 'poly', panSpread: 0.62,
        vco1Pitch: 0, vco1Tri: false, vco1Saw: true, vco1Pulse: true, vco1Pw: 0.25, vco1Level: 0.82,
        vco2Pitch: 12, vco2Fine: 0.08, vco2Saw: false, vco2Tri: true, vco2Level: 0.55,
        filterMode: 'bp4', cutoff: 0.38, resonance: 0.66, fltEnvAmt: 0.65, kbdTrack: 0.85,
        env1Attack: 0.002, env1Decay: 0.28, env1Sustain: 0.08, env1Release: 0.3,
        env2Attack: 0.002, env2Decay: 0.38, env2Sustain: 0.14, env2Release: 0.36,
        mod4Src: 'vel', mod4Dst: 'cutoff', mod4Amt: 0.38,
        masterVol: 0.66,
      },
    },
    {
      name: 'Allpass Alien Formant Sweep',
      category: 'SFX & Perc',
      params: {
        revision: 'vatrix12_mod', polyMode: 'poly', panSpread: 0.92,
        vco1Pitch: -12, vco1Saw: true, vco1Pulse: true, vco1Level: 0.78,
        vco2Pitch: -12, vco2Fine: 0.24, vco2Saw: true, vco2Level: 0.72,
        fmAmt: 0.18, fmDest: 'vcf',
        filterMode: 'ap3', cutoff: 0.42, resonance: 0.76, fltEnvAmt: -0.45,
        env1Attack: 0.24, env1Decay: 0.64, env1Sustain: 0.55, env1Release: 0.58,
        env2Attack: 0.12, env2Decay: 0.48, env2Sustain: 0.82, env2Release: 0.55,
        lfo3Rate: 0.56, lfo3Shape: 'sh', rampTime: 0.58, ramp2Time: 0.82,
        mod1Src: 'lfo3', mod1Dst: 'cutoff', mod1Amt: 0.42,
        mod6Src: 'ramp', mod6Dst: 'pan', mod6Amt: 0.72,
        mod8Src: 'ramp2', mod8Dst: 'resonance', mod8Amt: 0.35,
        masterVol: 0.63,
      },
    },
    {
      name: 'OV LP3 Creamy Sync Lead',
      category: 'Lead',
      params: {
        revision: 'xpanda_1984', polyMode: 'unison', unisonDetune: 0.32, panSpread: 0.45, lagRate: 0.14, lagSrc: 'kbd',
        vco1Pitch: 0, vco1Tri: true, vco1Saw: true, vco1Level: 0.82,
        vco2Pitch: 0, vco2Fine: 0.1, vco2Saw: true, vco2Sync: true, vco2Level: 0.76,
        filterMode: 'lp3', cutoff: 0.52, resonance: 0.44, fltEnvAmt: 0.48, kbdTrack: 0.8,
        env1Attack: 0.008, env1Decay: 0.34, env1Sustain: 0.54, env1Release: 0.26,
        env2Attack: 0.005, env2Decay: 0.3, env2Sustain: 0.88, env2Release: 0.25,
        mod6Src: 'ramp', mod6Dst: 'vco2Pitch', mod6Amt: 0.32,
        mod5Src: 'wheel', mod5Dst: 'vco12Pitch', mod5Amt: 0.18,
        mod7Src: 'lag', mod7Dst: 'cutoff', mod7Amt: 0.24,
        masterVol: 0.64,
      },
    },
    {
      name: 'Notch + LP1 Talking String',
      category: 'Pad',
      params: {
        revision: 'vatrix12_mod', polyMode: 'poly', panSpread: 0.85,
        vco1Pitch: 0, vco1Saw: true, vco1Pulse: true, vco1Pw: 0.35, vco1Level: 0.76,
        vco2Pitch: 12, vco2Fine: -0.15, vco2Saw: true, vco2Level: 0.65,
        filterMode: 'notch_lp1', cutoff: 0.48, resonance: 0.62, fltEnvAmt: 0.36,
        env1Attack: 0.32, env1Decay: 0.6, env1Sustain: 0.66, env1Release: 0.68,
        env2Attack: 0.28, env2Decay: 0.5, env2Sustain: 0.9, env2Release: 0.72,
        lfo1Rate: 0.24, lfo1Shape: 'tri', lfo2Rate: 0.38, lfo2Shape: 'sine',
        mod1Src: 'lfo1', mod1Dst: 'cutoff', mod1Amt: 0.36,
        mod3Src: 'lfo2', mod3Dst: 'vco1Pw', mod3Amt: 0.38,
        masterVol: 0.65,
      },
    },
    {
      name: 'Punchy Matrix Funk Bass',
      category: 'Bass',
      params: {
        revision: 'xpanda_1984', polyMode: 'unison', unisonDetune: 0.18, panSpread: 0.15,
        vco1Pitch: -12, vco1Saw: true, vco1Pulse: true, vco1Pw: 0.3, vco1Level: 0.86,
        vco2Pitch: -24, vco2Fine: 0.06, vco2Tri: true, vco2Saw: true, vco2Level: 0.75,
        filterMode: 'lp4', cutoff: 0.2, resonance: 0.46, fltEnvAmt: 0.76, kbdTrack: 0.6,
        env1Attack: 0.001, env1Decay: 0.22, env1Sustain: 0.14, env1Release: 0.18,
        env2Attack: 0.001, env2Decay: 0.28, env2Sustain: 0.56, env2Release: 0.18,
        trkSrc: 'vel', trkShape: 'exp', trkDepth: 0.75,
        mod4Src: 'vel', mod4Dst: 'cutoff', mod4Amt: 0.38,
        mod7Src: 'trk', mod7Dst: 'fltEnvAmt', mod7Amt: 0.32,
        masterVol: 0.66,
      },
    },
    {
      name: 'Delayed ENV3 Evolving Pad',
      category: 'Pad',
      params: {
        revision: 'vatrix12_mod', polyMode: 'poly', panSpread: 0.95,
        vco1Pitch: 0, vco1Tri: true, vco1Pulse: true, vco1Pw: 0.5, vco1Level: 0.75,
        vco2Pitch: 7, vco2Fine: 0.1, vco2Saw: true, vco2Level: 0.68,
        fmAmt: 0.08, fmDest: 'vcf',
        filterMode: 'hp2_lp1', cutoff: 0.42, resonance: 0.56, fltEnvAmt: 0.38,
        env1Attack: 0.45, env1Decay: 0.72, env1Sustain: 0.65, env1Release: 0.78,
        env2Attack: 0.35, env2Decay: 0.6, env2Sustain: 0.88, env2Release: 0.8,
        env3Delay: 0.48, env3Attack: 0.55, env3Decay: 0.7, env3Sustain: 0.75, env3Release: 0.7,
        ramp2Time: 0.78,
        mod2Src: 'env3', mod2Dst: 'vco2Pitch', mod2Amt: 0.015,
        mod3Src: 'env3', mod3Dst: 'fmAmt', mod3Amt: 0.48,
        mod1Src: 'lfo1', mod1Dst: 'pan', mod1Amt: 0.55,
        mod8Src: 'ramp2', mod8Dst: 'vco2Lvl', mod8Amt: 0.45,
        masterVol: 0.64,
      },
    },
    {
      name: 'HP3_LP1 Glassy Formant',
      category: 'Keys & Bells',
      params: {
        revision: 'xpanda_1984', polyMode: 'poly', panSpread: 0.72,
        vco1Pitch: 0, vco1Saw: true, vco1Level: 0.8,
        vco2Pitch: 12, vco2Fine: 0.05, vco2Pulse: true, vco2Pw: 0.25, vco2Level: 0.7,
        filterMode: 'hp3_lp1', cutoff: 0.46, resonance: 0.64, fltEnvAmt: 0.48,
        env1Attack: 0.004, env1Decay: 0.38, env1Sustain: 0.28, env1Release: 0.42,
        env2Attack: 0.003, env2Decay: 0.46, env2Sustain: 0.4, env2Release: 0.45,
        masterVol: 0.65,
      },
    },
    {
      name: 'Matrix S&H Cyber Sequence',
      category: 'Arp & Seq',
      params: {
        revision: 'xpanda_1984', polyMode: 'poly', panSpread: 0.82,
        vco1Pitch: -12, vco1Saw: true, vco1Level: 0.8,
        vco2Pitch: 0, vco2Fine: 0.14, vco2Pulse: true, vco2Pw: 0.2, vco2Level: 0.72,
        filterMode: 'bp2', cutoff: 0.42, resonance: 0.66, fltEnvAmt: 0.58,
        env1Attack: 0.002, env1Decay: 0.24, env1Sustain: 0.22, env1Release: 0.28,
        env2Attack: 0.002, env2Decay: 0.3, env2Sustain: 0.55, env2Release: 0.28,
        lfo3Rate: 0.72, lfo3Shape: 'sh',
        mod1Src: 'lfo3', mod1Dst: 'cutoff', mod1Amt: 0.52,
        mod2Src: 'lfo3', mod2Dst: 'pan', mod2Amt: 0.68,
        mod9Src: 'lfo3', mod9Dst: 'vco1Pw', mod9Amt: 0.45,
        masterVol: 0.65,
      },
    },
    {
      name: 'Vatrix-12 Massive Unison Wall',
      category: 'Brass & Poly',
      params: {
        revision: 'vatrix12_mod', polyMode: 'unison', unisonDetune: 0.62, panSpread: 0.92,
        vco1Pitch: -12, vco1Saw: true, vco1Pulse: true, vco1Pw: 0.44, vco1Level: 0.8,
        vco2Pitch: 0, vco2Fine: 0.18, vco2Saw: true, vco2Tri: true, vco2Level: 0.78,
        filterMode: 'lp4', cutoff: 0.56, resonance: 0.34, fltEnvAmt: 0.44, kbdTrack: 0.65,
        env1Attack: 0.018, env1Decay: 0.48, env1Sustain: 0.65, env1Release: 0.52,
        env2Attack: 0.01, env2Decay: 0.4, env2Sustain: 0.9, env2Release: 0.5,
        mod1Src: 'lfo1', mod1Dst: 'vco1Pw', mod1Amt: 0.35,
        masterVol: 0.63,
      },
      modRoutes: [{ source: 'velocity', target: 'xpanda.cutoff', min: 0.1, max: 0.95, depth: 0.28 }],
    },
    {
      name: 'Vatrix-12 Cinematic Brass',
      category: 'Brass & Poly',
      params: {
        revision: 'vatrix12_mod', polyMode: 'poly', panSpread: 0.86,
        vco1Pitch: 0, vco1Saw: true, vco1Pulse: true, vco1Pw: 0.38, vco1Level: 0.8,
        vco2Pitch: 0, vco2Fine: 0.16, vco2Saw: true, vco2Tri: false, vco2Level: 0.78,
        filterMode: 'lp4', cutoff: 0.34, resonance: 0.28, fltEnvAmt: 0.64, kbdTrack: 0.7,
        env1Attack: 0.045, env1Decay: 0.42, env1Sustain: 0.52, env1Release: 0.38,
        env2Attack: 0.025, env2Decay: 0.36, env2Sustain: 0.84, env2Release: 0.4,
        masterVol: 0.65,
      },
      modRoutes: [
        { source: 'velocity', target: 'xpanda.cutoff', min: 0.12, max: 0.9, depth: 0.36 },
        { source: 'velocity', target: 'xpanda.fltEnvAmt', min: 0.2, max: 0.95, depth: 0.25 },
      ],
    },
    {
      name: 'AP3 Stereo Formant Pluck',
      category: 'Arp & Seq',
      params: {
        revision: 'vatrix12_mod', polyMode: 'poly', panSpread: 0.88,
        vco1Pitch: 0, vco1Saw: true, vco1Pulse: true, vco1Pw: 0.24, vco1Level: 0.84,
        vco2Pitch: 12, vco2Fine: 0.08, vco2Tri: true, vco2Level: 0.62,
        filterMode: 'ap3', cutoff: 0.36, resonance: 0.68, fltEnvAmt: 0.62, kbdTrack: 0.8,
        env1Attack: 0.002, env1Decay: 0.24, env1Sustain: 0.14, env1Release: 0.26,
        env2Attack: 0.002, env2Decay: 0.28, env2Sustain: 0.2, env2Release: 0.28,
        masterVol: 0.65,
      },
      modRoutes: [{ source: 'velocity', target: 'xpanda.cutoff', min: 0.15, max: 0.92, depth: 0.38 }],
    },
    {
      name: 'LP2 Warm Analog Poly',
      category: 'Keys & Bells',
      params: {
        revision: 'xpanda_1984', polyMode: 'poly', panSpread: 0.58,
        vco1Pitch: 0, vco1Tri: true, vco1Pulse: true, vco1Pw: 0.48, vco1Level: 0.86,
        vco2Pitch: 12, vco2Fine: 0.04, vco2Tri: true, vco2Level: 0.44,
        fmAmt: 0.12, fmDest: 'vco1',
        filterMode: 'lp2', cutoff: 0.42, resonance: 0.2, fltEnvAmt: 0.48, kbdTrack: 0.65,
        env1Attack: 0.001, env1Decay: 0.45, env1Sustain: 0.16, env1Release: 0.4,
        env2Attack: 0.001, env2Decay: 0.55, env2Sustain: 0.22, env2Release: 0.42,
        masterVol: 0.66,
      },
      modRoutes: [
        { source: 'velocity', target: 'xpanda.fmAmt', min: 0.04, max: 0.55, depth: 0.32 },
        { source: 'velocity', target: 'xpanda.cutoff', min: 0.18, max: 0.9, depth: 0.28 },
      ],
    },
    {
      name: 'Dual VCO Deep Sub Bass',
      category: 'Bass',
      params: {
        revision: 'xpanda_1984', polyMode: 'unison', unisonDetune: 0.12, panSpread: 0.1,
        vco1Pitch: -24, vco1Tri: true, vco1Saw: true, vco1Level: 0.9,
        vco2Pitch: -12, vco2Fine: 0.04, vco2Saw: true, vco2Level: 0.72,
        filterMode: 'lp4', cutoff: 0.2, resonance: 0.36, fltEnvAmt: 0.72, kbdTrack: 0.55,
        env1Attack: 0.001, env1Decay: 0.26, env1Sustain: 0.18, env1Release: 0.18,
        env2Attack: 0.001, env2Decay: 0.34, env2Sustain: 0.68, env2Release: 0.2,
        masterVol: 0.66,
      },
      modRoutes: [{ source: 'velocity', target: 'xpanda.cutoff', min: 0.1, max: 0.78, depth: 0.3 }],
    },
    {
      name: 'Tracking Gen Bell-Curve Split',
      category: 'Pad',
      params: {
        revision: 'vatrix12_mod', polyMode: 'poly', panSpread: 0.92,
        vco1Pitch: 0, vco1Tri: true, vco1Saw: true, vco1Pulse: true, vco1Pw: 0.38, vco1Level: 0.72,
        vco2Pitch: 12, vco2Fine: 0.18, vco2Saw: true, vco2Level: 0.45, noiseLevel: 0.06,
        filterMode: 'lp3', cutoff: 0.38, resonance: 0.48, fltEnvAmt: 0.36, kbdTrack: 0.5,
        env1Attack: 0.34, env1Decay: 0.62, env1Sustain: 0.64, env1Release: 0.72,
        env2Attack: 0.28, env2Decay: 0.54, env2Sustain: 0.88, env2Release: 0.76,
        lfo1Rate: 0.18, lfo1Shape: 'sine', lfo2Rate: 0.32, lfo2Shape: 'tri',
        trkSrc: 'kbd', trkShape: 'bell', trkDepth: 0.85,
        lagSrc: 'lfo1', lagRate: 0.52, rampTime: 0.65, ramp2Time: 0.9,
        mod1Src: 'trk', mod1Dst: 'cutoff', mod1Amt: 0.52,
        mod2Src: 'trk', mod2Dst: 'vco2Lvl', mod2Amt: 0.48,
        mod3Src: 'lag', mod3Dst: 'vco1Pw', mod3Amt: 0.44,
        mod7Src: 'ramp2', mod7Dst: 'lfo2Rate', mod7Amt: 0.36,
        mod8Src: 'lfo2', mod8Dst: 'pan', mod8Amt: 0.58,
        mod9Src: 'ramp', mod9Dst: 'noiseLvl', mod9Amt: 0.22,
        masterVol: 0.64,
      },
      macros: [{ id: 1, name: 'CHARACTER', value: 0.5, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'xpanda.trkDepth', min: -0.6, max: 0.95, depth: 0.45, bipolar: true },
        { source: 'macro1', target: 'xpanda.cutoff', min: 0.25, max: 0.85, depth: 0.28, bipolar: true },
      ],
    },
    {
      name: '10-Slot Cross-Mod Matrix Swarm',
      category: 'Lead',
      params: {
        revision: 'vatrix12_mod', polyMode: 'poly', panSpread: 0.96,
        vco1Pitch: 0, vco1Saw: true, vco1Pulse: true, vco1Pw: 0.28, vco1Level: 0.78,
        vco2Pitch: 7, vco2Fine: -0.14, vco2Saw: true, vco2Tri: true, vco2Level: 0.66,
        fmAmt: 0.16, fmDest: 'vcf', noiseLevel: 0.08,
        filterMode: 'hp2_lp1', cutoff: 0.46, resonance: 0.58, fltEnvAmt: 0.52, kbdTrack: 0.72,
        env1Attack: 0.015, env1Decay: 0.44, env1Sustain: 0.48, env1Release: 0.46,
        env2Attack: 0.01, env2Decay: 0.4, env2Sustain: 0.84, env2Release: 0.48,
        env3Delay: 0.18, env3Attack: 0.35, env3Decay: 0.55, env3Sustain: 0.6, env3Release: 0.5,
        lfo1Rate: 0.28, lfo1Shape: 'tri', lfo2Rate: 0.54, lfo2Shape: 'sine', lfo3Rate: 0.42, lfo3Shape: 'sh',
        rampTime: 0.45, ramp2Time: 0.75, lagSrc: 'env1', lagRate: 0.38,
        trkSrc: 'kbd', trkShape: 'inv_v', trkDepth: 0.72,
        mod1Src: 'lfo1', mod1Dst: 'vco1Pw', mod1Amt: 0.42,
        mod2Src: 'lfo2', mod2Dst: 'vco2Pw', mod2Amt: -0.36,
        mod3Src: 'env3', mod3Dst: 'fmAmt', mod3Amt: 0.38,
        mod4Src: 'vel', mod4Dst: 'cutoff', mod4Amt: 0.36,
        mod5Src: 'wheel', mod5Dst: 'lfo1Rate', mod5Amt: 0.44,
        mod6Src: 'ramp', mod6Dst: 'resonance', mod6Amt: 0.24,
        mod7Src: 'ramp2', mod7Dst: 'lfo2Rate', mod7Amt: 0.34,
        mod8Src: 'trk', mod8Dst: 'cutoff', mod8Amt: 0.32,
        mod9Src: 'lag', mod9Dst: 'pan', mod9Amt: 0.64,
        mod10Src: 'lfo3', mod10Dst: 'noiseLvl', mod10Amt: 0.18,
        masterVol: 0.64,
      },
    },
    {
      "name": "CEM Saw Soloist",
      "category": "Lead",
      "params": {
        "revision": "xpanda_1984",
        "polyMode": "unison",
        "unisonDetune": 0.22,
        "panSpread": 0.42,
        "vco1Saw": true,
        "vco1Tri": false,
        "vco1Pulse": false,
        "vco1Level": 0.84,
        "vco2Saw": true,
        "vco2Tri": false,
        "vco2Pulse": false,
        "vco2Pitch": 0,
        "vco2Fine": 0.14,
        "vco2Level": 0.78,
        "filterMode": "lp4",
        "cutoff": 0.56,
        "resonance": 0.44,
        "fltEnvAmt": 0.52,
        "kbdTrack": 0.72,
        "env1Attack": 0.012,
        "env1Decay": 0.42,
        "env1Sustain": 0.56,
        "env1Release": 0.28,
        "env2Attack": 0.008,
        "env2Decay": 0.35,
        "env2Sustain": 0.8,
        "env2Release": 0.3,
        "lfo1Rate": 0.48,
        "mod1Src": "lfo1",
        "mod1Dst": "vco12Pitch",
        "mod1Amt": 0.05,
        "mod2Src": "vel",
        "mod2Dst": "cutoff",
        "mod2Amt": 0.32,
        "masterVol": 0.65
      },
      "channelFx": {
        "chainOrder": "drive,mod,delay,reverb,eq,comp",
        "driveEnabled": true,
        "driveModel": "tape_1073",
        "driveAmount": 0.38,
        "driveTone": 0.65,
        "driveMix": 0.75,
        "delayEnabled": true,
        "delayModel": "space_vibe_201",
        "delayTimeL": 0.32,
        "delayTimeR": 0.48,
        "delayFeedback": 0.36,
        "delayMix": 0.26,
        "reverbEnabled": true,
        "reverbModel": "hall_224",
        "reverbSize": 0.62,
        "reverbMix": 0.24
      }
    },
    {
      "name": "Formant Talk Lead",
      "category": "Lead",
      "params": {
        "revision": "vatrix12_mod",
        "polyMode": "poly",
        "panSpread": 0.55,
        "vco1Pulse": true,
        "vco1Saw": false,
        "vco1Pw": 0.32,
        "vco1Level": 0.8,
        "vco2Saw": true,
        "vco2Pitch": 12,
        "vco2Fine": 0.06,
        "vco2Level": 0.54,
        "filterMode": "hp2_lp1",
        "cutoff": 0.44,
        "resonance": 0.68,
        "fltEnvAmt": 0.54,
        "kbdTrack": 0.65,
        "lfo1Rate": 0.42,
        "lfo1Shape": "sine",
        "env1Attack": 0.018,
        "env1Decay": 0.34,
        "env1Sustain": 0.58,
        "env1Release": 0.26,
        "env2Attack": 0.01,
        "env2Decay": 0.3,
        "env2Sustain": 0.82,
        "env2Release": 0.3,
        "mod1Src": "lfo1",
        "mod1Dst": "cutoff",
        "mod1Amt": 0.28,
        "mod2Src": "env1",
        "mod2Dst": "vco1Pw",
        "mod2Amt": 0.36,
        "masterVol": 0.65
      },
      "channelFx": {
        "chainOrder": "mod,drive,delay,reverb,eq,comp",
        "modEnabled": true,
        "modMode": "vutron_2phase",
        "modRate": 0.34,
        "modDepth": 0.55,
        "modMix": 0.42,
        "delayEnabled": true,
        "delayModel": "duck_2290",
        "delayTimeL": 0.28,
        "delayTimeR": 0.42,
        "delayFeedback": 0.4,
        "delayMix": 0.3,
        "reverbEnabled": true,
        "reverbModel": "plate_140",
        "reverbSize": 0.48,
        "reverbMix": 0.18
      }
    },
    {
      "name": "Shoegaze Fuzz Lead",
      "category": "Lead",
      "params": {
        "revision": "xpanda_1984",
        "polyMode": "poly",
        "panSpread": 0.72,
        "vco1Saw": true,
        "vco1Level": 0.82,
        "vco2Saw": true,
        "vco2Pitch": 0,
        "vco2Fine": 0.26,
        "vco2Level": 0.78,
        "filterMode": "lp2",
        "cutoff": 0.62,
        "resonance": 0.34,
        "fltEnvAmt": 0.44,
        "kbdTrack": 0.6,
        "env1Attack": 0.025,
        "env1Decay": 0.55,
        "env1Sustain": 0.72,
        "env1Release": 0.58,
        "env2Attack": 0.025,
        "env2Decay": 0.6,
        "env2Sustain": 0.85,
        "env2Release": 0.65,
        "masterVol": 0.62
      },
      "channelFx": {
        "chainOrder": "reverb,drive,delay,mod,eq,comp",
        "reverbEnabled": true,
        "reverbModel": "plate_140",
        "reverbSize": 0.76,
        "reverbDamp": 0.42,
        "reverbMix": 0.46,
        "driveEnabled": true,
        "driveModel": "big_muv",
        "driveAmount": 0.58,
        "driveTone": 0.58,
        "driveMix": 0.72,
        "delayEnabled": true,
        "delayModel": "memory_van_vvd",
        "delayTimeL": 0.44,
        "delayTimeR": 0.44,
        "delayFeedback": 0.42,
        "delayMix": 0.28
      }
    },
    {
      "name": "Acid Notch Screamer",
      "category": "Lead",
      "params": {
        "revision": "vatrix12_mod",
        "polyMode": "unison",
        "unisonDetune": 0.14,
        "vco1Saw": true,
        "vco1Level": 0.85,
        "vco2Pulse": true,
        "vco2Saw": false,
        "vco2Pitch": -12,
        "vco2Pw": 0.38,
        "vco2Level": 0.62,
        "filterMode": "notch_lp1",
        "cutoff": 0.36,
        "resonance": 0.76,
        "fltEnvAmt": 0.74,
        "kbdTrack": 0.55,
        "env1Attack": 0.005,
        "env1Decay": 0.26,
        "env1Sustain": 0.28,
        "env1Release": 0.18,
        "env2Attack": 0.004,
        "env2Decay": 0.24,
        "env2Sustain": 0.72,
        "env2Release": 0.22,
        "mod1Src": "env1",
        "mod1Dst": "resonance",
        "mod1Amt": 0.24,
        "masterVol": 0.64
      },
      "channelFx": {
        "chainOrder": "eq,drive,delay,reverb,mod,comp",
        "eqHighDb": 3.5,
        "eqMidDb": 2.5,
        "driveEnabled": true,
        "driveModel": "tar_dist",
        "driveAmount": 0.52,
        "driveTone": 0.42,
        "driveMix": 0.7,
        "delayEnabled": true,
        "delayModel": "p3_evoplex",
        "delayTimeL": 0.24,
        "delayTimeR": 0.36,
        "delayFeedback": 0.34,
        "delayMix": 0.22
      }
    },
    {
      "name": "Raw Saw Ripper",
      "category": "Lead",
      "params": {
        "revision": "xpanda_1984",
        "polyMode": "unison",
        "unisonDetune": 0.11,
        "vco1Saw": true,
        "vco1Level": 0.92,
        "vco2Saw": true,
        "vco2Pitch": -12,
        "vco2Level": 0.68,
        "filterMode": "lp4",
        "cutoff": 0.68,
        "resonance": 0.42,
        "fltEnvAmt": 0.56,
        "kbdTrack": 0.72,
        "env1Attack": 0.002,
        "env1Decay": 0.22,
        "env1Sustain": 0.48,
        "env1Release": 0.14,
        "env2Attack": 0.002,
        "env2Decay": 0.2,
        "env2Sustain": 0.85,
        "env2Release": 0.16,
        "masterVol": 0.64
      },
      "channelFx": {
        "chainOrder": "drive,eq,comp,delay,mod,reverb",
        "driveEnabled": true,
        "driveModel": "ivanez_808",
        "driveAmount": 0.48,
        "driveTone": 0.64,
        "driveMix": 0.58,
        "eqHighDb": 2.0
      }
    },
    {
      "name": "Sync Laser Cut",
      "category": "Lead",
      "params": {
        "revision": "vatrix12_mod",
        "polyMode": "mono",
        "glide": 0.08,
        "vco1Saw": true,
        "vco1Level": 0.45,
        "vco2Saw": true,
        "vco2Pulse": true,
        "vco2Pitch": 7,
        "vco2Level": 0.95,
        "vcoSync": true,
        "filterMode": "lp2",
        "cutoff": 0.54,
        "resonance": 0.58,
        "fltEnvAmt": 0.62,
        "kbdTrack": 0.65,
        "env1Attack": 0.002,
        "env1Decay": 0.28,
        "env1Sustain": 0.24,
        "env1Release": 0.16,
        "env2Attack": 0.002,
        "env2Decay": 0.18,
        "env2Sustain": 0.82,
        "env2Release": 0.18,
        "mod1Src": "env1",
        "mod1Dst": "vco2Pitch",
        "mod1Amt": 0.78,
        "masterVol": 0.63
      },
      "channelFx": {
        "chainOrder": "drive,eq,delay,reverb,mod,comp",
        "driveEnabled": true,
        "driveModel": "tar_dist",
        "driveAmount": 0.42,
        "driveTone": 0.55,
        "driveMix": 0.52,
        "delayEnabled": true,
        "delayModel": "duck_2290",
        "delayTimeL": 0.22,
        "delayTimeR": 0.33,
        "delayFeedback": 0.3,
        "delayMix": 0.2
      }
    },
    {
      "name": "CEM Chainsaw Lead",
      "category": "Lead",
      "params": {
        "revision": "xpanda_1984",
        "polyMode": "unison",
        "unisonDetune": 0.19,
        "vco1Saw": true,
        "vco1Level": 0.9,
        "vco2Saw": true,
        "vco2Pulse": true,
        "vco2Pitch": 0,
        "vco2Detune": 0.14,
        "vco2Pw": 0.32,
        "vco2Level": 0.82,
        "filterMode": "lp3",
        "cutoff": 0.44,
        "resonance": 0.72,
        "fltEnvAmt": 0.76,
        "kbdTrack": 0.5,
        "env1Attack": 0.003,
        "env1Decay": 0.24,
        "env1Sustain": 0.36,
        "env1Release": 0.15,
        "env2Attack": 0.003,
        "env2Decay": 0.22,
        "env2Sustain": 0.8,
        "env2Release": 0.18,
        "masterVol": 0.62
      },
      "channelFx": {
        "chainOrder": "drive,eq,comp,delay,mod,reverb",
        "driveEnabled": true,
        "driveModel": "gross_hmv",
        "driveAmount": 0.64,
        "driveTone": 0.62,
        "driveMix": 0.74,
        "eqMidDb": 3.0
      }
    },
    {
      "name": "Cross-Mod Viper",
      "category": "Lead",
      "params": {
        "revision": "vatrix12_mod",
        "polyMode": "mono",
        "glide": 0.06,
        "vco1Saw": true,
        "vco1Level": 0.88,
        "vco2Tri": true,
        "vco2Saw": false,
        "vco2Pitch": 19,
        "vco2Level": 0.66,
        "fmAmt": 0.62,
        "filterMode": "bp4",
        "cutoff": 0.48,
        "resonance": 0.64,
        "fltEnvAmt": 0.72,
        "kbdTrack": 0.68,
        "env1Attack": 0.002,
        "env1Decay": 0.2,
        "env1Sustain": 0.34,
        "env1Release": 0.14,
        "env2Attack": 0.002,
        "env2Decay": 0.18,
        "env2Sustain": 0.84,
        "env2Release": 0.18,
        "mod1Src": "env1",
        "mod1Dst": "fmAmt",
        "mod1Amt": 0.42,
        "mod2Src": "lfo1",
        "mod2Dst": "cutoff",
        "mod2Amt": 0.18,
        "masterVol": 0.63
      },
      "channelFx": {
        "chainOrder": "drive,eq,delay,reverb,mod,comp",
        "driveEnabled": true,
        "driveModel": "tar_dist",
        "driveAmount": 0.56,
        "driveTone": 0.48,
        "driveMix": 0.64,
        "delayEnabled": true,
        "delayModel": "p3_evoplex",
        "delayTimeL": 0.19,
        "delayTimeR": 0.29,
        "delayFeedback": 0.32,
        "delayMix": 0.2
      }
    },
    {
      "name": "Formant Phase Shred",
      "category": "Lead",
      "params": {
        "revision": "vatrix12_mod",
        "polyMode": "unison",
        "unisonDetune": 0.22,
        "vco1Saw": true,
        "vco1Level": 0.86,
        "vco2Pulse": true,
        "vco2Saw": false,
        "vco2Pitch": -12,
        "vco2Pw": 0.28,
        "vco2Level": 0.74,
        "filterMode": "phase_lp1",
        "cutoff": 0.42,
        "resonance": 0.78,
        "fltEnvAmt": 0.8,
        "kbdTrack": 0.6,
        "env1Attack": 0.003,
        "env1Decay": 0.3,
        "env1Sustain": 0.32,
        "env1Release": 0.18,
        "env2Attack": 0.003,
        "env2Decay": 0.24,
        "env2Sustain": 0.78,
        "env2Release": 0.22,
        "mod1Src": "env1",
        "mod1Dst": "resonance",
        "mod1Amt": 0.28,
        "mod2Src": "lfo1",
        "mod2Dst": "vco2Pw",
        "mod2Amt": 0.36,
        "masterVol": 0.62
      },
      "channelFx": {
        "chainOrder": "drive,mod,delay,eq,comp,reverb",
        "driveEnabled": true,
        "driveModel": "big_muv",
        "driveAmount": 0.54,
        "driveTone": 0.58,
        "driveMix": 0.6,
        "modEnabled": true,
        "modMode": "flanger",
        "modRate": 0.28,
        "modDepth": 0.42,
        "modMix": 0.28,
        "delayEnabled": true,
        "delayModel": "duck_2290",
        "delayTimeL": 0.25,
        "delayTimeR": 0.375,
        "delayFeedback": 0.3,
        "delayMix": 0.2
      }
    },
    {
      "name": "Industrial Stinger",
      "category": "Lead",
      "params": {
        "revision": "xpanda_1984",
        "polyMode": "mono",
        "glide": 0.14,
        "vco1Saw": true,
        "vco1Pulse": true,
        "vco1Pw": 0.22,
        "vco1Level": 0.94,
        "vco2Saw": true,
        "vco2Pitch": 7,
        "vco2Level": 0.72,
        "filterMode": "lp2",
        "cutoff": 0.52,
        "resonance": 0.68,
        "fltEnvAmt": 0.84,
        "kbdTrack": 0.58,
        "env1Attack": 0.001,
        "env1Decay": 0.14,
        "env1Sustain": 0.22,
        "env1Release": 0.12,
        "env2Attack": 0.001,
        "env2Decay": 0.18,
        "env2Sustain": 0.82,
        "env2Release": 0.14,
        "mod1Src": "env1",
        "mod1Dst": "vco1Pitch",
        "mod1Amt": 0.24,
        "masterVol": 0.63
      },
      "channelFx": {
        "chainOrder": "drive,eq,reverb,comp,delay,mod",
        "driveEnabled": true,
        "driveModel": "gross_dsv",
        "driveAmount": 0.68,
        "driveTone": 0.6,
        "driveMix": 0.76,
        "eqHighDb": 3.0,
        "reverbEnabled": true,
        "reverbModel": "vrs_room",
        "reverbSize": 0.34,
        "reverbMix": 0.16
      }
    },
  ],

  // =========================================================================
  // 14. Lemons VDS-V (10 Iconic Analog Hex Drum Kits & Patterns)
  // =========================================================================
  vdsv: [
    {
      name: '1981 Classic Hex Kit',
      category: 'Drum Kits',
      params: {
        revision: 'vdsv_1981', bpm: 120, shuffle: 0.04, masterVol: 0.975,
        bdPitch: 0.34, bdBend: 0.64, bdDecay: 0.48, bdTone: 0.54, bdBalance: 0.14, bdClick: 0.74,
        sdPitch: 0.48, sdBend: 0.28, sdDecay: 0.38, sdTone: 0.68, sdBalance: 0.66, sdClick: 0.48,
        ltPitch: 0.30, ltBend: 0.72, ltDecay: 0.56, ltTone: 0.60, ltBalance: 0.15, ltClick: 0.58,
        mtPitch: 0.48, mtBend: 0.68, mtDecay: 0.52, mtTone: 0.64, mtBalance: 0.16, mtClick: 0.60,
        htPitch: 0.68, htBend: 0.64, htDecay: 0.48, htTone: 0.70, htBalance: 0.18, htClick: 0.64,
        hhPitch: 0.58, hhBend: 0.06, hhDecay: 0.24, hhTone: 0.78, hhBalance: 0.44, hhClick: 0.40,
        cyPitch: 0.48, cyBend: -0.05, cyDecay: 0.78, cyTone: 0.82, cyBalance: 0.38, cyClick: 0.52,
      },
      drumPattern: {
        bd: grid('x.....x...x.....'), sd: grid('....x.......x...'),
        ht: grid('............x...'), mt: grid('.............x..'), lt: grid('..............x.'),
        hh: grid('x.x.x.x.x.x.x.x.'), cy: grid('x...............'),
      },
    },
    {
      name: 'Gated Arena Tom Fill',
      category: 'Drum Kits',
      params: {
        revision: 'vds7_mod', bpm: 96, shuffle: 0.0, masterVol: 0.99,
        bdPitch: 0.28, bdBend: 0.58, bdDecay: 0.62, bdTone: 0.48, bdBalance: 0.18, bdClick: 0.78,
        sdPitch: 0.42, sdBend: 0.32, sdDecay: 0.58, sdTone: 0.72, sdBalance: 0.74, sdClick: 0.62,
        htPitch: 0.66, htBend: 0.52, htDecay: 0.68, htTone: 0.66, htBalance: 0.22, htClick: 0.72,
        mtPitch: 0.46, mtBend: 0.55, mtDecay: 0.72, mtTone: 0.60, mtBalance: 0.20, mtClick: 0.70,
        ltPitch: 0.26, ltBend: 0.60, ltDecay: 0.78, ltTone: 0.54, ltBalance: 0.18, ltClick: 0.68,
      },
      drumPattern: {
        bd: grid('x.........x..x..'), sd: grid('....x.......x...'),
        ht: grid('........xx......'), mt: grid('..........xx....'), lt: grid('............xxxx'),
        cy: grid('x...............'),
      },
    },
    {
      name: 'New Wave Laser Electro',
      category: 'Drum Kits',
      params: {
        revision: 'vdsv_1981', bpm: 130, shuffle: 0.0, masterVol: 0.975,
        bdPitch: 0.42, bdBend: 0.76, bdDecay: 0.42, bdTone: 0.64, bdBalance: 0.10, bdClick: 0.68,
        sdPitch: 0.56, sdBend: 0.48, sdDecay: 0.34, sdTone: 0.76, sdBalance: 0.58, sdClick: 0.55,
        htPitch: 0.78, htBend: 0.88, htDecay: 0.44, htTone: 0.82, htBalance: 0.08, htClick: 0.75,
        mtPitch: 0.58, mtBend: 0.84, mtDecay: 0.46, mtTone: 0.78, mtBalance: 0.08, mtClick: 0.72,
        ltPitch: 0.36, ltBend: 0.82, ltDecay: 0.50, ltTone: 0.72, ltBalance: 0.08, ltClick: 0.70,
        hhPitch: 0.70, hhBend: 0.22, hhDecay: 0.20, hhTone: 0.86, hhBalance: 0.32,
      },
      drumPattern: {
        bd: grid('x..x..x...x..x..'), sd: grid('....x.......x...'),
        ht: grid('..x.......x.....'), mt: grid('.....x.......x..'), lt: grid('.......x.......x'),
        hh: grid('x.x.x.x.x.x.x.x.'),
      },
    },
    {
      name: '80s Arena Dance Hex Kit',
      category: 'Drum Kits',
      params: {
        revision: 'vds7_mod', bpm: 114, shuffle: 0.06, masterVol: 0.975,
        bdPitch: 0.32, bdBend: 0.48, bdDecay: 0.52, bdTone: 0.56, bdBalance: 0.20, bdClick: 0.82,
        sdPitch: 0.45, sdBend: 0.22, sdDecay: 0.48, sdTone: 0.72, sdBalance: 0.78, sdClick: 0.66,
        hhPitch: 0.62, hhDecay: 0.26, hhTone: 0.80, hhBalance: 0.46, hhClick: 0.42,
        cyPitch: 0.54, cyDecay: 0.82, cyTone: 0.85, cyBalance: 0.42, cyClick: 0.56,
      },
      drumPattern: {
        bd: grid('x...x...x...x...'), sd: grid('....x.......x...'),
        hh: grid('xx.xxx.xxx.xxx.x'), cy: grid('x...............'), mt: grid('......x.......x.'),
      },
    },
    {
      name: 'Synthwave Outrun 1984',
      category: 'Drum Kits',
      params: {
        revision: 'vds7_mod', bpm: 118, shuffle: 0.0, masterVol: 0.99,
        bdPitch: 0.30, bdBend: 0.66, bdDecay: 0.58, bdTone: 0.60, bdBalance: 0.14, bdClick: 0.80,
        sdPitch: 0.44, sdBend: 0.36, sdDecay: 0.54, sdTone: 0.76, sdBalance: 0.76, sdClick: 0.58,
        ltPitch: 0.28, ltBend: 0.70, ltDecay: 0.64, ltTone: 0.66, ltBalance: 0.14,
        mtPitch: 0.48, mtBend: 0.70, mtDecay: 0.60, mtTone: 0.70, mtBalance: 0.14,
        htPitch: 0.68, htBend: 0.70, htDecay: 0.56, htTone: 0.74, htBalance: 0.14,
      },
      drumPattern: {
        bd: grid('x...x...x...x...'), sd: grid('....x.......x...'),
        ht: grid('............x...'), mt: grid('.............xx.'), lt: grid('...............x'),
        hh: grid('..x...x...x...x.'),
      },
    },
    {
      name: 'Up-Bend Sci-Fi Zaps',
      category: 'Drum Kits',
      params: {
        revision: 'vdsv_1981', bpm: 126, shuffle: 0.08, masterVol: 0.95,
        bdPitch: 0.38, bdBend: 0.62, bdDecay: 0.46, bdTone: 0.62, bdBalance: 0.12,
        htPitch: 0.45, htBend: -0.78, htDecay: 0.48, htTone: 0.80, htBalance: 0.06, htClick: 0.62,
        mtPitch: 0.32, mtBend: -0.68, mtDecay: 0.52, mtTone: 0.76, mtBalance: 0.06, mtClick: 0.58,
        ltPitch: 0.22, ltBend: -0.58, ltDecay: 0.58, ltTone: 0.70, ltBalance: 0.10, ltClick: 0.54,
        hhPitch: 0.50, hhBend: -0.52, hhDecay: 0.32, hhTone: 0.82, hhBalance: 0.24,
      },
      drumPattern: {
        bd: grid('x...x...x...x...'), sd: grid('....x.......x...'),
        ht: grid('..x.....x.......'), mt: grid('......x.....x...'), lt: grid('..........x...x.'),
        hh: grid('x.x.x.x.x.x.x.x.'),
      },
    },
    {
      name: 'Industrial 555 Noise Crush',
      category: 'Drum Kits',
      params: {
        revision: 'vds7_mod', bpm: 132, shuffle: 0.0, masterVol: 0.975,
        bdPitch: 0.26, bdBend: 0.44, bdDecay: 0.56, bdTone: 0.52, bdBalance: 0.32, bdClick: 0.88,
        sdPitch: 0.38, sdBend: 0.18, sdDecay: 0.62, sdTone: 0.78, sdBalance: 0.88, sdClick: 0.75,
        htPitch: 0.52, htBend: 0.45, htDecay: 0.40, htTone: 0.74, htBalance: 0.65,
        hhPitch: 0.34, hhBend: 0.28, hhDecay: 0.34, hhTone: 0.76, hhBalance: 0.30,
        cyPitch: 0.30, cyBend: -0.22, cyDecay: 0.86, cyTone: 0.80, cyBalance: 0.28, cyClick: 0.62,
      },
      drumPattern: {
        bd: grid('x..x..x...x..x..'), sd: grid('....x.......x.x.'),
        ht: grid('.x....x..x......'), cy: grid('x.......x.......'), hh: grid('x.xxx.xxx.xxx.xx'),
      },
    },
    {
      name: 'Italo Disco Hex Bass-Toms',
      category: 'Drum Kits',
      params: {
        revision: 'vdsv_1981', bpm: 122, shuffle: 0.0, masterVol: 0.975,
        bdPitch: 0.36, bdBend: 0.58, bdDecay: 0.44, bdTone: 0.58, bdBalance: 0.10, bdClick: 0.74,
        sdPitch: 0.50, sdBend: 0.32, sdDecay: 0.38, sdTone: 0.72, sdBalance: 0.70, sdClick: 0.50,
        ltPitch: 0.34, ltBend: 0.04, ltDecay: 0.36, ltTone: 0.62, ltBalance: 0.04,
        mtPitch: 0.52, mtBend: 0.04, mtDecay: 0.34, mtTone: 0.66, mtBalance: 0.04,
        htPitch: 0.72, htBend: 0.04, htDecay: 0.32, htTone: 0.70, htBalance: 0.04,
      },
      drumPattern: {
        bd: grid('x...x...x...x...'), sd: grid('....x.......x...'),
        lt: grid('..x...x.........'), mt: grid('..........x...x.'), ht: grid('............x...'),
        hh: grid('..x...x...x...x.'),
      },
    },
    {
      name: 'Progressive Odd-Time Rock',
      category: 'Drum Kits',
      params: {
        revision: 'vdsv_1981', bpm: 112, shuffle: 0.02, masterVol: 0.975,
        bdPitch: 0.30, bdBend: 0.52, bdDecay: 0.46, bdTone: 0.54, bdBalance: 0.16, bdClick: 0.78,
        sdPitch: 0.48, sdBend: 0.24, sdDecay: 0.42, sdTone: 0.74, sdBalance: 0.68, sdClick: 0.58,
        htPitch: 0.74, htBend: 0.62, htDecay: 0.48, htTone: 0.72,
        mtPitch: 0.54, mtBend: 0.64, mtDecay: 0.52, mtTone: 0.66,
        ltPitch: 0.32, ltBend: 0.66, ltDecay: 0.58, ltTone: 0.60,
        cyPitch: 0.56, cyDecay: 0.76, cyTone: 0.84, cyBalance: 0.36, cyClick: 0.58,
      },
      drumPattern: {
        bd: grid('x..x.x..x..x.x..'), sd: grid('....x.......x...'),
        ht: grid('........x.......'), mt: grid('.........xx.....'), lt: grid('...........x....'),
        cy: grid('x.......x.......'), hh: grid('..xx..xx..xx..xx'),
      },
    },
    {
      name: 'VDS-7 Pitched Melodic Arps',
      category: 'Drum Kits',
      params: {
        revision: 'vds7_mod', bpm: 124, shuffle: 0.1, masterVol: 0.95,
        bdPitch: 0.36, bdBend: 0.56, bdDecay: 0.44, bdTone: 0.56, bdBalance: 0.10,
        ltPitch: 0.28, ltBend: 0.12, ltDecay: 0.54, ltTone: 0.64, ltBalance: 0.02, ltClick: 0.45,
        mtPitch: 0.48, mtBend: 0.12, mtDecay: 0.50, mtTone: 0.68, mtBalance: 0.02, mtClick: 0.48,
        htPitch: 0.66, htBend: 0.12, htDecay: 0.46, htTone: 0.72, htBalance: 0.02, htClick: 0.50,
        hhPitch: 0.64, hhDecay: 0.18, hhTone: 0.80, hhBalance: 0.44,
      },
      drumPattern: {
        bd: grid('x...x...x...x...'), lt: grid('.x....x..x......'), mt: grid('..x.......x..x..'),
        ht: grid('...x...x......x.'), sd: grid('....x.......x...'), hh: grid('xxxxxxxxxxxxxxxx'),
      },
    },
    {
      name: 'New Wave Electro Hex Kit',
      category: 'Drum Kits',
      params: {
        revision: 'vdsv_1981', bpm: 128, shuffle: 0.0, masterVol: 0.975,
        bdPitch: 0.40, bdBend: 0.72, bdDecay: 0.36, bdTone: 0.62, bdBalance: 0.08, bdClick: 0.82,
        sdPitch: 0.58, sdBend: 0.38, sdDecay: 0.28, sdTone: 0.78, sdBalance: 0.52, sdClick: 0.70,
        htPitch: 0.76, htBend: 0.82, htDecay: 0.32, htTone: 0.80, htBalance: 0.10,
        hhPitch: 0.72, hhDecay: 0.16, hhTone: 0.86, hhBalance: 0.40,
      },
      drumPattern: {
        bd: grid('x...x...x...x...'), sd: grid('....x.......x...'),
        ht: grid('..x.....x..x....'), hh: grid('x.x.x.x.x.x.x.x.'),
      },
    },
    {
      name: '80s Blitz Synth-Pop Kit',
      category: 'Drum Kits',
      params: {
        revision: 'vdsv_1981', bpm: 116, shuffle: 0.05, masterVol: 0.975,
        bdPitch: 0.32, bdBend: 0.58, bdDecay: 0.52, bdTone: 0.54, bdBalance: 0.16, bdClick: 0.74,
        sdPitch: 0.44, sdBend: 0.26, sdDecay: 0.46, sdTone: 0.70, sdBalance: 0.72, sdClick: 0.54,
        mtPitch: 0.50, mtBend: 0.62, mtDecay: 0.56, mtTone: 0.65,
        ltPitch: 0.30, ltBend: 0.66, ltDecay: 0.62, ltTone: 0.58,
      },
      drumPattern: {
        bd: grid('x..x..x...x.....'), sd: grid('....x.......x...'),
        mt: grid('..........x.....'), lt: grid('............xx..'), hh: grid('x.x.x.x.x.x.x.x.'),
      },
    },
    {
      name: 'Heavy Arena Rock Toms',
      category: 'Drum Kits',
      params: {
        revision: 'vds7_mod', bpm: 110, shuffle: 0.02, masterVol: 0.99,
        bdPitch: 0.24, bdBend: 0.50, bdDecay: 0.60, bdTone: 0.50, bdBalance: 0.22, bdClick: 0.85,
        sdPitch: 0.40, sdBend: 0.28, sdDecay: 0.56, sdTone: 0.74, sdBalance: 0.80, sdClick: 0.68,
        htPitch: 0.70, htBend: 0.58, htDecay: 0.64, mtPitch: 0.48, mtBend: 0.60, mtDecay: 0.68,
        ltPitch: 0.26, ltBend: 0.64, ltDecay: 0.76, cyPitch: 0.52, cyDecay: 0.84, cyTone: 0.86,
      },
      drumPattern: {
        bd: grid('x..x....x.x.....'), sd: grid('....x.......x...'),
        ht: grid('........xx......'), mt: grid('..........xx....'), lt: grid('............x.x.'), cy: grid('x...............'),
      },
    },
    {
      name: '128 BPM Hex Disco Pulse',
      category: 'Drum Kits',
      params: {
        revision: 'vdsv_1981', bpm: 128, shuffle: 0.0, masterVol: 0.975,
        bdPitch: 0.35, bdBend: 0.62, bdDecay: 0.44, bdTone: 0.58, bdBalance: 0.12, bdClick: 0.78,
        sdPitch: 0.50, sdBend: 0.30, sdDecay: 0.36, sdTone: 0.72, sdBalance: 0.68,
        hhPitch: 0.66, hhDecay: 0.24, hhTone: 0.84, hhBalance: 0.36,
      },
      drumPattern: {
        bd: grid('x...x...x...x...'), sd: grid('....x.......x...'),
        hh: grid('xx.xxx.xxx.xxx.x'), mt: grid('......x.......x.'),
      },
    },
    {
      name: 'Dub Hex Rim & Noise',
      category: 'Drum Kits',
      params: {
        revision: 'vds7_mod', bpm: 104, shuffle: 0.14, masterVol: 0.95,
        bdPitch: 0.26, bdBend: 0.42, bdDecay: 0.54, bdTone: 0.44, bdBalance: 0.14,
        sdPitch: 0.46, sdBend: 0.20, sdDecay: 0.60, sdTone: 0.76, sdBalance: 0.86,
        htPitch: 0.82, htBend: -0.45, htDecay: 0.38, htTone: 0.78, htBalance: 0.22,
        cyPitch: 0.42, cyBend: -0.35, cyDecay: 0.88, cyTone: 0.80, cyBalance: 0.48,
      },
      drumPattern: {
        bd: grid('x.....x...x.....'), sd: grid('........x.......'),
        ht: grid('..x.......x..x..'), cy: grid('x.......x.......'), hh: grid('x.x.x.x.x.x.x.x.'),
      },
    },
    {
      name: 'Minimal Electro Toms',
      category: 'Drum Kits',
      params: {
        revision: 'vdsv_1981', bpm: 130, shuffle: 0.04, masterVol: 0.975,
        bdPitch: 0.34, bdBend: 0.66, bdDecay: 0.46, bdTone: 0.56, bdBalance: 0.08,
        ltPitch: 0.32, ltBend: 0.42, ltDecay: 0.44, mtPitch: 0.52, mtBend: 0.44, mtDecay: 0.40,
        htPitch: 0.72, htBend: 0.46, htDecay: 0.36, hhPitch: 0.68, hhDecay: 0.14, hhBalance: 0.34,
      },
      drumPattern: {
        bd: grid('x..x..x...x.....'), sd: grid('....x.......x...'),
        ht: grid('..x...x.......x.'), mt: grid('......x...x.....'), lt: grid('........x.....x.'),
        hh: grid('x.x.x.x.x.x.x.x.'),
      },
    },
    // --- C4 (v43 Overhaul): 5x16 Realistic Acoustic B20 Cymbal Audition Kits (MIDI C2..D#3, Choke G1) ---
    // Zero lo-fi, zero bitcrush, zero drive/saturation — 16 distinct realistic acoustic cymbals per category!
    vdsvWorkshopPreset('Workshop: 16x Ride', [
      { name: '01 20" NAT',  color: '#EAB308', Pitch: 0.54, Decay: 0.68, Tone: 0.84, Balance: 0.24, Click: 0.56, ExtWave: 0.68, ExtHarm: 0.32, ExtShimmer: 0.26, ExtFmDepth: 0.14, ExtFmRatio: 0.34, ExtNoiseDecay: 0.56, ExtNoiseHpf: 0.72, ExtTransMode: 'stick', ExtTransTone: 0.64, ExtTransDecay: 0.18, ExtHighEq: 0.10, ExtWidth: 0.38 },
      { name: '02 20" MED',  color: '#FACC15', Pitch: 0.58, Decay: 0.70, Tone: 0.86, Balance: 0.22, Click: 0.62, ExtWave: 0.68, ExtHarm: 0.34, ExtShimmer: 0.24, ExtFmDepth: 0.18, ExtFmRatio: 0.36, ExtNoiseDecay: 0.58, ExtNoiseHpf: 0.74, ExtTransMode: 'bell',  ExtTransTone: 0.70, ExtTransDecay: 0.24, ExtHighEq: 0.14, ExtWidth: 0.40 },
      { name: '03 22" DARK', color: '#B45309', Pitch: 0.38, Decay: 0.76, Tone: 0.74, Balance: 0.28, Click: 0.48, ExtWave: 0.67, ExtHarm: 0.36, ExtShimmer: 0.32, ExtFmDepth: 0.12, ExtFmRatio: 0.28, ExtNoiseType: 'pink', ExtNoiseDecay: 0.68, ExtNoiseHpf: 0.62, ExtTransMode: 'stick', ExtTransTone: 0.54, ExtTransDecay: 0.20, ExtLowEq: 0.14, ExtHighEq: -0.04, ExtWidth: 0.46 },
      { name: '04 21" SWEET',color: '#F59E0B', Pitch: 0.50, Decay: 0.74, Tone: 0.82, Balance: 0.30, Click: 0.52, ExtWave: 0.68, ExtHarm: 0.38, ExtShimmer: 0.30, ExtFmDepth: 0.14, ExtFmRatio: 0.32, ExtNoiseDecay: 0.66, ExtNoiseHpf: 0.70, ExtTransMode: 'stick', ExtTransTone: 0.62, ExtTransDecay: 0.22, ExtHighEq: 0.12, ExtWidth: 0.44 },
      { name: '05 20" PING', color: '#FDE047', Pitch: 0.68, Decay: 0.62, Tone: 0.90, Balance: 0.18, Click: 0.74, ExtWave: 0.70, ExtHarm: 0.28, ExtShimmer: 0.18, ExtFmDepth: 0.28, ExtFmRatio: 0.42, ExtNoiseDecay: 0.48, ExtNoiseHpf: 0.78, ExtTransMode: 'bell',  ExtTransTone: 0.78, ExtTransDecay: 0.26, ExtHighEq: 0.20, ExtWidth: 0.30 },
      { name: '06 22" HEAVY',color: '#D97706', Pitch: 0.64, Decay: 0.66, Tone: 0.88, Balance: 0.16, Click: 0.78, ExtWave: 0.71, ExtHarm: 0.30, ExtShimmer: 0.20, ExtFmDepth: 0.32, ExtFmRatio: 0.40, ExtNoiseDecay: 0.50, ExtNoiseHpf: 0.76, ExtTransMode: 'bell',  ExtTransTone: 0.76, ExtTransDecay: 0.34, ExtPunch: 0.14, ExtHighEq: 0.22, ExtWidth: 0.32 },
      { name: '07 20" BELL', color: '#F59E0B', Pitch: 0.70, Decay: 0.64, Tone: 0.88, Balance: 0.12, Click: 0.86, ExtWave: 0.69, ExtHarm: 0.26, ExtShimmer: 0.16, ExtFmDepth: 0.48, ExtFmRatio: 0.44, ExtNoiseDecay: 0.42, ExtNoiseHpf: 0.80, ExtTransMode: 'bell',  ExtTransTone: 0.82, ExtTransDecay: 0.46, ExtHighEq: 0.18, ExtWidth: 0.26 },
      { name: '08 20" DRY',  color: '#92400E', Pitch: 0.52, Decay: 0.40, Tone: 0.76, Balance: 0.18, Click: 0.66, ExtWave: 0.67, ExtHarm: 0.24, ExtShimmer: 0.10, ExtFmDepth: 0.14, ExtFmRatio: 0.34, ExtNoiseDecay: 0.32, ExtNoiseHpf: 0.74, ExtTransMode: 'stick', ExtTransTone: 0.68, ExtTransDecay: 0.14, ExtHighEq: 0.08, ExtWidth: 0.22 },
      { name: '09 22" JAZZ', color: '#CA8A04', Pitch: 0.44, Decay: 0.72, Tone: 0.78, Balance: 0.28, Click: 0.46, ExtWave: 0.67, ExtHarm: 0.34, ExtShimmer: 0.34, ExtFmDepth: 0.10, ExtFmRatio: 0.30, ExtNoiseType: 'pink', ExtNoiseDecay: 0.66, ExtNoiseHpf: 0.66, ExtTransMode: 'stick', ExtTransTone: 0.58, ExtTransDecay: 0.16, ExtLowEq: 0.08, ExtHighEq: 0.04, ExtWidth: 0.44 },
      { name: '10 21" WASH', color: '#FBBF24', Pitch: 0.48, Decay: 0.84, Tone: 0.84, Balance: 0.38, Click: 0.44, ExtWave: 0.69, ExtHarm: 0.46, ExtShimmer: 0.44, ExtFmDepth: 0.12, ExtFmRatio: 0.32, ExtNoiseDecay: 0.78, ExtNoiseHpf: 0.68, ExtTransMode: 'stick', ExtTransTone: 0.60, ExtTransDecay: 0.22, ExtHighEq: 0.14, ExtWidth: 0.58 },
      { name: '11 20" FLAT', color: '#EAB308', Pitch: 0.60, Decay: 0.52, Tone: 0.82, Balance: 0.30, Click: 0.56, ExtWave: 0.67, ExtHarm: 0.28, ExtShimmer: 0.20, ExtFmDepth: 0.02, ExtFmRatio: 0.30, ExtNoiseDecay: 0.48, ExtNoiseHpf: 0.76, ExtTransMode: 'stick', ExtTransTone: 0.72, ExtTransDecay: 0.12, ExtHighEq: 0.14, ExtWidth: 0.32 },
      { name: '12 22" RIVET',color: '#FEF08A', Pitch: 0.50, Decay: 0.86, Tone: 0.84, Balance: 0.40, Click: 0.46, ExtWave: 0.68, ExtHarm: 0.38, ExtShimmer: 0.52, ExtFmDepth: 0.08, ExtFmRatio: 0.32, ExtNoiseDecay: 0.86, ExtNoiseHpf: 0.78, ExtTransMode: 'stick', ExtTransTone: 0.62, ExtTransDecay: 0.18, ExtHighEq: 0.18, ExtWidth: 0.54 },
      { name: '13 20" BRITE',color: '#FEF08A', Pitch: 0.74, Decay: 0.64, Tone: 0.94, Balance: 0.24, Click: 0.66, ExtWave: 0.71, ExtHarm: 0.36, ExtShimmer: 0.28, ExtFmDepth: 0.18, ExtFmRatio: 0.40, ExtNoiseDecay: 0.58, ExtNoiseHpf: 0.80, ExtTransMode: 'bell',  ExtTransTone: 0.82, ExtTransDecay: 0.24, ExtHighEq: 0.26, ExtWidth: 0.40 },
      { name: '14 21" ROCK', color: '#F59E0B', Pitch: 0.62, Decay: 0.72, Tone: 0.88, Balance: 0.26, Click: 0.72, ExtWave: 0.70, ExtHarm: 0.38, ExtShimmer: 0.26, ExtFmDepth: 0.24, ExtFmRatio: 0.38, ExtNoiseDecay: 0.64, ExtNoiseHpf: 0.74, ExtTransMode: 'bell',  ExtTransTone: 0.74, ExtTransDecay: 0.30, ExtPunch: 0.12, ExtHighEq: 0.20, ExtWidth: 0.42 },
      { name: '15 19" CR-RD',color: '#EAB308', Pitch: 0.46, Decay: 0.78, Tone: 0.86, Balance: 0.38, Click: 0.54, ExtWave: 0.69, ExtHarm: 0.48, ExtShimmer: 0.38, ExtFmDepth: 0.14, ExtFmRatio: 0.32, ExtNoiseDecay: 0.74, ExtNoiseHpf: 0.68, ExtTransMode: 'stick', ExtTransTone: 0.66, ExtTransDecay: 0.22, ExtHighEq: 0.16, ExtWidth: 0.60 },
      { name: '16 22" STUD', color: '#FDE047', Pitch: 0.56, Decay: 0.70, Tone: 0.86, Balance: 0.24, Click: 0.64, ExtWave: 0.68, ExtHarm: 0.36, ExtShimmer: 0.24, ExtFmDepth: 0.26, ExtFmRatio: 0.36, ExtFmDecay: 0.18, ExtNoiseDecay: 0.58, ExtNoiseHpf: 0.74, ExtNoiseLpf: 0.96, ExtTransMode: 'bell', ExtTransTone: 0.72, ExtTransDecay: 0.28, ExtRes: 0.05, ExtFltEnv: 0.18, ExtHighEq: 0.16, ExtWidth: 0.40 },
    ]),
    vdsvWorkshopPreset('Workshop: 16x Splash', [
      { name: '01 6" TINY',  color: '#7DD3FC', Pitch: 0.94, Decay: 0.15, Tone: 0.96, Balance: 0.40, Click: 0.58, ExtWave: 0.68, ExtHarm: 0.38, ExtShimmer: 0.24, ExtFmDepth: 0.10, ExtNoiseHpf: 0.84, ExtNoiseDecay: 0.15, ExtTransTone: 0.88, ExtTransDecay: 0.10, ExtHighEq: 0.26, ExtPunch: 0.18, ExtWidth: 0.42 },
      { name: '02 8" FAST',  color: '#38BDF8', Pitch: 0.86, Decay: 0.20, Tone: 0.94, Balance: 0.42, Click: 0.56, ExtWave: 0.68, ExtHarm: 0.42, ExtShimmer: 0.28, ExtFmDepth: 0.12, ExtNoiseHpf: 0.80, ExtNoiseDecay: 0.20, ExtTransTone: 0.84, ExtTransDecay: 0.12, ExtHighEq: 0.24, ExtPunch: 0.16, ExtWidth: 0.48 },
      { name: '03 8" THIN',  color: '#BAE6FD', Pitch: 0.88, Decay: 0.22, Tone: 0.94, Balance: 0.46, Click: 0.50, ExtWave: 0.68, ExtHarm: 0.44, ExtShimmer: 0.32, ExtFmDepth: 0.08, ExtNoiseHpf: 0.82, ExtNoiseDecay: 0.22, ExtTransTone: 0.86, ExtTransDecay: 0.11, ExtHighEq: 0.28, ExtWidth: 0.52 },
      { name: '04 9" NAT',   color: '#0EA5E9', Pitch: 0.82, Decay: 0.24, Tone: 0.92, Balance: 0.42, Click: 0.52, ExtWave: 0.68, ExtHarm: 0.44, ExtShimmer: 0.30, ExtFmDepth: 0.10, ExtNoiseHpf: 0.78, ExtNoiseDecay: 0.24, ExtTransTone: 0.80, ExtTransDecay: 0.14, ExtHighEq: 0.22, ExtWidth: 0.50 },
      { name: '05 10" MED',  color: '#0284C7', Pitch: 0.76, Decay: 0.27, Tone: 0.90, Balance: 0.42, Click: 0.52, ExtWave: 0.68, ExtHarm: 0.46, ExtShimmer: 0.30, ExtFmDepth: 0.12, ExtNoiseHpf: 0.74, ExtNoiseDecay: 0.26, ExtTransTone: 0.78, ExtTransDecay: 0.15, ExtHighEq: 0.20, ExtWidth: 0.54 },
      { name: '06 10" DARK', color: '#075985', Pitch: 0.68, Decay: 0.26, Tone: 0.80, Balance: 0.38, Click: 0.48, ExtWave: 0.67, ExtHarm: 0.42, ExtShimmer: 0.26, ExtFmDepth: 0.10, ExtNoiseType: 'pink', ExtNoiseHpf: 0.68, ExtNoiseDecay: 0.26, ExtTransTone: 0.66, ExtLowEq: 0.10, ExtHighEq: 0.06, ExtWidth: 0.48 },
      { name: '07 10" BRITE',color: '#E0F2FE', Pitch: 0.84, Decay: 0.26, Tone: 0.96, Balance: 0.44, Click: 0.56, ExtWave: 0.70, ExtHarm: 0.46, ExtShimmer: 0.34, ExtFmDepth: 0.12, ExtNoiseHpf: 0.82, ExtNoiseDecay: 0.26, ExtTransTone: 0.86, ExtTransDecay: 0.14, ExtHighEq: 0.32, ExtWidth: 0.54 },
      { name: '08 10" DRY',  color: '#0369A1', Pitch: 0.78, Decay: 0.17, Tone: 0.84, Balance: 0.34, Click: 0.60, ExtWave: 0.67, ExtHarm: 0.34, ExtShimmer: 0.14, ExtFmDepth: 0.08, ExtNoiseHpf: 0.76, ExtNoiseDecay: 0.15, ExtTransTone: 0.78, ExtTransDecay: 0.12, ExtDecCurve: 'punch', ExtPunch: 0.22, ExtWidth: 0.30 },
      { name: '09 11" WARM', color: '#38BDF8', Pitch: 0.72, Decay: 0.30, Tone: 0.86, Balance: 0.40, Click: 0.48, ExtWave: 0.67, ExtHarm: 0.42, ExtShimmer: 0.28, ExtFmDepth: 0.10, ExtNoiseType: 'pink', ExtNoiseHpf: 0.70, ExtNoiseDecay: 0.28, ExtTransTone: 0.72, ExtHighEq: 0.12, ExtWidth: 0.52 },
      { name: '10 12" BIG',  color: '#0284C7', Pitch: 0.66, Decay: 0.35, Tone: 0.88, Balance: 0.42, Click: 0.50, ExtWave: 0.69, ExtHarm: 0.48, ExtShimmer: 0.34, ExtFmDepth: 0.14, ExtNoiseHpf: 0.70, ExtNoiseDecay: 0.34, ExtTransTone: 0.74, ExtTransDecay: 0.18, ExtHighEq: 0.18, ExtWidth: 0.58 },
      { name: '11 10" AIRY', color: '#67E8F9', Pitch: 0.82, Decay: 0.30, Tone: 0.96, Balance: 0.56, Click: 0.46, ExtWave: 0.68, ExtHarm: 0.42, ExtShimmer: 0.36, ExtFmDepth: 0.06, ExtNoiseHpf: 0.82, ExtNoiseDecay: 0.30, ExtTransTone: 0.82, ExtHighEq: 0.30, ExtWidth: 0.62 },
      { name: '12 8" BELL',  color: '#38BDF8', Pitch: 0.88, Decay: 0.26, Tone: 0.92, Balance: 0.26, Click: 0.70, ExtWave: 0.69, ExtHarm: 0.34, ExtShimmer: 0.22, ExtFmDepth: 0.28, ExtTransMode: 'bell', ExtTransTone: 0.84, ExtTransDecay: 0.24, ExtHighEq: 0.22, ExtWidth: 0.38 },
      { name: '13 10" CRISP',color: '#7DD3FC', Pitch: 0.84, Decay: 0.21, Tone: 0.95, Balance: 0.44, Click: 0.58, ExtWave: 0.69, ExtHarm: 0.44, ExtShimmer: 0.28, ExtFmDepth: 0.10, ExtNoiseHpf: 0.82, ExtNoiseDecay: 0.19, ExtHighEq: 0.30, ExtLowEq: -0.14, ExtWidth: 0.50 },
      { name: '14 12" FAST', color: '#0EA5E9', Pitch: 0.68, Decay: 0.24, Tone: 0.88, Balance: 0.44, Click: 0.56, ExtWave: 0.68, ExtHarm: 0.46, ExtShimmer: 0.26, ExtFmDepth: 0.12, ExtNoiseHpf: 0.72, ExtNoiseDecay: 0.22, ExtDecCurve: 'punch', ExtPunch: 0.20, ExtHighEq: 0.18, ExtWidth: 0.52 },
      { name: '15 8" CHOKED',color: '#22D3EE', Pitch: 0.82, Decay: 0.14, Tone: 0.90, Balance: 0.44, Click: 0.62, ExtWave: 0.68, ExtHarm: 0.40, ExtShimmer: 0.18, ExtFmDepth: 0.10, ExtNoiseHpf: 0.78, ExtNoiseDecay: 0.13, ExtDecCurve: 'punch', ExtPunch: 0.28, ExtWidth: 0.40 },
      { name: '16 10" STUD', color: '#BAE6FD', Pitch: 0.80, Decay: 0.25, Tone: 0.93, Balance: 0.38, Click: 0.54, ExtWave: 0.68, ExtHarm: 0.46, ExtShimmer: 0.32, ExtFmDepth: 0.12, ExtFmRatio: 0.36, ExtFmDecay: 0.12, ExtNoiseDecay: 0.24, ExtNoiseHpf: 0.78, ExtNoiseLpf: 0.98, ExtTransTone: 0.82, ExtTransDecay: 0.14, ExtRes: 0.05, ExtFltEnv: 0.22, ExtFltDecay: 0.16, ExtHighEq: 0.24, ExtPunch: 0.14, ExtWidth: 0.52 },
    ]),
    vdsvWorkshopPreset('Workshop: 16x China', [
      { name: '01 18" NAT',  color: '#F43F5E', Pitch: 0.38, Bend: -0.04, Decay: 0.46, Tone: 0.84, Balance: 0.44, Click: 0.60, ExtWave: 0.96, ExtHarm: 0.56, ExtShimmer: 0.32, ExtFmDepth: 0.14, ExtFmRatio: 0.24, ExtNoiseType: 'banded', ExtNoiseHpf: 0.50, ExtNoiseLpf: 0.88, ExtRes: 0.14, ExtPunch: 0.24, ExtDecCurve: 'punch', ExtWidth: 0.62 },
      { name: '02 18" FAST', color: '#FB7185', Pitch: 0.44, Bend: -0.04, Decay: 0.30, Tone: 0.88, Balance: 0.48, Click: 0.66, ExtWave: 0.98, ExtHarm: 0.54, ExtShimmer: 0.26, ExtFmDepth: 0.14, ExtFmRatio: 0.26, ExtNoiseType: 'banded', ExtNoiseHpf: 0.54, ExtNoiseDecay: 0.28, ExtRes: 0.14, ExtPunch: 0.32, ExtDecCurve: 'punch', ExtWidth: 0.56 },
      { name: '03 18" ORNT', color: '#E11D48', Pitch: 0.34, Bend: -0.05, Decay: 0.52, Tone: 0.86, Balance: 0.50, Click: 0.62, ExtWave: 1.00, ExtHarm: 0.66, ExtShimmer: 0.40, ExtFmDepth: 0.18, ExtFmRatio: 0.22, ExtNoiseType: 'banded', ExtNoiseHpf: 0.46, ExtNoiseLpf: 0.90, ExtRes: 0.16, ExtPunch: 0.24, ExtWidth: 0.66 },
      { name: '04 20" DARK', color: '#BE123C', Pitch: 0.24, Bend: -0.05, Decay: 0.62, Tone: 0.76, Balance: 0.42, Click: 0.54, ExtWave: 0.96, ExtHarm: 0.54, ExtShimmer: 0.36, ExtFmDepth: 0.14, ExtFmRatio: 0.20, ExtNoiseType: 'pink',   ExtNoiseHpf: 0.42, ExtNoiseLpf: 0.82, ExtLowEq: 0.12, ExtHighEq: 0.04, ExtWidth: 0.68 },
      { name: '05 16" BRITE',color: '#FDA4AF', Pitch: 0.54, Bend: -0.03, Decay: 0.44, Tone: 0.92, Balance: 0.46, Click: 0.64, ExtWave: 0.95, ExtHarm: 0.56, ExtShimmer: 0.36, ExtFmDepth: 0.12, ExtFmRatio: 0.28, ExtNoiseType: 'white',  ExtNoiseHpf: 0.60, ExtNoiseLpf: 0.95, ExtHighEq: 0.22, ExtPunch: 0.20, ExtWidth: 0.62 },
      { name: '06 14" MINI', color: '#FB7185', Pitch: 0.64, Bend: -0.03, Decay: 0.25, Tone: 0.90, Balance: 0.48, Click: 0.66, ExtWave: 0.96, ExtHarm: 0.52, ExtShimmer: 0.24, ExtFmDepth: 0.14, ExtFmRatio: 0.32, ExtNoiseType: 'banded', ExtNoiseHpf: 0.64, ExtNoiseDecay: 0.23, ExtHighEq: 0.22, ExtPunch: 0.28, ExtDecCurve: 'punch', ExtWidth: 0.50 },
      { name: '07 20" SWISH',color: '#F43F5E', Pitch: 0.38, Bend: -0.03, Decay: 0.78, Tone: 0.84, Balance: 0.48, Click: 0.48, ExtWave: 0.90, ExtHarm: 0.50, ExtShimmer: 0.48, ExtFmDepth: 0.10, ExtFmRatio: 0.24, ExtNoiseType: 'white',  ExtNoiseHpf: 0.52, ExtNoiseDecay: 0.78, ExtRes: 0.10, ExtWidth: 0.72 },
      { name: '08 18" METAL',color: '#E11D48', Pitch: 0.40, Bend: -0.04, Decay: 0.36, Tone: 0.88, Balance: 0.50, Click: 0.70, ExtWave: 0.98, ExtHarm: 0.62, ExtShimmer: 0.30, ExtFmDepth: 0.16, ExtNoiseType: 'banded', ExtNoiseHpf: 0.52, ExtNoiseDecay: 0.34, ExtPunch: 0.34, ExtDecCurve: 'punch', ExtHighEq: 0.16, ExtWidth: 0.60 },
      { name: '09 20" PANG', color: '#9F1239', Pitch: 0.46, Bend: -0.03, Decay: 0.56, Tone: 0.82, Balance: 0.34, Click: 0.62, ExtWave: 0.88, ExtHarm: 0.48, ExtShimmer: 0.30, ExtFmDepth: 0.16, ExtTransMode: 'bell', ExtTransTone: 0.64, ExtTransDecay: 0.30, ExtRes: 0.16, ExtWidth: 0.54 },
      { name: '10 16" THIN', color: '#FDA4AF', Pitch: 0.48, Bend: -0.04, Decay: 0.38, Tone: 0.88, Balance: 0.48, Click: 0.58, ExtWave: 0.96, ExtHarm: 0.58, ExtShimmer: 0.34, ExtFmDepth: 0.12, ExtNoiseType: 'white',  ExtNoiseHpf: 0.56, ExtNoiseDecay: 0.36, ExtHighEq: 0.18, ExtWidth: 0.62 },
      { name: '11 22" DEEP', color: '#BE123C', Pitch: 0.20, Bend: -0.06, Decay: 0.82, Tone: 0.74, Balance: 0.38, Click: 0.44, ExtWave: 0.95, ExtHarm: 0.58, ExtShimmer: 0.46, ExtFmDepth: 0.16, ExtNoiseType: 'pink',   ExtNoiseHpf: 0.38, ExtNoiseDecay: 0.78, ExtLowEq: 0.16, ExtWidth: 0.76 },
      { name: '12 18" TRASH',color: '#E11D48', Pitch: 0.36, Bend: -0.05, Decay: 0.44, Tone: 0.86, Balance: 0.52, Click: 0.64, ExtWave: 1.00, ExtHarm: 0.68, ExtShimmer: 0.36, ExtFmDepth: 0.18, ExtNoiseType: 'banded', ExtNoiseHpf: 0.48, ExtRes: 0.16, ExtPunch: 0.26, ExtWidth: 0.64 },
      { name: '13 18" AIRY', color: '#FDA4AF', Pitch: 0.42, Bend: -0.03, Decay: 0.58, Tone: 0.90, Balance: 0.56, Click: 0.54, ExtWave: 0.93, ExtHarm: 0.52, ExtShimmer: 0.44, ExtFmDepth: 0.12, ExtNoiseType: 'white',  ExtNoiseHpf: 0.58, ExtNoiseLpf: 0.96, ExtHighEq: 0.22, ExtWidth: 0.74 },
      { name: '14 16" DRY',  color: '#9F1239', Pitch: 0.42, Bend: -0.04, Decay: 0.26, Tone: 0.80, Balance: 0.42, Click: 0.64, ExtWave: 0.98, ExtHarm: 0.50, ExtShimmer: 0.16, ExtFmDepth: 0.12, ExtNoiseType: 'banded', ExtNoiseHpf: 0.54, ExtNoiseDecay: 0.24, ExtRes: 0.12, ExtPunch: 0.28, ExtWidth: 0.38 },
      { name: '15 19" HYBRD',color: '#FB7185', Pitch: 0.40, Bend: -0.03, Decay: 0.56, Tone: 0.88, Balance: 0.42, Click: 0.58, ExtWave: 0.84, ExtHarm: 0.54, ExtShimmer: 0.38, ExtFmDepth: 0.14, ExtNoiseType: 'white',  ExtNoiseHpf: 0.58, ExtNoiseLpf: 0.94, ExtHighEq: 0.18, ExtWidth: 0.66 },
      { name: '16 18" STUD', color: '#FECDD3', Pitch: 0.42, Bend: -0.04, Decay: 0.44, Tone: 0.86, Balance: 0.38, Click: 0.60, ExtWave: 0.98, ExtHarm: 0.54, ExtShimmer: 0.30, ExtFmDepth: 0.10, ExtFmRatio: 0.24, ExtFmDecay: 0.14, ExtNoiseType: 'banded', ExtNoiseDecay: 0.42, ExtNoiseHpf: 0.52, ExtNoiseLpf: 0.90, ExtTransTone: 0.68, ExtTransDecay: 0.18, ExtRes: 0.12, ExtFltEnv: 0.28, ExtFltDecay: 0.24, ExtLowEq: -0.06, ExtHighEq: 0.14, ExtPunch: 0.24, ExtDecCurve: 'punch', ExtWidth: 0.64 },
    ]),
    vdsvWorkshopPreset('Workshop: 16x Crash', [
      { name: '01 16" THIN', color: '#C084FC', Pitch: 0.56, Decay: 0.68, Tone: 0.92, Balance: 0.42, Click: 0.54, ExtWave: 0.68, ExtHarm: 0.48, ExtShimmer: 0.40, ExtFmDepth: 0.12, ExtNoiseHpf: 0.68, ExtHighEq: 0.22, ExtWidth: 0.68 },
      { name: '02 18" MED',  color: '#A855F7', Pitch: 0.44, Decay: 0.82, Tone: 0.90, Balance: 0.40, Click: 0.56, ExtWave: 0.69, ExtHarm: 0.52, ExtShimmer: 0.44, ExtFmDepth: 0.14, ExtNoiseHpf: 0.64, ExtHighEq: 0.18, ExtWidth: 0.74 },
      { name: '03 19" DARK', color: '#7E22CE', Pitch: 0.32, Decay: 0.84, Tone: 0.78, Balance: 0.38, Click: 0.48, ExtWave: 0.67, ExtHarm: 0.50, ExtShimmer: 0.40, ExtFmDepth: 0.12, ExtNoiseType: 'pink', ExtNoiseHpf: 0.56, ExtLowEq: 0.14, ExtHighEq: 0.04, ExtWidth: 0.72 },
      { name: '04 16" BRITE',color: '#E9D5FF', Pitch: 0.62, Decay: 0.76, Tone: 0.96, Balance: 0.42, Click: 0.58, ExtWave: 0.71, ExtHarm: 0.54, ExtShimmer: 0.44, ExtFmDepth: 0.14, ExtNoiseHpf: 0.74, ExtHighEq: 0.30, ExtWidth: 0.72 },
      { name: '05 16" FAST', color: '#A855F7', Pitch: 0.58, Decay: 0.48, Tone: 0.92, Balance: 0.44, Click: 0.60, ExtWave: 0.68, ExtHarm: 0.46, ExtShimmer: 0.34, ExtFmDepth: 0.12, ExtNoiseHpf: 0.70, ExtPunch: 0.20, ExtDecCurve: 'punch', ExtWidth: 0.64 },
      { name: '06 18" ROCK', color: '#9333EA', Pitch: 0.42, Decay: 0.86, Tone: 0.90, Balance: 0.42, Click: 0.66, ExtWave: 0.70, ExtHarm: 0.56, ExtShimmer: 0.44, ExtFmDepth: 0.16, ExtNoiseHpf: 0.64, ExtPunch: 0.16, ExtHighEq: 0.20, ExtWidth: 0.76 },
      { name: '07 17" EXPL', color: '#C084FC', Pitch: 0.50, Decay: 0.74, Tone: 0.94, Balance: 0.48, Click: 0.66, ExtWave: 0.70, ExtHarm: 0.58, ExtShimmer: 0.46, ExtFmDepth: 0.16, ExtNoiseHpf: 0.68, ExtPunch: 0.24, ExtHighEq: 0.24, ExtWidth: 0.80 },
      { name: '08 18" WARM', color: '#6B21A8', Pitch: 0.38, Decay: 0.80, Tone: 0.82, Balance: 0.36, Click: 0.48, ExtWave: 0.67, ExtHarm: 0.46, ExtShimmer: 0.38, ExtFmDepth: 0.10, ExtNoiseType: 'pink', ExtNoiseHpf: 0.60, ExtHighEq: 0.10, ExtWidth: 0.68 },
      { name: '09 18" TRASH',color: '#A855F7', Pitch: 0.42, Decay: 0.64, Tone: 0.88, Balance: 0.48, Click: 0.60, ExtWave: 0.84, ExtHarm: 0.58, ExtShimmer: 0.40, ExtFmDepth: 0.16, ExtNoiseType: 'banded', ExtNoiseHpf: 0.58, ExtWidth: 0.72 },
      { name: '10 20" SWELL',color: '#D8B4FE', Pitch: 0.40, Decay: 0.90, Tone: 0.88, Balance: 0.44, Click: 0.24, ExtWave: 0.68, ExtHarm: 0.52, ExtShimmer: 0.52, ExtFmDepth: 0.08, ExtAttack: 0.22, ExtNoiseHpf: 0.62, ExtWidth: 0.84 },
      { name: '11 17" NAT',  color: '#C084FC', Pitch: 0.50, Decay: 0.76, Tone: 0.90, Balance: 0.40, Click: 0.54, ExtWave: 0.68, ExtHarm: 0.50, ExtShimmer: 0.42, ExtFmDepth: 0.12, ExtNoiseHpf: 0.66, ExtHighEq: 0.18, ExtWidth: 0.70 },
      { name: '12 16" DRY',  color: '#581C87', Pitch: 0.48, Decay: 0.46, Tone: 0.82, Balance: 0.34, Click: 0.58, ExtWave: 0.67, ExtHarm: 0.40, ExtShimmer: 0.22, ExtFmDepth: 0.10, ExtNoiseHpf: 0.66, ExtNoiseDecay: 0.40, ExtWidth: 0.48 },
      { name: '13 19" WIDE', color: '#C084FC', Pitch: 0.44, Decay: 0.86, Tone: 0.92, Balance: 0.46, Click: 0.54, ExtWave: 0.69, ExtHarm: 0.54, ExtShimmer: 0.48, ExtFmDepth: 0.14, ExtNoiseHpf: 0.66, ExtHighEq: 0.22, ExtWidth: 0.90 },
      { name: '14 20" HEAVY',color: '#9333EA', Pitch: 0.34, Decay: 0.90, Tone: 0.86, Balance: 0.36, Click: 0.68, ExtWave: 0.71, ExtHarm: 0.54, ExtShimmer: 0.42, ExtFmDepth: 0.18, ExtTransMode: 'bell', ExtTransTone: 0.70, ExtHighEq: 0.16, ExtWidth: 0.72 },
      { name: '15 15" PAPER',color: '#E9D5FF', Pitch: 0.64, Decay: 0.58, Tone: 0.94, Balance: 0.46, Click: 0.52, ExtWave: 0.68, ExtHarm: 0.48, ExtShimmer: 0.38, ExtFmDepth: 0.08, ExtNoiseHpf: 0.72, ExtHighEq: 0.26, ExtWidth: 0.66 },
      { name: '16 18" STUD', color: '#E9D5FF', Pitch: 0.48, Bend: -0.02, Decay: 0.84, Tone: 0.90, Balance: 0.36, Click: 0.54, ExtWave: 0.68, ExtHarm: 0.54, ExtShimmer: 0.50, ExtFmDepth: 0.08, ExtFmRatio: 0.30, ExtFmDecay: 0.18, ExtNoiseDecay: 0.78, ExtNoiseHpf: 0.68, ExtNoiseLpf: 0.97, ExtTransTone: 0.74, ExtTransDecay: 0.20, ExtRes: 0.05, ExtFltEnv: 0.24, ExtFltDecay: 0.46, ExtHighEq: 0.20, ExtWidth: 0.72 },
    ]),
    vdsvWorkshopPreset('Workshop: 16x Open HH', [
      { name: '01 14" CRISP',color: '#E2E8F0', Pitch: 0.68, Bend: 0.01, Decay: 0.54, Tone: 0.92, Balance: 0.42, Click: 0.54, ExtWave: 0.68, ExtHarm: 0.38, ExtShimmer: 0.28, ExtFmDepth: 0.08, ExtNoiseHpf: 0.82, ExtHighEq: 0.22, ExtWidth: 0.32 },
      { name: '02 14" SIZZL',color: '#CBD5E1', Pitch: 0.62, Bend: 0.01, Decay: 0.70, Tone: 0.90, Balance: 0.50, Click: 0.46, ExtWave: 0.68, ExtHarm: 0.42, ExtShimmer: 0.42, ExtFmDepth: 0.08, ExtNoiseHpf: 0.80, ExtNoiseDecay: 0.70, ExtHighEq: 0.20, ExtWidth: 0.42 },
      { name: '03 13" TIGHT',color: '#94A3B8', Pitch: 0.72, Bend: 0.02, Decay: 0.32, Tone: 0.90, Balance: 0.38, Click: 0.58, ExtWave: 0.68, ExtHarm: 0.34, ExtShimmer: 0.18, ExtFmDepth: 0.06, ExtNoiseHpf: 0.82, ExtNoiseDecay: 0.30, ExtPunch: 0.18, ExtWidth: 0.24 },
      { name: '04 15" LOOSE',color: '#CBD5E1', Pitch: 0.52, Bend: 0.00, Decay: 0.68, Tone: 0.84, Balance: 0.46, Click: 0.48, ExtWave: 0.68, ExtHarm: 0.44, ExtShimmer: 0.36, ExtFmDepth: 0.10, ExtNoiseHpf: 0.74, ExtNoiseDecay: 0.66, ExtWidth: 0.42 },
      { name: '05 14" DARK', color: '#64748B', Pitch: 0.46, Bend: -0.01, Decay: 0.60, Tone: 0.78, Balance: 0.40, Click: 0.46, ExtWave: 0.67, ExtHarm: 0.36, ExtShimmer: 0.26, ExtFmDepth: 0.08, ExtNoiseType: 'pink', ExtNoiseHpf: 0.70, ExtHighEq: 0.04, ExtWidth: 0.34 },
      { name: '06 14" BRITE',color: '#F8FAFC', Pitch: 0.76, Bend: 0.02, Decay: 0.62, Tone: 0.96, Balance: 0.44, Click: 0.56, ExtWave: 0.70, ExtHarm: 0.42, ExtShimmer: 0.34, ExtFmDepth: 0.08, ExtNoiseHpf: 0.86, ExtHighEq: 0.30, ExtWidth: 0.38 },
      { name: '07 14" NAT',  color: '#E2E8F0', Pitch: 0.62, Bend: 0.01, Decay: 0.58, Tone: 0.88, Balance: 0.40, Click: 0.52, ExtWave: 0.68, ExtHarm: 0.38, ExtShimmer: 0.28, ExtFmDepth: 0.08, ExtNoiseHpf: 0.78, ExtNoiseDecay: 0.56, ExtHighEq: 0.18, ExtWidth: 0.34 },
      { name: '08 15" HEAVY',color: '#94A3B8', Pitch: 0.54, Bend: 0.00, Decay: 0.66, Tone: 0.86, Balance: 0.44, Click: 0.64, ExtWave: 0.70, ExtHarm: 0.46, ExtShimmer: 0.32, ExtFmDepth: 0.12, ExtNoiseHpf: 0.74, ExtPunch: 0.14, ExtHighEq: 0.18, ExtWidth: 0.40 },
      { name: '09 14" ROCK', color: '#CBD5E1', Pitch: 0.56, Bend: 0.00, Decay: 0.64, Tone: 0.88, Balance: 0.44, Click: 0.62, ExtWave: 0.69, ExtHarm: 0.46, ExtShimmer: 0.34, ExtFmDepth: 0.12, ExtNoiseHpf: 0.74, ExtPunch: 0.16, ExtHighEq: 0.20, ExtWidth: 0.40 },
      { name: '10 14" JAZZ', color: '#E2E8F0', Pitch: 0.58, Bend: 0.01, Decay: 0.54, Tone: 0.82, Balance: 0.36, Click: 0.44, ExtWave: 0.67, ExtHarm: 0.34, ExtShimmer: 0.28, ExtFmDepth: 0.06, ExtNoiseType: 'pink', ExtNoiseHpf: 0.76, ExtHighEq: 0.12, ExtWidth: 0.36 },
      { name: '11 14" WASH', color: '#94A3B8', Pitch: 0.52, Bend: -0.01, Decay: 0.72, Tone: 0.86, Balance: 0.52, Click: 0.48, ExtWave: 0.69, ExtHarm: 0.48, ExtShimmer: 0.38, ExtFmDepth: 0.10, ExtNoiseHpf: 0.72, ExtNoiseDecay: 0.70, ExtWidth: 0.46 },
      { name: '12 14" HALF', color: '#CBD5E1', Pitch: 0.64, Bend: 0.01, Decay: 0.42, Tone: 0.88, Balance: 0.42, Click: 0.58, ExtWave: 0.68, ExtHarm: 0.38, ExtShimmer: 0.24, ExtFmDepth: 0.08, ExtNoiseHpf: 0.78, ExtNoiseDecay: 0.40, ExtDecCurve: 'punch', ExtWidth: 0.30 },
      { name: '13 13" AIRY', color: '#F8FAFC', Pitch: 0.72, Bend: 0.02, Decay: 0.60, Tone: 0.94, Balance: 0.56, Click: 0.46, ExtWave: 0.68, ExtHarm: 0.38, ExtShimmer: 0.36, ExtFmDepth: 0.06, ExtNoiseHpf: 0.84, ExtHighEq: 0.28, ExtWidth: 0.48 },
      { name: '14 14" DRY',  color: '#64748B', Pitch: 0.60, Bend: 0.00, Decay: 0.38, Tone: 0.82, Balance: 0.34, Click: 0.60, ExtWave: 0.67, ExtHarm: 0.34, ExtShimmer: 0.16, ExtFmDepth: 0.08, ExtNoiseHpf: 0.78, ExtNoiseDecay: 0.36, ExtHighEq: 0.10, ExtWidth: 0.24 },
      { name: '15 13" FUNK', color: '#CBD5E1', Pitch: 0.74, Bend: 0.02, Decay: 0.38, Tone: 0.92, Balance: 0.42, Click: 0.64, ExtWave: 0.69, ExtHarm: 0.36, ExtShimmer: 0.24, ExtFmDepth: 0.10, ExtNoiseHpf: 0.82, ExtNoiseDecay: 0.36, ExtPunch: 0.20, ExtHighEq: 0.24, ExtWidth: 0.28 },
      { name: '16 14" STUD', color: '#F1F5F9', Pitch: 0.64, Bend: 0.01, Decay: 0.58, Tone: 0.90, Balance: 0.38, Click: 0.52, ExtWave: 0.68, ExtHarm: 0.38, ExtShimmer: 0.26, ExtFmDepth: 0.08, ExtNoiseDecay: 0.56, ExtNoiseHpf: 0.80, ExtNoiseLpf: 0.96, ExtTransTone: 0.76, ExtTransDecay: 0.15, ExtRes: 0.06, ExtHighEq: 0.18, ExtWidth: 0.34 },
    ]),
    {
      name: 'Hex Metal Annihilator (4-Bar)',
      category: 'Drum Kits',
      params: {
        revision: 'vds7_mod', bpm: 164, shuffle: 0.0, masterVol: 0.96,
        // Tight clicky sub-punch double-kick (zero drive/saturation)
        bdPitch: 0.20, bdBend: 0.42, bdDecay: 0.34, bdTone: 0.68, bdBalance: 0.14, bdClick: 0.86,
        bdExtOn: true, bdExtWave: 0.12, bdExtSubOct: 0.34, bdExtTransMode: 'beater', bdExtTransTone: 0.74, bdExtTransDecay: 0.14,
        bdExtPunch: 0.36, bdExtDecCurve: 'punch', bdExtLowEq: 0.22, bdExtHighEq: 0.18, bdExtDrive: 0.0,
        // Cracking heavy metal snare with real snare wire (zero drive/saturation)
        sdPitch: 0.44, sdBend: 0.20, sdDecay: 0.42, sdTone: 0.78, sdBalance: 0.66, sdClick: 0.80,
        sdExtOn: true, sdExtWave: 0.18, sdExtSnareWire: 0.68, sdExtNoiseType: 'white', sdExtNoiseDecay: 0.38, sdExtNoiseHpf: 0.38,
        sdExtTransMode: 'rim', sdExtTransTone: 0.68, sdExtTransDecay: 0.12, sdExtPunch: 0.28, sdExtHighEq: 0.14, sdExtDrive: 0.0,
        // DEEP punchy acoustic-electronic metal toms (NO high-pitched bongo/laser chirp!)
        htPitch: 0.30, htBend: 0.14, htDecay: 0.42, htTone: 0.62, htBalance: 0.14, htClick: 0.68,
        htExtOn: true, htExtWave: 0.10, htExtHarm: 0.18, htExtTransMode: 'stick', htExtTransTone: 0.56, htExtTransDecay: 0.14,
        htExtPunch: 0.22, htExtLowEq: 0.16, htExtDrive: 0.0,
        mtPitch: 0.20, mtBend: 0.12, mtDecay: 0.48, mtTone: 0.56, mtBalance: 0.12, mtClick: 0.66,
        mtExtOn: true, mtExtWave: 0.08, mtExtHarm: 0.16, mtExtTransMode: 'stick', mtExtTransTone: 0.50, mtExtTransDecay: 0.14,
        mtExtPunch: 0.22, mtExtLowEq: 0.20, mtExtDrive: 0.0,
        ltPitch: 0.10, ltBend: 0.10, ltDecay: 0.56, ltTone: 0.50, ltBalance: 0.10, ltClick: 0.64,
        ltExtOn: true, ltExtWave: 0.06, ltExtSubOct: 0.20, ltExtHarm: 0.14, ltExtTransMode: 'stick', ltExtTransTone: 0.44, ltExtTransDecay: 0.15,
        ltExtPunch: 0.24, ltExtLowEq: 0.26, ltExtDrive: 0.0,
        // Realistic acoustic B20 Hi-Hat & 18" Rock Crash (zero drive/saturation)
        hhPitch: 0.62, hhBend: 0.01, hhDecay: 0.20, hhTone: 0.90, hhBalance: 0.42, hhClick: 0.60,
        hhExtOn: true, hhExtWave: 0.68, hhExtHarm: 0.38, hhExtShimmer: 0.24, hhExtNoiseHpf: 0.80, hhExtChoke: 'g1', hhExtDrive: 0.0,
        cyPitch: 0.44, cyBend: -0.02, cyDecay: 0.84, cyTone: 0.90, cyBalance: 0.40, cyClick: 0.64,
        cyExtOn: true, cyExtWave: 0.70, cyExtHarm: 0.54, cyExtShimmer: 0.44, cyExtNoiseHpf: 0.64, cyExtHighEq: 0.18, cyExtWidth: 0.74, cyExtDrive: 0.0,
        // Extra Pad 8: Realistic 18" Metal China (clean acoustic trash, zero drive!)
        p8Active: true, p8IsMetal: true, p8Name: 'CHINA 18"', p8Color: '#F43F5E', p8MidiNote: 43,
        p8Pitch: 0.40, p8Bend: -0.04, p8Decay: 0.38, p8Tone: 0.88, p8Balance: 0.48, p8Click: 0.68, p8Level: 0.82,
        p8ExtOn: true, p8ExtWave: 0.98, p8ExtHarm: 0.60, p8ExtShimmer: 0.30, p8ExtNoiseType: 'banded', p8ExtNoiseHpf: 0.52,
        p8ExtPunch: 0.30, p8ExtDecCurve: 'punch', p8ExtWidth: 0.62, p8ExtDrive: 0.0,
      },
      drumPattern: {
        bd: grid('xxx.xx..xxx.xx..'), sd: grid('....x.......x...'),
        hh: grid('x.x.x.x.x.x.x.x.'), cy: grid('x...............'),
      },
      drumAccents: grid('x...x...x...x...'),
      patternChainEnabled: true,
      patternRepeatCounts: [1, 1, 1, 1],
      patternSlots: [
        {
          label: 'A',
          populated: true,
          drumPattern: {
            bd: grid('xxx.xx..xxx.xx..'), sd: grid('....x.......x...'),
            hh: grid('x.x.x.x.x.x.x.x.'), cy: grid('x...............'),
          },
          drumAccents: grid('x...x...x...x...'),
        },
        {
          label: 'B',
          populated: true,
          drumPattern: {
            bd: grid('x..x..x.x..x..x.'), sd: grid('....x.......x...'),
            hh: grid('x.x.x.x.x.x.x.x.'), p8: grid('x.......x.......'),
          },
          drumAccents: grid('x...x...x...x...'),
        },
        {
          label: 'C',
          populated: true,
          drumPattern: {
            bd: grid('xx..xx..xx..xx..'), sd: grid('..x...x...x...x.'),
            cy: grid('x...x...x...x...'), p8: grid('............x...'),
          },
          drumAccents: grid('x.x.x.x.x.x.x.x.'),
        },
        {
          label: 'D',
          populated: true,
          drumPattern: {
            bd: grid('xxxxxxxx........'), sd: grid('.x.x.x.x........'),
            ht: grid('........xxx.....'), mt: grid('...........xxx..'), lt: grid('..............xx'),
            cy: grid('x...............'),
          },
          drumAccents: grid('x.x.x.x.x..x..x.'),
        },
      ],
      // Clean punchy studio metal bus — strictly ZERO saturation / drive!
      channelFx: {
        driveEnabled: false, driveAmount: 0.0,
        eqEnabled: true, eqLow: 2.5, eqMid: -1.8, eqHigh: 2.8,
        compEnabled: true, compThreshold: -14, compRatio: 4.0, compAttack: 0.008, compRelease: 0.09,
      },
    },
  ],

  // =========================================================================
  // 15. Amina Strina V (16 Divide-Down String Machine & Vocal Choir Presets)
  // =========================================================================
  strina: [
    {
      name: '1974 Classic String Ensemble',
      category: 'Pad',
      params: {
        contraLevel: 0.38, celloLevel: 0.55, violaLevel: 0.72, violinLevel: 0.78,
        trumpetLevel: 0.18, hornLevel: 0.25, choirLevel: 0.0, choirVowel: 0.25,
        bassLevel: 0.65, paraphonic: true, crescendo: 0.22, sustain: 0.42, brilliance: 0.64,
        vibRate: 0.0, vibDepth: 0.0, vibDelay: 0.25,
        ensembleMode: 'classic', ensDepth: 0.68, ensRate: 0.5, stereoWidth: 0.82,
        phaserOn: false, phaserRate: 0.24, phaserDepth: 0.62, masterVol: 0.65,
      },
      macros: [{ id: 1, name: 'CHARACTER', value: 0.5, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'strina.brilliance', min: 0.25, max: 0.95, depth: 0.35, bipolar: true },
        { source: 'macro1', target: 'strina.ensDepth', min: 0.25, max: 0.95, depth: 0.3, bipolar: true },
      ],
    },
    {
      name: 'Oxygene Space Phaser Strings',
      category: 'Pad',
      params: {
        contraLevel: 0.22, celloLevel: 0.48, violaLevel: 0.82, violinLevel: 0.88,
        trumpetLevel: 0.0, hornLevel: 0.14, choirLevel: 0.18, choirVowel: 0.35,
        bassLevel: 0.45, paraphonic: true, crescendo: 0.38, sustain: 0.68, brilliance: 0.76,
        vibRate: 0.0, vibDepth: 0.0, vibDelay: 0.3,
        ensembleMode: 'stereo', ensDepth: 0.78, ensRate: 0.54, stereoWidth: 0.94,
        phaserOn: true, phaserRate: 0.18, phaserDepth: 0.82, masterVol: 0.64,
      },
    },
    {
      name: 'VP-33V Cathedral Choir Aah',
      category: 'Pad',
      params: {
        contraLevel: 0.12, celloLevel: 0.25, violaLevel: 0.34, violinLevel: 0.22,
        trumpetLevel: 0.0, hornLevel: 0.0, choirLevel: 0.94, choirVowel: 0.15,
        bassLevel: 0.32, paraphonic: false, crescendo: 0.42, sustain: 0.62, brilliance: 0.58,
        vibRate: 0.28, vibDepth: 0.18, vibDelay: 0.48,
        ensembleMode: 'choir', ensDepth: 0.74, ensRate: 0.46, stereoWidth: 0.9,
        phaserOn: false, phaserRate: 0.2, phaserDepth: 0.4, masterVol: 0.65,
      },
    },
    {
      name: 'Ethereal Vocal Ooh Pad',
      category: 'Pad',
      params: {
        contraLevel: 0.0, celloLevel: 0.18, violaLevel: 0.24, violinLevel: 0.14,
        trumpetLevel: 0.0, hornLevel: 0.1, choirLevel: 0.96, choirVowel: 0.88,
        bassLevel: 0.24, paraphonic: false, crescendo: 0.52, sustain: 0.76, brilliance: 0.44,
        vibRate: 0.22, vibDepth: 0.14, vibDelay: 0.55,
        ensembleMode: 'choir', ensDepth: 0.82, ensRate: 0.42, stereoWidth: 0.96,
        phaserOn: true, phaserRate: 0.12, phaserDepth: 0.42, masterVol: 0.65,
      },
    },
    {
      name: 'Disco Octave Violin Section',
      category: 'Brass & Poly',
      params: {
        contraLevel: 0.0, celloLevel: 0.18, violaLevel: 0.58, violinLevel: 0.96,
        trumpetLevel: 0.12, hornLevel: 0.0, choirLevel: 0.0, choirVowel: 0.5,
        bassLevel: 0.2, paraphonic: false, crescendo: 0.04, sustain: 0.24, brilliance: 0.86,
        vibRate: 0.38, vibDepth: 0.22, vibDelay: 0.2,
        ensembleMode: 'classic', ensDepth: 0.62, ensRate: 0.58, stereoWidth: 0.78,
        phaserOn: false, phaserRate: 0.24, phaserDepth: 0.5, masterVol: 0.64,
      },
    },
    {
      name: 'Warm French Horn & Cello',
      category: 'Brass & Poly',
      params: {
        contraLevel: 0.55, celloLevel: 0.86, violaLevel: 0.42, violinLevel: 0.16,
        trumpetLevel: 0.32, hornLevel: 0.88, choirLevel: 0.0, choirVowel: 0.2,
        bassLevel: 0.78, paraphonic: true, crescendo: 0.26, sustain: 0.48, brilliance: 0.46,
        vibRate: 0.18, vibDepth: 0.1, vibDelay: 0.4,
        ensembleMode: 'classic', ensDepth: 0.58, ensRate: 0.44, stereoWidth: 0.72,
        phaserOn: false, phaserRate: 0.2, phaserDepth: 0.5, masterVol: 0.65,
      },
    },
    {
      name: 'Full Symphony 6-Stop Tutti',
      category: 'Brass & Poly',
      params: {
        contraLevel: 0.68, celloLevel: 0.76, violaLevel: 0.78, violinLevel: 0.82,
        trumpetLevel: 0.56, hornLevel: 0.64, choirLevel: 0.36, choirVowel: 0.3,
        bassLevel: 0.82, paraphonic: true, crescendo: 0.28, sustain: 0.56, brilliance: 0.68,
        vibRate: 0.24, vibDepth: 0.12, vibDelay: 0.45,
        ensembleMode: 'stereo', ensDepth: 0.76, ensRate: 0.52, stereoWidth: 0.92,
        phaserOn: false, phaserRate: 0.22, phaserDepth: 0.5, masterVol: 0.63,
      },
    },
    {
      name: 'Bright Trumpet Brass Fanfare',
      category: 'Brass & Poly',
      params: {
        contraLevel: 0.2, celloLevel: 0.32, violaLevel: 0.26, violinLevel: 0.22,
        trumpetLevel: 0.96, hornLevel: 0.78, choirLevel: 0.0, choirVowel: 0.4,
        bassLevel: 0.48, paraphonic: false, crescendo: 0.08, sustain: 0.28, brilliance: 0.82,
        vibRate: 0.34, vibDepth: 0.16, vibDelay: 0.28,
        ensembleMode: 'classic', ensDepth: 0.46, ensRate: 0.5, stereoWidth: 0.68,
        phaserOn: false, phaserRate: 0.24, phaserDepth: 0.5, masterVol: 0.64,
      },
    },
    {
      name: 'Dry Divide-Down Harpsichord',
      category: 'Keys & Bells',
      params: {
        contraLevel: 0.14, celloLevel: 0.26, violaLevel: 0.64, violinLevel: 0.92,
        trumpetLevel: 0.28, hornLevel: 0.0, choirLevel: 0.0, choirVowel: 0.5,
        bassLevel: 0.35, paraphonic: false, crescendo: 0.0, sustain: 0.16, brilliance: 0.92,
        vibRate: 0.0, vibDepth: 0.0, vibDelay: 0.0,
        ensembleMode: 'off', ensDepth: 0.0, ensRate: 0.5, stereoWidth: 0.4,
        phaserOn: false, phaserRate: 0.2, phaserDepth: 0.4, masterVol: 0.66,
      },
    },
    {
      name: 'Dark Contra Bass Organ',
      category: 'Bass',
      params: {
        contraLevel: 0.96, celloLevel: 0.84, violaLevel: 0.18, violinLevel: 0.0,
        trumpetLevel: 0.0, hornLevel: 0.52, choirLevel: 0.0, choirVowel: 0.8,
        bassLevel: 0.96, paraphonic: true, crescendo: 0.06, sustain: 0.34, brilliance: 0.34,
        vibRate: 0.0, vibDepth: 0.0, vibDelay: 0.2,
        ensembleMode: 'classic', ensDepth: 0.42, ensRate: 0.42, stereoWidth: 0.52,
        phaserOn: false, phaserRate: 0.18, phaserDepth: 0.4, masterVol: 0.66,
      },
    },
    {
      name: 'Liquid Stereo Phaser Choir',
      category: 'Pad',
      params: {
        contraLevel: 0.16, celloLevel: 0.32, violaLevel: 0.48, violinLevel: 0.38,
        trumpetLevel: 0.0, hornLevel: 0.0, choirLevel: 0.88, choirVowel: 0.54,
        bassLevel: 0.4, paraphonic: false, crescendo: 0.46, sustain: 0.72, brilliance: 0.66,
        vibRate: 0.2, vibDepth: 0.12, vibDelay: 0.5,
        ensembleMode: 'choir', ensDepth: 0.8, ensRate: 0.48, stereoWidth: 0.96,
        phaserOn: true, phaserRate: 0.26, phaserDepth: 0.86, masterVol: 0.64,
      },
    },
    {
      name: 'Melancholy Chamber Viola',
      category: 'Lead',
      params: {
        contraLevel: 0.0, celloLevel: 0.46, violaLevel: 0.94, violinLevel: 0.42,
        trumpetLevel: 0.0, hornLevel: 0.0, choirLevel: 0.14, choirVowel: 0.28,
        bassLevel: 0.38, paraphonic: false, crescendo: 0.18, sustain: 0.4, brilliance: 0.54,
        vibRate: 0.36, vibDepth: 0.26, vibDelay: 0.32,
        ensembleMode: 'classic', ensDepth: 0.54, ensRate: 0.46, stereoWidth: 0.74,
        phaserOn: false, phaserRate: 0.2, phaserDepth: 0.5, masterVol: 0.65,
      },
    },
    {
      name: 'Krautrock Cosmic Wash',
      category: 'Pad',
      params: {
        contraLevel: 0.42, celloLevel: 0.62, violaLevel: 0.76, violinLevel: 0.84,
        trumpetLevel: 0.22, hornLevel: 0.36, choirLevel: 0.48, choirVowel: 0.64,
        bassLevel: 0.58, paraphonic: true, crescendo: 0.68, sustain: 0.88, brilliance: 0.72,
        vibRate: 0.16, vibDepth: 0.14, vibDelay: 0.6,
        ensembleMode: 'stereo', ensDepth: 0.9, ensRate: 0.62, stereoWidth: 1.0,
        phaserOn: true, phaserRate: 0.14, phaserDepth: 0.92, masterVol: 0.63,
      },
    },
    {
      name: 'New Wave Pluck Strings',
      category: 'Arp & Seq',
      params: {
        contraLevel: 0.18, celloLevel: 0.38, violaLevel: 0.74, violinLevel: 0.86,
        trumpetLevel: 0.24, hornLevel: 0.0, choirLevel: 0.0, choirVowel: 0.4,
        bassLevel: 0.46, paraphonic: false, crescendo: 0.01, sustain: 0.18, brilliance: 0.8,
        vibRate: 0.0, vibDepth: 0.0, vibDelay: 0.2,
        ensembleMode: 'stereo', ensDepth: 0.66, ensRate: 0.56, stereoWidth: 0.84,
        phaserOn: false, phaserRate: 0.3, phaserDepth: 0.5, masterVol: 0.65,
      },
    },
    {
      name: 'Solitary Tape String Solo',
      category: 'Lead',
      params: {
        contraLevel: 0.0, celloLevel: 0.28, violaLevel: 0.66, violinLevel: 0.88,
        trumpetLevel: 0.0, hornLevel: 0.18, choirLevel: 0.26, choirVowel: 0.42,
        bassLevel: 0.28, paraphonic: false, crescendo: 0.14, sustain: 0.38, brilliance: 0.48,
        vibRate: 0.42, vibDepth: 0.32, vibDelay: 0.24,
        ensembleMode: 'off', ensDepth: 0.0, ensRate: 0.5, stereoWidth: 0.5,
        phaserOn: true, phaserRate: 0.32, phaserDepth: 0.46, masterVol: 0.66,
      },
    },
    {
      name: 'Cinema Velvet Choir & Strings',
      category: 'Pad',
      params: {
        contraLevel: 0.44, celloLevel: 0.66, violaLevel: 0.72, violinLevel: 0.68,
        trumpetLevel: 0.0, hornLevel: 0.28, choirLevel: 0.78, choirVowel: 0.22,
        bassLevel: 0.64, paraphonic: false, crescendo: 0.44, sustain: 0.74, brilliance: 0.56,
        vibRate: 0.22, vibDepth: 0.14, vibDelay: 0.52,
        ensembleMode: 'choir', ensDepth: 0.76, ensRate: 0.48, stereoWidth: 0.94,
        phaserOn: false, phaserRate: 0.18, phaserDepth: 0.48, masterVol: 0.64,
      },
    },
    {
      "name": "Cathedral Shimmer Strings",
      "category": "Pad",
      "params": {
        "revision": "vp33v_1979",
        "violinLevel": 0.78,
        "violaLevel": 0.72,
        "celloLevel": 0.55,
        "contraLevel": 0.45,
        "bassLevel": 0.35,
        "choirLevel": 0.42,
        "choirVowel": 0.36,
        "ensembleMode": "stereo",
        "ensDepth": 0.72,
        "crescendo": 0.38,
        "sustain": 0.82,
        "brilliance": 0.62,
        "masterVol": 0.64
      },
      "channelFx": {
        "chainOrder": "reverb,mod,delay,eq,comp,drive",
        "reverbEnabled": true,
        "reverbModel": "shimmer_verb",
        "reverbSize": 0.84,
        "reverbMix": 0.4,
        "modEnabled": true,
        "modMode": "small_stone_vaser",
        "modRate": 0.18,
        "modDepth": 0.48,
        "modMix": 0.34
      }
    },
  ],

  // =========================================================================
  // 16. Bucha West 259 (16 Complex Oscillator, Wavefolder & Vactrol LPG Presets)
  // =========================================================================
  wc259: [
    {
      name: 'West Coast Wooden Bongo LPG',
      category: 'SFX & Perc',
      params: {
        waveMorph: 0.12, foldTimbre: 0.42, foldSymmetry: 0.5, subLevel: 0.2,
        modMode: 'track', modWave: 'sine', modCoarse: 0, modFine: 0.0,
        fmIndex: 0.18, amAmt: 0.0, modToFold: 0.0,
        lpgMode: 'both', lpgSpeed: 'med', lpgOffset: 0.08, lpgRes: 0.24, lpgDecay: 0.45, strikeAmt: 0.65,
        f1Attack: 0.005, f1Decay: 0.42, f1Curve: 0.65, f1Loop: false,
        f2Attack: 0.01, f2Decay: 0.32, f2Loop: false, f2ToFold: 0.48, f2ToFm: 0.15, f2ToPitch: 0.0,
        rndRate: 0.0, rndSmooth: 0.5, rndToFold: 0.0, rndToPitch: 0.0,
        polyMode: 'poly', glide: 0.0, masterVol: 0.65,
      },
      macros: [{ id: 1, name: 'CHARACTER', value: 0.5, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'wc259.foldTimbre', min: 0.1, max: 0.95, depth: 0.42, bipolar: true },
        { source: 'macro1', target: 'wc259.fmIndex', min: 0.0, max: 0.72, depth: 0.32, bipolar: true },
      ],
    },
    {
      name: 'Wavefolded Sub Growl Bass',
      category: 'Bass',
      params: {
        waveMorph: 0.08, foldTimbre: 0.78, foldSymmetry: 0.64, subLevel: 0.72,
        modMode: 'track', modWave: 'sine', modCoarse: -12, modFine: 0.04,
        fmIndex: 0.24, amAmt: 0.0, modToFold: 0.12,
        lpgMode: 'both', lpgSpeed: 'fast', lpgOffset: 0.06, lpgRes: 0.32, lpgDecay: 0.36, strikeAmt: 0.72,
        f1Attack: 0.002, f1Decay: 0.38, f1Curve: 0.72, f1Loop: false,
        f2Attack: 0.002, f2Decay: 0.24, f2Loop: false, f2ToFold: 0.64, f2ToFm: 0.22, f2ToPitch: 0.0,
        rndRate: 0.0, rndSmooth: 0.4, rndToFold: 0.0, rndToPitch: 0.0,
        polyMode: 'mono', glide: 0.14, masterVol: 0.65,
      },
    },
    {
      name: 'Thru-Zero FM Glass Marimba',
      category: 'Keys & Bells',
      params: {
        waveMorph: 0.0, foldTimbre: 0.16, foldSymmetry: 0.5, subLevel: 0.14,
        modMode: 'track', modWave: 'sine', modCoarse: 19, modFine: 0.0,
        fmIndex: 0.58, amAmt: 0.12, modToFold: 0.0,
        lpgMode: 'both', lpgSpeed: 'med', lpgOffset: 0.04, lpgRes: 0.18, lpgDecay: 0.52, strikeAmt: 0.84,
        f1Attack: 0.001, f1Decay: 0.5, f1Curve: 0.78, f1Loop: false,
        f2Attack: 0.001, f2Decay: 0.22, f2Loop: false, f2ToFold: 0.24, f2ToFm: 0.52, f2ToPitch: 0.0,
        rndRate: 0.0, rndSmooth: 0.5, rndToFold: 0.0, rndToPitch: 0.0,
        polyMode: 'poly', glide: 0.0, masterVol: 0.65,
      },
    },
    {
      name: 'Asymmetric Diode Brass Lead',
      category: 'Lead',
      params: {
        waveMorph: 0.36, foldTimbre: 0.68, foldSymmetry: 0.78, subLevel: 0.32,
        modMode: 'track', modWave: 'tri', modCoarse: 12, modFine: 0.06,
        fmIndex: 0.14, amAmt: 0.0, modToFold: 0.18,
        lpgMode: 'lpf', lpgSpeed: 'med', lpgOffset: 0.24, lpgRes: 0.28, lpgDecay: 0.58, strikeAmt: 0.35,
        f1Attack: 0.04, f1Decay: 0.65, f1Curve: 0.5, f1Loop: false,
        f2Attack: 0.05, f2Decay: 0.48, f2Loop: false, f2ToFold: 0.55, f2ToFm: 0.18, f2ToPitch: 0.0,
        rndRate: 0.0, rndSmooth: 0.5, rndToFold: 0.0, rndToPitch: 0.0,
        polyMode: 'unison', glide: 0.12, masterVol: 0.64,
      },
    },
    {
      name: 'Vactrol Slow Singing Pad',
      category: 'Pad',
      params: {
        waveMorph: 0.24, foldTimbre: 0.52, foldSymmetry: 0.42, subLevel: 0.45,
        modMode: 'track', modWave: 'sine', modCoarse: 7, modFine: 0.08,
        fmIndex: 0.12, amAmt: 0.08, modToFold: 0.22,
        lpgMode: 'both', lpgSpeed: 'slow', lpgOffset: 0.22, lpgRes: 0.36, lpgDecay: 0.84, strikeAmt: 0.18,
        f1Attack: 0.42, f1Decay: 0.85, f1Curve: 0.4, f1Loop: false,
        f2Attack: 0.36, f2Decay: 0.72, f2Loop: true, f2ToFold: 0.42, f2ToFm: 0.16, f2ToPitch: 0.0,
        rndRate: 0.18, rndSmooth: 0.86, rndToFold: 0.28, rndToPitch: 0.0,
        polyMode: 'poly', glide: 0.0, masterVol: 0.64,
      },
    },
    {
      name: 'Krell Generative Random Patch',
      category: 'Arp & Seq',
      params: {
        waveMorph: 0.28, foldTimbre: 0.58, foldSymmetry: 0.62, subLevel: 0.18,
        modMode: 'audio', modWave: 'sine', modCoarse: 14, modFine: 0.22,
        fmIndex: 0.38, amAmt: 0.16, modToFold: 0.32,
        lpgMode: 'both', lpgSpeed: 'med', lpgOffset: 0.06, lpgRes: 0.42, lpgDecay: 0.46, strikeAmt: 0.78,
        f1Attack: 0.008, f1Decay: 0.36, f1Curve: 0.7, f1Loop: true,
        f2Attack: 0.015, f2Decay: 0.28, f2Loop: true, f2ToFold: 0.58, f2ToFm: 0.34, f2ToPitch: 0.08,
        rndRate: 0.54, rndSmooth: 0.12, rndToFold: 0.68, rndToPitch: 0.42,
        polyMode: 'mono', glide: 0.0, masterVol: 0.64,
      },
    },
    {
      name: 'Metallic Ring-Mod Bell Gong',
      category: 'Keys & Bells',
      params: {
        waveMorph: 0.18, foldTimbre: 0.34, foldSymmetry: 0.36, subLevel: 0.08,
        modMode: 'track', modWave: 'sine', modCoarse: 17, modFine: 0.38,
        fmIndex: 0.44, amAmt: 0.72, modToFold: 0.26,
        lpgMode: 'both', lpgSpeed: 'slow', lpgOffset: 0.04, lpgRes: 0.28, lpgDecay: 0.86, strikeAmt: 0.88,
        f1Attack: 0.002, f1Decay: 0.82, f1Curve: 0.75, f1Loop: false,
        f2Attack: 0.002, f2Decay: 0.48, f2Loop: false, f2ToFold: 0.38, f2ToFm: 0.42, f2ToPitch: 0.0,
        rndRate: 0.0, rndSmooth: 0.5, rndToFold: 0.0, rndToPitch: 0.0,
        polyMode: 'poly', glide: 0.0, masterVol: 0.64,
      },
    },
    {
      name: 'Rubber Acid Bucha Pluck',
      category: 'Bass',
      params: {
        waveMorph: 0.48, foldTimbre: 0.64, foldSymmetry: 0.28, subLevel: 0.55,
        modMode: 'track', modWave: 'saw', modCoarse: 0, modFine: -0.05,
        fmIndex: 0.12, amAmt: 0.0, modToFold: 0.2,
        lpgMode: 'both', lpgSpeed: 'fast', lpgOffset: 0.04, lpgRes: 0.58, lpgDecay: 0.34, strikeAmt: 0.82,
        f1Attack: 0.001, f1Decay: 0.28, f1Curve: 0.82, f1Loop: false,
        f2Attack: 0.001, f2Decay: 0.22, f2Loop: false, f2ToFold: 0.72, f2ToFm: 0.18, f2ToPitch: -0.04,
        rndRate: 0.0, rndSmooth: 0.5, rndToFold: 0.0, rndToPitch: 0.0,
        polyMode: 'mono', glide: 0.08, masterVol: 0.65,
      },
    },
    {
      name: 'Looping Function Drone',
      category: 'Pad',
      params: {
        waveMorph: 0.16, foldTimbre: 0.46, foldSymmetry: 0.55, subLevel: 0.62,
        modMode: 'lo', modWave: 'tri', modCoarse: -12, modFine: 0.0,
        fmIndex: 0.08, amAmt: 0.18, modToFold: 0.56,
        lpgMode: 'both', lpgSpeed: 'slow', lpgOffset: 0.38, lpgRes: 0.44, lpgDecay: 0.76, strikeAmt: 0.2,
        f1Attack: 0.28, f1Decay: 0.52, f1Curve: 0.5, f1Loop: true,
        f2Attack: 0.18, f2Decay: 0.44, f2Loop: true, f2ToFold: 0.54, f2ToFm: 0.24, f2ToPitch: 0.0,
        rndRate: 0.24, rndSmooth: 0.78, rndToFold: 0.36, rndToPitch: 0.0,
        polyMode: 'poly', glide: 0.0, masterVol: 0.64,
      },
    },
    {
      name: 'Snappy VCA Wavefold Clav',
      category: 'Keys & Bells',
      params: {
        waveMorph: 0.58, foldTimbre: 0.72, foldSymmetry: 0.74, subLevel: 0.16,
        modMode: 'track', modWave: 'square', modCoarse: 12, modFine: 0.0,
        fmIndex: 0.08, amAmt: 0.0, modToFold: 0.14,
        lpgMode: 'vca', lpgSpeed: 'fast', lpgOffset: 0.02, lpgRes: 0.12, lpgDecay: 0.32, strikeAmt: 0.9,
        f1Attack: 0.001, f1Decay: 0.3, f1Curve: 0.78, f1Loop: false,
        f2Attack: 0.001, f2Decay: 0.18, f2Loop: false, f2ToFold: 0.62, f2ToFm: 0.1, f2ToPitch: 0.0,
        rndRate: 0.0, rndSmooth: 0.5, rndToFold: 0.0, rndToPitch: 0.0,
        polyMode: 'poly', glide: 0.0, masterVol: 0.65,
      },
    },
    {
      name: 'Liquid Sci-Fi Laser Zap',
      category: 'SFX & Perc',
      params: {
        waveMorph: 0.1, foldTimbre: 0.5, foldSymmetry: 0.5, subLevel: 0.12,
        modMode: 'audio', modWave: 'sine', modCoarse: 24, modFine: 0.14,
        fmIndex: 0.74, amAmt: 0.22, modToFold: 0.4,
        lpgMode: 'both', lpgSpeed: 'fast', lpgOffset: 0.04, lpgRes: 0.64, lpgDecay: 0.38, strikeAmt: 0.92,
        f1Attack: 0.001, f1Decay: 0.34, f1Curve: 0.85, f1Loop: false,
        f2Attack: 0.001, f2Decay: 0.16, f2Loop: false, f2ToFold: 0.45, f2ToFm: 0.68, f2ToPitch: 0.55,
        rndRate: 0.0, rndSmooth: 0.2, rndToFold: 0.0, rndToPitch: 0.0,
        polyMode: 'mono', glide: 0.0, masterVol: 0.64,
      },
    },
    {
      name: 'Harmonic Sine Overtones',
      category: 'Keys & Bells',
      params: {
        waveMorph: 0.0, foldTimbre: 0.38, foldSymmetry: 0.5, subLevel: 0.28,
        modMode: 'track', modWave: 'sine', modCoarse: 12, modFine: 0.0,
        fmIndex: 0.22, amAmt: 0.0, modToFold: 0.0,
        lpgMode: 'both', lpgSpeed: 'med', lpgOffset: 0.1, lpgRes: 0.18, lpgDecay: 0.62, strikeAmt: 0.52,
        f1Attack: 0.004, f1Decay: 0.58, f1Curve: 0.62, f1Loop: false,
        f2Attack: 0.012, f2Decay: 0.42, f2Loop: false, f2ToFold: 0.52, f2ToFm: 0.2, f2ToPitch: 0.0,
        rndRate: 0.0, rndSmooth: 0.5, rndToFold: 0.0, rndToPitch: 0.0,
        polyMode: 'poly', glide: 0.0, masterVol: 0.66,
      },
    },
    {
      name: 'Sub-Audio Wobble Fold Bass',
      category: 'Bass',
      params: {
        waveMorph: 0.22, foldTimbre: 0.74, foldSymmetry: 0.68, subLevel: 0.82,
        modMode: 'lo', modWave: 'sine', modCoarse: 0, modFine: 0.0,
        fmIndex: 0.06, amAmt: 0.0, modToFold: 0.64,
        lpgMode: 'lpf', lpgSpeed: 'med', lpgOffset: 0.26, lpgRes: 0.38, lpgDecay: 0.54, strikeAmt: 0.42,
        f1Attack: 0.005, f1Decay: 0.52, f1Curve: 0.58, f1Loop: false,
        f2Attack: 0.01, f2Decay: 0.36, f2Loop: false, f2ToFold: 0.46, f2ToFm: 0.0, f2ToPitch: 0.0,
        rndRate: 0.0, rndSmooth: 0.5, rndToFold: 0.0, rndToPitch: 0.0,
        polyMode: 'mono', glide: 0.16, masterVol: 0.65,
      },
    },
    {
      name: 'West Coast Kalimba Pluck',
      category: 'Keys & Bells',
      params: {
        waveMorph: 0.06, foldTimbre: 0.28, foldSymmetry: 0.48, subLevel: 0.1,
        modMode: 'track', modWave: 'tri', modCoarse: 24, modFine: 0.02,
        fmIndex: 0.32, amAmt: 0.1, modToFold: 0.0,
        lpgMode: 'both', lpgSpeed: 'fast', lpgOffset: 0.04, lpgRes: 0.26, lpgDecay: 0.42, strikeAmt: 0.86,
        f1Attack: 0.001, f1Decay: 0.38, f1Curve: 0.76, f1Loop: false,
        f2Attack: 0.001, f2Decay: 0.14, f2Loop: false, f2ToFold: 0.36, f2ToFm: 0.38, f2ToPitch: 0.04,
        rndRate: 0.0, rndSmooth: 0.5, rndToFold: 0.0, rndToPitch: 0.0,
        polyMode: 'poly', glide: 0.0, masterVol: 0.66,
      },
    },
    {
      name: 'Chaotic FM Fold Screamer',
      category: 'Lead',
      params: {
        waveMorph: 0.76, foldTimbre: 0.88, foldSymmetry: 0.84, subLevel: 0.25,
        modMode: 'track', modWave: 'saw', modCoarse: 7, modFine: -0.12,
        fmIndex: 0.64, amAmt: 0.34, modToFold: 0.48,
        lpgMode: 'lpf', lpgSpeed: 'fast', lpgOffset: 0.42, lpgRes: 0.46, lpgDecay: 0.48, strikeAmt: 0.55,
        f1Attack: 0.008, f1Decay: 0.54, f1Curve: 0.55, f1Loop: false,
        f2Attack: 0.01, f2Decay: 0.32, f2Loop: false, f2ToFold: 0.58, f2ToFm: 0.42, f2ToPitch: 0.0,
        rndRate: 0.0, rndSmooth: 0.5, rndToFold: 0.0, rndToPitch: 0.0,
        polyMode: 'unison', glide: 0.1, masterVol: 0.63,
      },
    },
    {
      name: 'Organic Vactrol Poly Keys',
      category: 'Keys & Bells',
      params: {
        waveMorph: 0.18, foldTimbre: 0.44, foldSymmetry: 0.54, subLevel: 0.24,
        modMode: 'track', modWave: 'sine', modCoarse: 12, modFine: 0.03,
        fmIndex: 0.16, amAmt: 0.04, modToFold: 0.08,
        lpgMode: 'both', lpgSpeed: 'med', lpgOffset: 0.12, lpgRes: 0.22, lpgDecay: 0.54, strikeAmt: 0.6,
        f1Attack: 0.004, f1Decay: 0.48, f1Curve: 0.64, f1Loop: false,
        f2Attack: 0.006, f2Decay: 0.34, f2Loop: false, f2ToFold: 0.44, f2ToFm: 0.18, f2ToPitch: 0.0,
        rndRate: 0.0, rndSmooth: 0.5, rndToFold: 0.0, rndToPitch: 0.0,
        polyMode: 'poly', glide: 0.0, masterVol: 0.65,
      },
    },
    {
      "name": "West-Coast Tape Marimba",
      "category": "Keys & Bells",
      "params": {
        "waveMorph": 0.15,
        "foldTimbre": 0.52,
        "foldSymmetry": 0.58,
        "fmIndex": 0.18,
        "lpgMode": "both",
        "lpgSpeed": "med",
        "lpgOffset": 0.08,
        "lpgRes": 0.24,
        "lpgDecay": 0.38,
        "strikeAmt": 0.72,
        "f1Attack": 0.003,
        "f1Decay": 0.26,
        "polyMode": "poly",
        "masterVol": 0.65
      },
      "channelFx": {
        "chainOrder": "delay,reverb,eq,comp,drive,mod",
        "delayEnabled": true,
        "delayModel": "space_vibe_201",
        "delayTimeL": 0.26,
        "delayTimeR": 0.39,
        "delayFeedback": 0.44,
        "delayMix": 0.32,
        "reverbEnabled": true,
        "reverbModel": "vrs_room",
        "reverbSize": 0.58,
        "reverbMix": 0.26
      }
    },
    {
      "name": "Folded Obsidian Lead",
      "category": "Lead",
      "params": {
        "waveMorph": 0.42,
        "foldTimbre": 0.78,
        "foldSymmetry": 0.38,
        "fmIndex": 0.36,
        "modToFold": 0.32,
        "lpgMode": "both",
        "lpgSpeed": "fast",
        "lpgOffset": 0.24,
        "lpgRes": 0.35,
        "lpgDecay": 0.58,
        "strikeAmt": 0.48,
        "f1Attack": 0.006,
        "f1Decay": 0.65,
        "polyMode": "mono",
        "glide": 0.14,
        "masterVol": 0.64
      },
      "channelFx": {
        "chainOrder": "drive,delay,reverb,mod,eq,comp",
        "driveEnabled": true,
        "driveModel": "west_fold",
        "driveAmount": 0.44,
        "driveTone": 0.6,
        "driveMix": 0.58,
        "delayEnabled": true,
        "delayModel": "duck_2290",
        "delayTimeL": 0.32,
        "delayTimeR": 0.48,
        "delayFeedback": 0.42,
        "delayMix": 0.3,
        "reverbEnabled": true,
        "reverbModel": "plate_140",
        "reverbSize": 0.64,
        "reverbMix": 0.24
      }
    },
  ],
};

import { V43_EXPANSION_PRESETS } from './presetsV43.ts';
import { V435_EXPANSION_PRESETS } from './presetsV435.ts';
import { V436_EXTRA_PRESETS } from './presetsV436.ts';
import { V437_PRESETS } from './presetsV437.ts';

// Clean non-drone West 259 lpgOffset floor (< 0.35 -> 0.0) so standard percussive/melodic patches decay to silence
if (SYNTH_PRESETS.wc259) {
  for (const p of SYNTH_PRESETS.wc259) {
    const off = Number(p.params.lpgOffset ?? 0);
    if (off > 0 && off < 0.35) {
      p.params.lpgOffset = 0.0;
    }
  }
}

// Append curated factory preset expansions.
for (const expansion of [V43_EXPANSION_PRESETS, V435_EXPANSION_PRESETS, V436_EXTRA_PRESETS, V437_PRESETS]) {
  for (const [instId, extraList] of Object.entries(expansion)) {
    if (!SYNTH_PRESETS[instId]) continue;
    for (const preset of extraList) {
      if (!SYNTH_PRESETS[instId].some((p) => p.name === preset.name)) {
        SYNTH_PRESETS[instId].push(preset);
      }
    }
  }
}

// Ensure velocity-sensitive melodic presets (and expressive Keys/Piano/Pluck presets — excluding Organs/Accordions)
// have controllable MOD VELOCITY -> voiceAmp, with linear velocity curve by default (user-selectable in MOD drawer).
const DRUM_INST_IDS = new Set(['d808', 'd909', 'leandrum', 'vdsv']);
for (const [instId, list] of Object.entries(SYNTH_PRESETS)) {
  for (const preset of list) {
    if (preset.name === 'INIT' || preset.category === 'Init') continue;
    if (typeof preset.params?.masterVol === 'number') {
      const mv = Math.max(0.55, Math.min(1.0, preset.params.masterVol));
      preset.params.masterVol = Number((0.64 + ((mv - 0.55) / 0.45) * 0.12).toFixed(3));
    }
  }
  if (DRUM_INST_IDS.has(instId)) continue;
  const voiceAmpTarget = `${instId}.voiceAmp`;
  for (const preset of list) {
    if (preset.name === 'INIT' || preset.category === 'Init') continue;
    const isFixedDynamics = /organ|accordion|musette/i.test(preset.name);
    if (isFixedDynamics) continue;
    const routes = preset.modRoutes ?? [];
    const hasVelRoute = routes.some((r) => r.source === 'velocity');
    const isKeysOrPiano =
      preset.category === 'Keys & Bells' ||
      /piano|ep\b|e-piano|tine|reed|clav|bell|marimba|vibe|harp|pluck|celesta|kalimba|steelpan/i.test(preset.name);
    if (!hasVelRoute && !isKeysOrPiano) continue;
    const hasVoiceAmp = routes.some((r) => r.source === 'velocity' && r.target === voiceAmpTarget);
    if (!hasVoiceAmp) {
      preset.modRoutes = [
        { source: 'velocity', target: voiceAmpTarget, min: isKeysOrPiano ? 0.08 : 0.16, max: 1.0, depth: 1.0 },
        ...routes,
      ];
    }
  }
}

// Preset color tags are user-defined (no default auto-coloring): users add colors via the
// right-click 8-color picker in the Preset Picker, persisted in userconfig.json.


