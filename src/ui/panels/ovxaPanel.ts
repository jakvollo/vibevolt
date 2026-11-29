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

const ID = 'ovxa';

export function renderOvXaPanel(meta: InstrumentMeta, onRerender: () => void): HTMLElement {
  const root = el('div', 'hw-chassis theme-ovxa');
  root.appendChild(createPanelHeader(meta, onRerender));

  const chassis = el('div', 'ovxa-faceplate');
  const pinstripes = el('div', 'ovxa-pinstripes');
  pinstripes.innerHTML =
    '<span class="ob-logo">OV-Xa</span><span class="ob-sub">8-VOICE PROGRAMMABLE POLYPHONIC SYNTHESIZER</span>';
  chassis.appendChild(pinstripes);

  const grid = el('div', 'ovxa-grid');

  // 1. MASTER & CONTROL (2 balanced sub-rows: 3 top, 2 bottom)
  const secMaster = el('div', 'ovxa-section');
  secMaster.appendChild(el('div', 'ovxa-sec-title', 'CONTROL & STEREO'));
  const mRow1 = el('div', 'ovxa-knobs');
  mRow1.append(
    createKnob({ id: ID, param: 'masterVol', label: 'VOLUME', min: 0, max: 1, defaultValue: 0.78, style: 'Analog Poly' }),
    createKnob({ id: ID, param: 'panSpread', label: 'PAN SPREAD', min: 0, max: 1, defaultValue: 0.75, style: 'Analog Poly' }),
    createSwitch({ id: ID, param: 'unison', label: 'UNISON', defaultValue: false, variant: 'led-red' })
  );
  const mRow2 = el('div', 'ovxa-knobs');
  mRow2.append(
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
    createKnob({ id: ID, param: 'unisonDetune', label: 'UNI DETUNE', min: 0, max: 1, curve: 1.8, defaultValue: 0.42, style: 'Analog Poly', size: 'sm' })
  );
  secMaster.append(mRow1, mRow2);

  // 2. MODULATION (LFO — 2 balanced sub-rows: 2 top, 3 bottom)
  const secMod = el('div', 'ovxa-section');
  secMod.appendChild(el('div', 'ovxa-sec-title', 'MODULATION'));
  const modRow1 = el('div', 'ovxa-knobs');
  modRow1.append(
    createKnobWithSync({
      id: ID,
      param: 'lfoRate',
      syncParam: 'lfoSync',
      label: 'RATE',
      min: 0,
      max: 1,
      defaultValue: 0.3,
      style: 'Analog Poly',
      size: 'sm',
      format: (v) => fmtPeriodHz(0.06, 250, v),
    }),
    createSelector({
      id: ID,
      param: 'lfoShape',
      label: 'WAVE',
      options: [
        { value: 'sine', label: '∿' },
        { value: 'square', label: '⊓' },
        { value: 'sh', label: 'S&H' },
      ],
      defaultValue: 'sine',
    })
  );
  const modRow2 = el('div', 'ovxa-knobs');
  modRow2.append(
    createKnob({ id: ID, param: 'lfoOscAmt', label: 'OSC MOD', min: 0, max: 1, curve: 2.5, defaultValue: 0.02, style: 'Analog Poly', size: 'sm' }),
    createKnob({ id: ID, param: 'lfoFltAmt', label: 'FLT MOD', min: 0, max: 1, curve: 2.5, defaultValue: 0, style: 'Analog Poly', size: 'sm' }),
    createKnob({ id: ID, param: 'lfoPwmAmt', label: 'PWM MOD', min: 0, max: 1, defaultValue: 0.1, style: 'Analog Poly', size: 'sm' })
  );
  secMod.append(modRow1, modRow2);

  // 3. OSCILLATORS 1 & 2 (2 balanced sub-rows: 6 top, 5 bottom)
  const secOsc = el('div', 'ovxa-section is-wide');
  secOsc.appendChild(el('div', 'ovxa-sec-title', 'OSCILLATORS (CEM3340 DUAL VCO)'));
  const oscRow1 = el('div', 'ovxa-knobs');
  oscRow1.append(
    createKnob({ id: ID, param: 'osc1Pitch', label: 'OSC 1 FREQ', min: -24, max: 24, step: 1, defaultValue: 0, bipolar: true, style: 'Analog Poly', format: (v) => `${v >= 0 ? '+' : ''}${Math.round(v)}` }),
    createSwitch({ id: ID, param: 'osc1Saw', label: 'O1 SAW', defaultValue: true, variant: 'led-red' }),
    createSwitch({ id: ID, param: 'osc1Pulse', label: 'O1 PLS', defaultValue: false, variant: 'led-red' }),
    createKnob({ id: ID, param: 'osc2Pitch', label: 'OSC 2 FREQ', min: -24, max: 24, step: 1, defaultValue: 0, bipolar: true, style: 'Analog Poly', format: (v) => `${v >= 0 ? '+' : ''}${Math.round(v)}` }),
    createKnob({ id: ID, param: 'osc2Detune', label: 'DETUNE', min: -0.6, max: 0.6, defaultValue: 0.14, bipolar: true, style: 'Analog Poly', size: 'sm', format: (v) => `${v >= 0 ? '+' : ''}${v.toFixed(2)}` }),
    createSwitch({ id: ID, param: 'osc2Saw', label: 'O2 SAW', defaultValue: true, variant: 'led-red' })
  );
  const oscRow2 = el('div', 'ovxa-knobs');
  oscRow2.append(
    createSwitch({ id: ID, param: 'osc2Pulse', label: 'O2 PLS', defaultValue: false, variant: 'led-red' }),
    createKnob({ id: ID, param: 'pw', label: 'PW', min: 0.05, max: 0.95, defaultValue: 0.5, style: 'Analog Poly', size: 'sm' }),
    createSwitch({ id: ID, param: 'osc2Sync', label: 'SYNC', defaultValue: false, variant: 'led-red' }),
    createKnob({ id: ID, param: 'xmod', label: 'X-MOD', min: 0, max: 1, curve: 2.2, defaultValue: 0, style: 'Analog Poly', size: 'sm' }),
    createKnob({ id: ID, param: 'noiseLevel', label: 'NOISE', min: 0, max: 1, defaultValue: 0, style: 'Analog Poly', size: 'sm' })
  );
  secOsc.append(oscRow1, oscRow2);

  // 4. FILTER (CEM3320 / SVF SVF — 2 balanced rows)
  const secFlt = el('div', 'ovxa-section is-wide');
  secFlt.appendChild(el('div', 'ovxa-sec-title', 'FILTER (12dB / 24dB / SVF SVF)'));
  const fltBody = el('div', 'ovxa-col-body');
  const fltRow1 = el('div', 'ovxa-knobs');
  fltRow1.append(
    createKnob({ id: ID, param: 'cutoff', label: 'FREQUENCY', min: 0, max: 1, defaultValue: 0.52, style: 'Analog Poly', size: 'lg' }),
    createKnob({ id: ID, param: 'resonance', label: 'RESONANCE', min: 0, max: 1, defaultValue: 0.25, style: 'Analog Poly', size: 'lg' }),
    createKnob({ id: ID, param: 'fltEnvAmt', label: 'MODULATION', min: 0, max: 1, defaultValue: 0.5, style: 'Analog Poly', size: 'md' })
  );
  const fltRow2 = el('div', 'ovxa-knobs');
  fltRow2.append(
    createKnob({ id: ID, param: 'svfMorph', label: 'SVF LP↔HP', min: 0, max: 1, defaultValue: 0, style: 'Analog Poly', size: 'md', accent: '#3a86ff' }),
    createSwitch({ id: ID, param: 'svfBandpass', label: 'SVF BP', defaultValue: false, variant: 'led-amber' }),
    createSwitch({ id: ID, param: 'kbdTrack', label: 'TRACK', defaultValue: true, variant: 'led-red' })
  );
  fltBody.append(fltRow1, fltRow2);
  secFlt.appendChild(fltBody);

  // 5. ENVELOPES (2 balanced sub-decks: Filter ADSR + Loudness ADSR)
  const secEnv = el('div', 'ovxa-section is-wide');
  secEnv.appendChild(el('div', 'ovxa-sec-title', 'FILTER & LOUDNESS ENVELOPES'));
  const envBody = el('div', 'ovxa-col-body');
  const envFltCard = el('div', 'ovxa-env-sub');
  envFltCard.appendChild(el('span', 'ovxa-env-tag', 'FILTER ENV'));
  const envFltRow = el('div', 'ovxa-knobs');
  envFltRow.append(
    createKnob({ id: ID, param: 'fltAttack', label: 'FLT A', min: 0, max: 1, defaultValue: 0.02, style: 'Analog Poly', size: 'md', format: (v) => fmtExpTime(v, 0.002, 4.5, 2.4) }),
    createKnob({ id: ID, param: 'fltDecay', label: 'FLT D', min: 0, max: 1, defaultValue: 0.42, style: 'Analog Poly', size: 'md', format: (v) => fmtExpTime(v, 0.006, 6.0, 2.4) }),
    createKnob({ id: ID, param: 'fltSustain', label: 'FLT S', min: 0, max: 1, defaultValue: 0.55, style: 'Analog Poly', size: 'md' }),
    createKnob({ id: ID, param: 'fltRelease', label: 'FLT R', min: 0, max: 1, defaultValue: 0.35, style: 'Analog Poly', size: 'md', format: (v) => fmtExpTime(v, 0.006, 6.0, 2.4) })
  );
  envFltCard.appendChild(envFltRow);

  const envAmpCard = el('div', 'ovxa-env-sub');
  envAmpCard.appendChild(el('span', 'ovxa-env-tag', 'LOUDNESS ENV'));
  const envAmpRow = el('div', 'ovxa-knobs');
  envAmpRow.append(
    createKnob({ id: ID, param: 'ampAttack', label: 'AMP A', min: 0, max: 1, defaultValue: 0.01, style: 'Analog Poly', size: 'md', format: (v) => fmtExpTime(v, 0.002, 4.0, 2.4) }),
    createKnob({ id: ID, param: 'ampDecay', label: 'AMP D', min: 0, max: 1, defaultValue: 0.35, style: 'Analog Poly', size: 'md', format: (v) => fmtExpTime(v, 0.006, 6.0, 2.4) }),
    createKnob({ id: ID, param: 'ampSustain', label: 'AMP S', min: 0, max: 1, defaultValue: 0.85, style: 'Analog Poly', size: 'md' }),
    createKnob({ id: ID, param: 'ampRelease', label: 'AMP R', min: 0, max: 1, defaultValue: 0.35, style: 'Analog Poly', size: 'md', format: (v) => fmtExpTime(v, 0.006, 6.0, 2.4) })
  );
  envAmpCard.appendChild(envAmpRow);

  envBody.append(envFltCard, envAmpCard);
  secEnv.appendChild(envBody);

  const row1 = el('div', 'ovxa-row');
  row1.append(secMaster, secMod, secOsc);

  const row2 = el('div', 'ovxa-row');
  row2.append(secFlt, secEnv);

  grid.append(row1, row2);
  chassis.appendChild(grid);
  root.appendChild(chassis);
  return root;
}
