import type { InstrumentMeta } from '../../state/instruments.ts';
import {
  createKnob,
  createKnobWithSync,
  createPanelHeader,
  createSelector,
  createSwitch,
  el,
} from '../controls.ts';
import { fmtExpTime, fmtPeriodHz } from '../timeFormat.ts';

const ID = 'profit5';

export function renderProfit5Panel(meta: InstrumentMeta, onRerender: () => void): HTMLElement {
  const root = el('div', 'hw-chassis theme-profit5');
  root.appendChild(createPanelHeader(meta, onRerender));

  const cabinet = el('div', 'p5-wood-cabinet');
  const faceplate = el('div', 'p5-faceplate');

  // Row 1: POLY-MOD | LFO / WHEEL-MOD | OSCILLATOR A | OSCILLATOR B
  const row1 = el('div', 'p5-row');

  const polyMod = el('div', 'p5-section');
  polyMod.appendChild(el('div', 'p5-sec-title', 'POLY-MOD'));
  const pmBody = el('div', 'p5-grid');
  pmBody.append(
    createKnob({ id: ID, param: 'polyFltEnvAmt', label: 'FILT ENV', min: 0, max: 1, defaultValue: 0, style: 'Profit', size: 'sm' }),
    createKnob({ id: ID, param: 'polyOscBAmt', label: 'OSC B', min: 0, max: 1, defaultValue: 0, style: 'Profit', size: 'sm' }),
    createSwitch({ id: ID, param: 'polyDestFreqA', label: 'FREQ A', defaultValue: false, variant: 'led-red' }),
    createSwitch({ id: ID, param: 'polyDestPwA', label: 'PW A', defaultValue: false, variant: 'led-red' }),
    createSwitch({ id: ID, param: 'polyDestFilter', label: 'FILTER', defaultValue: false, variant: 'led-red' })
  );
  polyMod.appendChild(pmBody);

  const lfoMod = el('div', 'p5-section');
  lfoMod.appendChild(el('div', 'p5-sec-title', 'LFO & WHEEL-MOD'));
  const lfoBody = el('div', 'p5-grid');
  lfoBody.append(
    createKnobWithSync({
      id: ID,
      param: 'lfoRate',
      syncParam: 'lfoSync',
      label: 'FREQ',
      min: 0,
      max: 1,
      defaultValue: 0.3,
      style: 'Profit',
      size: 'sm',
      format: (v) => fmtPeriodHz(0.15, 100, v),
    }),
    createKnob({ id: ID, param: 'lfoInitialAmt', label: 'INITIAL AMT', min: 0, max: 1, curve: 2.5, defaultValue: 0, style: 'Profit', size: 'sm' }),
    createSelector({
      id: ID,
      param: 'lfoShape',
      label: 'SHAPE',
      options: [
        { value: 'tri', label: '△' },
        { value: 'saw', label: '⋀╲' },
        { value: 'square', label: '⊓' },
      ],
      defaultValue: 'tri',
    }),
    createSwitch({ id: ID, param: 'wheelDestFreqA', label: 'FREQ A', defaultValue: true, variant: 'led-red' }),
    createSwitch({ id: ID, param: 'wheelDestFreqB', label: 'FREQ B', defaultValue: true, variant: 'led-red' }),
    createSwitch({ id: ID, param: 'wheelDestPw', label: 'PW A/B', defaultValue: false, variant: 'led-red' }),
    createSwitch({ id: ID, param: 'wheelDestFilter', label: 'FILTER', defaultValue: false, variant: 'led-red' })
  );
  lfoMod.appendChild(lfoBody);

  const oscA = el('div', 'p5-section');
  oscA.appendChild(el('div', 'p5-sec-title', 'OSCILLATOR A'));
  const oscABody = el('div', 'p5-grid');
  oscABody.append(
    createKnob({ id: ID, param: 'oscAFreq', label: 'FREQ', min: -24, max: 24, step: 1, defaultValue: 0, bipolar: true, style: 'Profit', size: 'md', format: (v) => `${v >= 0 ? '+' : ''}${Math.round(v)}` }),
    createKnob({ id: ID, param: 'oscAPw', label: 'PULSE WIDTH', min: 0.05, max: 0.95, defaultValue: 0.5, style: 'Profit', size: 'md' }),
    createSwitch({ id: ID, param: 'oscASaw', label: 'SAW', defaultValue: true, variant: 'led-red' }),
    createSwitch({ id: ID, param: 'oscAPulse', label: 'PULSE', defaultValue: false, variant: 'led-red' }),
    createSwitch({ id: ID, param: 'oscASync', label: 'SYNC', defaultValue: false, variant: 'led-red' })
  );
  oscA.appendChild(oscABody);

  const oscB = el('div', 'p5-section is-wide');
  oscB.appendChild(el('div', 'p5-sec-title', 'OSCILLATOR B'));
  const oscBBody = el('div', 'p5-grid');
  oscBBody.append(
    createKnob({ id: ID, param: 'oscBFreq', label: 'FREQ', min: -24, max: 24, step: 1, defaultValue: 0, bipolar: true, style: 'Profit', size: 'md', format: (v) => `${v >= 0 ? '+' : ''}${Math.round(v)}` }),
    createKnob({ id: ID, param: 'oscBFine', label: 'FINE', min: -0.5, max: 0.5, defaultValue: 0.08, bipolar: true, style: 'Profit', size: 'md', format: (v) => `${v >= 0 ? '+' : ''}${v.toFixed(2)}` }),
    createKnob({ id: ID, param: 'oscBPw', label: 'PULSE WIDTH', min: 0.05, max: 0.95, defaultValue: 0.5, style: 'Profit', size: 'md' }),
    createSwitch({ id: ID, param: 'oscBSaw', label: 'SAW', defaultValue: true, variant: 'led-red' }),
    createSwitch({ id: ID, param: 'oscBTri', label: 'TRI', defaultValue: false, variant: 'led-red' }),
    createSwitch({ id: ID, param: 'oscBPulse', label: 'PULSE', defaultValue: false, variant: 'led-red' }),
    createSwitch({ id: ID, param: 'oscBLowFreq', label: 'LO FREQ', defaultValue: false, variant: 'led-red' }),
    createSwitch({ id: ID, param: 'oscBKbd', label: 'KBD', defaultValue: true, variant: 'led-red' })
  );
  oscB.appendChild(oscBBody);

  row1.append(polyMod, lfoMod, oscA, oscB);

  // Row 2: MIXER | FILTER | AMPLIFIER | VOICE / PROGRAMMER
  const row2 = el('div', 'p5-row');

  const mixer = el('div', 'p5-section is-narrow-bot');
  mixer.appendChild(el('div', 'p5-sec-title', 'MIXER'));
  const mixBody = el('div', 'p5-grid');
  mixBody.append(
    createKnob({ id: ID, param: 'oscALevel', label: 'OSC A', min: 0, max: 1, defaultValue: 0.8, style: 'Profit', size: 'md' }),
    createKnob({ id: ID, param: 'oscBLevel', label: 'OSC B', min: 0, max: 1, defaultValue: 0.75, style: 'Profit', size: 'md' }),
    createKnob({ id: ID, param: 'noiseLevel', label: 'NOISE', min: 0, max: 1, defaultValue: 0, style: 'Profit', size: 'md' })
  );
  mixer.appendChild(mixBody);

  const flt = el('div', 'p5-section is-wide');
  flt.appendChild(el('div', 'p5-sec-title', 'FILTER (SSM2040 / CEM3320)'));
  const fltBody = el('div', 'p5-flt-body');
  const fltTop = el('div', 'p5-sub-row');
  fltTop.append(
    createKnob({ id: ID, param: 'cutoff', label: 'CUTOFF', min: 0, max: 1, curve: 1.4, defaultValue: 0.45, style: 'Profit', size: 'lg' }),
    createKnob({ id: ID, param: 'resonance', label: 'RESONANCE', min: 0, max: 1, defaultValue: 0.28, style: 'Profit', size: 'md' }),
    createKnob({ id: ID, param: 'fltEnvAmt', label: 'ENV AMT', min: 0, max: 1, defaultValue: 0.55, style: 'Profit', size: 'md' }),
    createSwitch({ id: ID, param: 'kbdTrack', label: 'KBD TRACK', defaultValue: true, variant: 'led-red' })
  );
  const fltBot = el('div', 'p5-sub-row');
  fltBot.append(
    createKnob({ id: ID, param: 'fltAttack', label: 'ATTACK', min: 0, max: 1, defaultValue: 0.02, style: 'Profit', size: 'md', format: (v) => fmtExpTime(v, 0.002, 4.5, 2.4) }),
    createKnob({ id: ID, param: 'fltDecay', label: 'DECAY', min: 0, max: 1, defaultValue: 0.4, style: 'Profit', size: 'md', format: (v) => fmtExpTime(v, 0.006, 6.0, 2.4) }),
    createKnob({ id: ID, param: 'fltSustain', label: 'SUSTAIN', min: 0, max: 1, defaultValue: 0.35, style: 'Profit', size: 'md' }),
    createKnob({ id: ID, param: 'fltRelease', label: 'RELEASE', min: 0, max: 1, defaultValue: 0.3, style: 'Profit', size: 'md', format: (v) => fmtExpTime(v, 0.006, 6.0, 2.4) })
  );
  fltBody.append(fltTop, fltBot);
  flt.appendChild(fltBody);

  const amp = el('div', 'p5-section');
  amp.appendChild(el('div', 'p5-sec-title', 'AMPLIFIER'));
  const ampBody = el('div', 'p5-grid-2x2');
  ampBody.append(
    createKnob({ id: ID, param: 'ampAttack', label: 'ATTACK', min: 0, max: 1, defaultValue: 0.01, style: 'Profit', size: 'md', format: (v) => fmtExpTime(v, 0.002, 4.0, 2.4) }),
    createKnob({ id: ID, param: 'ampDecay', label: 'DECAY', min: 0, max: 1, defaultValue: 0.35, style: 'Profit', size: 'md', format: (v) => fmtExpTime(v, 0.006, 6.0, 2.4) }),
    createKnob({ id: ID, param: 'ampSustain', label: 'SUSTAIN', min: 0, max: 1, defaultValue: 0.8, style: 'Profit', size: 'md' }),
    createKnob({ id: ID, param: 'ampRelease', label: 'RELEASE', min: 0, max: 1, defaultValue: 0.3, style: 'Profit', size: 'md', format: (v) => fmtExpTime(v, 0.006, 6.0, 2.4) })
  );
  amp.appendChild(ampBody);

  const prog = el('div', 'p5-section');
  prog.appendChild(el('div', 'p5-sec-title', 'Profit-5 CONTROL'));
  const progBody = el('div', 'p5-prog-box');
  const led7 = el('div', 'p5-7seg', '5-VOX');
  progBody.append(
    led7,
    createSwitch({ id: ID, param: 'unison', label: 'UNISON', defaultValue: false, variant: 'led-red' }),
    createSelector({
      id: ID,
      param: 'unisonMode',
      label: 'UNI MODE',
      options: [
        { value: 'mono', label: 'MONO' },
        { value: 'poly', label: 'POLY' },
      ],
      defaultValue: 'mono',
    }),
    createKnob({ id: ID, param: 'unisonDetune', label: 'UNI DETUNE', min: 0, max: 1, curve: 1.8, defaultValue: 0.35, style: 'Profit', size: 'md' }),
    createKnob({ id: ID, param: 'glide', label: 'GLIDE', min: 0, max: 1, curve: 2.0, defaultValue: 0, style: 'Profit', size: 'md', format: (v) => (v <= 0.005 ? 'OFF' : fmtExpTime(v, 0.004, 1.4, 2.2)) }),
    createKnob({ id: ID, param: 'masterVol', label: 'MASTER VOL', min: 0, max: 1, defaultValue: 0.78, style: 'Profit', size: 'lg' })
  );
  prog.appendChild(progBody);

  row2.append(mixer, flt, amp, prog);
  faceplate.append(row1, row2);
  cabinet.appendChild(faceplate);
  root.appendChild(cabinet);
  return root;
}
