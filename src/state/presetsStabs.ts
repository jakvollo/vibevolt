// Short stabs and hits for the synths that can carry rich content in a few hundred milliseconds.
import type { SynthPreset } from './presets.ts';
import { patcher, type Macro, type Move } from './presetsWest.ts';

type Over = Record<string, any>;
type Bank = Record<string, SynthPreset[]>;

const room = (mix = 0.14, decay = 0.35, model = 'plate_140') => ({ reverbEnabled: true, reverbModel: model, reverbMix: mix, reverbDecay: decay });
const chorus = (mix: number) => ({ modEnabled: true, modMode: 'chorus', modMix: mix });
const fx = (...parts: Over[]) => ({ channelFx: Object.assign({}, ...parts) });

export function stabPresets(): Bank {
  const out: Bank = {};

  // ---- XD7: op = [ratio, level, decay rate, velocity sensitivity, detune] ----
  const xdOps = (algorithm: number, feedback: number, ops: number[][]) => {
    const p: Over = { algorithm, feedback };
    for (let i = 0; i < 6; i++) {
      const [ratio, level, r2, velSens = 2, detune = 0] = ops[i] ?? [1, 0, 60];
      Object.assign(p, {
        [`op${i + 1}.on`]: level > 0, [`op${i + 1}.ratio`]: ratio, [`op${i + 1}.level`]: level,
        [`op${i + 1}.detune`]: detune, [`op${i + 1}.velSens`]: velSens,
        [`op${i + 1}.r1`]: 99, [`op${i + 1}.r2`]: r2, [`op${i + 1}.r3`]: r2, [`op${i + 1}.r4`]: 60,
        [`op${i + 1}.l1`]: 99, [`op${i + 1}.l2`]: 0, [`op${i + 1}.l3`]: 0, [`op${i + 1}.l4`]: 0,
      });
    }
    return p;
  };
  const xd = patcher(out, 'xd7', { revision: 'mk2_16bit', transpose: 0, lfoSpeed: 35, lfoPmd: 0, lfoAmd: 0, lfoWave: 'sine' });
  xd('Orchestra Shard Stab', 'Brass & Poly', xdOps(22, 7, [[1, 99, 52], [1, 82, 56], [1.5, 92, 52, 2, 3], [2, 84, 54, 2, -3], [3, 80, 55], [1, 74, 56]]),
    [['BRIGHT', ['op2.level', 16], ['feedback', 2]], ['STACK', ['op3.level', 20], ['op5.level', 20]]], [['op6.level', 20]], fx(room(0.18, 0.45, 'hall_224')));
  xd('FM Iron Hit', 'SFX & Perc', xdOps(1, 7, [[1, 99, 55], [3.5, 90, 58], [0.5, 94, 54], [1.41, 88, 58], [7.07, 80, 60], [11, 74, 64]]),
    [['IRON', ['op2.level', 16], ['feedback', 2]], ['CRUNCH', ['op4.level', 18], ['op6.level', 20]]], [['op5.level', 20]], fx(room(0.12)));
  xd('Crystal Chord Stab', 'Keys & Bells', xdOps(5, 3, [[1, 99, 50], [4, 70, 58], [1.5, 90, 50, 2, 4], [6, 66, 60], [2.5, 80, 50, 2, -4], [10, 56, 64]]),
    [['CRYSTAL', ['op2.level', 18], ['op4.level', 18]], ['CHORD', ['op3.level', 22], ['op5.level', 22]]], [['op2.level', 25]], fx(chorus(0.25), room(0.18, 0.45)));

  // ---- X-Panda ------------------------------------------------------------
  const xp = patcher(out, 'xpanda', {
    revision: 'xpanda_1984', polyMode: 'poly', panSpread: 0.45, vco1Pitch: 0, vco1Tri: false, vco1Saw: true, vco1Pulse: false,
    vco1Pw: 0.5, vco1Level: 0.8, vco2Pitch: 0, vco2Fine: 0.05, vco2Tri: false, vco2Saw: true, vco2Pulse: false, vco2Pw: 0.5,
    vco2Sync: false, vco2Level: 0.76, fmAmt: 0.0, noiseLevel: 0.0, filterMode: 'lp4', cutoff: 0.3, resonance: 0.3,
    fltEnvAmt: 0.66, kbdTrack: 0.6, env1Attack: 0.0, env1Decay: 0.24, env1Sustain: 0.0, env1Release: 0.16,
    env2Attack: 0.0, env2Decay: 0.3, env2Sustain: 0.0, env2Release: 0.18,
  });
  const xlen: Macro = ['LENGTH', ['env2Decay', 0.18], ['env1Decay', 0.16]];
  xp('Matrix Brass Stab', 'Brass & Poly', { vco2Pitch: 7, vco1Pulse: true, mod1Src: 'env1', mod1Dst: 'vco1Pw', mod1Amt: 0.4 },
    [['OPEN', ['cutoff', 0.25], ['fltEnvAmt', 0.2]], xlen], [['fmAmt', 0.75]], fx(room(0.14)));
  xp('Notch Bite Hit', 'SFX & Perc', { filterMode: 'notch2', cutoff: 0.42, resonance: 0.66, noiseLevel: 0.35, vco2Pitch: -12, fmAmt: 0.3, fltEnvAmt: 0.6 },
    [['BITE', ['cutoff', 0.3], ['resonance', 0.25]], xlen], [['noiseLevel', 0.5]], fx(room(0.12)));
  xp('Fifth Stack Stab', 'Brass & Poly', { polyMode: 'unison', unisonDetune: 0.22, vco2Pitch: 19, filterMode: 'lp2', cutoff: 0.34 },
    [['OPEN', ['cutoff', 0.26]], xlen], [['resonance', 0.45]], fx(chorus(0.2), room(0.16, 0.4)));

  // ---- V-Xa ---------------------------------------------------------------
  const ov = patcher(out, 'ovxa', {
    revision: 'ovxa_12', panSpread: 0.45, unison: false, osc1Pitch: 0, osc1Saw: true, osc1Pulse: false, osc2Pitch: 0,
    osc2Detune: 0.12, osc2Saw: true, osc2Pulse: false, pw: 0.5, osc2Sync: false, xmod: 0.0, noiseLevel: 0.0, cutoff: 0.34,
    resonance: 0.2, fltEnvAmt: 0.62, svfMorph: 0.0, svfBandpass: false, kbdTrack: true, lfoRate: 0.3, lfoShape: 'sine',
    lfoOscAmt: 0.0, lfoFltAmt: 0.0, lfoPwmAmt: 0.0, fltAttack: 0.0, fltDecay: 0.22, fltSustain: 0.0, fltRelease: 0.14,
    ampAttack: 0.0, ampDecay: 0.28, ampSustain: 0.0, ampRelease: 0.16, fEnvOsc2: 0.0,
  });
  const olen: Macro = ['LENGTH', ['ampDecay', 0.18], ['fltDecay', 0.14]];
  ov('Sync Tear Stab', 'Brass & Poly', { osc2Sync: true, osc2Pitch: 10, fEnvOsc2: 0.55, cutoff: 0.55 },
    [['TEAR', ['fEnvOsc2', 0.4]], olen], [['cutoff', 0.4]], fx(room(0.14)));
  ov('Cross-Mod Anvil Hit', 'SFX & Perc', { xmod: 0.6, osc2Pitch: 17, osc1Pulse: true, cutoff: 0.48, resonance: 0.4, noiseLevel: 0.15 },
    [['ANVIL', ['xmod', 0.35], ['noiseLevel', 0.15]], olen], [['resonance', 0.4]], fx(room(0.12)));
  ov('Wide Octave Stab', 'Brass & Poly', { unison: true, unisonDetune: 0.3, osc2Pitch: 12, panSpread: 0.6, cutoff: 0.38, ampDecay: 0.32 },
    [['OPEN', ['cutoff', 0.28], ['fltEnvAmt', 0.2]], olen], [['resonance', 0.65]], fx(chorus(0.22), room(0.18, 0.45)));

  // ---- Prompt-5 -----------------------------------------------------------
  const p5 = patcher(out, 'profit5', {
    revision: 'rev3_cem3320', oscAFreq: 0, oscASaw: true, oscAPulse: false, oscAPw: 0.5, oscASync: false, oscBFreq: 0,
    oscBFine: 0.07, oscBPw: 0.5, oscBSaw: true, oscBTri: false, oscBPulse: false, oscBLowFreq: false, oscBKbd: true,
    oscALevel: 0.8, oscBLevel: 0.76, noiseLevel: 0.0, cutoff: 0.3, resonance: 0.3, fltEnvAmt: 0.66, kbdTrack: true,
    fltAttack: 0.0, fltDecay: 0.24, fltSustain: 0.0, fltRelease: 0.16, ampAttack: 0.0, ampDecay: 0.3, ampSustain: 0.0,
    ampRelease: 0.16, unison: false, glide: 0.0, polyFltEnvAmt: 0.0, polyOscBAmt: 0.0, polyDestFreqA: false,
    polyDestPwA: false, polyDestFilter: false, lfoRate: 0.3, lfoInitialAmt: 0.0,
  });
  const plen: Macro = ['LENGTH', ['ampDecay', 0.18], ['fltDecay', 0.14]];
  p5('Poly Mod Shout Stab', 'Brass & Poly', { oscASync: true, oscAFreq: 7, polyDestFreqA: true, polyFltEnvAmt: 0.5, polyOscBAmt: 0.2, cutoff: 0.46 },
    [['SHOUT', ['polyFltEnvAmt', 0.4]], plen], [['polyOscBAmt', 0.5]], fx(room(0.14)));
  p5('Fifth Punch Stab', 'Brass & Poly', { oscBFreq: 7, unison: true, unisonMode: 'mono', unisonDetune: 0.2, cutoff: 0.32 },
    [['OPEN', ['cutoff', 0.28], ['fltEnvAmt', 0.2]], plen], [['resonance', 0.45]], fx(chorus(0.18), room(0.16, 0.4)));
  p5('Metal Sweep Hit', 'SFX & Perc', { oscBFreq: 18, oscBSaw: false, oscBPulse: true, polyDestFreqA: true, polyOscBAmt: 0.6, cutoff: 0.5, resonance: 0.55, noiseLevel: 0.2 },
    [['METAL', ['polyOscBAmt', 0.35]], plen], [['cutoff', 0.4]], fx(room(0.14)));

  // ---- VU106 --------------------------------------------------------------
  const vu = patcher(out, 'vuno106', {
    revision: 'vuno106', range: '8', sawOn: true, pulseOn: true, subLevel: 0.5, noiseLevel: 0, pwmMode: 'man', pwmAmt: 0.6,
    lfoRate: 0.4, lfoDelay: 0, lfoFilterAmt: 0, hpfMode: 1, cutoff: 0.3, resonance: 0.3, envAmt: 0.66, kbdTrack: 0.6,
    attack: 0, decay: 0.3, sustain: 0, release: 0.16, chorusMode: 2,
  });
  const vlen: Macro = ['LENGTH', ['decay', 0.18]];
  vu('PWM Chorus Stab', 'Brass & Poly', { pwmAmt: 0.74, cutoff: 0.34 },
    [['OPEN', ['cutoff', 0.28], ['envAmt', 0.2]], vlen], [['resonance', 0.55]], fx(room(0.16, 0.4)));
  vu('Sub Snap Hit', 'Bass', { range: '16', subLevel: 1.0, sawOn: false, cutoff: 0.24, resonance: 0.5, envAmt: 0.74, decay: 0.26, chorusMode: 0 },
    [['SNAP', ['envAmt', 0.24], ['resonance', 0.3]], vlen], [['cutoff', 0.45]]);
  vu('Noise Edge Stab', 'SFX & Perc', { noiseLevel: 0.6, range: '4', cutoff: 0.4, resonance: 0.62, envAmt: 0.55, decay: 0.24 },
    [['EDGE', ['resonance', 0.3], ['noiseLevel', 0.3]], vlen], [['cutoff', 0.4]], fx(room(0.14)));

  // ---- HS8000 -------------------------------------------------------------
  const hs = patcher(out, 'vp8000', {
    revision: 'vp8000_1997', osc1Wave: 'hypersaw', osc1Ctrl1: 0.5, osc1Ctrl2: 0.66, osc2Wave: 'saw', osc2Range: 0, osc2Fine: 0.05,
    osc2Pw: 0.4, oscBalance: 0.3, xmod: 0, ringMod: false, pitchEnvDepth: 0.0, pitchEnvDecay: 0.1, filterType: 'lpf', slope24: true,
    cutoff: 0.36, resonance: 0.34, keyFollow: 0.6, fltEnvAmt: 0.66, fltAttack: 0, fltDecay: 0.2, fltSustain: 0, fltRelease: 0.14,
    ampAttack: 0, ampDecay: 0.24, ampSustain: 0, ampRelease: 0.16, unison: false, unisonMode: 'mono', unisonDetune: 0.25,
    toneBass: 0.55, toneTreble: 0.6, chorusMix: 0.2, delayMix: 0,
  });
  const hlen: Macro = ['LENGTH', ['ampDecay', 0.16], ['fltDecay', 0.14]];
  hs('Supersaw Rave Stab', 'Brass & Poly', { osc2Range: 7, osc1Ctrl1: 0.62, cutoff: 0.44 },
    [['SPREAD', ['osc1Ctrl1', 0.3], ['osc1Ctrl2', 0.2]], hlen], [['cutoff', 0.4]], fx(room(0.18, 0.45, 'hall_224')));
  hs('Ring Flash Hit', 'SFX & Perc', { ringMod: true, osc1Wave: 'saw', osc2Range: 17, oscBalance: 0.6, pitchEnvDepth: 0.4, pitchEnvDecay: 0.3, cutoff: 0.55 },
    [['FLASH', ['pitchEnvDepth', 0.4]], hlen], [['resonance', 0.55]], fx(room(0.14)));
  hs('Feedback Bark Stab', 'Brass & Poly', { osc1Wave: 'feedback', osc1Ctrl1: 0.55, osc1Ctrl2: 0.6, osc2Range: -12, filterType: 'bpf', cutoff: 0.52, resonance: 0.6 },
    [['BARK', ['cutoff', 0.25], ['resonance', 0.3]], hlen], [['cutoff', 0.4]], fx(room(0.14)));

  // ---- CARP 26 ------------------------------------------------------------
  const ca = patcher(out, 'carp2600', {
    revision: 'rev1_4012', vco1Coarse: 0, vco1Wave: 0, vco2Coarse: 0, vco2Fine: 0.08, vco2Wave: 0, vco3Coarse: -12, vco3Wave: 0,
    vco3LfMode: false, vco1Level: 0.8, vco2Level: 0.72, vco3Level: 0.6, ringModLevel: 0, noiseLevel: 0, cutoff: 0.3,
    resonance: 0.3, vcfAdsrAmt: 0.62, kbdTrack: 0.5, adsrAttack: 0, adsrDecay: 0.28, adsrSustain: 0, adsrRelease: 0.18,
    vcaSource: 'adsr', springMix: 0.18,
  });
  const clen: Macro = ['LENGTH', ['adsrDecay', 0.18]];
  ca('Ring Clang Hit', 'SFX & Perc', { ringModLevel: 0.85, vco2Coarse: 18, vco3Level: 0.2, cutoff: 0.55, springMix: 0.4 },
    [['CLANG', ['ringModLevel', 0.15], ['vco2Coarse', 6]], clen], [['resonance', 0.55]]);
  ca('Triple Stack Stab', 'Brass & Poly', { vco2Coarse: 7, vco3Coarse: 12, cutoff: 0.34 },
    [['OPEN', ['cutoff', 0.28], ['vcfAdsrAmt', 0.2]], clen], [['resonance', 0.45]], fx(room(0.14)));
  ca('Noise Burst Stab', 'SFX & Perc', { noiseLevel: 0.7, vco1Level: 0.5, vco2Coarse: 5, cutoff: 0.4, resonance: 0.6 },
    [['BURST', ['noiseLevel', 0.3], ['resonance', 0.25]], clen], [['cutoff', 0.4]], fx(room(0.12)));

  // ---- MS-XX --------------------------------------------------------------
  const ms = patcher(out, 'mvs20', {
    revision: 'rev1_v35', vco1Wave: 1, vco1Scale: '8', vco2Wave: 1, vco2Scale: '8', vco2Pitch: 0.07, vco1Level: 0.82,
    vco2Level: 0.74, hpfCutoff: 0.12, hpfPeak: 0.3, hpfMgAmt: 0, hpfEg2Amt: 0, lpfCutoff: 0.3, lpfPeak: 0.5, mgRate: 0.35,
    mgPitchAmt: 0, mgFilterAmt: 0, eg1PitchAmt: 0, eg2FilterAmt: 0.66, modAmt: 1, eg2Attack: 0.0, eg2Decay: 0.28,
    eg2Sustain: 0, eg2Release: 0.16, portamento: 0,
  });
  const mlen: Macro = ['LENGTH', ['eg2Decay', 0.18]];
  ms('Screaming Peak Stab', 'Brass & Poly', { lpfPeak: 0.78, vco2Pitch: 7, lpfCutoff: 0.34 },
    [['SCREAM', ['lpfPeak', 0.2], ['lpfCutoff', 0.2]], mlen], [['hpfCutoff', 0.45]], fx(room(0.12)));
  ms('Dual Filter Bark', 'SFX & Perc', { hpfCutoff: 0.38, hpfPeak: 0.66, lpfCutoff: 0.36, lpfPeak: 0.66, vco2Scale: '16' },
    [['BARK', ['hpfCutoff', 0.22], ['lpfCutoff', 0.22]], mlen], [['lpfPeak', 0.3]], fx(room(0.14)));
  ms('Gritty Fourth Hit', 'Bass', { vco1Scale: '16', vco2Scale: '16', vco2Pitch: 5, vco1Wave: 2, lpfCutoff: 0.26, lpfPeak: 0.42, eg2Decay: 0.32 },
    [['GRIT', ['lpfPeak', 0.3], ['eg2FilterAmt', 0.25]], mlen], [['lpfCutoff', 0.45]]);

  // ---- MOO-D --------------------------------------------------------------
  const md = patcher(out, 'modelv', {
    revision: 'rev1_discrete', osc1Range: '8', osc1Wave: 2, osc1On: true, osc1Vol: 0.9, osc2Range: '8', osc2Detune: 0.08,
    osc2Wave: 2, osc2On: true, osc2Vol: 0.82, osc3Range: '8', osc3Detune: -0.08, osc3Wave: 2, osc3On: true, osc3Vol: 0.74,
    noiseOn: false, cutoff: 0.3, emphasis: 0.25, contourAmt: 0.66, glide: 0, glideOn: false, fltAttack: 0.0, fltDecay: 0.24,
    fltSustain: 0.0, ampAttack: 0.0, ampDecay: 0.3, ampSustain: 0.0,
  });
  const mdlen: Macro = ['LENGTH', ['ampDecay', 0.18], ['fltDecay', 0.14]];
  const snarl: Move[] = [['emphasis', 0.55]];
  md('Triad Thump Stab', 'Brass & Poly', { osc2Detune: 3, osc3Detune: 7, cutoff: 0.34 },
    [['OPEN', ['cutoff', 0.28], ['contourAmt', 0.2]], mdlen], snarl, fx(room(0.14)));
  md('Fifth Brass Hit', 'Brass & Poly', { osc2Detune: 7, osc3Range: '16', osc3Detune: 0.05, fltAttack: 0.06, cutoff: 0.3 },
    [['BRASS', ['cutoff', 0.26], ['contourAmt', 0.2]], mdlen], snarl, fx(room(0.16, 0.4)));
  md('Octave Punch Stab', 'Bass', { osc1Range: '16', osc2Range: '8', osc3Range: '32', cutoff: 0.26, emphasis: 0.4, ampDecay: 0.34 },
    [['PUNCH', ['contourAmt', 0.25], ['emphasis', 0.25]], mdlen], [['cutoff', 0.45]]);

  return out;
}
