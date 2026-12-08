import type { SynthPreset } from './presets.ts';

function grid(s: string): boolean[] {
  const clean = s.replace(/\s+/g, '');
  return Array.from({ length: 16 }, (_, i) => clean[i] === 'x' || clean[i] === 'X' || clean[i] === '1');
}

interface XdOpSpec {
  on?: boolean;
  ratio: number;
  detune?: number;
  level: number;
  velSens?: number;
  r: [number, number, number, number];
  l: [number, number, number, number];
}

function xdPatch(
  name: string,
  category: SynthPreset['category'],
  revision: 'mk1_12bit' | 'mk2_16bit',
  algorithm: number,
  feedback: number,
  lfo: { speed: number; wave?: string; pmd?: number; amd?: number },
  ops: [XdOpSpec, XdOpSpec, XdOpSpec, XdOpSpec, XdOpSpec, XdOpSpec],
  extra?: Partial<SynthPreset>
): SynthPreset {
  const params: Record<string, number | string | boolean> = {
    revision,
    algorithm,
    feedback,
    transpose: 0,
    lfoSpeed: lfo.speed,
    lfoWave: lfo.wave ?? 'tri',
    lfoPmd: lfo.pmd ?? 0,
    lfoAmd: lfo.amd ?? 0,
    masterVol: 0.65,
  };
  ops.forEach((op, idx) => {
    const p = `op${idx + 1}.`;
    params[`${p}on`] = op.on ?? true;
    params[`${p}ratio`] = op.ratio;
    params[`${p}detune`] = op.detune ?? 0;
    params[`${p}level`] = op.level;
    params[`${p}velSens`] = op.velSens ?? 2;
    params[`${p}r1`] = op.r[0];
    params[`${p}r2`] = op.r[1];
    params[`${p}r3`] = op.r[2];
    params[`${p}r4`] = op.r[3];
    params[`${p}l1`] = op.l[0];
    params[`${p}l2`] = op.l[1];
    params[`${p}l3`] = op.l[2];
    params[`${p}l4`] = op.l[3];
  });
  return { name, category, params, ...extra };
}

// ============================================================================
// VibeVolt v43.0 Factory Preset Expansion:
// - Clean INIT preset for EVERY one of the 16 instruments
// - Deep, complex evolving pads across poly/modular/FM/West-Coast synths
// - Massive non-piano XD7 FM sonic expansion (industrial bass, bowed strings,
//   brass, acid leads, choir drones, kalimba, synthwave poly, cathedral pads)
// - New curated patches across ALL 16 instruments (zero saturation on metal drums!)
// ============================================================================
export const V43_EXPANSION_PRESETS: Record<string, SynthPreset[]> = {
  // 1. Model V
  modelv: [
    {
      name: 'INIT',
      category: 'Init',
      params: {
        revision: 'rev1_early', tune: 0, glide: 0.0, modMix: 0.0, oscModOn: false, filterModOn: false,
        osc1Range: "8'", osc1Wave: 'saw', osc1On: true, osc1Vol: 0.72,
        osc2Range: "8'", osc2Wave: 'saw', osc2Detune: 0.0, osc2On: false, osc2Vol: 0.0,
        osc3Range: "8'", osc3Wave: 'tri', osc3Detune: 0.0, osc3Control: true, osc3On: false, osc3Vol: 0.0,
        noiseOn: false, noiseVol: 0.0, noiseColor: 'white', a440On: false,
        cutoff: 0.85, emphasis: 0.0, contourAmt: 0.0, kbdCtrl1: true, kbdCtrl2: false,
        fltAttack: 0.0, fltDecay: 0.25, fltSustain: 1.0,
        ampAttack: 0.0, ampDecay: 0.25, ampSustain: 1.0, decaySwitch: false,
        masterVol: 0.65,
      },
    },
    {
      name: 'Subterranean Velvet Drone',
      category: 'Pad',
      params: {
        revision: 'rev1_early', tune: 0, glide: 0.32, modMix: 0.18, oscModOn: false, filterModOn: true,
        osc1Range: "16'", osc1Wave: 'saw', osc1On: true, osc1Vol: 0.68,
        osc2Range: "8'", osc2Wave: 'triSaw', osc2Detune: 0.11, osc2On: true, osc2Vol: 0.56,
        osc3Range: "LO", osc3Wave: 'tri', osc3Detune: -0.08, osc3Control: false, osc3On: false, osc3Vol: 0.0,
        noiseOn: true, noiseVol: 0.14, noiseColor: 'pink',
        cutoff: 0.36, emphasis: 0.44, contourAmt: 0.42, kbdCtrl1: true, kbdCtrl2: true,
        fltAttack: 0.58, fltDecay: 0.72, fltSustain: 0.55,
        ampAttack: 0.52, ampDecay: 0.68, ampSustain: 0.88, decaySwitch: true,
        masterVol: 0.65,
      },
      channelFx: {
        modEnabled: true, modMode: 'ensemble', modRate: 0.24, modDepth: 0.52, modMix: 0.42,
        reverbEnabled: true, reverbModel: 'hall_224', reverbSize: 0.84, reverbDecay: 0.78, reverbDamp: 0.42, reverbMix: 0.40,
      },
    },
    {
      name: 'Searing Triple-Saw Solo',
      category: 'Lead',
      params: {
        revision: 'rev3_late', tune: 0, glide: 0.14, modMix: 0.0, oscModOn: false, filterModOn: false,
        osc1Range: "8'", osc1Wave: 'saw', osc1On: true, osc1Vol: 0.78,
        osc2Range: "8'", osc2Wave: 'saw', osc2Detune: 0.08, osc2On: true, osc2Vol: 0.72,
        osc3Range: "4'", osc3Wave: 'widePulse', osc3Detune: -0.07, osc3Control: true, osc3On: true, osc3Vol: 0.48,
        noiseOn: false, noiseVol: 0.0,
        cutoff: 0.58, emphasis: 0.38, contourAmt: 0.56, kbdCtrl1: true, kbdCtrl2: true,
        fltAttack: 0.01, fltDecay: 0.36, fltSustain: 0.48,
        ampAttack: 0.01, ampDecay: 0.32, ampSustain: 0.86, decaySwitch: true,
        masterVol: 0.65,
      },
      channelFx: {
        delayEnabled: true, delayModel: 'space_vibe_201', delayTimeL: 0.32, delayTimeR: 0.46, delayFeedback: 0.38, delayMix: 0.26,
      },
    },
  ],

  // 2. VP-8000
  vp8000: [
    {
      name: 'INIT',
      category: 'Init',
      params: {
        revision: 'vp8000_1996', osc1Wave: 'saw', osc1Ctrl1: 0.0, osc1Ctrl2: 0.0,
        osc2Wave: 'saw', osc2Range: 0, osc2Fine: 0.0, osc2Pw: 0.5, oscBalance: 0.0,
        crossMod: 0.0, osc2Sync: false, ringMod: false, unison: false, unisonMode: 'poly', unisonDetune: 0.0, portamento: 0.0,
        filterType: 'lpf', slope24: true, cutoff: 0.88, resonance: 0.0, fltEnvAmt: 0.0, keyFollow: 0.5, fltLfoAmt: 0.0,
        fltAttack: 0.0, fltDecay: 0.25, fltSustain: 1.0, fltRelease: 0.12,
        ampAttack: 0.0, ampDecay: 0.25, ampSustain: 1.0, ampRelease: 0.12,
        pitchEnvDepth: 0.0, pitchEnvDecay: 0.1, lfo1Rate: 0.25, lfo1PitchAmt: 0.0, lfo2Rate: 0.2, lfo2CtrlAmt: 0.0,
        toneBass: 0.5, toneTreble: 0.5, chorusMix: 0.0, delayMix: 0.0, masterVol: 0.65,
      },
    },
    {
      name: 'Nebula Drift Super-Pad',
      category: 'Pad',
      params: {
        revision: 'vp8080_1998', osc1Wave: 'supersaw', osc1Ctrl1: 0.64, osc1Ctrl2: 0.58,
        osc2Wave: 'tri', osc2Range: 12, osc2Fine: 0.08, osc2Pw: 0.45, oscBalance: 0.34,
        crossMod: 0.12, osc2Sync: false, ringMod: false, unison: false, unisonDetune: 0.24, portamento: 0.12,
        filterType: 'lpf', slope24: false, cutoff: 0.32, resonance: 0.34, fltEnvAmt: 0.44, keyFollow: 0.6, fltLfoAmt: 0.22,
        fltAttack: 0.68, fltDecay: 0.76, fltSustain: 0.48, fltRelease: 0.72,
        ampAttack: 0.58, ampDecay: 0.65, ampSustain: 0.86, ampRelease: 0.74,
        lfo1Rate: 0.16, lfo1Shape: 'sine', lfo1PitchAmt: 0.03, lfo2Rate: 0.22, lfo2CtrlAmt: 0.38,
        toneBass: 0.54, toneTreble: 0.62, chorusMix: 0.56, delayTime: 0.48, delayFeedback: 0.48, delayMix: 0.34, masterVol: 0.65,
      },
      macros: [{ id: 1, name: 'BLOOM', value: 0.45, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'vp8000.cutoff', min: 0.18, max: 0.84, depth: 0.52 },
        { source: 'macro1', target: 'vp8000.crossMod', min: 0.04, max: 0.36, depth: 0.28 },
      ],
      channelFx: {
        reverbEnabled: true, reverbModel: 'shimmer_verb', reverbSize: 0.88, reverbDecay: 0.80, reverbDamp: 0.36, reverbMix: 0.38,
      },
    },
    {
      name: 'Cyber Feedback Pluck Arp',
      category: 'Arp & Seq',
      params: {
        revision: 'vp8080_1998', osc1Wave: 'fb_osc', osc1Ctrl1: 0.58, osc1Ctrl2: 0.62,
        osc2Wave: 'saw', osc2Range: -12, osc2Fine: -0.06, oscBalance: 0.38,
        filterType: 'bpf', slope24: false, cutoff: 0.46, resonance: 0.42, fltEnvAmt: 0.62, keyFollow: 0.75,
        fltAttack: 0.0, fltDecay: 0.24, fltSustain: 0.12, fltRelease: 0.26,
        ampAttack: 0.0, ampDecay: 0.28, ampSustain: 0.18, ampRelease: 0.28,
        chorusMix: 0.32, delayTime: 0.34, delayFeedback: 0.46, delayMix: 0.36, masterVol: 0.65,
      },
    },
  ],

  // 3. MVS-20
  mvs20: [
    {
      name: 'INIT',
      category: 'Init',
      params: {
        revision: 'rev1_v35', vco1Wave: 1, vco1Pw: 0.5, vco1Scale: "8'",
        vco2Wave: 0, vco2Pitch: 0, vco2Scale: "8'", masterTune: 0, portamento: 0.0,
        vco1Level: 0.8, vco2Level: 0.0, hpfCutoff: 0.0, hpfPeak: 0.0, hpfMgAmt: 0.0, hpfEg2Amt: 0.0,
        lpfCutoff: 0.9, lpfPeak: 0.0, mgRate: 0.35, mgShape: 0.5, mgPitchAmt: 0.0, mgFilterAmt: 0.0,
        eg1PitchAmt: 0.0, eg2FilterAmt: 0.0, modAmt: 0.5,
        eg1Attack: 0.0, eg1Release: 0.1, eg2Hold: 0.0, eg2Attack: 0.0, eg2Decay: 0.25, eg2Sustain: 1.0, eg2Release: 0.12,
        masterVol: 0.65,
      },
      mvs20Cables: [],
    },
    {
      name: 'Sub-Resonant Patchbay Pad',
      category: 'Pad',
      params: {
        revision: 'rev1_v35', vco1Wave: 1, vco1Pw: 0.42, vco1Scale: "16'",
        vco2Wave: 3, vco2Pitch: 7.04, vco2Scale: "8'", portamento: 0.24,
        vco1Level: 0.68, vco2Level: 0.52, hpfCutoff: 0.18, hpfPeak: 0.48, hpfMgAmt: 0.26, hpfEg2Amt: 0.16,
        lpfCutoff: 0.42, lpfPeak: 0.52, mgRate: 0.18, mgShape: 0.52, mgPitchAmt: 0.04, mgFilterAmt: 0.24,
        eg1PitchAmt: 0.0, eg2FilterAmt: 0.42, modAmt: 0.65,
        eg1Attack: 0.62, eg1Release: 0.68, eg2Hold: 0.12, eg2Attack: 0.58, eg2Decay: 0.70, eg2Sustain: 0.72, eg2Release: 0.72,
        masterVol: 0.65,
      },
      mvs20Cables: [
        { from: 'eg1', to: 'hpf_cut', color: '#f59e0b' },
        { from: 'mg_tri', to: 'lpf_cut', color: '#38bdf8' },
      ],
      channelFx: {
        modEnabled: true, modMode: 'dimension_v', modRate: 0.28, modDepth: 0.62, modMix: 0.50,
        reverbEnabled: true, reverbModel: 'plate_140', reverbSize: 0.80, reverbDecay: 0.72, reverbMix: 0.40,
      },
    },
    {
      name: 'Industrial Screaming Acid',
      category: 'Bass',
      params: {
        revision: 'rev1_v35', vco1Wave: 1, vco1Scale: "16'", vco2Wave: 2, vco2Pitch: 12.0, vco2Scale: "16'",
        vco1Level: 0.85, vco2Level: 0.45, hpfCutoff: 0.26, hpfPeak: 0.74, lpfCutoff: 0.34, lpfPeak: 0.76,
        eg2FilterAmt: 0.64, eg2Attack: 0.0, eg2Decay: 0.28, eg2Sustain: 0.22, eg2Release: 0.16,
        masterVol: 0.65,
      },
      mvs20Cables: [{ from: 'eg2', to: 'hpf_cut', color: '#ef4444' }],
    },
  ],

  // 4. Profit-5
  profit5: [
    {
      name: 'INIT',
      category: 'Init',
      params: {
        revision: 'rev3_cem3320', oscAFreq: 0, oscASaw: true, oscAPulse: false, oscAPw: 0.5, oscASync: false,
        oscBFreq: 0, oscBFine: 0.0, oscBSaw: false, oscBTri: false, oscBPulse: false, oscBPw: 0.5, oscBLowFreq: false, oscBKbd: true,
        oscALevel: 0.8, oscBLevel: 0.0, noiseLevel: 0.0,
        polyFltEnvAmt: 0.0, polyOscBAmt: 0.0, polyDestFreqA: false, polyDestPwA: false, polyDestFilter: false,
        lfoRate: 0.3, lfoShape: 'tri', lfoInitialAmt: 0.0,
        wheelDestFreqA: false, wheelDestFreqB: false, wheelDestFilter: false, wheelDestPw: false,
        cutoff: 0.88, resonance: 0.0, fltEnvAmt: 0.0, kbdTrack: true,
        fltAttack: 0.0, fltDecay: 0.25, fltSustain: 1.0, fltRelease: 0.12,
        ampAttack: 0.0, ampDecay: 0.25, ampSustain: 1.0, ampRelease: 0.12,
        unison: false, unisonDetune: 0.0, glide: 0.0, masterVol: 0.65,
      },
    },
    {
      name: 'Poly-Mod Glass Horizon Pad',
      category: 'Pad',
      params: {
        revision: 'rev2_ssm2040', oscAFreq: 0, oscASaw: true, oscAPulse: true, oscAPw: 0.44, oscASync: false,
        oscBFreq: 7, oscBFine: 0.07, oscBSaw: false, oscBTri: true, oscBPulse: false, oscBLowFreq: false, oscBKbd: true,
        oscALevel: 0.68, oscBLevel: 0.54, noiseLevel: 0.06,
        polyFltEnvAmt: 0.34, polyOscBAmt: 0.16, polyDestFreqA: false, polyDestPwA: true, polyDestFilter: true,
        lfoRate: 0.18, lfoShape: 'sine', lfoInitialAmt: 0.18, wheelDestFilter: true, wheelDestPw: true,
        cutoff: 0.34, resonance: 0.38, fltEnvAmt: 0.46, kbdTrack: true,
        fltAttack: 0.62, fltDecay: 0.74, fltSustain: 0.52, fltRelease: 0.76,
        ampAttack: 0.54, ampDecay: 0.66, ampSustain: 0.86, ampRelease: 0.78,
        unison: true, unisonMode: 'poly', unisonDetune: 0.28, glide: 0.10, masterVol: 0.65,
      },
      macros: [{ id: 1, name: 'POLY-MOD', value: 0.42, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'profit5.polyOscBAmt', min: 0.04, max: 0.42, depth: 0.38 },
        { source: 'macro1', target: 'profit5.cutoff', min: 0.20, max: 0.82, depth: 0.50 },
      ],
      channelFx: {
        modEnabled: true, modMode: 'chorus', modRate: 0.26, modDepth: 0.48, modMix: 0.38,
        reverbEnabled: true, reverbModel: 'hall_224', reverbSize: 0.86, reverbDecay: 0.78, reverbMix: 0.38,
      },
    },
    {
      name: 'Velvet Analog Poly Keys',
      category: 'Keys & Bells',
      params: {
        revision: 'rev3_cem3320', oscAFreq: 0, oscASaw: true, oscAPulse: true, oscAPw: 0.32,
        oscBFreq: 12, oscBFine: 0.05, oscBTri: true, oscBSaw: false, oscALevel: 0.70, oscBLevel: 0.44,
        cutoff: 0.44, resonance: 0.22, fltEnvAmt: 0.48, kbdTrack: true,
        fltAttack: 0.01, fltDecay: 0.42, fltSustain: 0.24, fltRelease: 0.38,
        ampAttack: 0.01, ampDecay: 0.48, ampSustain: 0.42, ampRelease: 0.44, masterVol: 0.65,
      },
      channelFx: {
        delayEnabled: true, delayModel: 'memory_van_vvd', delayTimeL: 0.28, delayTimeR: 0.42, delayFeedback: 0.34, delayMix: 0.24,
      },
    },
    {
      name: 'Cathedral Drift Poly Pad',
      category: 'Pad',
      params: {
        revision: 'rev3_cem3320', oscAFreq: 0, oscASaw: true, oscAPulse: false, oscAPw: 0.5,
        oscBFreq: 0, oscBFine: 0.14, oscBTri: false, oscBSaw: true, oscALevel: 0.62, oscBLevel: 0.58,
        cutoff: 0.36, resonance: 0.16, fltEnvAmt: 0.28, kbdTrack: true,
        fltAttack: 0.58, fltDecay: 0.65, fltSustain: 0.52, fltRelease: 0.78,
        ampAttack: 0.52, ampDecay: 0.60, ampSustain: 0.84, ampRelease: 0.80, masterVol: 0.62,
      },
      channelFx: {
        reverbEnabled: true, reverbModel: 'ambient_space', reverbSize: 0.92, reverbDecay: 0.86, reverbMix: 0.46,
      },
    },
    {
      name: '80s Gated Brass Stab',
      category: 'Brass',
      params: {
        revision: 'rev3_cem3320', oscAFreq: 0, oscASaw: true, oscAPulse: true, oscAPw: 0.42,
        oscBFreq: 0, oscBFine: 0.08, oscBTri: false, oscBSaw: true, oscALevel: 0.72, oscBLevel: 0.66,
        cutoff: 0.32, resonance: 0.20, fltEnvAmt: 0.68, kbdTrack: true,
        fltAttack: 0.02, fltDecay: 0.28, fltSustain: 0.38, fltRelease: 0.22,
        ampAttack: 0.01, ampDecay: 0.30, ampSustain: 0.76, ampRelease: 0.20, masterVol: 0.66,
      },
      channelFx: {
        reverbEnabled: true, reverbModel: 'gated_80s', reverbSize: 0.62, reverbDecay: 0.48, reverbMix: 0.34,
      },
    },
  ],

  // 5. Vuno-106
  vuno106: [
    {
      name: 'INIT',
      category: 'Init',
      params: {
        revision: 'vuno106', range: "8'", sawOn: true, pulseOn: false, pwmAmt: 0.0, pwmMode: 'man',
        subLevel: 0.0, noiseLevel: 0.0, lfoRate: 0.3, lfoDelay: 0.0, lfoPitchAmt: 0.0, lfoFilterAmt: 0.0,
        hpfMode: 1, cutoff: 0.88, resonance: 0.0, envAmt: 0.0, envPolarity: 1, kbdTrack: 0.5,
        attack: 0.0, decay: 0.25, sustain: 1.0, release: 0.12, vcaMode: 'env', vcaLevel: 0.65,
        chorusMode: 0, bbdNoise: 0.0, unison: false, unisonDetune: 0.0, extEnabled: false,
      },
    },
    {
      name: 'Solstice Extended Morph Pad',
      category: 'Pad',
      params: {
        revision: 'vuno106', range: "8'", sawOn: true, pulseOn: true, pwmAmt: 0.62, pwmMode: 'lfo',
        subLevel: 0.42, noiseLevel: 0.08, lfoRate: 0.24, lfoDelay: 0.28, lfoPitchAmt: 0.04, lfoFilterAmt: 0.22,
        hpfMode: 0, cutoff: 0.34, resonance: 0.34, envAmt: 0.46, envPolarity: 1, kbdTrack: 0.65,
        attack: 0.58, decay: 0.72, sustain: 0.82, release: 0.76, vcaMode: 'env', vcaLevel: 0.65,
        chorusMode: 2, bbdNoise: 0.08, unison: false,
        extEnabled: true, extFltEnvOn: true, extFltAttack: 0.68, extFltDecay: 0.78, extFltSustain: 0.42, extFltRelease: 0.74,
        extSubShape: 'tri', extVoiceSpread: 0.82, extVcfDrive: 0.16, extBassComp: 0.52, extChorusMix: 0.76, extChorusWidth: 0.92,
      },
      macros: [{ id: 1, name: 'HORIZON', value: 0.4, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'vuno106.cutoff', min: 0.18, max: 0.82, depth: 0.54 },
        { source: 'macro1', target: 'vuno106.pwmAmt', min: 0.2, max: 0.9, depth: 0.38 },
      ],
      channelFx: {
        reverbEnabled: true, reverbModel: 'hall_224', reverbSize: 0.86, reverbDecay: 0.78, reverbMix: 0.36,
      },
    },
    {
      name: 'Midnight Sub-2Oct Bass',
      category: 'Bass',
      params: {
        revision: 'vuno60', range: "16'", sawOn: true, pulseOn: true, pwmAmt: 0.34, pwmMode: 'env',
        subLevel: 0.74, noiseLevel: 0.0, hpfMode: 0, cutoff: 0.28, resonance: 0.28, envAmt: 0.58, kbdTrack: 0.4,
        attack: 0.0, decay: 0.32, sustain: 0.35, release: 0.18, vcaMode: 'env', vcaLevel: 0.65,
        chorusMode: 1, bbdNoise: 0.0,
        extEnabled: true, extFltEnvOn: true, extFltAttack: 0.0, extFltDecay: 0.24, extFltSustain: 0.16, extFltRelease: 0.16,
        extSubShape: 'sub2', extVcfDrive: 0.24, extBassComp: 0.68, extChorusMix: 0.35,
      },
    },
    {
      name: 'Neon Gated Synthwave Keys',
      category: 'Keys & Bells',
      params: {
        revision: 'vuno106', range: "8'", sawOn: true, pulseOn: true, pwmAmt: 0.46, pwmMode: 'lfo',
        subLevel: 0.28, noiseLevel: 0.0, hpfMode: 1, cutoff: 0.48, resonance: 0.18, envAmt: 0.44, kbdTrack: 0.65,
        attack: 0.005, decay: 0.36, sustain: 0.38, release: 0.28, vcaMode: 'env', vcaLevel: 0.64,
        chorusMode: 2, bbdNoise: 0.0,
      },
      channelFx: {
        reverbEnabled: true, reverbModel: 'gated_80s', reverbSize: 0.66, reverbDecay: 0.52, reverbMix: 0.32,
      },
    },
    {
      name: 'Crystal Ambient Pluck',
      category: 'Pluck & Arp',
      params: {
        revision: 'vuno106', range: "4'", sawOn: false, pulseOn: true, pwmAmt: 0.26, pwmMode: 'man',
        subLevel: 0.34, noiseLevel: 0.0, hpfMode: 1, cutoff: 0.24, resonance: 0.24, envAmt: 0.66, kbdTrack: 0.55,
        attack: 0.0, decay: 0.22, sustain: 0.0, release: 0.34, vcaMode: 'env', vcaLevel: 0.68,
        chorusMode: 1, bbdNoise: 0.0,
      },
      channelFx: {
        eqModel: 'clean_eq', eqLow: 0.0, eqMid: 1.2, eqHigh: 2.0,
        reverbEnabled: true, reverbModel: 'ambient_space', reverbSize: 0.88, reverbDecay: 0.82, reverbMix: 0.40,
      },
    },
  ],

  // 6. OV-Xa
  ovxa: [
    {
      name: 'INIT',
      category: 'Init',
      params: {
        revision: 'ovxa_12', svfMorph: 0.0, svfBandpass: false,
        osc1Pitch: 0, osc1Saw: true, osc1Pulse: false,
        osc2Pitch: 0, osc2Detune: 0.0, osc2Saw: false, osc2Pulse: false, pw: 0.5, osc2Sync: false, xmod: 0.0, noiseLevel: 0.0,
        cutoff: 0.88, resonance: 0.0, fltEnvAmt: 0.0, kbdTrack: true,
        lfoRate: 0.3, lfoShape: 'tri', lfoOscAmt: 0.0, lfoFltAmt: 0.0, lfoPwmAmt: 0.0,
        fltAttack: 0.0, fltDecay: 0.25, fltSustain: 1.0, fltRelease: 0.12,
        ampAttack: 0.0, ampDecay: 0.25, ampSustain: 1.0, ampRelease: 0.12,
        panSpread: 0.5, unison: false, unisonDetune: 0.0, masterVol: 0.65,
      },
    },
    {
      name: 'Astral SVF Notch Cathedral Pad',
      category: 'Pad',
      params: {
        revision: 'svf_12', svfMorph: 0.48, svfBandpass: false,
        osc1Pitch: 0, osc1Saw: true, osc1Pulse: true,
        osc2Pitch: 12, osc2Detune: 0.09, osc2Saw: true, osc2Pulse: false, pw: 0.38, xmod: 0.14, noiseLevel: 0.08,
        cutoff: 0.38, resonance: 0.46, fltEnvAmt: 0.42, kbdTrack: true,
        lfoRate: 0.14, lfoShape: 'sine', lfoOscAmt: 0.02, lfoFltAmt: 0.28, lfoPwmAmt: 0.42,
        fltAttack: 0.66, fltDecay: 0.78, fltSustain: 0.56, fltRelease: 0.78,
        ampAttack: 0.58, ampDecay: 0.68, ampSustain: 0.88, ampRelease: 0.80,
        panSpread: 0.94, unison: false, masterVol: 0.65,
      },
      macros: [{ id: 1, name: 'SVF MORPH', value: 0.48, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'ovxa.svfMorph', min: 0.0, max: 0.92, depth: 0.72 },
        { source: 'macro1', target: 'ovxa.cutoff', min: 0.22, max: 0.84, depth: 0.46 },
      ],
      channelFx: {
        reverbEnabled: true, reverbModel: 'hall_224', reverbSize: 0.88, reverbDecay: 0.82, reverbMix: 0.40,
      },
    },
    {
      name: 'Cinema Brass Unison Swell',
      category: 'Brass & Poly',
      params: {
        revision: 'ovxa_24', osc1Pitch: 0, osc1Saw: true, osc1Pulse: false,
        osc2Pitch: 0, osc2Detune: 0.12, osc2Saw: true, osc2Pulse: true, pw: 0.44,
        cutoff: 0.34, resonance: 0.28, fltEnvAmt: 0.58, kbdTrack: true,
        fltAttack: 0.24, fltDecay: 0.56, fltSustain: 0.52, fltRelease: 0.48,
        ampAttack: 0.18, ampDecay: 0.48, ampSustain: 0.86, ampRelease: 0.46,
        panSpread: 0.88, unison: true, unisonMode: 'poly', unisonDetune: 0.32, masterVol: 0.65,
      },
    },
  ],

  // 7. SH LOL
  shlol: [
    {
      name: 'INIT',
      category: 'Init',
      params: {
        revision: 'shlol_1982', range: "8'", tune: 0.0, portamento: 0.0,
        sawLevel: 0.8, pulseLevel: 0.0, subLevel: 0.0, subMode: '1oct', noiseLevel: 0.0,
        pwmAmt: 0.0, pwmSource: 'man', vcoMod: 0.0,
        cutoff: 0.88, resonance: 0.0, envAmt: 0.0, modAmt: 0.0, kbdTrack: 0.5,
        attack: 0.0, decay: 0.25, sustain: 1.0, release: 0.12, vcaMode: 'env',
        lfoRate: 0.3, lfoShape: 'tri', seqPlaying: false, arpMode: 'off', masterVol: 0.65,
      },
    },
    {
      name: 'Liquid Acid Squelch Bass',
      category: 'Bass',
      params: {
        revision: 'nova_mod', range: "16'", portamento: 0.12,
        sawLevel: 0.72, pulseLevel: 0.54, subLevel: 0.62, subMode: '1oct', pwmAmt: 0.38, pwmSource: 'env',
        cutoff: 0.22, resonance: 0.72, envAmt: 0.68, modAmt: 0.06, kbdTrack: 0.55,
        attack: 0.0, decay: 0.24, sustain: 0.14, release: 0.14, vcaMode: 'env', masterVol: 0.65,
      },
    },
    {
      name: 'Silky Sub-Pulse Pluck',
      category: 'Keys & Bells',
      params: {
        revision: 'shlol_1982', range: "8'", sawLevel: 0.35, pulseLevel: 0.78, subLevel: 0.52, subMode: '2oct',
        pwmAmt: 0.48, pwmSource: 'lfo', lfoRate: 0.28, lfoShape: 'tri',
        cutoff: 0.36, resonance: 0.26, envAmt: 0.54, kbdTrack: 0.65,
        attack: 0.0, decay: 0.32, sustain: 0.12, release: 0.26, vcaMode: 'env', masterVol: 0.65,
      },
      channelFx: {
        delayEnabled: true, delayModel: 'space_vibe_201', delayTimeL: 0.25, delayTimeR: 0.375, delayFeedback: 0.42, delayMix: 0.28,
      },
    },
  ],

  // 8. XD7 — MASSIVE NON-PIANO FM EXPANSION + INIT!
  xd7: [
    xdPatch('INIT', 'Init', 'mk2_16bit', 1, 0, { speed: 24, pmd: 0, amd: 0 }, [
      { on: true,  ratio: 1, level: 99, velSens: 0, r: [99, 99, 99, 75], l: [99, 99, 99, 0] },
      { on: false, ratio: 1, level: 0,  velSens: 0, r: [99, 99, 99, 75], l: [99, 99, 99, 0] },
      { on: false, ratio: 1, level: 0,  velSens: 0, r: [99, 99, 99, 75], l: [99, 99, 99, 0] },
      { on: false, ratio: 1, level: 0,  velSens: 0, r: [99, 99, 99, 75], l: [99, 99, 99, 0] },
      { on: false, ratio: 1, level: 0,  velSens: 0, r: [99, 99, 99, 75], l: [99, 99, 99, 0] },
      { on: false, ratio: 1, level: 0,  velSens: 0, r: [99, 99, 99, 75], l: [99, 99, 99, 0] },
    ]),
    // 1. Complex Evolving FM Pad (Alg 19: triple-carrier glass + slow harmonic bloom)
    xdPatch('Abyssal FM Evolving Pad', 'Pad', 'mk2_16bit', 19, 5, { speed: 18, wave: 'sine', pmd: 6, amd: 14 }, [
      { ratio: 1,   detune: -3, level: 96, velSens: 0, r: [24, 18, 16, 26], l: [99, 88, 78, 0] },
      { ratio: 2,   detune: 4,  level: 78, velSens: 2, r: [16, 22, 14, 24], l: [95, 72, 46, 0] },
      { ratio: 3.5, detune: -5, level: 68, velSens: 3, r: [12, 18, 16, 28], l: [92, 64, 30, 0] },
      { ratio: 1,   detune: 3,  level: 94, velSens: 0, r: [20, 18, 16, 24], l: [99, 86, 76, 0] },
      { ratio: 0.5, detune: 2,  level: 90, velSens: 0, r: [28, 22, 18, 22], l: [99, 90, 82, 0] },
      { ratio: 1.5, detune: -2, level: 74, velSens: 2, r: [14, 20, 16, 28], l: [94, 68, 42, 0] },
    ], {
      macros: [{ id: 1, name: 'HARMONIC BLOOM', value: 0.45, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'xd7.op2.level', min: 0.40, max: 0.95, depth: 0.45 },
        { source: 'macro1', target: 'xd7.op6.level', min: 0.35, max: 0.92, depth: 0.48 },
      ],
      channelFx: {
        modEnabled: true, modMode: 'ensemble', modRate: 0.22, modDepth: 0.52, modMix: 0.44,
        reverbEnabled: true, reverbModel: 'shimmer_verb', reverbSize: 0.88, reverbDecay: 0.80, reverbDamp: 0.34, reverbMix: 0.42,
      },
    }),
    // 2. Aggressive Industrial / EBM Growl FM Bass (Alg 1: deep stacked feedback growl)
    xdPatch('Cyber Industrial FM Bass', 'Bass', 'mk1_12bit', 1, 7, { speed: 12, pmd: 0, amd: 0 }, [
      { ratio: 0.5, detune: 0,  level: 99, velSens: 0, r: [99, 54, 40, 78], l: [99, 88, 72, 0] },
      { ratio: 0.5, detune: 2,  level: 90, velSens: 0, r: [99, 64, 44, 76], l: [99, 76, 48, 0] },
      { ratio: 1,   detune: -2, level: 96, velSens: 0, r: [99, 50, 38, 76], l: [99, 86, 68, 0] },
      { ratio: 2,   detune: 3,  level: 86, velSens: 3, r: [99, 68, 48, 74], l: [99, 66, 28, 0] },
      { ratio: 3,   detune: -4, level: 78, velSens: 3, r: [99, 74, 52, 74], l: [99, 52, 16, 0] },
      { ratio: 1,   detune: 5,  level: 88, velSens: 0, r: [99, 60, 42, 74], l: [99, 74, 42, 0] },
    ], {
      channelFx: {
        driveEnabled: true, driveModel: 'tube_amp', driveAmount: 0.32, driveTone: 0.58, driveMix: 0.45,
      },
    }),
    // 3. Bowed FM Cello & Chamber Strings (Alg 15: rich warm bowed harmonic string texture)
    xdPatch('Bowed FM Cello Ensemble', 'Pad', 'mk2_16bit', 15, 6, { speed: 34, wave: 'sine', pmd: 10, amd: 6 }, [
      { ratio: 1,   detune: -2, level: 98, velSens: 0, r: [38, 28, 22, 42], l: [99, 92, 86, 0] },
      { ratio: 1,   detune: 2,  level: 82, velSens: 0, r: [34, 30, 22, 44], l: [96, 82, 68, 0] },
      { ratio: 1,   detune: 4,  level: 96, velSens: 0, r: [36, 28, 22, 40], l: [99, 90, 84, 0] },
      { ratio: 2,   detune: -3, level: 76, velSens: 3, r: [30, 26, 20, 42], l: [94, 78, 62, 0] },
      { ratio: 3,   detune: 3,  level: 66, velSens: 3, r: [42, 34, 26, 46], l: [90, 66, 44, 0] },
      { ratio: 1,   detune: -4, level: 78, velSens: 0, r: [32, 28, 22, 44], l: [95, 80, 66, 0] },
    ], {
      channelFx: {
        modEnabled: true, modMode: 'dimension_v', modRate: 0.30, modDepth: 0.54, modMix: 0.42,
        reverbEnabled: true, reverbModel: 'hall_224', reverbSize: 0.78, reverbDecay: 0.66, reverbMix: 0.34,
      },
    }),
    // 4. Cinematic Titanium FM Brass Fanfare (Alg 22: bold metallic horn swell)
    xdPatch('Titanium Brass Fanfare', 'Brass & Poly', 'mk1_12bit', 22, 7, { speed: 28, pmd: 5, amd: 0 }, [
      { ratio: 1,   detune: -2, level: 98, velSens: 0, r: [72, 48, 30, 58], l: [99, 92, 84, 0] },
      { ratio: 1,   detune: 3,  level: 88, velSens: 4, r: [64, 44, 32, 60], l: [99, 86, 70, 0] },
      { ratio: 1,   detune: 4,  level: 96, velSens: 0, r: [70, 46, 28, 56], l: [99, 90, 82, 0] },
      { ratio: 1,   detune: -4, level: 94, velSens: 0, r: [68, 46, 28, 56], l: [99, 88, 80, 0] },
      { ratio: 0.5, detune: 1,  level: 92, velSens: 0, r: [74, 50, 32, 58], l: [99, 90, 82, 0] },
      { ratio: 1,   detune: 2,  level: 90, velSens: 4, r: [60, 42, 30, 62], l: [99, 88, 72, 0] },
    ], {
      channelFx: {
        reverbEnabled: true, reverbModel: 'plate_140', reverbSize: 0.70, reverbDecay: 0.58, reverbMix: 0.28,
      },
    }),
    // 5. Obsidian Acid FM Lead (Alg 16: screaming resonant-like FM sweep lead)
    xdPatch('Obsidian Acid FM Lead', 'Lead', 'mk1_12bit', 16, 7, { speed: 32, pmd: 0, amd: 0 }, [
      { ratio: 1,   detune: 0,  level: 99, velSens: 0, r: [99, 58, 36, 68], l: [99, 88, 76, 0] },
      { ratio: 1,   detune: 2,  level: 88, velSens: 0, r: [95, 62, 40, 66], l: [99, 76, 52, 0] },
      { ratio: 3,   detune: -2, level: 82, velSens: 3, r: [98, 66, 44, 68], l: [99, 64, 24, 0] },
      { ratio: 5,   detune: 4,  level: 74, velSens: 4, r: [99, 72, 50, 70], l: [99, 46, 12, 0] },
      { ratio: 1,   detune: -3, level: 84, velSens: 0, r: [96, 60, 38, 66], l: [99, 72, 46, 0] },
      { ratio: 2,   detune: 3,  level: 86, velSens: 3, r: [99, 64, 42, 68], l: [99, 78, 38, 0] },
    ], {
      channelFx: {
        delayEnabled: true, delayModel: 'duck_2290', delayTimeL: 0.26, delayTimeR: 0.39, delayFeedback: 0.42, delayMix: 0.28,
      },
    }),
    // 6. Organic Wooden Kalimba / Marimba Pluck (Alg 5: woody percussive thumb piano)
    xdPatch('Crystalline Kalimba Pluck', 'SFX & Perc', 'mk2_16bit', 5, 3, { speed: 20, pmd: 0, amd: 0 }, [
      { ratio: 1,    detune: 0,  level: 99, velSens: 0, r: [99, 68, 52, 72], l: [99, 64, 0, 0] },
      { ratio: 3.98, detune: 3,  level: 72, velSens: 5, r: [99, 84, 68, 80], l: [99, 24, 0, 0] },
      { ratio: 1,    detune: 2,  level: 94, velSens: 0, r: [99, 64, 48, 70], l: [99, 58, 0, 0] },
      { ratio: 2.76, detune: -4, level: 68, velSens: 4, r: [99, 82, 66, 78], l: [99, 20, 0, 0] },
      { ratio: 2,    detune: -1, level: 82, velSens: 0, r: [99, 74, 58, 74], l: [99, 42, 0, 0] },
      { ratio: 6.14, detune: 5,  level: 62, velSens: 5, r: [99, 88, 72, 82], l: [99, 14, 0, 0] },
    ], {
      channelFx: {
        delayEnabled: true, delayModel: 'space_vibe_201', delayTimeL: 0.24, delayTimeR: 0.36, delayFeedback: 0.46, delayMix: 0.30,
        reverbEnabled: true, reverbModel: 'vrs_room', reverbSize: 0.66, reverbDecay: 0.54, reverbMix: 0.28,
      },
    }),
    // 7. Cathedral FM Choir Drone (Alg 32/20: airy formant vocal pad)
    xdPatch('Cathedral FM Choir Drone', 'Pad', 'mk2_16bit', 20, 4, { speed: 22, wave: 'sine', pmd: 8, amd: 10 }, [
      { ratio: 1,   detune: -3, level: 96, velSens: 0, r: [26, 22, 18, 28], l: [99, 90, 82, 0] },
      { ratio: 2,   detune: 2,  level: 94, velSens: 0, r: [22, 20, 16, 26], l: [96, 86, 78, 0] },
      { ratio: 3,   detune: 4,  level: 72, velSens: 0, r: [18, 24, 18, 30], l: [92, 74, 58, 0] },
      { ratio: 1,   detune: 3,  level: 95, velSens: 0, r: [24, 20, 18, 28], l: [99, 88, 80, 0] },
      { ratio: 4,   detune: -4, level: 64, velSens: 0, r: [20, 26, 20, 32], l: [88, 66, 48, 0] },
      { ratio: 0.5, detune: 1,  level: 68, velSens: 0, r: [20, 22, 18, 28], l: [90, 72, 54, 0] },
    ], {
      channelFx: {
        reverbEnabled: true, reverbModel: 'hall_224', reverbSize: 0.90, reverbDecay: 0.84, reverbMix: 0.44,
      },
    }),
    // 8. Punchy Synthwave FM Poly Stab (Alg 7: bright crisp 80s poly stab)
    xdPatch('Synthwave FM Poly Stab', 'Brass & Poly', 'mk1_12bit', 7, 6, { speed: 24, pmd: 3, amd: 0 }, [
      { ratio: 1,   detune: -3, level: 98, velSens: 0, r: [99, 52, 34, 62], l: [99, 82, 58, 0] },
      { ratio: 1,   detune: 3,  level: 84, velSens: 3, r: [99, 64, 42, 66], l: [99, 68, 30, 0] },
      { ratio: 1,   detune: 4,  level: 96, velSens: 0, r: [99, 50, 32, 60], l: [99, 80, 56, 0] },
      { ratio: 2,   detune: -3, level: 80, velSens: 3, r: [99, 66, 44, 64], l: [99, 64, 24, 0] },
      { ratio: 1,   detune: 2,  level: 78, velSens: 0, r: [99, 58, 38, 62], l: [99, 72, 40, 0] },
      { ratio: 3,   detune: -4, level: 74, velSens: 4, r: [99, 70, 48, 66], l: [99, 56, 18, 0] },
    ], {
      channelFx: {
        modEnabled: true, modMode: 'chorus', modRate: 0.34, modDepth: 0.46, modMix: 0.36,
      },
    }),
  ],

  // 9. CARP 2600
  carp2600: [
    {
      name: 'INIT',
      category: 'Init',
      params: {
        revision: 'rev1_4012', portamento: 0.0,
        vco1Coarse: 0, vco1Fine: 0.0, vco1Wave: 'saw', vco1LfMode: false, vco1Level: 0.8,
        vco2Coarse: 0, vco2Fine: 0.0, vco2Wave: 'saw', vco2Pw: 0.5, vco2Sync: false, vco2FmAmt: 0.0, vco2Level: 0.0,
        vco3Coarse: 0, vco3Fine: 0.0, vco3Wave: 'tri', vco3LfMode: false, vco3Kbd: true, vco3Level: 0.0,
        ringModLevel: 0.0, noiseLevel: 0.0,
        cutoff: 0.88, resonance: 0.0, kbdTrack: 0.5, vcfAdsrAmt: 0.0, shFilterMod: 0.0, vcfVco2Fm: 0.0,
        shRate: 0.0, shVcoMod: 0.0,
        adsrAttack: 0.0, adsrDecay: 0.25, adsrSustain: 1.0, adsrRelease: 0.12,
        arAttack: 0.0, arRelease: 0.12, vcaUseAdsr: true, springMix: 0.0, masterVol: 0.65,
      },
    },
    {
      name: 'Ring-Mod Nebula Drone Pad',
      category: 'Pad',
      params: {
        revision: 'rev1_4012', portamento: 0.28,
        vco1Coarse: 0, vco1Wave: 'saw', vco1Level: 0.56,
        vco2Coarse: 7, vco2Fine: 0.09, vco2Wave: 'pulse', vco2Pw: 0.38, vco2Level: 0.48,
        vco3Coarse: -12, vco3Wave: 'tri', vco3Level: 0.44,
        ringModLevel: 0.28, noiseLevel: 0.08,
        cutoff: 0.34, resonance: 0.42, kbdTrack: 0.65, vcfAdsrAmt: 0.48, vcfVco2Fm: 0.12,
        adsrAttack: 0.64, adsrDecay: 0.72, adsrSustain: 0.64, adsrRelease: 0.74,
        vcaUseAdsr: true, springMix: 0.32, masterVol: 0.65,
      },
      channelFx: {
        modEnabled: true, modMode: 'ensemble', modRate: 0.24, modDepth: 0.56, modMix: 0.44,
        reverbEnabled: true, reverbModel: 'hall_224', reverbSize: 0.84, reverbDecay: 0.76, reverbMix: 0.38,
      },
    },
  ],

  // 10. X-Panda
  xpanda: [
    {
      name: 'INIT',
      category: 'Init',
      params: {
        revision: 'xpanda_6', polyMode: 'poly', unisonDetune: 0.0, panSpread: 0.4, lagRate: 0.0, lagSrc: 'kbd',
        vco1Pitch: 0, vco1Pw: 0.5, vco1Level: 0.8, vco1Tri: false, vco1Saw: true, vco1Pulse: false,
        vco2Pitch: 0, vco2Fine: 0.0, vco2Pw: 0.5, vco2Level: 0.0, vco2Tri: false, vco2Saw: false, vco2Pulse: false, vco2Sync: false,
        fmAmt: 0.0, fmDest: 'vco1', noiseLevel: 0.0,
        filterMode: 'lp4', cutoff: 0.88, resonance: 0.0, fltEnvAmt: 0.0, kbdTrack: 0.5,
        env1Attack: 0.0, env1Decay: 0.25, env1Sustain: 1.0, env1Release: 0.12,
        env2Attack: 0.0, env2Decay: 0.25, env2Sustain: 1.0, env2Release: 0.12,
        env3Delay: 0.0, env3Attack: 0.0, env3Decay: 0.25, env3Sustain: 1.0, env3Release: 0.12,
        lfo1Rate: 0.3, lfo1Shape: 'tri', lfo2Rate: 0.3, lfo2Shape: 'tri', lfo3Rate: 0.3, lfo3Shape: 'tri',
        rampTime: 0.2, ramp2Time: 0.3, trkDepth: 0.0,
        mod1On: false, mod2On: false, mod3On: false, mod4On: false, mod5On: false,
        mod6On: false, mod7On: false, mod8On: false, mod9On: false, mod10On: false,
        masterVol: 0.65,
      },
    },
    {
      name: 'Vatrix-12 Prism Evolving Pad',
      category: 'Pad',
      params: {
        revision: 'vatrix_12', polyMode: 'poly', panSpread: 0.94, lagRate: 0.14, lagSrc: 'kbd',
        vco1Pitch: 0, vco1Pw: 0.42, vco1Level: 0.70, vco1Tri: true, vco1Saw: true, vco1Pulse: true,
        vco2Pitch: 12, vco2Fine: 0.09, vco2Pw: 0.56, vco2Level: 0.56, vco2Tri: false, vco2Saw: true, vco2Pulse: true,
        fmAmt: 0.14, fmDest: 'vcf', noiseLevel: 0.07,
        filterMode: 'ph3_lp1', cutoff: 0.36, resonance: 0.48, fltEnvAmt: 0.42, kbdTrack: 0.68,
        env1Attack: 0.62, env1Decay: 0.78, env1Sustain: 0.54, env1Release: 0.76,
        env2Attack: 0.56, env2Decay: 0.72, env2Sustain: 0.86, env2Release: 0.80,
        env3Delay: 0.36, env3Attack: 0.68, env3Decay: 0.74, env3Sustain: 0.48, env3Release: 0.72,
        lfo1Rate: 0.14, lfo1Shape: 'sine', lfo2Rate: 0.22, lfo2Shape: 'tri', lfo3Rate: 0.09, lfo3Shape: 'sine',
        rampTime: 0.65, ramp2Time: 0.78,
        mod1On: true, mod1Src: 'lfo1', mod1Dst: 'cutoff', mod1Amt: 0.34,
        mod2On: true, mod2Src: 'env3', mod2Dst: 'vco1_pw', mod2Amt: 0.46,
        mod3On: true, mod3Src: 'lfo2', mod3Dst: 'pan', mod3Amt: 0.52,
        mod4On: true, mod4Src: 'ramp1', mod4Dst: 'fm', mod4Amt: 0.26,
        mod5On: true, mod5Src: 'lfo3', mod5Dst: 'res', mod5Amt: 0.22,
        masterVol: 0.65,
      },
      macros: [{ id: 1, name: 'PRISM SHIFT', value: 0.42, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'xpanda.cutoff', min: 0.18, max: 0.86, depth: 0.56 },
        { source: 'macro1', target: 'xpanda.fmAmt', min: 0.04, max: 0.44, depth: 0.36 },
      ],
      channelFx: {
        reverbEnabled: true, reverbModel: 'shimmer_verb', reverbSize: 0.90, reverbDecay: 0.82, reverbMix: 0.40,
      },
    },
    {
      name: 'Notch-LP1 Holographic Swell',
      category: 'Pad',
      params: {
        revision: 'vatrix_12', polyMode: 'poly', panSpread: 0.86,
        vco1Pitch: 0, vco1Level: 0.72, vco1Saw: true, vco1Pulse: true, vco1Pw: 0.36,
        vco2Pitch: 7, vco2Fine: -0.07, vco2Level: 0.52, vco2Saw: true, vco2Tri: true,
        filterMode: 'notch_lp1', cutoff: 0.44, resonance: 0.56, fltEnvAmt: 0.36, kbdTrack: 0.72,
        env1Attack: 0.54, env1Decay: 0.70, env1Sustain: 0.60, env1Release: 0.72,
        env2Attack: 0.48, env2Decay: 0.64, env2Sustain: 0.88, env2Release: 0.76,
        lfo1Rate: 0.18, lfo1Shape: 'sine', lfo2Rate: 0.11, lfo2Shape: 'tri',
        mod1On: true, mod1Src: 'lfo1', mod1Dst: 'cutoff', mod1Amt: 0.40,
        mod2On: true, mod2Src: 'lfo2', mod2Dst: 'vco2_pw', mod2Amt: 0.38,
        masterVol: 0.65,
      },
      channelFx: {
        delayEnabled: true, delayModel: 'space_vibe_201', delayTimeL: 0.34, delayTimeR: 0.51, delayFeedback: 0.46, delayMix: 0.30,
        reverbEnabled: true, reverbModel: 'hall_224', reverbSize: 0.84, reverbDecay: 0.76, reverbMix: 0.36,
      },
    },
  ],

  // 11. Strina V
  strina: [
    {
      name: 'INIT',
      category: 'Init',
      params: {
        revision: 'strina_1974', contraLevel: 0.0, celloLevel: 0.0, violaLevel: 0.75, violinLevel: 0.0,
        trumpetLevel: 0.0, hornLevel: 0.0, choirLevel: 0.0, choirVowel: 0.25, bassLevel: 0.0,
        bassSplit: false, paraphonic: false, crescendo: 0.05, sustain: 0.20, brilliance: 0.72,
        vibRate: 0.0, vibDepth: 0.0, vibDelay: 0.0,
        ensembleMode: 'off', ensDepth: 0.5, ensRate: 0.5, stereoWidth: 0.5,
        phaserOn: false, phaserRate: 0.24, phaserDepth: 0.5, masterVol: 0.65,
      },
    },
    {
      name: 'Celestial Choir & Phaser Wash',
      category: 'Pad',
      params: {
        revision: 'vp33v_1979', contraLevel: 0.24, celloLevel: 0.42, violaLevel: 0.68, violinLevel: 0.74,
        trumpetLevel: 0.0, hornLevel: 0.22, choirLevel: 0.76, choirVowel: 0.46, bassLevel: 0.38,
        bassSplit: true, paraphonic: false, crescendo: 0.56, sustain: 0.74, brilliance: 0.72,
        vibRate: 0.22, vibDepth: 0.14, vibDelay: 0.42,
        ensembleMode: 'choir', ensDepth: 0.80, ensRate: 0.48, stereoWidth: 0.94,
        phaserOn: true, phaserRate: 0.14, phaserDepth: 0.68, masterVol: 0.65,
      },
      macros: [{ id: 1, name: 'VOWEL MORPH', value: 0.46, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'strina.choirVowel', min: 0.05, max: 0.95, depth: 0.85 },
        { source: 'macro1', target: 'strina.brilliance', min: 0.32, max: 0.92, depth: 0.40 },
      ],
      channelFx: {
        reverbEnabled: true, reverbModel: 'hall_224', reverbSize: 0.88, reverbDecay: 0.80, reverbMix: 0.40,
      },
    },
    {
      name: 'Gliding Sci-Fi Theremin Strings',
      category: 'Lead',
      params: {
        revision: 'strina_1974', contraLevel: 0.0, celloLevel: 0.35, violaLevel: 0.72, violinLevel: 0.86,
        trumpetLevel: 0.0, hornLevel: 0.0, choirLevel: 0.28, choirVowel: 0.62, bassLevel: 0.0,
        bassSplit: false, paraphonic: true, crescendo: 0.18, sustain: 0.64, brilliance: 0.82, glide: 0.46,
        vibRate: 0.42, vibDepth: 0.32, vibDelay: 0.24,
        ensembleMode: 'classic', ensDepth: 0.72, ensRate: 0.54, stereoWidth: 0.88,
        phaserOn: false, masterVol: 0.66,
      },
      channelFx: {
        reverbEnabled: true, reverbModel: 'ambient_space', reverbSize: 0.90, reverbDecay: 0.84, reverbMix: 0.42,
      },
    },
    {
      name: 'Infinite Horizon Strina Void',
      category: 'Pad',
      params: {
        revision: 'strina_1974', contraLevel: 0.42, celloLevel: 0.64, violaLevel: 0.76, violinLevel: 0.62,
        trumpetLevel: 0.0, hornLevel: 0.30, choirLevel: 0.40, choirVowel: 0.35, bassLevel: 0.32,
        bassSplit: true, paraphonic: false, crescendo: 0.68, sustain: 0.84, brilliance: 0.64, glide: 0.14,
        vibRate: 0.18, vibDepth: 0.12, vibDelay: 0.50,
        ensembleMode: 'classic', ensDepth: 0.86, ensRate: 0.44, stereoWidth: 0.96,
        phaserOn: true, phaserRate: 0.10, phaserDepth: 0.56, masterVol: 0.62,
      },
      channelFx: {
        reverbEnabled: true, reverbModel: 'ambient_space', reverbSize: 0.96, reverbDecay: 0.92, reverbMix: 0.50,
      },
    },
  ],

  // 12. West 259
  wc259: [
    {
      name: 'INIT',
      category: 'Init',
      params: {
        revision: 'wc259_1975', waveMorph: 0.0, foldTimbre: 0.0, foldSymmetry: 0.5, subLevel: 0.0,
        modMode: 'track', modWave: 'sine', modCoarse: 0, modFine: 0.0, fmIndex: 0.0, amAmt: 0.0, modToFold: 0.0,
        lpgMode: 'both', lpgSpeed: 'med', lpgOffset: 0.0, lpgRes: 0.0, lpgDecay: 0.35, strikeAmt: 0.3,
        f1Attack: 0.0, f1Decay: 0.45, f1Curve: 0.5, f1Loop: false,
        f2Attack: 0.0, f2Decay: 0.35, f2Loop: false, f2ToFold: 0.0, f2ToFm: 0.0, f2ToPitch: 0.0,
        rndRate: 0.0, rndSmooth: 0.5, rndToFold: 0.0, rndToPitch: 0.0,
        polyMode: 'poly', glide: 0.0, masterVol: 0.65,
      },
    },
    {
      name: 'Solaris Wavefold Evolving Pad',
      category: 'Pad',
      params: {
        revision: 'wc259_hot', waveMorph: 0.24, foldTimbre: 0.38, foldSymmetry: 0.56, subLevel: 0.28,
        modMode: 'track', modWave: 'tri', modCoarse: 12, modFine: 0.06, fmIndex: 0.20, amAmt: 0.14, modToFold: 0.28,
        lpgMode: 'both', lpgSpeed: 'slow', lpgOffset: 0.0, lpgRes: 0.34, lpgDecay: 0.84, strikeAmt: 0.18,
        f1Attack: 0.56, f1Decay: 0.86, f1Curve: 0.62, f1Loop: false,
        f2Attack: 0.68, f2Decay: 0.82, f2Loop: false, f2ToFold: 0.44, f2ToFm: 0.26, f2ToPitch: 0.0,
        rndRate: 0.18, rndSmooth: 0.88, rndToFold: 0.24, rndToPitch: 0.02,
        polyMode: 'poly', glide: 0.12, masterVol: 0.65,
      },
      macros: [{ id: 1, name: 'FOLD BLOOM', value: 0.38, visible: true, enabled: true }],
      modRoutes: [
        { source: 'macro1', target: 'wc259.foldTimbre', min: 0.12, max: 0.84, depth: 0.56 },
        { source: 'macro1', target: 'wc259.fmIndex', min: 0.06, max: 0.56, depth: 0.40 },
      ],
      channelFx: {
        delayEnabled: true, delayModel: 'space_vibe_201', delayTimeL: 0.36, delayTimeR: 0.54, delayFeedback: 0.48, delayMix: 0.32,
        reverbEnabled: true, reverbModel: 'shimmer_verb', reverbSize: 0.88, reverbDecay: 0.82, reverbMix: 0.42,
      },
    },
  ],

  // 13. D-808
  d808: [
    {
      name: 'INIT',
      category: 'Init',
      params: { revision: 'orig_1980', bpm: 120, shuffle: 0.0, accent: 0.5, masterVol: 0.85 },
      drumPattern: {
        bd: grid('x...x...x...x...'), sd: grid('....x.......x...'), ch: grid('x.x.x.x.x.x.x.x.'),
      },
      drumAccents: grid('x...............'),
    },
    {
      name: 'Deep Electro Sub Groove',
      category: 'Drum Kits',
      params: {
        revision: 'orig_1980', bpm: 128, shuffle: 0.04, accent: 0.65, masterVol: 0.88,
        bdLevel: 0.94, bdTone: 0.48, bdDecay: 0.86, sdLevel: 0.82, sdTone: 0.62, sdSnappy: 0.72,
        cpLevel: 0.76, cbLevel: 0.68, chLevel: 0.74, ohLevel: 0.66, ohDecay: 0.42,
      },
      drumPattern: {
        bd: grid('x.....x...x.....'), sd: grid('....x.......x...'), cp: grid('....x.........x.'),
        cb: grid('..x...x...x..x..'), ch: grid('x.xxx.x.x.xxx.x.'), oh: grid('..x.......x.....'),
      },
      drumAccents: grid('x...x.....x.....'),
    },
  ],

  // 14. D-909
  d909: [
    {
      name: 'INIT',
      category: 'Init',
      params: { revision: 'orig_1983', bpm: 124, shuffle: 0.0, accent: 0.5, masterVol: 0.85 },
      drumPattern: {
        bd: grid('x...x...x...x...'), sd: grid('....x.......x...'), ch: grid('..x...x...x...x.'),
      },
      drumAccents: grid('x...............'),
    },
    {
      name: 'Clean Berlin Peak-Time Kit',
      category: 'Drum Kits',
      params: {
        revision: 'orig_1983', bpm: 136, shuffle: 0.0, accent: 0.62, masterVol: 0.88,
        bdLevel: 0.94, bdTune: 0.44, bdAttack: 0.72, bdDecay: 0.62,
        sdLevel: 0.78, sdTone: 0.56, sdSnappy: 0.70, cpLevel: 0.74,
        chLevel: 0.76, chDecay: 0.28, ohLevel: 0.72, ohDecay: 0.48, rdLevel: 0.68, rdTune: 0.56,
      },
      drumPattern: {
        bd: grid('x...x...x...x...'), cp: grid('....x.......x...'),
        ch: grid('x.xxx.xxx.xxx.xx'), oh: grid('..x...x...x...x.'), rd: grid('x.x.x.x.x.x.x.x.'),
      },
      drumAccents: grid('x.x.x.x.x.x.x.x.'),
    },
  ],

  // 15. LeanDrum
  leandrum: [
    {
      name: 'INIT',
      category: 'Init',
      params: { revision: 'ld2_35khz', bpm: 116, shuffle: 0.0, accent: 0.5, masterVol: 0.85 },
      drumPattern: {
        bd: grid('x...x...x...x...'), sd: grid('....x.......x...'), ch: grid('x.x.x.x.x.x.x.x.'),
      },
      drumAccents: grid('x...............'),
    },
    {
      name: 'Clean Arena Rock Ballad Kit',
      category: 'Drum Kits',
      params: {
        revision: 'ld2_35khz', bpm: 94, shuffle: 0.04, accent: 0.58, masterVol: 0.88,
        bdLevel: 0.92, bdTune: 0.42, sdLevel: 0.90, sdTune: 0.46,
        ltLevel: 0.82, ltTune: 0.34, mtLevel: 0.80, mtTune: 0.42, htLevel: 0.78, htTune: 0.50,
        chLevel: 0.72, ohLevel: 0.68, crLevel: 0.78, rdLevel: 0.74,
      },
      drumPattern: {
        bd: grid('x.....x.x.......'), sd: grid('....x.......x...'),
        ch: grid('x.x.x.x.x.x.x...'), oh: grid('..............x.'), cr: grid('x...............'),
      },
      drumAccents: grid('x...x.......x...'),
      channelFx: {
        reverbEnabled: true, reverbModel: 'plate_140', reverbSize: 0.72, reverbDecay: 0.54, reverbMix: 0.24,
      },
    },
  ],

  // 16. Lemons VDS-V
  vdsv: [
    {
      name: 'INIT',
      category: 'Init',
      params: {
        revision: 'vds5_1981', bpm: 120, shuffle: 0.0, masterVol: 0.88,
        bdPitch: 0.28, bdBend: 0.45, bdDecay: 0.44, bdTone: 0.55, bdBalance: 0.10, bdClick: 0.60,
        sdPitch: 0.48, sdBend: 0.24, sdDecay: 0.42, sdTone: 0.70, sdBalance: 0.68, sdClick: 0.58,
        htPitch: 0.38, htBend: 0.20, htDecay: 0.40, mtPitch: 0.28, mtBend: 0.20, mtDecay: 0.44, ltPitch: 0.16, ltBend: 0.18, ltDecay: 0.50,
        hhPitch: 0.64, hhDecay: 0.18, hhTone: 0.88, hhBalance: 0.42, cyPitch: 0.48, cyDecay: 0.76, cyTone: 0.90, cyBalance: 0.40,
      },
      drumPattern: {
        bd: grid('x...x...x...x...'), sd: grid('....x.......x...'), hh: grid('x.x.x.x.x.x.x.x.'),
      },
      drumAccents: grid('x...............'),
    },
    {
      name: 'Clean Prog Metal Studio Kit',
      category: 'Drum Kits',
      params: {
        revision: 'vds7_mod', bpm: 144, shuffle: 0.0, masterVol: 0.94,
        // Clean, ultra-tight double-kick + cracking snare + DEEP rock/metal toms + realistic B20 cymbals (ZERO saturation!)
        bdPitch: 0.18, bdBend: 0.38, bdDecay: 0.30, bdTone: 0.66, bdBalance: 0.12, bdClick: 0.84,
        bdExtOn: true, bdExtWave: 0.10, bdExtSubOct: 0.36, bdExtTransMode: 'beater', bdExtTransTone: 0.76, bdExtTransDecay: 0.12,
        bdExtPunch: 0.34, bdExtDecCurve: 'punch', bdExtLowEq: 0.20, bdExtHighEq: 0.16, bdExtDrive: 0.0,
        sdPitch: 0.46, sdBend: 0.18, sdDecay: 0.38, sdTone: 0.80, sdBalance: 0.64, sdClick: 0.78,
        sdExtOn: true, sdExtWave: 0.16, sdExtSnareWire: 0.72, sdExtNoiseType: 'white', sdExtNoiseDecay: 0.34, sdExtNoiseHpf: 0.40,
        sdExtTransMode: 'rim', sdExtTransTone: 0.70, sdExtTransDecay: 0.11, sdExtPunch: 0.26, sdExtDrive: 0.0,
        htPitch: 0.28, htBend: 0.12, htDecay: 0.40, htTone: 0.60, htBalance: 0.12, htClick: 0.66,
        htExtOn: true, htExtWave: 0.08, htExtHarm: 0.16, htExtTransMode: 'stick', htExtPunch: 0.20, htExtLowEq: 0.16, htExtDrive: 0.0,
        mtPitch: 0.18, mtBend: 0.10, mtDecay: 0.46, mtTone: 0.54, mtBalance: 0.10, mtClick: 0.64,
        mtExtOn: true, mtExtWave: 0.06, mtExtHarm: 0.14, mtExtTransMode: 'stick', mtExtPunch: 0.20, mtExtLowEq: 0.20, mtExtDrive: 0.0,
        ltPitch: 0.09, ltBend: 0.08, ltDecay: 0.56, ltTone: 0.48, ltBalance: 0.08, ltClick: 0.62,
        ltExtOn: true, ltExtWave: 0.05, ltExtSubOct: 0.22, ltExtTransMode: 'stick', ltExtPunch: 0.22, ltExtLowEq: 0.26, ltExtDrive: 0.0,
        hhPitch: 0.64, hhBend: 0.01, hhDecay: 0.22, hhTone: 0.90, hhBalance: 0.42, hhClick: 0.56,
        hhExtOn: true, hhExtWave: 0.68, hhExtHarm: 0.38, hhExtShimmer: 0.24, hhExtNoiseHpf: 0.80, hhExtChoke: 'g1', hhExtDrive: 0.0,
        cyPitch: 0.46, cyBend: -0.02, cyDecay: 0.82, cyTone: 0.90, cyBalance: 0.38, cyClick: 0.60,
        cyExtOn: true, cyExtWave: 0.69, cyExtHarm: 0.52, cyExtShimmer: 0.44, cyExtNoiseHpf: 0.66, cyExtHighEq: 0.18, cyExtWidth: 0.74, cyExtDrive: 0.0,
        p8Active: true, p8IsMetal: true, p8Name: 'RIDE 20"', p8Color: '#FACC15', p8MidiNote: 43,
        p8Pitch: 0.58, p8Bend: -0.01, p8Decay: 0.68, p8Tone: 0.88, p8Balance: 0.22, p8Click: 0.72, p8Level: 0.82,
        p8ExtOn: true, p8ExtWave: 0.69, p8ExtHarm: 0.34, p8ExtShimmer: 0.24, p8ExtFmDepth: 0.26, p8ExtTransMode: 'bell', p8ExtTransTone: 0.74, p8ExtDrive: 0.0,
      },
      drumPattern: {
        bd: grid('x.xx..x.x.xx....'), sd: grid('....x.......x...'),
        p8: grid('x.x.x.x.x.x.x.x.'), cy: grid('x...............'),
      },
      drumAccents: grid('x...x...x...x...'),
      channelFx: {
        driveEnabled: false, driveAmount: 0.0,
        eqEnabled: true, eqLow: 2.0, eqMid: -1.4, eqHigh: 2.4,
        compEnabled: true, compThreshold: -14, compRatio: 3.8, compAttack: 0.008, compRelease: 0.09,
      },
    },
  ],
};
