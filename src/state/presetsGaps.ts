// Patches for the thin spots of the factory bank: short instrument lists, empty categories, missing drum genres.
import type { SynthPreset } from './presets.ts';

type Over = Record<string, any>;
type Bank = Record<string, SynthPreset[]>;

const wheel = (target: string, from: number, to: number) => ({ source: 'modWheel' as const, target, min: from, max: to, depth: 1 });

// ---- VU106 ---------------------------------------------------------------
const VU = {
  revision: 'vuno106', range: '8', sawOn: true, pulseOn: false, subLevel: 0.3, noiseLevel: 0, pwmMode: 'man', pwmAmt: 0.3,
  lfoRate: 0.3, lfoDelay: 0.1, lfoFilterAmt: 0, hpfMode: 1, cutoff: 0.45, resonance: 0.2, envAmt: 0.35, kbdTrack: 0.6,
  attack: 0.02, decay: 0.45, sustain: 0.7, release: 0.35, chorusMode: 1,
};
// ---- MOO-D ---------------------------------------------------------------
const MD = {
  revision: 'rev1_discrete', osc1Range: '8', osc1Wave: 2, osc1On: true, osc1Vol: 0.85, osc2Range: '8', osc2Detune: 0.08,
  osc2Wave: 2, osc2On: true, osc2Vol: 0.8, osc3Range: '8', osc3Detune: -0.08, osc3Wave: 2, osc3On: false, osc3Vol: 0.7,
  noiseOn: false, cutoff: 0.5, emphasis: 0.2, contourAmt: 0.4, glide: 0.1, glideOn: false, fltAttack: 0.02, fltDecay: 0.45,
  fltSustain: 0.45, ampAttack: 0.01, ampDecay: 0.45, ampSustain: 0.8,
};
// ---- MS-XX ---------------------------------------------------------------
const MS = {
  revision: 'rev1_v35', vco1Wave: 1, vco1Scale: '8', vco2Wave: 1, vco2Scale: '8', vco2Pitch: 0.06, vco1Level: 0.8,
  vco2Level: 0.7, hpfCutoff: 0.1, hpfPeak: 0.2, hpfMgAmt: 0, hpfEg2Amt: 0, lpfCutoff: 0.45, lpfPeak: 0.4, mgRate: 0.35,
  mgPitchAmt: 0, mgFilterAmt: 0, eg1PitchAmt: 0, eg2FilterAmt: 0.45, modAmt: 1, eg2Attack: 0.01, eg2Decay: 0.4,
  eg2Sustain: 0.6, eg2Release: 0.3, portamento: 0,
};

// ---- 3003 ----------------------------------------------------------------
// Step bits: semitones above C1, +64 accent, +128 slide, 268 = rest.
const A = 64, S = 128, R = 268;
const ACID = { wave: 'saw', bpm: 128, masterVol: 0.6, shuffle: 0.04, cutoff: 0.3, resonance: 0.6, envMod: 0.55,
  decay: 0.35, accent: 0.75, overdrive: 0.1, glideMs: 60 };

// Drum lanes written as 16 characters, x = hit.
const lanes = (rows: Record<string, string>) =>
  Object.fromEntries(Object.entries(rows).map(([voice, row]) => [voice, Array.from({ length: 16 }, (_, i) => row[i] === 'x')]));

export function gapPresets(base: Bank): Bank {
  const out: Bank = {};
  const add = (inst: string, preset: Record<string, any>) => (out[inst] ??= []).push(preset as SynthPreset);
  const patch = (inst: string, defaults: Over) => (name: string, category: string, over: Over, wheelTo: [string, number, number], extra: Over = {}) =>
    add(inst, { name, category, params: { ...defaults, masterVol: 0.65, ...over }, modRoutes: [wheel(`${inst}.${wheelTo[0]}`, wheelTo[1], wheelTo[2])], ...extra });

  const vu = patch('vuno106', VU);
  vu('Glacier Sweep Pad', 'Pad', { pulseOn: true, pwmMode: 'lfo', pwmAmt: 0.7, lfoRate: 0.16, cutoff: 0.26, resonance: 0.5, envAmt: 0.55, attack: 0.7, decay: 0.85, sustain: 0.5, release: 0.75, chorusMode: 2 }, ['cutoff', 0.26, 0.7]);
  vu('Hollow PWM Pad', 'Pad', { sawOn: false, pulseOn: true, pwmMode: 'lfo', pwmAmt: 0.85, lfoRate: 0.34, subLevel: 0.0, hpfMode: 2, cutoff: 0.58, attack: 0.42, release: 0.6, chorusMode: 3 }, ['pwmAmt', 0.85, 0.3]);
  vu('Analog Fanfare Brass', 'Brass & Poly', { cutoff: 0.3, resonance: 0.14, envAmt: 0.62, attack: 0.16, decay: 0.42, sustain: 0.62, release: 0.24, subLevel: 0.45 }, ['cutoff', 0.3, 0.68]);
  vu('Sforzando Poly Stab', 'Brass & Poly', { pulseOn: true, pwmAmt: 0.55, cutoff: 0.22, resonance: 0.3, envAmt: 0.82, attack: 0.04, decay: 0.3, sustain: 0.25, release: 0.18, chorusMode: 2 }, ['envAmt', 0.82, 0.45]);
  vu('Percussive Tone Organ', 'Keys & Bells', { sawOn: false, pulseOn: true, pwmAmt: 0.0, range: '4', subLevel: 0.8, cutoff: 0.62, envAmt: 0.0, attack: 0.0, decay: 0.1, sustain: 1.0, release: 0.02, chorusMode: 2 }, ['lfoRate', 0.3, 0.7]);
  vu('Soft Reed Keys', 'Keys & Bells', { sawOn: false, pulseOn: true, pwmAmt: 0.6, subLevel: 0.2, cutoff: 0.34, resonance: 0.1, envAmt: 0.4, attack: 0.01, decay: 0.66, sustain: 0.3, release: 0.34 }, ['cutoff', 0.34, 0.64]);
  vu('Resonant Sweep Arp', 'Arp & Seq', { range: '4', cutoff: 0.3, resonance: 0.7, envAmt: 0.56, decay: 0.36, sustain: 0.18, release: 0.22, chorusMode: 2 }, ['cutoff', 0.3, 0.72]);
  vu('Vibrato Solo Flute', 'Lead', { sawOn: false, pulseOn: true, pwmAmt: 0.02, subLevel: 0.0, noiseLevel: 0.05, cutoff: 0.4, resonance: 0.18, envAmt: 0.1, lfoRate: 0.58, lfoDelay: 0.45, lfoFilterAmt: 0.08, attack: 0.14, sustain: 0.85, release: 0.2, chorusMode: 0 }, ['lfoFilterAmt', 0.08, 0.4]);

  const md = patch('modelv', MD);
  md('Three-VCO Drift Pad', 'Pad', { osc2Detune: 0.2, osc3On: true, osc3Detune: -0.2, osc3Range: '4', cutoff: 0.36, contourAmt: 0.22, fltAttack: 0.62, fltDecay: 0.7, ampAttack: 0.55, ampDecay: 0.75 }, ['cutoff', 0.36, 0.7]);
  md('Fat Fifth Brass', 'Brass & Poly', { osc2Detune: 0.04, osc3On: true, osc3Detune: 7, cutoff: 0.34, contourAmt: 0.6, fltAttack: 0.14, fltDecay: 0.4, fltSustain: 0.4, ampAttack: 0.06 }, ['cutoff', 0.34, 0.7]);
  md('Muted Horn Solo', 'Brass & Poly', { osc2On: false, osc1Wave: 1, osc1Vol: 1, osc3On: true, osc3Detune: 0.04, osc3Wave: 1, cutoff: 0.42, emphasis: 0.34, contourAmt: 0.42, fltAttack: 0.24, ampAttack: 0.08, glideOn: true, glide: 0.08 }, ['cutoff', 0.42, 0.7]);
  md('Rounded Electric Piano', 'Keys & Bells', { osc1Wave: 0, osc2Wave: 0, osc2Range: '4', osc2Vol: 0.4, osc2Detune: 0.02, osc1Vol: 1, osc3On: true, osc3Wave: 0, osc3Vol: 0.6, osc3Detune: -0.03, cutoff: 0.58, contourAmt: 0.34, fltDecay: 0.5, fltSustain: 0.1, ampDecay: 0.66, ampSustain: 0.2 }, ['cutoff', 0.58, 0.8]);
  md('Rubber Seq Pluck', 'Arp & Seq', { osc1Wave: 3, osc2Wave: 3, osc2Range: '16', osc1Vol: 1, cutoff: 0.34, emphasis: 0.55, contourAmt: 0.66, fltDecay: 0.22, fltSustain: 0.0, ampDecay: 0.36, ampSustain: 0.0 }, ['emphasis', 0.55, 0.85]);
  md('Noise Wind Riser', 'SFX & Perc', { osc1Range: '32', osc1Vol: 0.7, osc2On: false, noiseOn: true, cutoff: 0.34, emphasis: 0.72, contourAmt: 0.7, fltAttack: 0.7, fltDecay: 0.7, ampAttack: 0.36, ampDecay: 0.8 }, ['emphasis', 0.72, 0.9]);

  const ms = patch('mvs20', MS);
  ms('Twin Saw Poly Brass', 'Brass & Poly', { vco2Pitch: 0.14, lpfCutoff: 0.3, lpfPeak: 0.3, eg2FilterAmt: 0.66, eg2Attack: 0.14, eg2Decay: 0.45, eg2Sustain: 0.55 }, ['lpfCutoff', 0.3, 0.7]);
  ms('Nasal Band Horn', 'Brass & Poly', { vco1Wave: 2, hpfCutoff: 0.36, hpfPeak: 0.55, lpfCutoff: 0.42, lpfPeak: 0.46, eg2Attack: 0.1, eg2FilterAmt: 0.4 }, ['hpfCutoff', 0.36, 0.6]);
  ms('Glass Filter Keys', 'Keys & Bells', { vco1Wave: 0, vco2Wave: 0, vco2Scale: '4', hpfCutoff: 0.18, lpfCutoff: 0.56, lpfPeak: 0.2, eg2FilterAmt: 0.3, eg2Decay: 0.55, eg2Sustain: 0.12, eg2Release: 0.42 }, ['lpfCutoff', 0.56, 0.82]);
  ms('Hollow Square Organ', 'Keys & Bells', { vco1Wave: 2, vco2Wave: 2, vco2Scale: '4', vco2Pitch: 0.01, lpfCutoff: 0.62, lpfPeak: 0.1, eg2FilterAmt: 0.0, eg2Attack: 0.004, eg2Sustain: 1.0, eg2Release: 0.08, mgRate: 0.52 }, ['mgPitchAmt', 0.0, 0.14]);
  ms('Slow Peak Swell', 'Pad', { hpfCutoff: 0.2, hpfPeak: 0.62, lpfCutoff: 0.26, lpfPeak: 0.66, mgRate: 0.14, mgFilterAmt: 0.24, eg2FilterAmt: 0.5, eg2Attack: 0.72, eg2Decay: 0.8, eg2Sustain: 0.7, eg2Release: 0.7 }, ['mgFilterAmt', 0.24, 0.6]);

  const acid = (name: string, category: string, over: Over, v303Steps: number[]) =>
    add('v303', { name, category, params: { ...ACID, ...over }, v303Steps, modRoutes: [wheel('v303.cutoff', over.cutoff ?? ACID.cutoff, Math.min(1, (over.cutoff ?? ACID.cutoff) + 0.4))] });
  acid('Classic Squelch', 'Bass', { resonance: 0.84, envMod: 0.72, decay: 0.3 }, [A+12, 12, S+24, 12, R, A+S+15, 17, R, 12, A+12, S+12, 19, R, A+10, S+12, 24]);
  acid('Octave Jumper', 'Arp & Seq', { bpm: 132, cutoff: 0.48, resonance: 0.8, decay: 0.2 }, [A+12, 24, 12, 24, A+12, 24, 15, 27, A+12, 24, 12, 24, A+S+17, 29, 19, 31]);
  acid('Slow Slide Dub', 'Bass', { wave: 'square', bpm: 92, cutoff: 0.18, resonance: 0.45, envMod: 0.3, decay: 0.7, glideMs: 140, shuffle: 0.2 }, [A+5, R, R, S+5, 8, R, R, R, A+3, R, S+3, S+10, 8, R, R, R]);
  acid('Screaming Peak', 'Lead', { bpm: 138, cutoff: 0.55, resonance: 0.95, envMod: 0.85, decay: 0.55, accent: 0.95, overdrive: 0.5, glideMs: 50 }, [A+S+24, S+27, 31, R, A+S+29, 27, R, A+24, S+22, 24, R, A+S+34, S+31, 27, A+24, R]);
  acid('Hollow Square Walk', 'Bass', { wave: 'square', bpm: 118, cutoff: 0.26, resonance: 0.5, envMod: 0.42 }, [12, R, 15, R, 17, 18, 19, R, 22, R, 19, R, 17, 15, A+14, R]);
  acid('Dirty Overdrive Riff', 'Bass', { bpm: 135, cutoff: 0.24, resonance: 0.7, envMod: 0.5, overdrive: 0.72, accent: 0.85 }, [A+7, 7, R, 7, A+19, R, 7, S+10, 12, R, A+7, 7, R, A+S+5, 7, 19]);
  acid('Triplet Feel Shuffle', 'Arp & Seq', { bpm: 124, shuffle: 0.34, cutoff: 0.33, decay: 0.26 }, [A+12, 19, 24, A+15, 22, 27, A+12, 19, 24, A+17, 24, 29, A+S+14, 21, 26, R]);
  acid('Rolling Sixteenth Drive', 'Arp & Seq', { bpm: 142, cutoff: 0.3, resonance: 0.74, envMod: 0.4, decay: 0.16 }, [A+9, 9, 9, A+9, 9, 9, A+12, 9, 9, A+9, 9, 9, A+10, 9, A+7, 9]);
  acid('Deep Minimal Pulse', 'Bass', { bpm: 122, cutoff: 0.14, resonance: 0.55, envMod: 0.34, decay: 0.44, accent: 0.9 }, [A+4, R, R, 4, R, R, A+4, R, R, 4, R, R, A+7, R, 16, R]);
  acid('Laser Accent Hook', 'Lead', { bpm: 150, cutoff: 0.4, resonance: 0.9, envMod: 1.0, decay: 0.14, accent: 1.0 }, [A+35, R, 23, R, A+30, 23, R, A+35, R, 23, A+28, R, 23, A+33, R, 11]);
  acid('Question And Answer', 'Arp & Seq', { bpm: 130, wave: 'square', cutoff: 0.44, resonance: 0.5, glideMs: 80 }, [A+12, S+15, 19, R, S+22, 19, R, R, A+12, S+10, 7, R, S+10, 12, R, R]);
  acid('Rubber Ball Bounce', 'Bass', { wave: 'square', bpm: 126, cutoff: 0.2, resonance: 0.78, envMod: 0.66, decay: 0.22, shuffle: 0.12 }, [A+S+0, 24, R, 0, R, A+S+3, 27, R, 0, R, A+S+5, 29, R, S+7, 19, R]);

  // Drum genres the machines did not cover yet. Kit settings start from each machine's first preset.
  const kit = (inst: string, name: string, bpm: number, shuffle: number, rows: Record<string, string>, over: Over = {}) => {
    const first = base[inst][0];
    add(inst, { name, category: first.category, params: { ...first.params, bpm, shuffle, ...over }, drumPattern: lanes(rows) });
  };
  kit('d808', 'Dembow Street 95', 95, 0.0, { bd: 'x...x...x...x...', sd: '...x..x....x..x.', ch: 'x.x.x.x.x.x.x.x.', cb: '..........x.....' });
  kit('d808', 'Footwork 160 Skitter', 160, 0.0, { bd: 'x..x..x.x..x..x.', sd: '........x.......', cp: '....x.......x...', ch: 'xx.xxx.xxx.xxx.x', rs: '..x...x...x...x.' }, { bdDecay: 0.34 });
  kit('d808', 'Box Bossa 120', 120, 0.0, { bd: 'x..xx..xx..xx..x', rs: 'x..x..x...x..x..', ch: 'xxxxxxxxxxxxxxxx' }, { bdDecay: 0.24 });
  kit('d909', 'Drum & Bass Roller 174', 174, 0.0, { bd: 'x.........x.....', sd: '....x..x.x..x..x', ch: 'x.x.x.x.x.x.x.x.', oh: '..............x.' }, { bdDecay: 0.34 });
  kit('d909', 'Afro House Sway 122', 122, 0.14, { bd: 'x...x...x...x...', cp: '....x.......x...', rs: '..x..x....x..x..', lt: '.......x......x.', mt: '...x.......x....', ch: 'xxxxxxxxxxxxxxxx', oh: '..x...x...x...x.' });
  kit('d909', 'Hard Schranz 150', 150, 0.0, { bd: 'x.x.x...x.x.x...', sd: '....x.......x...', ch: 'xxxxxxxxxxxxxxxx', oh: '..x...x...x...x.', rs: '...x..x....x..x.' }, { bdDecay: 0.72, bdAttack: 0.85 });
  kit('leandrum', 'One Drop Riddim 76', 76, 0.22, { bd: '........x.......', sd: '........x.......', ch: 'x.x.x.x.x.x.x.x.', cp: '..............x.' });
  kit('leandrum', 'City Night Pop 108', 108, 0.06, { bd: 'x......x..x.....', sd: '....x.......x...', cp: '....x.......x...', ch: 'x.xxx.xxx.xxx.x.', oh: '...............x' });

  return out;
}
