import { createDefaultFxState } from '../dsp/fx/masterRack.ts';
import { INSTRUMENTS } from './instruments.ts';
import { BPM_INSTRUMENT_IDS, CHANNEL_ORDER, type BpmInstrumentId } from './studioState.ts';

export type ParamKind = 'float' | 'int' | 'bool' | 'enum';
export type ParamScope = 'instrument' | 'globalFx' | 'channelFx' | 'mixer' | 'studio';

export interface StudioParamDef {
  canonicalId: string; // e.g. "ovxa.cutoff", "fx.global.reverbDecay", "mixer.vp8000.gain"
  vstId: number; // Deterministic collision-free 31-bit FNV-1a ID (1..0x7FFFFFFE)
  scope: ParamScope;
  instrumentId?: string;
  key: string;
  label: string;
  kind: ParamKind;
  min: number;
  max: number;
  step: number;
  defaultValue: number | string | boolean;
  options?: string[];
}

export function fnv1a31FromSeed(input: string, seed = 0x811c9dc5): number {
  let h = seed | 0;
  for (let i = 0; i < input.length; i++) {
    h ^= input.charCodeAt(i);
    h = Math.imul(h, 0x01000193);
  }
  const masked = (h >>> 0) & 0x7fffffff;
  return masked === 0 ? 1 : masked === 0x7fffffff ? 0x7ffffffe : masked;
}

export function fnv1a31(input: string): number {
  return fnv1a31FromSeed(input, 0x811c9dc5);
}

// Exact FNV-1a prefix seeds preserving all 1333 v32 VST3 parameter IDs across the v33 rebrand
const LEGACY_PREFIX_SEEDS: ReadonlyArray<readonly [string, number]> = [
  ['fx.modelv.', 0xa20e4420],
  ['mixer.modelv.', 0xc8888f09],
  ['modelv.', 0x30606316],
  ['fx.vp8000.', 0xbf3fa409],
  ['mixer.vp8000.', 0xa6cc7690],
  ['vp8000.', 0xfa1c66b3],
  ['fx.mvs20.', 0x7000ff29],
  ['mixer.mvs20.', 0x26e758a4],
  ['mvs20.', 0xd4a73f7f],
  ['fx.profit5.', 0x5e426558],
  ['mixer.profit5.', 0xc5dd12e5],
  ['profit5.', 0x1a54f2d6],
  ['fx.vuno106.', 0xb171d6b8],
  ['mixer.vuno106.', 0xd44826d3],
  ['vuno106.', 0x91c3349a],
  ['fx.ovxa.', 0x93424455],
  ['mixer.ovxa.', 0x4b8b93b0],
  ['ovxa.', 0xec9e19a3],
  ['fx.shlol.', 0xa9276036],
  ['mixer.shlol.', 0x67718c29],
  ['shlol.', 0x95982894],
  ['fx.xd7.', 0xdd7e6fa6],
  ['mixer.xd7.', 0xe44f2d71],
  ['xd7.', 0xbfd88cf4],
  ['fx.carp2600.', 0x0bdfb1fa],
  ['mixer.carp2600.', 0x96d30145],
  ['carp2600.', 0x662e77b8],
  ['fx.xpanda.', 0xff93fd0b],
  ['mixer.xpanda.', 0xa74ea3b8],
  ['xpanda.', 0xf168d79d],
  ['fx.d808.', 0xb56318bf],
  ['mixer.d808.', 0x2b73f53c],
  ['d808.', 0x549c4edd],
  ['fx.d909.', 0x98371877],
  ['mixer.d909.', 0x9bf968a4],
  ['d909.', 0xf3a8b4d5],
  ['fx.leandrum.', 0x9fcea466],
  ['mixer.leandrum.', 0x1144990b],
  ['leandrum.', 0x77177118],
  ['fx.vdsv.', 0x99f85d41],
  ['mixer.vdsv.', 0xc928d2ac],
  ['vdsv.', 0x66ea4a23],
];

const LEGACY_EXACT_VST_IDS: Record<string, number> = {
  'ovxa.svfMorph': 0x5fe8ac90,
  'ovxa.svfBandpass': 0x07647900,
};

const REGISTRY_LIST: StudioParamDef[] = [];
const BY_CANONICAL = new Map<string, StudioParamDef>();
const BY_VST_ID = new Map<number, StudioParamDef>();

function allocVstId(canonicalId: string): number {
  let candidate: number;
  if (canonicalId in LEGACY_EXACT_VST_IDS) {
    candidate = LEGACY_EXACT_VST_IDS[canonicalId];
  } else {
    candidate = fnv1a31(canonicalId);
    for (const [pfx, seed] of LEGACY_PREFIX_SEEDS) {
      if (canonicalId.startsWith(pfx)) {
        candidate = fnv1a31FromSeed(canonicalId.slice(pfx.length), seed);
        break;
      }
    }
  }
  while (BY_VST_ID.has(candidate)) {
    candidate = candidate >= 0x7ffffffe ? 1 : candidate + 1;
  }
  return candidate;
}

function addParam(def: Omit<StudioParamDef, 'vstId'>): void {
  if (BY_CANONICAL.has(def.canonicalId)) {
    throw new Error(`Duplicate canonical param ID: ${def.canonicalId}`);
  }
  const vstId = allocVstId(def.canonicalId);
  const full: StudioParamDef = { ...def, vstId };
  REGISTRY_LIST.push(full);
  BY_CANONICAL.set(full.canonicalId, full);
  BY_VST_ID.set(full.vstId, full);
}

function instFloat(
  instrumentId: string,
  key: string,
  label: string,
  defaultValue: number,
  min = 0,
  max = 1,
  step = 0
): void {
  addParam({
    canonicalId: `${instrumentId}.${key}`,
    scope: 'instrument',
    instrumentId,
    key,
    label,
    kind: 'float',
    min,
    max,
    step,
    defaultValue,
  });
}

function instInt(instrumentId: string, key: string, label: string, defaultValue: number, min: number, max: number): void {
  addParam({
    canonicalId: `${instrumentId}.${key}`,
    scope: 'instrument',
    instrumentId,
    key,
    label,
    kind: 'int',
    min,
    max,
    step: 1,
    defaultValue,
  });
}

function instBool(instrumentId: string, key: string, label: string, defaultValue: boolean): void {
  addParam({
    canonicalId: `${instrumentId}.${key}`,
    scope: 'instrument',
    instrumentId,
    key,
    label,
    kind: 'bool',
    min: 0,
    max: 1,
    step: 1,
    defaultValue,
  });
}

function instEnum(instrumentId: string, key: string, label: string, options: string[], defaultValue: string): void {
  addParam({
    canonicalId: `${instrumentId}.${key}`,
    scope: 'instrument',
    instrumentId,
    key,
    label,
    kind: 'enum',
    min: 0,
    max: Math.max(1, options.length - 1),
    step: 1,
    defaultValue,
    options,
  });
}

// ---------------------------------------------------------------------------
// 1. Instrument Hardware Revisions (all 12 instruments)
// ---------------------------------------------------------------------------
for (const inst of INSTRUMENTS) {
  if (inst.revisions.length < 2) continue; // A fixed revision has no selectable VST parameter.
  instEnum(
    inst.id,
    'revision',
    `${inst.parodyName} Revision`,
    inst.revisions.map((r) => r.id),
    inst.revisions[0].id
  );
}

// ---------------------------------------------------------------------------
// 2. MOO-D
// ---------------------------------------------------------------------------
instFloat('modelv', 'tune', 'Tune', 0, -1, 1);
instFloat('modelv', 'glide', 'Glide', 0.05);
instFloat('modelv', 'modMix', 'Mod Mix', 0);
instBool('modelv', 'glideOn', 'Glide On', true);
instBool('modelv', 'osc3Control', 'Osc 3 Ctrl', true);
instBool('modelv', 'oscModOn', 'Osc Mod', false);
instBool('modelv', 'filterModOn', 'Filter Mod', false);
instEnum('modelv', 'osc1Range', 'Osc 1 Range', ['32', '16', '8', '4', '2'], '8');
instInt('modelv', 'osc1Wave', 'Osc 1 Wave', 2, 0, 5);
instBool('modelv', 'osc1On', 'Osc 1 On', true);
instFloat('modelv', 'osc1Vol', 'Osc 1 Vol', 0.85);
instEnum('modelv', 'osc2Range', 'Osc 2 Range', ['32', '16', '8', '4', '2'], '8');
instFloat('modelv', 'osc2Detune', 'Osc 2 Freq', 0, -7, 7);
instInt('modelv', 'osc2Wave', 'Osc 2 Wave', 2, 0, 5);
instBool('modelv', 'osc2On', 'Osc 2 On', true);
instFloat('modelv', 'osc2Vol', 'Osc 2 Vol', 0.75);
instEnum('modelv', 'osc3Range', 'Osc 3 Range', ['LO', '32', '16', '8', '4', '2'], '16');
instFloat('modelv', 'osc3Detune', 'Osc 3 Freq', 0, -7, 7);
instInt('modelv', 'osc3Wave', 'Osc 3 Wave', 2, 0, 5);
instBool('modelv', 'osc3On', 'Osc 3 On', true);
instFloat('modelv', 'osc3Vol', 'Osc 3 Vol', 0.6);
instFloat('modelv', 'noiseVol', 'Noise Vol', 0.25);
instBool('modelv', 'noiseOn', 'Noise On', false);
instEnum('modelv', 'noiseType', 'Noise Color', ['white', 'pink'], 'white');
instFloat('modelv', 'cutoff', 'Cutoff', 0.55);
instFloat('modelv', 'emphasis', 'Emphasis', 0.35);
instFloat('modelv', 'contourAmt', 'Contour Amt', 0.65);
instBool('modelv', 'kbdCtrl1', 'Kbd Ctrl 1/3', true);
instBool('modelv', 'kbdCtrl2', 'Kbd Ctrl 2/3', true);
instFloat('modelv', 'fltAttack', 'Filter Attack', 0.005);
instFloat('modelv', 'fltDecay', 'Filter Decay', 0.35);
instFloat('modelv', 'fltSustain', 'Filter Sustain', 0.25);
instFloat('modelv', 'ampAttack', 'Loudness Attack', 0.004);
instFloat('modelv', 'ampDecay', 'Loudness Decay', 0.38);
instFloat('modelv', 'ampSustain', 'Loudness Sustain', 0.75);
instBool('modelv', 'decaySwitch', 'Decay Switch', true);
instFloat('modelv', 'masterVol', 'Master Volume', 0.65);
instBool('modelv', 'a440On', 'A440 Calibrator', false);

// ---------------------------------------------------------------------------
// 3. HS8000
// ---------------------------------------------------------------------------
instFloat('vp8000', 'oscBalance', 'Osc Balance', 0.22);
instFloat('vp8000', 'xmod', 'Cross Mod', 0);
instFloat('vp8000', 'pitchEnvDepth', 'Pitch Env Depth', 0, -1, 1);
instFloat('vp8000', 'pitchEnvDecay', 'Pitch Env Decay', 0.15);
instEnum('vp8000', 'osc1Wave', 'Osc 1 Wave', ['hypersaw', 'feedback', 'tri_mod', 'noise', 'saw', 'square'], 'hypersaw');
instFloat('vp8000', 'osc1Ctrl1', 'Osc 1 Ctrl 1', 0.62);
instFloat('vp8000', 'osc1Ctrl2', 'Osc 1 Ctrl 2', 0.72);
instEnum('vp8000', 'osc2Wave', 'Osc 2 Wave', ['saw', 'square', 'tri', 'noise'], 'saw');
instInt('vp8000', 'osc2Range', 'Osc 2 Range', 0, -24, 24);
instFloat('vp8000', 'osc2Fine', 'Osc 2 Fine', 0, -1, 1);
instFloat('vp8000', 'osc2Pw', 'Osc 2 PW', 0.5, 0.06, 0.94);
instBool('vp8000', 'osc2Sync', 'Osc 2 Sync', false);
instBool('vp8000', 'ringMod', 'Ring Mod', false);
instFloat('vp8000', 'lfo1Rate', 'LFO 1 Rate', 0.32);
instEnum('vp8000', 'lfo1Shape', 'LFO 1 Wave', ['tri', 'saw', 'square', 'sh'], 'tri');
instFloat('vp8000', 'lfo1PitchAmt', 'LFO 1 Pitch', 0);
instFloat('vp8000', 'lfo2Rate', 'LFO 2 Rate', 0.28);
instFloat('vp8000', 'lfo2CtrlAmt', 'LFO 2 Ctrl', 0);
instEnum('vp8000', 'filterType', 'Filter Type', ['lpf', 'bpf', 'hpf'], 'lpf');
instBool('vp8000', 'slope24', '24dB Slope', true);
instFloat('vp8000', 'cutoff', 'Cutoff', 0.68);
instFloat('vp8000', 'resonance', 'Resonance', 0.24);
instFloat('vp8000', 'fltEnvAmt', 'Filter Env Amt', 0.48, -1, 1);
instFloat('vp8000', 'keyFollow', 'Key Follow', 0.6);
instFloat('vp8000', 'fltLfoAmt', 'Filter LFO', 0);
instFloat('vp8000', 'fltAttack', 'Filter Attack', 0.008);
instFloat('vp8000', 'fltDecay', 'Filter Decay', 0.42);
instFloat('vp8000', 'fltSustain', 'Filter Sustain', 0.45);
instFloat('vp8000', 'fltRelease', 'Filter Release', 0.35);
instFloat('vp8000', 'ampAttack', 'Amp Attack', 0.006);
instFloat('vp8000', 'ampDecay', 'Amp Decay', 0.35);
instFloat('vp8000', 'ampSustain', 'Amp Sustain', 0.85);
instFloat('vp8000', 'ampRelease', 'Amp Release', 0.32);
instBool('vp8000', 'unison', 'Unison', false);
instEnum('vp8000', 'unisonMode', 'Unison Mode', ['mono', 'poly'], 'poly');
instFloat('vp8000', 'unisonDetune', 'Unison Detune', 0.38);
instFloat('vp8000', 'portamento', 'Portamento', 0);
instFloat('vp8000', 'toneBass', 'Bass EQ', 0.55);
instFloat('vp8000', 'toneTreble', 'Treble EQ', 0.58);
instFloat('vp8000', 'chorusMix', 'Chorus Mix', 0.28);
instFloat('vp8000', 'delayTime', 'Delay Time', 0.35);
instFloat('vp8000', 'delayFeedback', 'Delay Fbk', 0.3);
instFloat('vp8000', 'delayMix', 'Delay Mix', 0.12);
instFloat('vp8000', 'masterVol', 'Master Volume', 0.65);

// ---------------------------------------------------------------------------
// 4. MS-XX
// ---------------------------------------------------------------------------
instInt('mvs20', 'vco1Wave', 'VCO 1 Wave', 1, 0, 3);
instFloat('mvs20', 'vco1Pw', 'VCO 1 PW', 0.35, 0.08, 0.92);
instEnum('mvs20', 'vco1Scale', 'VCO 1 Scale', ['32', '16', '8', '4'], '8');
instInt('mvs20', 'vco2Wave', 'VCO 2 Wave', 0, 0, 3);
instFloat('mvs20', 'vco2Pitch', 'VCO 2 Pitch', 0, -12, 12);
instEnum('mvs20', 'vco2Scale', 'VCO 2 Scale', ['16', '8', '4', '2'], '4');
instFloat('mvs20', 'vco1Level', 'VCO 1 Level', 0.78);
instFloat('mvs20', 'vco2Level', 'VCO 2 Level', 0.72);
instFloat('mvs20', 'portamento', 'Portamento', 0.05);
instFloat('mvs20', 'masterTune', 'Master Tune', 0, -1, 1);
instFloat('mvs20', 'hpfCutoff', 'HPF Cutoff', 0.08);
instFloat('mvs20', 'hpfPeak', 'HPF Peak', 0.2);
instFloat('mvs20', 'hpfMgAmt', 'HPF MG/Ext', 0);
instFloat('mvs20', 'hpfEg2Amt', 'HPF EG2/Ext', 0);
instFloat('mvs20', 'lpfCutoff', 'LPF Cutoff', 0.68);
instFloat('mvs20', 'lpfPeak', 'LPF Peak', 0.45);
instFloat('mvs20', 'mgFilterAmt', 'LPF MG/Ext', 0);
instFloat('mvs20', 'eg2FilterAmt', 'LPF EG2/Ext', 0.55);
instFloat('mvs20', 'mgRate', 'MG Rate', 0.35);
instFloat('mvs20', 'mgShape', 'MG Shape', 0.5, 0.02, 0.98);
instFloat('mvs20', 'modAmt', 'Total Mod Amt', 1.0, 0, 1.5);
instFloat('mvs20', 'mgPitchAmt', 'MG -> VCO', 0);
instFloat('mvs20', 'eg1Attack', 'EG1 Attack', 0.02);
instFloat('mvs20', 'eg1Release', 'EG1 Release', 0.35);
instFloat('mvs20', 'eg1PitchAmt', 'EG1 -> VCO', 0);
instFloat('mvs20', 'eg2Hold', 'EG2 Hold', 0);
instFloat('mvs20', 'eg2Attack', 'EG2 Attack', 0.005);
instFloat('mvs20', 'eg2Decay', 'EG2 Decay', 0.35);
instFloat('mvs20', 'eg2Sustain', 'EG2 Sustain', 0.7);
instFloat('mvs20', 'eg2Release', 'EG2 Release', 0.28);
instFloat('mvs20', 'masterVol', 'Master Volume', 0.65);
instFloat('mvs20', 'eg1Delay', 'EG1 Delay', 0);

// ---------------------------------------------------------------------------
// 5. Prompt-5
// ---------------------------------------------------------------------------
instFloat('profit5', 'polyFltEnvAmt', 'Poly Filter Env', 0);
instFloat('profit5', 'polyOscBAmt', 'Poly Osc B', 0);
instBool('profit5', 'polyDestFreqA', 'Poly -> Freq A', false);
instBool('profit5', 'polyDestPwA', 'Poly -> PW A', false);
instBool('profit5', 'polyDestFilter', 'Poly -> Filter', false);
instFloat('profit5', 'lfoRate', 'LFO Rate', 0.35);
instFloat('profit5', 'lfoInitialAmt', 'LFO Initial Amt', 0);
instEnum('profit5', 'lfoShape', 'LFO Shape', ['saw', 'tri', 'square'], 'tri');
instBool('profit5', 'wheelDestFreqA', 'Wheel -> Freq A', true);
instBool('profit5', 'wheelDestFreqB', 'Wheel -> Freq B', true);
instBool('profit5', 'wheelDestPw', 'Wheel -> PW', false);
instBool('profit5', 'wheelDestFilter', 'Wheel -> Filter', false);
instInt('profit5', 'oscAFreq', 'Osc A Freq', 0, -24, 24);
instFloat('profit5', 'oscAPw', 'Osc A PW', 0.5, 0.05, 0.95);
instBool('profit5', 'oscASaw', 'Osc A Saw', true);
instBool('profit5', 'oscAPulse', 'Osc A Pulse', false);
instBool('profit5', 'oscASync', 'Osc A Sync', false);
instInt('profit5', 'oscBFreq', 'Osc B Freq', -12, -24, 24);
instFloat('profit5', 'oscBFine', 'Osc B Fine', 0, -0.5, 0.5);
instFloat('profit5', 'oscBPw', 'Osc B PW', 0.5, 0.05, 0.95);
instBool('profit5', 'oscBSaw', 'Osc B Saw', true);
instBool('profit5', 'oscBTri', 'Osc B Tri', false);
instBool('profit5', 'oscBPulse', 'Osc B Pulse', false);
instBool('profit5', 'oscBLowFreq', 'Osc B Lo Freq', false);
instBool('profit5', 'oscBKbd', 'Osc B Kbd', true);
instFloat('profit5', 'oscALevel', 'Osc A Level', 0.75);
instFloat('profit5', 'oscBLevel', 'Osc B Level', 0.72);
instFloat('profit5', 'noiseLevel', 'Noise Level', 0);
instFloat('profit5', 'cutoff', 'Cutoff', 0.52);
instFloat('profit5', 'resonance', 'Resonance', 0.28);
instFloat('profit5', 'fltEnvAmt', 'Filter Env Amt', 0.55);
instBool('profit5', 'kbdTrack', 'Kbd Track', true);
instFloat('profit5', 'fltAttack', 'Filter Attack', 0.008);
instFloat('profit5', 'fltDecay', 'Filter Decay', 0.45);
instFloat('profit5', 'fltSustain', 'Filter Sustain', 0.35);
instFloat('profit5', 'fltRelease', 'Filter Release', 0.38);
instFloat('profit5', 'ampAttack', 'Amp Attack', 0.006);
instFloat('profit5', 'ampDecay', 'Amp Decay', 0.4);
instFloat('profit5', 'ampSustain', 'Amp Sustain', 0.75);
instFloat('profit5', 'ampRelease', 'Amp Release', 0.42);
instBool('profit5', 'unison', 'Unison', false);
instEnum('profit5', 'unisonMode', 'Unison Mode', ['mono', 'poly'], 'mono');
instFloat('profit5', 'unisonDetune', 'Unison Detune', 0.35);
instFloat('profit5', 'glide', 'Glide', 0);
instFloat('profit5', 'masterVol', 'Master Volume', 0.65);

// ---------------------------------------------------------------------------
// 6. VU106
// ---------------------------------------------------------------------------
instFloat('vuno106', 'lfoRate', 'LFO Rate', 0.35);
instFloat('vuno106', 'lfoDelay', 'LFO Delay', 0.1);
instEnum('vuno106', 'range', 'DCO Range', ['16', '8', '4'], '8');
instBool('vuno106', 'pulseOn', 'Pulse On', true);
instBool('vuno106', 'sawOn', 'Saw On', true);
instEnum('vuno106', 'pwmMode', 'PWM Mode', ['lfo', 'man', 'env'], 'lfo');
instFloat('vuno106', 'lfoPitchAmt', 'DCO LFO Amt', 0);
instFloat('vuno106', 'pwmAmt', 'DCO PWM Amt', 0.45);
instFloat('vuno106', 'subLevel', 'Sub Level', 0.45);
instFloat('vuno106', 'noiseLevel', 'Noise Level', 0.03);
instInt('vuno106', 'hpfMode', 'HPF Mode', 0, 0, 3);
instFloat('vuno106', 'cutoff', 'VCF Freq', 0.48);
instFloat('vuno106', 'resonance', 'VCF Res', 0.25);
instFloat('vuno106', 'envAmt', 'VCF Env', 0.45);
instFloat('vuno106', 'lfoFilterAmt', 'VCF LFO', 0);
instFloat('vuno106', 'kbdTrack', 'VCF Kybd', 0.5);
instInt('vuno106', 'envPolarity', 'Env Polarity', 1, -1, 1);
instEnum('vuno106', 'vcaMode', 'VCA Mode', ['env', 'gate'], 'env');
instFloat('vuno106', 'vcaLevel', 'VCA Level', 0.65);
instFloat('vuno106', 'attack', 'Attack', 0.01);
instFloat('vuno106', 'decay', 'Decay', 0.42);
instFloat('vuno106', 'sustain', 'Sustain', 0.58);
instFloat('vuno106', 'release', 'Release', 0.36);
instInt('vuno106', 'chorusMode', 'Chorus Mode', 1, 0, 3);
instBool('vuno106', 'bbdNoise', 'BBD Noise', true);
instBool('vuno106', 'unison', 'Unison', false);
instEnum('vuno106', 'unisonMode', 'Unison Mode', ['mono', 'poly'], 'poly');
instFloat('vuno106', 'unisonDetune', 'Unison Detune', 0.35);

// ---------------------------------------------------------------------------
// 7. V-Xa
// ---------------------------------------------------------------------------
instFloat('ovxa', 'masterVol', 'Master Volume', 0.65);
instFloat('ovxa', 'panSpread', 'Pan Spread', 0.75);
instBool('ovxa', 'unison', 'Unison', false);
instEnum('ovxa', 'unisonMode', 'Unison Mode', ['mono', 'poly'], 'mono');
instFloat('ovxa', 'unisonDetune', 'Unison Detune', 0.42);
instFloat('ovxa', 'lfoRate', 'LFO Rate', 0.3);
instEnum('ovxa', 'lfoShape', 'LFO Wave', ['sine', 'tri', 'saw', 'rev_saw', 'square', 'sh'], 'sine');
instFloat('ovxa', 'lfoOscAmt', 'Osc Mod', 0);
instFloat('ovxa', 'lfoFltAmt', 'Filter Mod', 0);
instFloat('ovxa', 'lfoPwmAmt', 'PWM Mod', 0);
instInt('ovxa', 'osc1Pitch', 'Osc 1 Freq', 0, -24, 24);
instBool('ovxa', 'osc1Saw', 'Osc 1 Saw', true);
instBool('ovxa', 'osc1Pulse', 'Osc 1 Pulse', false);
instInt('ovxa', 'osc2Pitch', 'Osc 2 Freq', 0, -24, 24);
instFloat('ovxa', 'osc2Detune', 'Osc 2 Detune', 0, -0.6, 0.6);
instBool('ovxa', 'osc2Saw', 'Osc 2 Saw', true);
instBool('ovxa', 'osc2Pulse', 'Osc 2 Pulse', false);
instFloat('ovxa', 'pw', 'Pulse Width', 0.5, 0.05, 0.95);
instBool('ovxa', 'osc2Sync', 'Hard Sync', false);
instFloat('ovxa', 'xmod', 'Cross Mod', 0);
instFloat('ovxa', 'noiseLevel', 'Noise Level', 0);
instFloat('ovxa', 'cutoff', 'Filter Cutoff', 0.52);
instFloat('ovxa', 'resonance', 'Resonance', 0.25);
instFloat('ovxa', 'fltEnvAmt', 'Filter Env Amt', 0.5);
instFloat('ovxa', 'svfMorph', 'LP-N-HP Morph', 0);
instBool('ovxa', 'svfBandpass', 'SVF Bandpass', false);
instBool('ovxa', 'kbdTrack', 'Kbd Track', true);
instFloat('ovxa', 'fltAttack', 'Filter Attack', 0.02);
instFloat('ovxa', 'fltDecay', 'Filter Decay', 0.42);
instFloat('ovxa', 'fltSustain', 'Filter Sustain', 0.55);
instFloat('ovxa', 'fltRelease', 'Filter Release', 0.35);
instFloat('ovxa', 'ampAttack', 'Amp Attack', 0.01);
instFloat('ovxa', 'ampDecay', 'Amp Decay', 0.35);
instFloat('ovxa', 'ampSustain', 'Amp Sustain', 0.85);
instFloat('ovxa', 'ampRelease', 'Amp Release', 0.35);
instFloat('ovxa', 'fEnvOsc2', 'F-Env -> Osc 2', 0);
instBool('ovxa', 'vco2Half', 'Osc 2 Half', false);

// ---------------------------------------------------------------------------
// 8. SH-LOL
// ---------------------------------------------------------------------------
instFloat('shlol', 'lfoRate', 'LFO Rate', 0.35);
instEnum('shlol', 'lfoShape', 'LFO Wave', ['tri', 'square', 'sh', 'saw'], 'tri');
instEnum('shlol', 'range', 'VCO Range', ['16', '8', '4', '2'], '8');
instFloat('shlol', 'vcoMod', 'VCO Mod', 0);
instFloat('shlol', 'pwmAmt', 'PWM Amt', 0.25);
instEnum('shlol', 'pwmSource', 'PWM Source', ['man', 'lfo', 'env'], 'lfo');
instFloat('shlol', 'tune', 'Tune', 0, -1, 1);
instFloat('shlol', 'portamento', 'Portamento', 0.04);
instFloat('shlol', 'pulseLevel', 'Pulse Level', 0.6);
instFloat('shlol', 'sawLevel', 'Saw Level', 0.8);
instFloat('shlol', 'subLevel', 'Sub Level', 0.55);
instEnum('shlol', 'subMode', 'Sub Mode', ['1oct', '2oct_sq', '2oct_pulse'], '1oct');
instFloat('shlol', 'noiseLevel', 'Noise Level', 0);
instFloat('shlol', 'cutoff', 'VCF Freq', 0.45);
instFloat('shlol', 'resonance', 'VCF Res', 0.4);
instFloat('shlol', 'envAmt', 'VCF Env', 0.65);
instFloat('shlol', 'modAmt', 'VCF Mod', 0);
instFloat('shlol', 'kbdTrack', 'VCF Kybd', 0.6);
instEnum('shlol', 'vcaMode', 'VCA Mode', ['env', 'gate'], 'env');
instFloat('shlol', 'attack', 'Attack', 0.003);
instFloat('shlol', 'decay', 'Decay', 0.32);
instFloat('shlol', 'sustain', 'Sustain', 0.45);
instFloat('shlol', 'release', 'Release', 0.2);
instFloat('shlol', 'masterVol', 'Master Volume', 0.65);
instEnum('shlol', 'arpMode', 'Arp Mode', ['off', 'up', 'down', 'updown'], 'off');
instInt('shlol', 'bpm', 'Seq BPM', 124, 60, 200);

// ---------------------------------------------------------------------------
// 9. Yahaha XD7 (Global + 6 Operators)
// ---------------------------------------------------------------------------
instInt('xd7', 'algorithm', 'Algorithm', 5, 1, 32);
instInt('xd7', 'feedback', 'Feedback', 6, 0, 7);
instInt('xd7', 'transpose', 'Transpose', 0, -24, 24);
instInt('xd7', 'lfoSpeed', 'LFO Speed', 34, 0, 99);
instInt('xd7', 'lfoPmd', 'LFO PMD', 0, 0, 99);
instInt('xd7', 'lfoAmd', 'LFO AMD', 0, 0, 99);
instEnum('xd7', 'lfoWave', 'LFO Wave', ['tri', 'sine', 'saw', 'square', 'sh'], 'tri');
instFloat('xd7', 'masterVol', 'Master Volume', 0.65);
for (let op = 1; op <= 6; op++) {
  const pfx = `op${op}.`;
  instBool('xd7', `${pfx}on`, `Op${op} Active`, true);
  instInt('xd7', `${pfx}level`, `Op${op} Level`, 99, 0, 99);
  instFloat('xd7', `${pfx}ratio`, `Op${op} Ratio`, op === 2 ? 14 : 1, 0.5, 16, 0.05);
  instInt('xd7', `${pfx}detune`, `Op${op} Detune`, 0, -7, 7);
  instInt('xd7', `${pfx}velSens`, `Op${op} Vel Sens`, 2, 0, 7);
  instInt('xd7', `${pfx}r1`, `Op${op} EG R1`, 95, 0, 99);
  instInt('xd7', `${pfx}r2`, `Op${op} EG R2`, 55, 0, 99);
  instInt('xd7', `${pfx}r3`, `Op${op} EG R3`, 35, 0, 99);
  instInt('xd7', `${pfx}r4`, `Op${op} EG R4`, 65, 0, 99);
  instInt('xd7', `${pfx}l1`, `Op${op} EG L1`, 99, 0, 99);
  instInt('xd7', `${pfx}l2`, `Op${op} EG L2`, 85, 0, 99);
  instInt('xd7', `${pfx}l3`, `Op${op} EG L3`, 60, 0, 99);
  instInt('xd7', `${pfx}l4`, `Op${op} EG L4`, 0, 0, 99);
}

// ---------------------------------------------------------------------------
// 10. CARP 26
// ---------------------------------------------------------------------------
instInt('carp2600', 'vco1Coarse', 'VCO 1 Coarse', 0, -24, 24);
instFloat('carp2600', 'vco1Fine', 'VCO 1 Fine', 0, -1, 1);
instInt('carp2600', 'vco1Wave', 'VCO 1 Wave', 0, 0, 2);
instBool('carp2600', 'vco1LfMode', 'VCO 1 LF Mode', false);
instInt('carp2600', 'vco2Coarse', 'VCO 2 Coarse', 0, -24, 24);
instFloat('carp2600', 'vco2Fine', 'VCO 2 Fine', 0, -1, 1);
instFloat('carp2600', 'vco2Pw', 'VCO 2 PW', 0.45, 0.05, 0.95);
instFloat('carp2600', 'vco2FmAmt', 'VCO 2 ADSR FM', 0);
instInt('carp2600', 'vco2Wave', 'VCO 2 Wave', 0, 0, 3);
instBool('carp2600', 'vco2Sync', 'VCO 2 Sync', false);
instInt('carp2600', 'vco3Coarse', 'VCO 3 Coarse', -12, -24, 24);
instFloat('carp2600', 'vco3Fine', 'VCO 3 Fine', 0, -1, 1);
instInt('carp2600', 'vco3Wave', 'VCO 3 Wave', 0, 0, 2);
instBool('carp2600', 'vco3LfMode', 'VCO 3 LF Mode', false);
instFloat('carp2600', 'shRate', 'S&H Rate', 0.35);
instFloat('carp2600', 'shVcoMod', 'S&H -> VCO', 0);
instFloat('carp2600', 'shFilterMod', 'S&H -> VCF', 0);
instEnum('carp2600', 'noiseColor', 'Noise Color', ['white', 'pink'], 'white');
instFloat('carp2600', 'vco1Level', 'VCO 1 Level', 0.72);
instFloat('carp2600', 'vco2Level', 'VCO 2 Level', 0.7);
instFloat('carp2600', 'vco3Level', 'VCO 3 Level', 0.55);
instFloat('carp2600', 'ringModLevel', 'Ring Mod Level', 0);
instFloat('carp2600', 'noiseLevel', 'Noise Level', 0);
instFloat('carp2600', 'cutoff', 'VCF Cutoff', 0.54);
instFloat('carp2600', 'resonance', 'VCF Resonance', 0.38);
instFloat('carp2600', 'vcfAdsrAmt', 'VCF ADSR Amt', 0.62);
instFloat('carp2600', 'vcfVco2Fm', 'VCF VCO2 FM', 0);
instFloat('carp2600', 'kbdTrack', 'Kbd Track', 0.75);
instFloat('carp2600', 'adsrAttack', 'ADSR Attack', 0.005);
instFloat('carp2600', 'adsrDecay', 'ADSR Decay', 0.38);
instFloat('carp2600', 'adsrSustain', 'ADSR Sustain', 0.45);
instFloat('carp2600', 'adsrRelease', 'ADSR Release', 0.3);
instFloat('carp2600', 'arAttack', 'AR Attack', 0.008);
instFloat('carp2600', 'arRelease', 'AR Release', 0.32);
instEnum('carp2600', 'vcaSource', 'VCA Source', ['adsr', 'ar'], 'ar');
instFloat('carp2600', 'portamento', 'Portamento', 0.04);
instFloat('carp2600', 'springMix', 'Spring Reverb', 0.22);
instFloat('carp2600', 'masterVol', 'Master Volume', 0.65);
instFloat('carp2600', 'vcfDirect', 'VCF Direct', 0);

// ---------------------------------------------------------------------------
// 11. 808
// ---------------------------------------------------------------------------
for (const [k, l, d, min, max] of [
  ['accentLevel', 'Accent', 0.7, 0, 1],
  ['bdLevel', 'BD Level', 0.92, 0, 1],
  ['bdTone', 'BD Tone', 0.5, 0, 1],
  ['bdDecay', 'BD Decay', 0.58, 0, 1],
  ['sdLevel', 'SD Level', 0.82, 0, 1],
  ['sdTone', 'SD Tone', 0.55, 0, 1],
  ['sdSnappy', 'SD Snappy', 0.72, 0, 1],
  ['ltLevel', 'LT Level', 0.75, 0, 1],
  ['ltTuning', 'LT Tuning', 0.5, 0, 1],
  ['ltConga', 'LT/LC Conga', 0, 0, 1],
  ['mtLevel', 'MT Level', 0.75, 0, 1],
  ['mtTuning', 'MT Tuning', 0.5, 0, 1],
  ['mtConga', 'MT/MC Conga', 0, 0, 1],
  ['htLevel', 'HT Level', 0.75, 0, 1],
  ['htTuning', 'HT Tuning', 0.5, 0, 1],
  ['htConga', 'HT/HC Conga', 0, 0, 1],
  ['rsLevel', 'RS Level', 0.72, 0, 1],
  ['rsClaves', 'RS/CL Clave', 0, 0, 1],
  ['cpLevel', 'CP Level', 0.78, 0, 1],
  ['cbLevel', 'CB Level', 0.68, 0, 1],
  ['cyLevel', 'CY Level', 0.72, 0, 1],
  ['cyTone', 'CY Tone', 0.55, 0, 1],
  ['cyDecay', 'CY Decay', 0.6, 0, 1],
  ['ohLevel', 'OH Level', 0.75, 0, 1],
  ['ohDecay', 'OH Decay', 0.45, 0, 1],
  ['chLevel', 'CH Level', 0.78, 0, 1],
  ['swing', 'Swing', 0, 0, 0.35],
  ['masterVol', 'Master Volume', 0.65, 0, 1],
] as const) {
  instFloat('d808', k, l, d, min, max);
}
instInt('d808', 'bpm', 'Tempo BPM', 120, 60, 200);

// ---------------------------------------------------------------------------
// 12. 909
// ---------------------------------------------------------------------------
for (const [k, l, d, min, max] of [
  ['bdTune', 'BD Tune', 0.5, 0, 1],
  ['bdLevel', 'BD Level', 0.9, 0, 1],
  ['bdAttack', 'BD Attack', 0.65, 0, 1],
  ['bdDecay', 'BD Decay', 0.55, 0, 1],
  ['sdTune', 'SD Tune', 0.5, 0, 1],
  ['sdLevel', 'SD Level', 0.82, 0, 1],
  ['sdTone', 'SD Tone', 0.55, 0, 1],
  ['sdSnappy', 'SD Snappy', 0.68, 0, 1],
  ['ltTune', 'LT Tune', 0.5, 0, 1],
  ['ltLevel', 'LT Level', 0.75, 0, 1],
  ['ltDecay', 'LT Decay', 0.5, 0, 1],
  ['mtTune', 'MT Tune', 0.5, 0, 1],
  ['mtLevel', 'MT Level', 0.75, 0, 1],
  ['mtDecay', 'MT Decay', 0.5, 0, 1],
  ['htTune', 'HT Tune', 0.5, 0, 1],
  ['htLevel', 'HT Level', 0.75, 0, 1],
  ['htDecay', 'HT Decay', 0.5, 0, 1],
  ['rsLevel', 'RS Level', 0.7, 0, 1],
  ['cpLevel', 'CP Level', 0.78, 0, 1],
  ['chLevel', 'CH Level', 0.78, 0, 1],
  ['chDecay', 'CH Decay', 0.35, 0, 1],
  ['ohLevel', 'OH Level', 0.75, 0, 1],
  ['ohDecay', 'OH Decay', 0.55, 0, 1],
  ['crLevel', 'CR Level', 0.7, 0, 1],
  ['crTune', 'CR Tune', 0.5, 0, 1],
  ['rdLevel', 'RD Level', 0.72, 0, 1],
  ['rdTune', 'RD Tune', 0.5, 0, 1],
  ['shuffle', 'Shuffle', 0, 0, 0.35],
  ['accentLevel', 'Accent', 0.72, 0, 1],
  ['masterVol', 'Master Volume', 0.65, 0, 1],
] as const) {
  instFloat('d909', k, l, d, min, max);
}
instInt('d909', 'bpm', 'Tempo BPM', 128, 60, 200);

// ---------------------------------------------------------------------------
// 13. LeanDrum LM-V
// ---------------------------------------------------------------------------
instFloat('leandrum', 'tuneBass', 'Bass Tune', 0, -1, 1);
instFloat('leandrum', 'tuneSnare', 'Snare Tune', 0, -1, 1);
instFloat('leandrum', 'tuneTom', 'Tom Tune', 0, -1, 1);
instFloat('leandrum', 'tuneConga', 'Conga Tune', 0, -1, 1);
instFloat('leandrum', 'hiHatDecay', 'HiHat Decay', 0.45, 0, 1);
instInt('leandrum', 'bpm', 'Tempo BPM', 114, 50, 200);
instFloat('leandrum', 'shuffle', 'Shuffle', 0.14, 0, 0.35);
instFloat('leandrum', 'masterVol', 'Master Volume', 0.65, 0, 1);
for (const v of ['bd', 'sd', 'ss', 'ch', 'oh', 'lt', 'mt', 'ht', 'cr', 'rd', 'cb', 'cp', 'cab', 'tam', 'cga']) {
  instFloat('leandrum', `pan_${v}`, `${v.toUpperCase()} Pan`, 0, -1, 1);
  instFloat('leandrum', `lvl_${v}`, `${v.toUpperCase()} Gain`, 0.85, 0, 1.2);
}

// ---------------------------------------------------------------------------
// 13b. X-Panda (6-Voice CEM3374/CEM3372 Matrix Synth)
// ---------------------------------------------------------------------------
instInt('xpanda', 'vco1Pitch', 'VCO 1 Pitch', 0, -24, 24);
instBool('xpanda', 'vco1Tri', 'VCO 1 Tri', true);
instBool('xpanda', 'vco1Saw', 'VCO 1 Saw', true);
instBool('xpanda', 'vco1Pulse', 'VCO 1 Pulse', false);
instFloat('xpanda', 'vco1Pw', 'VCO 1 PW', 0.45, 0.05, 0.95);
instFloat('xpanda', 'vco1Level', 'VCO 1 Level', 0.72);
instInt('xpanda', 'vco2Pitch', 'VCO 2 Pitch', 0, -24, 24);
instFloat('xpanda', 'vco2Fine', 'VCO 2 Fine', 0, -1, 1);
instBool('xpanda', 'vco2Tri', 'VCO 2 Tri', false);
instBool('xpanda', 'vco2Saw', 'VCO 2 Saw', true);
instBool('xpanda', 'vco2Pulse', 'VCO 2 Pulse', false);
instFloat('xpanda', 'vco2Pw', 'VCO 2 PW', 0.4, 0.05, 0.95);
instBool('xpanda', 'vco2Sync', 'VCO 2 Sync', false);
instFloat('xpanda', 'vco2Level', 'VCO 2 Level', 0.68);
instFloat('xpanda', 'fmAmt', 'Linear FM Amt', 0.0, 0, 1);
instEnum('xpanda', 'fmDest', 'Linear FM Dest', ['vco1', 'vcf'], 'vco1');
instFloat('xpanda', 'noiseLevel', 'Noise Level', 0.0);
instEnum(
  'xpanda',
  'filterMode',
  'VCF 15-Mode',
  ['lp4', 'lp3', 'lp2', 'lp1', 'hp3', 'hp2', 'hp1', 'bp4', 'bp2', 'notch2', 'ap3', 'ph3_lp1', 'hp2_lp1', 'hp3_lp1', 'notch_lp1'],
  'lp4'
);
instFloat('xpanda', 'cutoff', 'VCF Cutoff', 0.52);
instFloat('xpanda', 'resonance', 'VCF Resonance', 0.28);
instFloat('xpanda', 'fltEnvAmt', 'VCF Env Amt', 0.55, -1, 1);
instFloat('xpanda', 'kbdTrack', 'Kbd Track', 0.65);
instFloat('xpanda', 'env1Attack', 'ENV 1 Attack', 0.008);
instFloat('xpanda', 'env1Decay', 'ENV 1 Decay', 0.48);
instFloat('xpanda', 'env1Sustain', 'ENV 1 Sustain', 0.38);
instFloat('xpanda', 'env1Release', 'ENV 1 Release', 0.42);
instFloat('xpanda', 'env2Attack', 'ENV 2 Attack', 0.006);
instFloat('xpanda', 'env2Decay', 'ENV 2 Decay', 0.42);
instFloat('xpanda', 'env2Sustain', 'ENV 2 Sustain', 0.82);
instFloat('xpanda', 'env2Release', 'ENV 2 Release', 0.45);
instFloat('xpanda', 'env3Delay', 'ENV 3 Delay', 0.0);
instFloat('xpanda', 'env3Attack', 'ENV 3 Attack', 0.22);
instFloat('xpanda', 'env3Decay', 'ENV 3 Decay', 0.55);
instFloat('xpanda', 'env3Sustain', 'ENV 3 Sustain', 0.5);
instFloat('xpanda', 'env3Release', 'ENV 3 Release', 0.48);
instFloat('xpanda', 'lfo1Rate', 'LFO 1 Rate', 0.28);
instEnum('xpanda', 'lfo1Shape', 'LFO 1 Wave', ['tri', 'saw', 'square', 'sh', 'sine'], 'tri');
instFloat('xpanda', 'lfo2Rate', 'LFO 2 Rate', 0.42);
instEnum('xpanda', 'lfo2Shape', 'LFO 2 Wave', ['tri', 'saw', 'square', 'sh', 'sine'], 'sine');
instFloat('xpanda', 'lfo3Rate', 'LFO 3 Rate', 0.65);
instEnum('xpanda', 'lfo3Shape', 'LFO 3 Wave', ['tri', 'saw', 'square', 'sh', 'sine'], 'sh');
instFloat('xpanda', 'rampTime', 'Ramp Time', 0.35);
instFloat('xpanda', 'lagRate', 'Lag Glide', 0.02);
instEnum('xpanda', 'polyMode', 'Voice Mode', ['poly', 'unison'], 'poly');
instFloat('xpanda', 'unisonDetune', 'Unison Detune', 0.38);
instFloat('xpanda', 'panSpread', 'Pan Spread', 0.78);
instFloat('xpanda', 'masterVol', 'Master Volume', 0.65);

const XP_SRCS = ['none', 'env1', 'env2', 'env3', 'lfo1', 'lfo2', 'lfo3', 'ramp', 'vel', 'kbd', 'wheel', 'trk', 'lag', 'ramp2'];
const XP_DSTS = ['vco1Pitch', 'vco2Pitch', 'vco12Pitch', 'vco1Pw', 'vco2Pw', 'fmAmt', 'cutoff', 'resonance', 'vca', 'lfo1Rate', 'pan', 'vco1Lvl', 'vco2Lvl', 'noiseLvl', 'lfo2Rate', 'fltEnvAmt'];
const XP_DEF_SLOTS: Array<[string, string, number]> = [
  ['lfo1', 'vco12Pitch', 0.0],
  ['env3', 'fmAmt', 0.0],
  ['lfo2', 'vco1Pw', 0.0],
  ['vel', 'cutoff', 0.28],
  ['wheel', 'lfo1Rate', 0.15],
  ['ramp', 'cutoff', 0.0],
  ['none', 'cutoff', 0.0],
  ['none', 'cutoff', 0.0],
  ['none', 'cutoff', 0.0],
  ['none', 'cutoff', 0.0],
];
for (let m = 1; m <= 10; m++) {
  const [ds, dd, da] = XP_DEF_SLOTS[m - 1];
  instEnum('xpanda', `mod${m}Src`, `Matrix ${m} Src`, XP_SRCS, ds);
  instEnum('xpanda', `mod${m}Dst`, `Matrix ${m} Dst`, XP_DSTS, dd);
  instFloat('xpanda', `mod${m}Amt`, `Matrix ${m} Amt`, da, -1, 1);
}
instFloat('xpanda', 'ramp2Time', 'Ramp 2 Time', 0.65);
instEnum('xpanda', 'lagSrc', 'Lag Source', ['kbd', 'lfo1', 'env1', 'wheel', 'vel'], 'kbd');
instEnum('xpanda', 'trkSrc', 'Tracking Source', ['kbd', 'vel', 'lfo1', 'env1', 'wheel'], 'kbd');
instEnum('xpanda', 'trkShape', 'Tracking Curve', ['linear', 'exp', 's_curve', 'bell', 'inv_v', 'step'], 's_curve');
instFloat('xpanda', 'trkDepth', 'Tracking Depth', 0.65, -1, 1);

// ---------------------------------------------------------------------------
// 13c. Lemons HEX-V (7-Channel Analog Hexagonal Drum Brain)
// ---------------------------------------------------------------------------
instInt('vdsv', 'bpm', 'Tempo BPM', 122, 50, 220);
instFloat('vdsv', 'shuffle', 'Shuffle', 0.06, 0, 0.35);
instFloat('vdsv', 'masterVol', 'Master Volume', 0.975, 0, 1.5);
const SDS_DEF_VOICES: Array<[string, number, number, number, number, number, number, number, number]> = [
  ['bd', 0.34, 0.62, 0.48, 0.55, 0.14, 0.72, 0.92, 0.0],
  ['sd', 0.48, 0.28, 0.38, 0.68, 0.64, 0.45, 0.88, 0.0],
  ['lt', 0.30, 0.68, 0.56, 0.58, 0.16, 0.55, 0.82, 0.0],
  ['mt', 0.48, 0.64, 0.52, 0.62, 0.18, 0.58, 0.82, 0.0],
  ['ht', 0.68, 0.60, 0.48, 0.68, 0.20, 0.62, 0.82, 0.0],
  ['hh', 0.58, 0.08, 0.24, 0.78, 0.44, 0.40, 0.78, 0.0],
  ['cy', 0.48, 0.0, 0.78, 0.82, 0.38, 0.52, 0.80, 0.0],
];
for (const [v, pitch, bend, decay, tone, bal, click, lvl, pan] of SDS_DEF_VOICES) {
  const tag = v.toUpperCase();
  instFloat('vdsv', `${v}Pitch`, `${tag} Pitch`, pitch, 0, 1);
  instFloat('vdsv', `${v}Bend`, `${tag} Bend`, bend, -1, 1);
  instFloat('vdsv', `${v}Decay`, `${tag} Decay`, decay, 0, 1);
  instFloat('vdsv', `${v}Tone`, `${tag} Filter`, tone, 0, 1);
  instFloat('vdsv', `${v}Balance`, `${tag} Tone/Noise`, bal, 0, 1);
  instFloat('vdsv', `${v}Click`, `${tag} Click`, click, 0, 1);
  instFloat('vdsv', `${v}Level`, `${tag} Level`, lvl, 0, 1.3);
  instFloat('vdsv', `pan_${v}`, `${tag} Pan`, pan, -1, 1);
}

// ---------------------------------------------------------------------------
// 14. Global Studio Master FX + 14x Independent Channel FX Inserts
// ---------------------------------------------------------------------------
const FX_DEFAULTS = createDefaultFxState();
const FX_SPECS: Array<{
  key: string;
  label: string;
  kind: ParamKind;
  min: number;
  max: number;
  options?: string[];
}> = [
  { key: 'driveEnabled', label: 'Drive On', kind: 'bool', min: 0, max: 1 },
  { key: 'driveAmount', label: 'Drive Amt', kind: 'float', min: 0, max: 1 },
  { key: 'driveTone', label: 'Drive Tone', kind: 'float', min: 0, max: 1 },
  { key: 'driveMix', label: 'Drive Mix', kind: 'float', min: 0, max: 1 },
  { key: 'modEnabled', label: 'Mod On', kind: 'bool', min: 0, max: 1 },
  {
    key: 'modMode',
    label: 'Mod Mode',
    kind: 'enum',
    min: 0,
    max: 6,
    options: ['chorus', 'dimension_v', 'ensemble', 'vutron_2phase', 'small_stone_vaser', 'flanger', 'phaser'],
  },
  { key: 'modRate', label: 'Mod Rate', kind: 'float', min: 0, max: 1 },
  { key: 'modDepth', label: 'Mod Depth', kind: 'float', min: 0, max: 1 },
  { key: 'modFeedback', label: 'Mod Feedback', kind: 'float', min: 0, max: 0.95 },
  { key: 'modMix', label: 'Mod Mix', kind: 'float', min: 0, max: 1 },
  { key: 'delayEnabled', label: 'Delay On', kind: 'bool', min: 0, max: 1 },
  { key: 'delayTimeL', label: 'Delay Time L', kind: 'float', min: 0.01, max: 1.5 },
  { key: 'delayTimeR', label: 'Delay Time R', kind: 'float', min: 0.01, max: 1.5 },
  { key: 'delayPingPong', label: 'Ping-Pong', kind: 'bool', min: 0, max: 1 },
  { key: 'delayFeedback', label: 'Delay Feedback', kind: 'float', min: 0, max: 1.05 },
  { key: 'delayDamp', label: 'Delay Damp', kind: 'float', min: 0, max: 1 },
  { key: 'delayFlutter', label: 'Delay Flutter', kind: 'float', min: 0, max: 1 },
  { key: 'delayMix', label: 'Delay Mix', kind: 'float', min: 0, max: 1 },
  { key: 'reverbEnabled', label: 'Reverb On', kind: 'bool', min: 0, max: 1 },
  { key: 'reverbPreDelay', label: 'Reverb PreDelay', kind: 'float', min: 0, max: 0.25 },
  { key: 'reverbSize', label: 'Reverb Size', kind: 'float', min: 0.1, max: 1 },
  { key: 'reverbDecay', label: 'Reverb Decay', kind: 'float', min: 0, max: 1 },
  { key: 'reverbDamp', label: 'Reverb Damp', kind: 'float', min: 0, max: 1 },
  { key: 'reverbWidth', label: 'Reverb Width', kind: 'float', min: 0, max: 1 },
  { key: 'reverbMix', label: 'Reverb Mix', kind: 'float', min: 0, max: 1 },
  { key: 'eqLowDb', label: 'EQ Low dB', kind: 'float', min: -12, max: 12 },
  { key: 'eqMidDb', label: 'EQ Mid dB', kind: 'float', min: -12, max: 12 },
  { key: 'eqHighDb', label: 'EQ High dB', kind: 'float', min: -12, max: 12 },
  { key: 'compThreshold', label: 'Comp Thresh', kind: 'float', min: 0.15, max: 1 },
  { key: 'compRatio', label: 'Comp Ratio', kind: 'float', min: 1, max: 12 },
  { key: 'compMakeup', label: 'Comp Makeup', kind: 'float', min: 0.5, max: 3 },
  { key: 'masterGain', label: 'FX Master Gain', kind: 'float', min: 0, max: 1.5 },
];

for (const fx of FX_SPECS) {
  addParam({
    canonicalId: `fx.global.${fx.key}`,
    scope: 'globalFx',
    key: fx.key,
    label: `Master ${fx.label}`,
    kind: fx.kind,
    min: fx.min,
    max: fx.max,
    step: fx.kind === 'bool' || fx.kind === 'enum' ? 1 : 0,
    defaultValue: FX_DEFAULTS[fx.key],
    options: fx.options,
  });
}

for (const chId of CHANNEL_ORDER) {
  for (const fx of FX_SPECS) {
    addParam({
      canonicalId: `fx.${chId}.${fx.key}`,
      scope: 'channelFx',
      instrumentId: chId,
      key: fx.key,
      label: `${chId.toUpperCase()} ${fx.label}`,
      kind: fx.kind,
      min: fx.min,
      max: fx.max,
      step: fx.kind === 'bool' || fx.kind === 'enum' ? 1 : 0,
      defaultValue: FX_DEFAULTS[fx.key],
      options: fx.options,
    });
  }
}

// ---------------------------------------------------------------------------
// 15. 12-Channel Multi-Out Mixer + Studio Global Controls
// ---------------------------------------------------------------------------
for (const chId of CHANNEL_ORDER) {
  addParam({
    canonicalId: `mixer.${chId}.gain`,
    scope: 'mixer',
    instrumentId: chId,
    key: 'gain',
    label: `${chId.toUpperCase()} Master Lvl`,
    kind: 'float',
    min: 0,
    max: 1.5,
    step: 0,
    defaultValue: 0.35481338923357547, // -9.0 dB default headroom
  });
  addParam({
    canonicalId: `mixer.${chId}.pan`,
    scope: 'mixer',
    instrumentId: chId,
    key: 'pan',
    label: `${chId.toUpperCase()} Pan`,
    kind: 'float',
    min: -1,
    max: 1,
    step: 0,
    defaultValue: 0,
  });
  addParam({
    canonicalId: `mixer.${chId}.outputEnabled`,
    scope: 'mixer',
    instrumentId: chId,
    key: 'outputEnabled',
    label: `${chId.toUpperCase()} Output On`,
    kind: 'bool',
    min: 0,
    max: 1,
    step: 1,
    defaultValue: true,
  });
  addParam({
    canonicalId: `mixer.${chId}.solo`,
    scope: 'mixer',
    instrumentId: chId,
    key: 'solo',
    label: `${chId.toUpperCase()} Solo`,
    kind: 'bool',
    min: 0,
    max: 1,
    step: 1,
    defaultValue: false,
  });
}

addParam({
  canonicalId: 'studio.activeInstrument',
  scope: 'studio',
  key: 'activeInstrument',
  label: 'Active Instrument',
  kind: 'enum',
  min: 0,
  max: INSTRUMENTS.length - 1,
  step: 1,
  defaultValue: INSTRUMENTS[0].id,
  options: INSTRUMENTS.map((i) => i.id),
});

addParam({
  canonicalId: 'env.enabled',
  scope: 'studio',
  key: 'enabled',
  label: 'Real Env On',
  kind: 'bool',
  min: 0,
  max: 1,
  step: 1,
  defaultValue: false,
});

addParam({
  canonicalId: 'env.tempC',
  scope: 'studio',
  key: 'tempC',
  label: 'Ambient Temp C',
  kind: 'float',
  min: -15,
  max: 55,
  step: 0.5,
  defaultValue: 22,
});

addParam({
  canonicalId: 'env.humidityPct',
  scope: 'studio',
  key: 'humidityPct',
  label: 'Humidity %',
  kind: 'float',
  min: 5,
  max: 98,
  step: 1,
  defaultValue: 45,
});

export { BPM_INSTRUMENT_IDS, type BpmInstrumentId };

// Appended at the tail of registry to keep VST3 parameter IDs 1..1147 100% backwards compatible
for (const bpmInstId of BPM_INSTRUMENT_IDS) {
  instBool(bpmInstId, 'dawSync', 'DAW Sync', false);
}

addParam({
  canonicalId: 'studio.hostBpm',
  scope: 'studio',
  key: 'hostBpm',
  label: 'Host / Master BPM',
  kind: 'int',
  min: 40,
  max: 240,
  step: 1,
  defaultValue: 120,
});

for (const clkId of ['shlol', 'd808', 'd909', 'leandrum', 'vdsv', 'v303']) {
  instBool(clkId, 'seqPlaying', 'Sequencer Play', false);
}
for (let s = 0; s < 16; s++) {
  instInt('shlol', `seqNote${s}`, `Seq Step ${s + 1} Note`, 48, 24, 96);
}
instBool('mvs20', 'momentaryPressed', 'Momentary Switch', false);

addParam({
  canonicalId: 'studio.modWheel',
  scope: 'studio',
  key: 'modWheel',
  label: 'Mod Wheel (CC1)',
  kind: 'float',
  min: 0,
  max: 1,
  step: 0,
  defaultValue: 0,
});

for (let m = 1; m <= 8; m++) {
  addParam({
    canonicalId: `studio.macro${m}`,
    scope: 'studio',
    key: `macro${m}`,
    label: `Macro ${m}`,
    kind: 'float',
    min: 0,
    max: 1,
    step: 0,
    defaultValue: 0,
  });
}

const NEW_FX_MODEL_SPECS: Array<{
  key: string;
  label: string;
  options: string[];
}> = [
  {
    key: 'driveModel',
    label: 'Drive Circuit',
    options: [
      'tape_1073',
      'tar_dist',
      'ivanez_808',
      'big_muv',
      'gross_dsv',
      'alone_ventaur',
      'vuzz_face',
      'gross_hmv',
      'tube_amp',
      'west_fold',
      'vpc60_12',
      'bitcrusher',
    ],
  },
  { key: 'delayModel', label: 'Delay Circuit', options: ['space_vibe_201', 'memory_van_vvd', 'p3_evoplex', 'duck_2290', 'oil_container'] },
  { key: 'reverbModel', label: 'Reverb Circuit', options: ['hall_224', 'plate_140', 'spring_tank_3', 'vrs_room', 'shimmer_verb', 'ambient_space', 'gated_80s'] },
  { key: 'eqModel', label: 'EQ Circuit', options: ['console_4000v', 'vqp1a_tube', 'eq_550v', 'clean_eq'] },
  { key: 'compModel', label: 'Comp Circuit', options: ['vbus_vca', 'lava_opto', 'v176_fet'] },
];

for (const fx of NEW_FX_MODEL_SPECS) {
  addParam({
    canonicalId: `fx.global.${fx.key}`,
    scope: 'globalFx',
    key: fx.key,
    label: `Master ${fx.label}`,
    kind: 'enum',
    min: 0,
    max: fx.options.length - 1,
    step: 1,
    defaultValue: fx.options[0],
    options: fx.options,
  });
  for (const chId of CHANNEL_ORDER) {
    addParam({
      canonicalId: `fx.${chId}.${fx.key}`,
      scope: 'channelFx',
      instrumentId: chId,
      key: fx.key,
      label: `${chId.toUpperCase()} ${fx.label}`,
      kind: 'enum',
      min: 0,
      max: fx.options.length - 1,
      step: 1,
      defaultValue: fx.options[0],
      options: fx.options,
    });
  }
}

addParam({
  canonicalId: 'fx.global.driveBias',
  scope: 'globalFx',
  key: 'driveBias',
  label: 'Master Drive Bias / Mod',
  kind: 'float',
  min: 0,
  max: 1,
  step: 0,
  defaultValue: 0.5,
});
for (const chId of CHANNEL_ORDER) {
  addParam({
    canonicalId: `fx.${chId}.driveBias`,
    scope: 'channelFx',
    instrumentId: chId,
    key: 'driveBias',
    label: `${chId.toUpperCase()} Drive Bias / Mod`,
    kind: 'float',
    min: 0,
    max: 1,
    step: 0,
    defaultValue: 0.5,
  });
}

// Appended tail IDs (v21+): Per-Rate/Delay BPM SYNC toggles (backwards-compatible VST3 IDs)
const BPM_SYNC_SYNTH_SPECS: ReadonlyArray<{ instrumentId: string; key: string; label: string }> = [
  { instrumentId: 'shlol', key: 'lfoSync', label: 'SH-LOL LFO BPM Sync' },
  { instrumentId: 'vuno106', key: 'lfoSync', label: 'VU106 LFO BPM Sync' },
  { instrumentId: 'profit5', key: 'lfoSync', label: 'Prompt-5 LFO BPM Sync' },
  { instrumentId: 'ovxa', key: 'lfoSync', label: 'V-Xa LFO BPM Sync' },
  { instrumentId: 'mvs20', key: 'mgSync', label: 'MS-XX MG BPM Sync' },
  { instrumentId: 'vp8000', key: 'lfo1Sync', label: 'HS8000 LFO 1 BPM Sync' },
  { instrumentId: 'vp8000', key: 'lfo2Sync', label: 'HS8000 LFO 2 BPM Sync' },
  { instrumentId: 'vp8000', key: 'delaySync', label: 'HS8000 Delay BPM Sync' },
  { instrumentId: 'xd7', key: 'lfoSync', label: 'Yahaha XD7 LFO BPM Sync' },
  { instrumentId: 'carp2600', key: 'shSync', label: 'CARP 26 S&H BPM Sync' },
  { instrumentId: 'xpanda', key: 'lfo1Sync', label: 'X-Panda LFO 1 BPM Sync' },
  { instrumentId: 'xpanda', key: 'lfo2Sync', label: 'X-Panda LFO 2 BPM Sync' },
  { instrumentId: 'xpanda', key: 'lfo3Sync', label: 'X-Panda LFO 3 BPM Sync' },
];

for (const spec of BPM_SYNC_SYNTH_SPECS) {
  addParam({
    canonicalId: `${spec.instrumentId}.${spec.key}`,
    scope: 'instrument',
    instrumentId: spec.instrumentId,
    key: spec.key,
    label: spec.label,
    kind: 'bool',
    min: 0,
    max: 1,
    step: 1,
    defaultValue: false,
  });
}

const BPM_SYNC_FX_SPECS: ReadonlyArray<{ key: string; label: string }> = [
  { key: 'modRateSync', label: 'Mod Rate BPM Sync' },
  { key: 'delayTimeLSync', label: 'Delay L BPM Sync' },
  { key: 'delayTimeRSync', label: 'Delay R BPM Sync' },
];

for (const fxSync of BPM_SYNC_FX_SPECS) {
  addParam({
    canonicalId: `fx.global.${fxSync.key}`,
    scope: 'globalFx',
    key: fxSync.key,
    label: `Master ${fxSync.label}`,
    kind: 'bool',
    min: 0,
    max: 1,
    step: 1,
    defaultValue: false,
  });
  for (const chId of CHANNEL_ORDER) {
    addParam({
      canonicalId: `fx.${chId}.${fxSync.key}`,
      scope: 'channelFx',
      instrumentId: chId,
      key: fxSync.key,
      label: `${chId.toUpperCase()} ${fxSync.label}`,
      kind: 'bool',
      min: 0,
      max: 1,
      step: 1,
      defaultValue: false,
    });
  }
}

addParam({
  canonicalId: 'studio.velocity',
  scope: 'studio',
  key: 'velocity',
  label: 'Note Velocity',
  kind: 'float',
  min: 0,
  max: 1,
  step: 0,
  defaultValue: 0.88,
});

// ---------------------------------------------------------------------------
// 16. Amina Strina (1974 Divide-Down String Machine & Vocal Choir Ensemble)
// ---------------------------------------------------------------------------
instFloat('strina', 'contraLevel', 'Contra Bass 16\'', 0.38);
instFloat('strina', 'celloLevel', 'Cello 8\'', 0.55);
instFloat('strina', 'violaLevel', 'Viola 8\'', 0.72);
instFloat('strina', 'violinLevel', 'Violin 4\'', 0.78);
instFloat('strina', 'trumpetLevel', 'Trumpet 8\'', 0.18);
instFloat('strina', 'hornLevel', 'Horn 16\'', 0.25);
instFloat('strina', 'choirLevel', 'Choir Level', 0.0);
instFloat('strina', 'choirVowel', 'Choir Vowel', 0.25);
instFloat('strina', 'bassLevel', 'Bass Level', 0.65);
instBool('strina', 'paraphonic', 'Paraphonic Mode', true);
instFloat('strina', 'crescendo', 'Crescendo (Attack)', 0.22);
instFloat('strina', 'sustain', 'Sustain (Release)', 0.42);
instFloat('strina', 'brilliance', 'Brilliance Tone', 0.64);
instFloat('strina', 'vibRate', 'Vibrato Rate', 0.0);
instFloat('strina', 'vibDepth', 'Vibrato Depth', 0.0);
instFloat('strina', 'vibDelay', 'Vibrato Delay', 0.25);
instEnum('strina', 'ensembleMode', 'Ensemble Mode', ['off', 'classic', 'stereo', 'choir'], 'classic');
instFloat('strina', 'ensDepth', 'Ensemble Depth', 0.68);
instFloat('strina', 'ensRate', 'Ensemble Rate', 0.5);
instFloat('strina', 'stereoWidth', 'Stereo Width', 0.82);
instBool('strina', 'phaserOn', 'Analog Phaser On', false);
instFloat('strina', 'phaserRate', 'Phaser Rate', 0.24);
instFloat('strina', 'phaserDepth', 'Phaser Depth', 0.62);
instFloat('strina', 'masterVol', 'Master Volume', 0.65);

// ---------------------------------------------------------------------------
// 17. Booklet West 259 (1975 Complex Oscillator + Wavefolder + Vactrol LPG)
// ---------------------------------------------------------------------------
instFloat('wc259', 'waveMorph', 'Wave Morph', 0.12);
instFloat('wc259', 'foldTimbre', 'Wavefolder Timbre', 0.42);
instFloat('wc259', 'foldSymmetry', 'Wavefolder Symmetry', 0.5);
instFloat('wc259', 'subLevel', 'Sub Sine Level', 0.2);
instEnum('wc259', 'modMode', 'Mod Osc Mode', ['track', 'audio', 'lo'], 'track');
instEnum('wc259', 'modWave', 'Mod Osc Wave', ['sine', 'tri', 'saw', 'square'], 'sine');
instInt('wc259', 'modCoarse', 'Mod Coarse', 0, -24, 24);
instFloat('wc259', 'modFine', 'Mod Fine', 0.0, -1, 1);
instFloat('wc259', 'fmIndex', 'Thru-Zero FM Index', 0.18);
instFloat('wc259', 'amAmt', 'AM / Ring Mod', 0.0);
instFloat('wc259', 'modToFold', 'Mod → Timbre', 0.0);
instEnum('wc259', 'lpgMode', 'LPG Mode', ['both', 'lpf', 'vca'], 'both');
instEnum('wc259', 'lpgSpeed', 'Vactrol Speed', ['fast', 'med', 'slow'], 'med');
instFloat('wc259', 'lpgOffset', 'LPG Offset', 0.08);
instFloat('wc259', 'lpgRes', 'LPG Resonance', 0.24, 0, 0.95);
instFloat('wc259', 'lpgDecay', 'Vactrol Decay', 0.45);
instFloat('wc259', 'strikeAmt', 'Strike Impulse', 0.65);
instFloat('wc259', 'f1Attack', 'Func 1 Attack', 0.005);
instFloat('wc259', 'f1Decay', 'Func 1 Decay', 0.42);
instFloat('wc259', 'f1Curve', 'Func 1 Curve', 0.65);
instBool('wc259', 'f1Loop', 'Func 1 Loop', false);
instFloat('wc259', 'f2Attack', 'Func 2 Attack', 0.01);
instFloat('wc259', 'f2Decay', 'Func 2 Decay', 0.32);
instBool('wc259', 'f2Loop', 'Func 2 Loop', false);
instFloat('wc259', 'f2ToFold', 'Func 2 → Timbre', 0.48, -1, 1);
instFloat('wc259', 'f2ToFm', 'Func 2 → FM', 0.15, -1, 1);
instFloat('wc259', 'f2ToPitch', 'Func 2 → Pitch', 0.0, -1, 1);
instFloat('wc259', 'rndRate', 'Random Rate', 0.0);
instFloat('wc259', 'rndSmooth', 'Random Smooth', 0.5);
instFloat('wc259', 'rndToFold', 'Random → Timbre', 0.0);
instFloat('wc259', 'rndToPitch', 'Random → Pitch', 0.0);
instEnum('wc259', 'polyMode', 'Voice Mode', ['poly', 'mono', 'unison'], 'poly');
instFloat('wc259', 'glide', 'Glide', 0.0);
instFloat('wc259', 'masterVol', 'Master Volume', 0.65);

// >>> QOL_LINKS_BEGIN
addParam({ canonicalId: 'studio.qolPreset',       scope: 'studio', key: 'qolPreset',       label: 'QoL: Preset Select',   kind: 'float', min: 0, max: 1, step: 0, defaultValue: 0 });
addParam({ canonicalId: 'studio.qolInstrument',   scope: 'studio', key: 'qolInstrument',   label: 'QoL: Synth Select',    kind: 'float', min: 0, max: 1, step: 0, defaultValue: 0 });
addParam({ canonicalId: 'studio.qolPatternSlot',  scope: 'studio', key: 'qolPatternSlot',  label: 'QoL: Pattern Slot',    kind: 'float', min: 0, max: 1, step: 0, defaultValue: 0 });
addParam({ canonicalId: 'studio.qolPatternChain', scope: 'studio', key: 'qolPatternChain', label: 'QoL: Pattern Chain',   kind: 'float', min: 0, max: 1, step: 0, defaultValue: 0 });
addParam({ canonicalId: 'studio.qolThemeNext',    scope: 'studio', key: 'qolThemeNext',    label: 'QoL: Next Theme',      kind: 'float', min: 0, max: 1, step: 0, defaultValue: 0 });
addParam({ canonicalId: 'studio.qolThemePrev',    scope: 'studio', key: 'qolThemePrev',    label: 'QoL: Prev Theme',      kind: 'float', min: 0, max: 1, step: 0, defaultValue: 0 });
// <<< QOL_LINKS_END

instEnum('v303', 'wave', 'Wave', ['saw', 'square'], 'saw');
instFloat('v303', 'tuning', 'Tuning', 0, -12, 12);
instFloat('v303', 'cutoff', 'Cutoff', 0.34);
instFloat('v303', 'resonance', 'Resonance', 0.72);
instFloat('v303', 'envMod', 'Envelope Modulation', 0.62);
instFloat('v303', 'decay', 'Decay', 0.35);
instFloat('v303', 'accent', 'Accent', 0.7);
instFloat('v303', 'overdrive', 'Overdrive', 0);
instFloat('v303', 'masterVol', 'Volume', 0.65);
instInt('v303', 'bpm', 'BPM', 124, 40, 240);
instFloat('v303', 'shuffle', 'Shuffle', 0, 0, 0.4);
instBool('v303', 'midiGlide', 'MIDI Glide', true);
instInt('v303', 'glideMs', 'Glide Time (ms)', 60, 0, 500);

export const STUDIO_PARAM_REGISTRY: readonly StudioParamDef[] = Object.freeze(REGISTRY_LIST);

export function getParamDef(canonicalId: string): StudioParamDef | undefined {
  return BY_CANONICAL.get(canonicalId);
}

export function getParamByVstId(vstId: number): StudioParamDef | undefined {
  return BY_VST_ID.get(vstId);
}

export function normalizeParamValue(def: StudioParamDef, rawValue: number | string | boolean): number {
  if (def.kind === 'bool') {
    return rawValue ? 1 : 0;
  }
  if (def.kind === 'enum' && def.options && def.options.length > 1) {
    const idx = def.options.indexOf(String(rawValue));
    const safeIdx = idx >= 0 ? idx : 0;
    return safeIdx / (def.options.length - 1);
  }
  const span = def.max - def.min || 1;
  return Math.max(0, Math.min(1, (Number(rawValue) - def.min) / span));
}

export function denormalizeParamValue(def: StudioParamDef, norm: number): number | string | boolean {
  const n = Math.max(0, Math.min(1, Number(norm)));
  if (def.kind === 'bool') {
    return n >= 0.5;
  }
  if (def.kind === 'enum' && def.options && def.options.length > 0) {
    const idx = Math.min(def.options.length - 1, Math.max(0, Math.round(n * (def.options.length - 1))));
    return def.options[idx];
  }
  const val = def.min + n * (def.max - def.min);
  if (def.kind === 'int' || def.step === 1) {
    return Math.round(val);
  }
  if (def.step > 0) {
    return Math.round(val / def.step) * def.step;
  }
  return val;
}

export interface VstParamMapFile {
  pluginName: 'VibeVolt';
  format: 'vibevolt-param-map';
  version: 1;
  totalCount: number;
  params: Array<{
    vstId: number;
    canonicalId: string;
    scope: ParamScope;
    instrumentId?: string;
    key: string;
    label: string;
    kind: ParamKind;
    min: number;
    max: number;
    step: number;
    defaultNormalized: number;
    options?: string[];
  }>;
}

export function exportParamMapForVst(): VstParamMapFile {
  return {
    pluginName: 'VibeVolt',
    format: 'vibevolt-param-map',
    version: 1,
    totalCount: STUDIO_PARAM_REGISTRY.length,
    params: STUDIO_PARAM_REGISTRY.map((p) => ({
      vstId: p.vstId,
      canonicalId: p.canonicalId,
      scope: p.scope,
      ...(p.instrumentId ? { instrumentId: p.instrumentId } : {}),
      key: p.key,
      label: p.label,
      kind: p.kind,
      min: p.min,
      max: p.max,
      step: p.step,
      defaultNormalized: normalizeParamValue(p, p.defaultValue),
      ...(p.options ? { options: p.options } : {}),
    })),
  };
}
