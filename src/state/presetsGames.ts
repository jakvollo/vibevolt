// Video-game flavoured patches: 8-bit platformer, 16-bit cartridge, console menu and a boot sweep.
// All timbres are built from the synth engines; no samples and no melodies from any game.
import type { SynthPreset } from './presets.ts';
import { patcher, type Macro, type Move } from './presetsWest.ts';

type Over = Record<string, any>;
type Bank = Record<string, SynthPreset[]>;

const room = (mix = 0.14, decay = 0.35, model = 'plate_140') => ({ reverbEnabled: true, reverbModel: model, reverbMix: mix, reverbDecay: decay });
const hall = (mix: number, decay = 0.65, model = 'hall_224') => room(mix, decay, model);
const echo = (mix: number, fb = 0.35, pingPong = false) => ({ delayEnabled: true, delayModel: 'memory_van_vvd', delayMix: mix, delayFeedback: fb, delayPingPong: pingPong });
const chorus = (mix: number) => ({ modEnabled: true, modMode: 'chorus', modMix: mix });
const crush = (amount: number, mix: number) => ({ driveEnabled: true, driveModel: 'bitcrusher', driveAmount: amount, driveMix: mix });
const fx = (...parts: Over[]) => ({ channelFx: Object.assign({}, ...parts) });
const grid = (s: string) => Array.from(s, (c) => c === 'x');

// XD7 operator: [ratio, level, attack rate, decay rate, sustain level, release rate, velocity, detune]
type Op = [number, number, number?, number?, number?, number?, number?, number?];
const xdOps = (algorithm: number, feedback: number, ops: Op[]) => {
  const p: Over = { algorithm, feedback };
  for (let i = 0; i < 6; i++) {
    const [ratio, level, r1 = 99, r2 = 50, sus = 0, r4 = 60, velSens = 2, detune = 0] = ops[i] ?? [1, 0];
    Object.assign(p, {
      [`op${i + 1}.on`]: level > 0, [`op${i + 1}.ratio`]: ratio, [`op${i + 1}.level`]: level,
      [`op${i + 1}.detune`]: detune, [`op${i + 1}.velSens`]: velSens,
      [`op${i + 1}.r1`]: r1, [`op${i + 1}.r2`]: r2, [`op${i + 1}.r3`]: r2, [`op${i + 1}.r4`]: r4,
      [`op${i + 1}.l1`]: 99, [`op${i + 1}.l2`]: sus, [`op${i + 1}.l3`]: sus, [`op${i + 1}.l4`]: 0,
    });
  }
  return p;
};

export function gamePresets(): Bank {
  const out: Bank = {};

  // ---- SH-LOL -------------------------------------------------------------
  const sh = patcher(out, 'shlol', {
    revision: 'stock_gray', range: '8', tune: 0, portamento: 0.0, sawLevel: 0.0, pulseLevel: 0.95, subLevel: 0.0,
    subMode: '1oct', noiseLevel: 0.0, pwmSource: 'man', pwmAmt: 0.57, lfoRate: 0.55, lfoShape: 'tri', vcoMod: 0.0,
    cutoff: 0.78, resonance: 0.1, envAmt: 0.15, modAmt: 0.0, kbdTrack: 0.6, vcaMode: 'env',
    attack: 0.0, decay: 0.28, sustain: 0.55, release: 0.08, arpMode: 'off',
  });
  sh('Super Dario Horse', 'Lead', { portamento: 0.06, subLevel: 0.15 },
    [['DUTY', ['pwmAmt', 0.35]], ['BOUNCE', ['decay', 0.2], ['sustain', 0.35]]], [['vcoMod', 0.22]], fx(echo(0.1, 0.2)));

  // ---- HS8000 -------------------------------------------------------------
  const hs = patcher(out, 'vp8000', {
    revision: 'vp8000_1997', osc1Wave: 'square', osc1Ctrl1: 0.5, osc1Ctrl2: 0.3, osc2Wave: 'square', osc2Range: 0,
    osc2Fine: 0.0, osc2Pw: 0.5, oscBalance: 1.0, xmod: 0, ringMod: false, pitchEnvDepth: 0.0, pitchEnvDecay: 0.3,
    lfo1Rate: 0.6, lfo1Shape: 'square', lfo1PitchAmt: 0.0, filterType: 'lpf', slope24: false, cutoff: 0.8,
    resonance: 0.1, keyFollow: 0.6, fltEnvAmt: 0.0, fltAttack: 0, fltDecay: 0.3, fltSustain: 1, fltRelease: 0.2,
    ampAttack: 0, ampDecay: 0.34, ampSustain: 0, ampRelease: 0.2, unison: false, toneBass: 0.5, toneTreble: 0.55,
    chorusMix: 0.0, delayMix: 0,
  });
  hs('Horse Jump', 'SFX & Perc', { pitchEnvDepth: -0.5, pitchEnvDecay: 0.36 },
    [['HEIGHT', ['pitchEnvDepth', 0.35]], ['AIRTIME', ['pitchEnvDecay', 0.2], ['ampDecay', 0.14]]], [['lfo1PitchAmt', 0.3]], fx(crush(0.3, 0.4)));
  hs('Pipe Down', 'SFX & Perc', { pitchEnvDepth: 0.62, pitchEnvDecay: 0.6, lfo1PitchAmt: 0.22, lfo1Rate: 0.66, ampDecay: 0.46, cutoff: 0.6 },
    [['DEPTH', ['pitchEnvDepth', 0.3]], ['WOBBLE', ['lfo1PitchAmt', 0.2], ['lfo1Rate', 0.2]]], [['pitchEnvDecay', 0.3]], fx(crush(0.3, 0.45), room(0.12)));

  // ---- X-Panda ------------------------------------------------------------
  const xp = patcher(out, 'xpanda', {
    revision: 'xpanda_1984', polyMode: 'poly', panSpread: 0.25, vco1Pitch: 0, vco1Tri: false, vco1Saw: false, vco1Pulse: true,
    vco1Pw: 0.5, vco1Level: 0.8, vco2Pitch: 0, vco2Fine: 0.0, vco2Tri: false, vco2Saw: false, vco2Pulse: true, vco2Pw: 0.5,
    vco2Sync: false, vco2Level: 0.0, fmAmt: 0.0, noiseLevel: 0.0, filterMode: 'lp4', cutoff: 0.8, resonance: 0.05,
    fltEnvAmt: 0.0, kbdTrack: 0.6, env1Attack: 0.0, env1Decay: 0.3, env1Sustain: 0.0, env1Release: 0.2,
    env2Attack: 0.0, env2Decay: 0.42, env2Sustain: 0.0, env2Release: 0.24, env3Delay: 0.0, env3Attack: 0.0,
    env3Decay: 0.5, env3Sustain: 1.0, env3Release: 0.3, lfo1Rate: 0.6, lfo1Shape: 'square', lfo2Rate: 0.3,
    lfo2Shape: 'sine', rampTime: 0.3,
  });
  // Matrix pitch moves in steps of 7 semitones per unit of amount: 0.714 is a fourth.
  xp('Dario Coin', 'SFX & Perc', { masterVol: 0.76, vco1Level: 1.0, vco2Pitch: 12, vco2Fine: 0.06, vco2Level: 0.7, vco1Pitch: 12, env3Delay: 0.17, mod1Src: 'env3', mod1Dst: 'vco12Pitch', mod1Amt: 0.714, env2Decay: 0.46 },
    [['SHINE', ['cutoff', 0.18], ['vco1Pw', 0.3]], ['RING', ['env2Decay', 0.2]]], [['env3Delay', 0.2]], fx(room(0.1)));
  xp('Mushroom Up', 'SFX & Perc', {
    rampTime: 0.42, env2Decay: 0.55, lfo1Rate: 0.72, mod1Src: 'ramp', mod1Dst: 'vco12Pitch', mod1Amt: 1.0,
    mod2Src: 'ramp', mod2Dst: 'vco12Pitch', mod2Amt: 0.71, mod3Src: 'lfo1', mod3Dst: 'vco12Pitch', mod3Amt: 0.3,
  }, [['SPEED', ['rampTime', 0.18], ['lfo1Rate', 0.14]], ['SPARKLE', ['cutoff', 0.18], ['vco1Pw', 0.3]]], [['resonance', 0.55]], fx(crush(0.25, 0.35), echo(0.14, 0.25)));
  xp('Game Over Man', 'Lead', {
    vco1Pitch: 0, rampTime: 0.78, env2Decay: 0.55, env2Sustain: 0.5, env2Release: 0.4, lfo1Shape: 'sine', lfo1Rate: 0.48, cutoff: 0.6,
    mod1Src: 'ramp', mod1Dst: 'vco12Pitch', mod1Amt: -1.0, mod2Src: 'ramp', mod2Dst: 'vco12Pitch', mod2Amt: -0.71,
    mod3Src: 'lfo1', mod3Dst: 'vco12Pitch', mod3Amt: 0.05,
  }, [['FALL', ['rampTime', 0.2]], ['SAD', ['cutoff', 0.25], ['vco1Pw', 0.3]]], [['mod3Amt', 0.3]], fx(crush(0.25, 0.35), room(0.18, 0.45)));
  xp('Star Rush', 'Arp & Seq', {
    masterVol: 0.76, vco1Level: 1.0, vco1Pitch: 6, vco2Pitch: 18, vco2Level: 0.6, vco2Pw: 0.25, lfo1Rate: 0.74, env2Sustain: 0.8, env2Release: 0.2, cutoff: 0.66,
    resonance: 0.2, panSpread: 0.6, mod1Src: 'lfo1', mod1Dst: 'vco12Pitch', mod1Amt: 0.857, mod2Src: 'lfo2', mod2Dst: 'cutoff', mod2Amt: 0.2,
  }, [['SPEED', ['lfo1Rate', 0.18]], ['SHINE', ['cutoff', 0.28], ['vco2Level', 0.3]]], [['lfo2Rate', 0.5]], fx(echo(0.22, 0.4, true)));
  xp('Crystal Prelude', 'Keys & Bells', {
    vco1Pulse: false, vco1Tri: true, vco2Pulse: false, vco2Tri: true, vco2Pitch: 19, vco2Level: 0.8, vco1Level: 1.0, masterVol: 0.76, filterMode: 'lp2', fmAmt: 0.12,
    env2Decay: 0.56, env2Release: 0.5, cutoff: 0.9, panSpread: 0.6,
  }, [['GLASS', ['fmAmt', 0.12], ['vco2Level', 0.3]], ['CASCADE', ['env2Decay', 0.2], ['env2Release', 0.25]]], [['cutoff', -0.35]], fx(echo(0.34, 0.55, true), hall(0.24)));
  xp('Barrel Jungle Pad', 'Pad', {
    vco1Pulse: false, vco1Saw: true, vco2Pulse: false, vco2Tri: true, vco2Pitch: -12, vco2Level: 0.9, vco1Level: 1.0, masterVol: 0.76, filterMode: 'lp2', noiseLevel: 0.05,
    cutoff: 0.42, resonance: 0.34, env2Attack: 0.5, env2Sustain: 0.85, env2Release: 0.62, env2Decay: 0.6, panSpread: 0.7,
    lfo2Rate: 0.22, mod1Src: 'lfo2', mod1Dst: 'cutoff', mod1Amt: 0.3, mod2Src: 'lfo3', mod2Dst: 'pan', mod2Amt: 0.35, lfo3Rate: 0.16,
  }, [['HUMID', ['cutoff', 0.2], ['resonance', 0.2]], ['RAIN', ['noiseLevel', 0.05], ['lfo2Rate', 0.14]]], [['resonance', 0.45]], fx(chorus(0.25), hall(0.36, 0.8)));
  xp('Cube Boot', 'SFX & Perc', {
    vco1Saw: true, vco1Pulse: false, vco2Tri: true, vco2Pulse: false, vco2Pitch: 19, vco2Level: 0.8, vco1Level: 1.0, masterVol: 0.76, filterMode: 'lp2', rampTime: 0.55,
    cutoff: 0.54, resonance: 0.36, fltEnvAmt: 0.5, env1Attack: 0.55, env1Sustain: 0.6, env2Attack: 0.1, env2Decay: 0.66, env2Release: 0.6,
    panSpread: 0.7, mod1Src: 'ramp', mod1Dst: 'vco12Pitch', mod1Amt: 1.0, mod2Src: 'ramp', mod2Dst: 'fmAmt', mod2Amt: 0.25,
  }, [['RISE', ['rampTime', 0.2], ['env1Attack', 0.2]], ['BLOOM', ['cutoff', 0.22], ['fmAmt', 0.0]]], [['resonance', 0.4]], fx(echo(0.3, 0.5, true), hall(0.34, 0.8)));
  xp('Station Two Startup', 'SFX & Perc', {
    vco1Saw: true, vco1Pulse: false, vco1Pitch: -12, vco2Pulse: false, vco2Tri: true, vco2Pitch: 24, vco2Fine: 0.12, vco2Level: 0.04,
    noiseLevel: 0.12, vco1Level: 1.0, masterVol: 0.76, filterMode: 'lp2', cutoff: 0.24, resonance: 0.36, fltEnvAmt: 0.45, env1Attack: 0.8, env1Decay: 0.7, env1Sustain: 0.6, env1Release: 0.75,
    env2Attack: 0.56, env2Decay: 0.8, env2Sustain: 0.9, env2Release: 0.8, env3Delay: 0.7, env3Attack: 0.7, panSpread: 0.85,
    lfo2Rate: 0.14, lfo3Rate: 0.34, mod1Src: 'env3', mod1Dst: 'vco2Lvl', mod1Amt: 0.6, mod2Src: 'lfo2', mod2Dst: 'cutoff', mod2Amt: 0.16,
    mod3Src: 'lfo3', mod3Dst: 'pan', mod3Amt: 0.6, mod4Src: 'env3', mod4Dst: 'fmAmt', mod4Amt: 0.16,
  }, [['DEPTHS', ['cutoff', 0.14], ['noiseLevel', 0.1]], ['SPARKLE', ['env3Delay', 0.2], ['fmAmt', 0.0], ['vco2Fine', 0.12]]], [['resonance', 0.45]],
  fx(echo(0.3, 0.55, true), hall(0.55, 0.92, 'shimmer_verb')));

  // ---- MOO-D --------------------------------------------------------------
  const md = patcher(out, 'modelv', {
    revision: 'rev1_discrete', osc1Range: '16', osc1Wave: 3, osc1On: true, osc1Vol: 0.9, osc2Range: '16', osc2Detune: 0.0,
    osc2Wave: 3, osc2On: false, osc2Vol: 0.6, osc3Range: '32', osc3Detune: 0.0, osc3Wave: 0, osc3On: false, osc3Vol: 0.6,
    noiseOn: false, cutoff: 0.34, emphasis: 0.12, contourAmt: 0.4, glide: 0, glideOn: false, fltAttack: 0.0, fltDecay: 0.24,
    fltSustain: 0.2, ampAttack: 0.0, ampDecay: 0.3, ampSustain: 0.5,
  });
  const snarl: Move[] = [['emphasis', 0.55]];
  md('Underground Level', 'Bass', { ampDecay: 0.22, ampSustain: 0.0, fltDecay: 0.18 },
    [['OPEN', ['cutoff', 0.24], ['contourAmt', 0.25]], ['LENGTH', ['ampDecay', 0.18], ['fltDecay', 0.14]]], snarl);
  md('Pocket Triangle Bass', 'Bass', { osc1Wave: 0, osc3On: true, osc3Vol: 0.3, cutoff: 0.6, contourAmt: 0.1, ampSustain: 0.85, ampDecay: 0.4 },
    [['TONE', ['cutoff', 0.3]], ['SUB', ['osc3Vol', 0.3]]], snarl, fx(crush(0.35, 0.3)));
  md('Wee Shop Bossa Bass', 'Bass', { osc1Wave: 0, osc2On: true, osc2Wave: 1, osc2Vol: 0.35, cutoff: 0.24, contourAmt: 0.3, fltDecay: 0.3, ampDecay: 0.44, ampSustain: 0.25 },
    [['WARMTH', ['cutoff', 0.18], ['osc2Vol', 0.25]], ['PLUCK', ['contourAmt', 0.25], ['ampDecay', 0.16]]], snarl, fx(room(0.1)));

  // ---- Prompt-5 -----------------------------------------------------------
  const p5 = patcher(out, 'profit5', {
    revision: 'rev3_cem3320', oscAFreq: 0, oscASaw: false, oscAPulse: true, oscAPw: 0.5, oscASync: false, oscBFreq: -12,
    oscBFine: 0.14, oscBPw: 0.25, oscBSaw: false, oscBTri: false, oscBPulse: true, oscBLowFreq: false, oscBKbd: true,
    oscALevel: 0.76, oscBLevel: 0.72, noiseLevel: 0.0, cutoff: 0.34, resonance: 0.3, fltEnvAmt: 0.3, kbdTrack: true,
    fltAttack: 0.0, fltDecay: 0.4, fltSustain: 0.3, fltRelease: 0.3, ampAttack: 0.02, ampDecay: 0.4, ampSustain: 0.7,
    ampRelease: 0.34, unison: false, glide: 0.0, polyFltEnvAmt: 0.0, polyOscBAmt: 0.0, polyDestFreqA: false,
    polyDestPwA: false, polyDestFilter: false, lfoRate: 0.3, lfoInitialAmt: 0.0,
  });
  p5('Castle Level', 'Lead', { unison: true, unisonMode: 'mono', unisonDetune: 0.3 },
    [['DREAD', ['cutoff', 0.25], ['resonance', 0.25]], ['DECAY', ['oscBFine', 0.14], ['unisonDetune', 0.25]]], [['cutoff', 0.45]], fx(echo(0.14, 0.3), hall(0.26, 0.7)));
  p5('Street Brawler Stab', 'Brass & Poly', {
    oscASaw: true, oscBSaw: true, oscBFreq: 7, fltEnvAmt: 0.7, fltDecay: 0.22, fltSustain: 0.0, ampDecay: 0.28, ampSustain: 0.0,
    ampRelease: 0.16, polyOscBAmt: 0.2, polyDestFreqA: true, cutoff: 0.36,
  }, [['PUNCH', ['cutoff', 0.26], ['fltEnvAmt', 0.2]], ['GRIT', ['polyOscBAmt', 0.2]]], [['resonance', 0.5]], fx(crush(0.25, 0.3), room(0.18, 0.4)));

  // ---- VU106 --------------------------------------------------------------
  const vu = patcher(out, 'vuno106', {
    revision: 'vuno106', range: '8', sawOn: false, pulseOn: true, subLevel: 0.2, noiseLevel: 0, pwmMode: 'lfo', pwmAmt: 0.5,
    lfoRate: 0.3, lfoDelay: 0, lfoFilterAmt: 0, lfoPitchAmt: 0, hpfMode: 1, cutoff: 0.4, resonance: 0.3, envAmt: 0.1,
    kbdTrack: 0.6, attack: 0.1, decay: 0.5, sustain: 0.8, release: 0.34, chorusMode: 2,
  });
  vu('Underwater Level', 'Lead', { cutoff: 0.32, resonance: 0.48, lfoFilterAmt: 0.34, lfoPitchAmt: 0.05, lfoRate: 0.26, attack: 0.24, release: 0.5, chorusMode: 3 },
    [['WATER', ['lfoFilterAmt', 0.3], ['cutoff', 0.16]], ['CURRENT', ['lfoPitchAmt', 0.05], ['resonance', 0.22]]], [['lfoRate', 0.45]], fx(echo(0.2, 0.4), hall(0.28)));
  vu('Wee Forecast Pad', 'Pad', { sawOn: true, attack: 0.5, release: 0.6, cutoff: 0.36, resonance: 0.14, chorusMode: 1, pwmAmt: 0.34 },
    [['SUNNY', ['cutoff', 0.24]], ['BREEZE', ['pwmAmt', 0.3], ['lfoRate', 0.2]]], [['lfoFilterAmt', 0.3]], fx(hall(0.34, 0.75)));
  vu('Rainbow Kart Lead', 'Lead', { sawOn: true, pwmAmt: 0.6, cutoff: 0.58, resonance: 0.26, envAmt: 0.3, lfoRate: 0.56, lfoPitchAmt: 0.03, lfoDelay: 0.34, attack: 0.0, release: 0.18, sustain: 0.75 },
    [['BOOST', ['cutoff', 0.26], ['envAmt', 0.2]], ['RACE', ['pwmAmt', 0.38], ['resonance', 0.24]]], [['lfoPitchAmt', 0.35]], fx(echo(0.2, 0.36)));

  // ---- V-Xa ---------------------------------------------------------------
  const ov = patcher(out, 'ovxa', {
    revision: 'ovxa_12', panSpread: 0.4, unison: false, osc1Pitch: 0, osc1Saw: true, osc1Pulse: false, osc2Pitch: 0,
    osc2Detune: 0.1, osc2Saw: false, osc2Pulse: true, pw: 0.3, osc2Sync: false, xmod: 0.0, noiseLevel: 0.04, cutoff: 0.36,
    resonance: 0.18, fltEnvAmt: 0.46, svfMorph: 0.0, svfBandpass: false, kbdTrack: true, lfoRate: 0.3, lfoShape: 'sine',
    lfoOscAmt: 0.0, lfoFltAmt: 0.0, lfoPwmAmt: 0.0, fltAttack: 0.0, fltDecay: 0.2, fltSustain: 0.0, fltRelease: 0.18,
    ampAttack: 0.0, ampDecay: 0.26, ampSustain: 0.0, ampRelease: 0.2, fEnvOsc2: 0.0,
  });
  ov('Village Pizzicato', 'Keys & Bells', {},
    [['PLUCK', ['fltEnvAmt', 0.25], ['cutoff', 0.16]], ['LENGTH', ['ampDecay', 0.18], ['fltDecay', 0.14]]], [['cutoff', 0.4]], fx(chorus(0.18), room(0.22, 0.5)));

  // ---- Strina --------------------------------------------------------------
  const st = patcher(out, 'strina', {
    contraLevel: 0.0, celloLevel: 0.4, violaLevel: 0.6, violinLevel: 0.7, trumpetLevel: 0.0, hornLevel: 0.0,
    choirLevel: 0.0, choirVowel: 0.3, bassLevel: 0.3, paraphonic: false, crescendo: 0.2, sustain: 0.5, brilliance: 0.6,
    vibRate: 0.45, vibDepth: 0.1, vibDelay: 0.3, ensembleMode: 'stereo', ensDepth: 0.66, ensRate: 0.5, stereoWidth: 0.9,
    phaserOn: false, phaserRate: 0.24, phaserDepth: 0.5,
  });
  st('Final Boss Choir', 'Pad', { choirLevel: 0.95, violaLevel: 0.35, violinLevel: 0.3, celloLevel: 0.55, contraLevel: 0.5, hornLevel: 0.35, choirVowel: 0.12, ensembleMode: 'choir', crescendo: 0.24 },
    [['VOWEL', ['choirVowel', 0.3]], ['MENACE', ['hornLevel', 0.35], ['brilliance', 0.25]]], [['violinLevel', 0.65]], fx(hall(0.42, 0.86)));
  st('Airship Strings', 'Pad', { violinLevel: 0.85, violaLevel: 0.7, celloLevel: 0.6, trumpetLevel: 0.2, hornLevel: 0.45, brilliance: 0.68 },
    [['SKY', ['brilliance', 0.3], ['violinLevel', 0.15]], ['FANFARE', ['trumpetLevel', 0.2], ['hornLevel', 0.35]]], [['vibDepth', 0.6]], fx(hall(0.34, 0.75)));

  // ---- XD7 ----------------------------------------------------------------
  const xd = patcher(out, 'xd7', { revision: 'mk2_16bit', transpose: 0, lfoSpeed: 35, lfoPmd: 0, lfoAmd: 0, lfoWave: 'sine' });
  xd('Blue Hedgehog Bass', 'Bass', xdOps(5, 6, [[0.5, 99, 99, 38, 0], [0.5, 84, 99, 52, 30], [1, 80, 99, 46, 0], [3, 78, 99, 46, 0], [0.5, 70, 99, 40, 0], [5, 76, 99, 50, 0]]),
    [['SLAP', ['op2.level', 14], ['op4.level', 20]], ['EDGE', ['feedback', 1], ['op6.level', 22]]], [['op4.level', 22]], fx(chorus(0.14)));
  xd('Chili Zone Brass', 'Brass & Poly', xdOps(5, 6, [[1, 99, 70, 40, 88], [1, 78, 62, 40, 76], [1, 92, 68, 40, 86, 60, 2, 5], [1, 74, 58, 40, 72], [2, 72, 66, 40, 70, 60, 2, -4], [2, 60, 60, 40, 60]]),
    [['BLARE', ['op2.level', 16], ['op4.level', 16]], ['FAT', ['op5.level', 27], ['op6.level', 26], ['feedback', 1]]], [['lfoPmd', 22]], fx(chorus(0.2), room(0.16, 0.45, 'hall_224')));
  xd('Hero of Thyme Flute', 'Lead', { ...xdOps(5, 6, [[1, 99, 66, 40, 92, 55], [1, 62, 60, 40, 52, 55], [2, 56, 60, 40, 46, 55], [1, 58, 60, 40, 46, 55], [1, 0], [1, 0]]), lfoPmd: 8, lfoSpeed: 36 },
    [['BREATH', ['op2.level', 22], ['op4.level', 26]], ['VIBRATO', ['lfoPmd', 8]]], [['lfoPmd', 24]], fx(echo(0.14, 0.28), hall(0.28)));
  xd('Elf Fountain Harp', 'Keys & Bells', xdOps(5, 2, [[1, 99, 99, 30, 0, 36], [3, 74, 99, 44, 0], [2, 80, 99, 34, 0, 36, 2, 4], [5, 70, 99, 46, 0], [1, 76, 99, 28, 0, 36, 2, -4], [1, 74, 99, 34, 0]]),
    [['SILK', ['op2.level', 16], ['op4.level', 18]], ['BLOOM', ['op3.level', 18], ['op5.level', 20]]], [['op6.level', 22]], fx(chorus(0.2), echo(0.18, 0.35, true), hall(0.34, 0.75)));
  xd('Ice Cavern Bells', 'Keys & Bells', xdOps(5, 1, [[1, 99, 99, 28, 0, 34], [3.5, 80, 99, 32, 0, 34], [2, 74, 99, 32, 0, 34, 2, 5], [7.07, 72, 99, 38, 0], [4, 74, 99, 34, 0, 34, 2, -5], [9, 72, 99, 36, 0]]),
    [['FROST', ['op2.level', 16], ['op4.level', 18]], ['SHIMMER', ['op5.level', 22], ['op6.level', 20]]], [['op6.level', 24]], fx(echo(0.24, 0.45, true), hall(0.4, 0.85)));
  xd('Wee Menu Mallet', 'Keys & Bells', xdOps(5, 0, [[1, 99, 99, 44, 0, 50], [4, 74, 99, 60, 0], [4, 78, 99, 52, 0], [1, 72, 99, 58, 0], [1, 0], [1, 0]]),
    [['HARD', ['op2.level', 20], ['op4.level', 24]], ['AIR', ['op3.level', 30]]], [['op2.level', 22]], fx(room(0.2, 0.45)));
  xd('Wee Shop Bossa Keys', 'Keys & Bells', xdOps(5, 3, [[1, 99, 99, 30, 46, 52], [1, 70, 99, 40, 30], [1, 84, 99, 32, 42, 52, 2, 3], [1, 50, 99, 44, 20], [1, 64, 99, 38, 0, 52, 2, -3], [14, 68, 99, 56, 0]]),
    [['BELL', ['op6.level', 20], ['op5.level', 30]], ['WARM', ['op2.level', 18], ['op4.level', 18]]], [['op2.level', 20]], fx(chorus(0.28), room(0.16, 0.4)));
  xd('Resort Whistle', 'Lead', { ...xdOps(5, 0, [[2, 99, 62, 40, 94, 55], [2, 55, 60, 40, 42, 55]]), lfoPmd: 9, lfoSpeed: 38 },
    [['VIBRATO', ['lfoPmd', 9], ['lfoSpeed', 10]], ['BREATH', ['op2.level', 25]]], [['lfoPmd', 24]], fx(echo(0.12, 0.24), hall(0.24)));
  xd('Cursor Hover', 'SFX & Perc', xdOps(5, 0, [[4, 99, 99, 74, 0, 80], [6, 48, 99, 80, 0, 80]]),
    [['TONE', ['op2.level', 28]], ['TAIL', ['op1.r2', 16]]], [['op2.level', 30]], fx(room(0.12, 0.3)));
  xd('Disc Confirm', 'SFX & Perc', xdOps(5, 0, [[2, 99, 99, 46, 0, 46], [7, 50, 99, 62, 0], [3, 82, 76, 40, 0, 42], [6, 72, 76, 48, 0], [1, 0], [1, 0]]),
    [['BRIGHT', ['op2.level', 22], ['op4.level', 22]], ['SECOND', ['op3.level', 18]]], [['op4.level', 26]], fx(echo(0.2, 0.3, true), hall(0.26)));

  // ---- West 259 ------------------------------------------------------------
  const w = patcher(out, 'wc259', {
    revision: 'wc259_1975', polyMode: 'poly', waveMorph: 0.05, foldTimbre: 0.14, foldSymmetry: 0.1, subLevel: 0.1,
    modMode: 'track', modWave: 'sine', modCoarse: 12, modFine: 0.0, fmIndex: 0.08, amAmt: 0, modToFold: 0,
    lpgMode: 'both', lpgSpeed: 'med', lpgOffset: 0.0, lpgRes: 0.24, lpgDecay: 0.34, strikeAmt: 0.62,
    f1Attack: 0.0, f1Decay: 0.36, f1Curve: 0.55, f1Loop: false, f1Sync: false, f2Attack: 0.0, f2Decay: 0.14,
    f2Loop: false, f2Sync: false, f2ToFold: 0.2, f2ToFm: 0.1, f2ToPitch: 0, rndRate: 0.2, rndSmooth: 0.5,
    rndToFold: 0, rndToPitch: 0, glide: 0,
  });
  w('Bounty Hunter Cave', 'SFX & Perc', { modCoarse: 7, modFine: 0.27, fmIndex: 0.3, lpgDecay: 0.62, lpgSpeed: 'slow', f1Decay: 0.62, rndToPitch: 0.03, rndRate: 0.34, foldTimbre: 0.22 },
    [['ALIEN', ['fmIndex', 0.2], ['modFine', 0.2]], ['CAVE', ['lpgDecay', 0.24], ['rndToPitch', 0.03]]], [['foldTimbre', 0.45]], fx(echo(0.36, 0.55, true), hall(0.38, 0.85)));
  w('Plaza Marimba', 'Keys & Bells', { modCoarse: 19, lpgDecay: 0.32, f1Decay: 0.34 },
    [['WOOD', ['fmIndex', 0.08], ['strikeAmt', 0.3]], ['LENGTH', ['lpgDecay', 0.16], ['f1Decay', 0.14]]], [['foldTimbre', 0.4]], fx(room(0.18, 0.4)));
  w('Me Maker Plink', 'SFX & Perc', { modCoarse: 24, lpgDecay: 0.18, f1Decay: 0.22, f2ToPitch: 0.16, lpgSpeed: 'fast', lpgRes: 0.45 },
    [['FACE', ['f2ToPitch', 0.16], ['modCoarse', 7]], ['BLOOP', ['lpgDecay', 0.14]]], [['fmIndex', 0.45]], fx(room(0.14)));

  // ---- HEX-V ---------------------------------------------------------------
  const piece = (id: string, pitch: number, bend: number, decay: number, tone: number, balance: number, click: number) => ({
    [`${id}Pitch`]: pitch, [`${id}Bend`]: bend, [`${id}Decay`]: decay, [`${id}Tone`]: tone, [`${id}Balance`]: balance, [`${id}Click`]: click,
  });
  const hex = patcher(out, 'vdsv', {
    revision: 'vdsv_1981', bpm: 140, shuffle: 0, masterVol: 0.95,
    ...piece('bd', 0.36, 0.8, 0.26, 0.4, 0.04, 0.3), ...piece('sd', 0.5, 0.1, 0.24, 0.8, 0.94, 0.2),
    ...piece('lt', 0.32, 0.8, 0.3, 0.5, 0.02, 0.2), ...piece('mt', 0.5, 0.8, 0.28, 0.55, 0.02, 0.2),
    ...piece('ht', 0.7, 0.8, 0.24, 0.6, 0.02, 0.2), ...piece('hh', 0.7, 0.0, 0.08, 0.9, 1.0, 0.1),
    ...piece('cy', 0.56, 0.0, 0.5, 0.85, 0.97, 0.1),
  });
  hex('8-Bit Noise Kit', 'Drum Kits', {},
    [['LENGTH', ['sdDecay', 0.16], ['hhDecay', 0.06], ['bdDecay', 0.16]], ['PITCH', ['bdPitch', 0.2], ['sdPitch', 0.3], ['hhPitch', 0.25]]], [['bdBend', 0.2], ['ltBend', 0.2]],
    {
      ...fx(crush(0.45, 0.7)),
      drumPattern: {
        bd: grid('x.......x.x.....'), sd: grid('....x.......x...'), hh: grid('x.x.x.x.x.x.x.xx'),
        ht: grid('..............x.'), lt: grid('...............x'), cy: grid('x...............'),
      },
    });

  // ---- 8008 ----------------------------------------------------------------
  const tr = patcher(out, 'd808', {
    revision: 'stock_1980', bpm: 132, swing: 0, masterVol: 0.95, bdDecay: 0.34, bdTone: 0.3, bdLevel: 0.7,
    sdSnappy: 0.3, sdLevel: 0.4, rsLevel: 0.62, chLevel: 0.42, ohLevel: 0.34, ohDecay: 0.3, cbLevel: 0.2,
  });
  tr('Lounge Kit', 'Drum Kits', {},
    [['SOFT', ['bdTone', 0.25], ['chLevel', 0.3]], ['ROOM', ['bdDecay', 0.2], ['ohDecay', 0.25]]], [['rsLevel', 0.38], ['ohLevel', 0.34]],
    {
      ...fx(room(0.2, 0.4)),
      drumPattern: {
        bd: grid('x..xx..xx..xx..x'), rs: grid('x..x..x...x..x..'), ch: grid('xxxxxxxxxxxxxxxx'), oh: grid('..............x.'),
      },
    });

  return out;
}
