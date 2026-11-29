import type { InstrumentMeta } from '../../state/instruments.ts';
import {
  createKnob,
  createKnobWithSync,
  createPanelHeader,
  createSelector,
  createSwitch,
  el,
} from '../controls.ts';
import { fmtExpTime, fmtPeriodHz, fmtTimeSec } from '../timeFormat.ts';

const ID = 'vp8000';

export function renderVp8000Panel(meta: InstrumentMeta, onRerender: () => void): HTMLElement {
  const root = el('div', 'hw-chassis theme-vp8000');
  root.appendChild(createPanelHeader(meta, onRerender));

  const chassis = el('div', 'jp8-faceplate');

  const topStripe = el('div', 'jp8-stripe');
  topStripe.innerHTML =
    '<span class="jp8-brand">VP-8000</span><span class="jp8-sub">ANALOG MODELING SYNTHESIZER · HYPERSAW · FEEDBACK OSC</span>';
  chassis.appendChild(topStripe);

  // ROW 1: OSC COMMON | OSC 1 (HYPERSAW / FEEDBACK / TRI-MOD) | OSC 2 | LFO 1 & 2
  const row1 = el('div', 'jp8-row');

  const secCommon = el('div', 'jp8-section');
  secCommon.appendChild(el('div', 'jp8-sec-title', 'OSC COMMON'));
  const commonGrid = el('div', 'jp8-grid-2x2');
  commonGrid.append(
    createKnob({ id: ID, param: 'oscBalance', label: 'OSC BAL', min: 0, max: 1, defaultValue: 0.22, style: 'vp8000', size: 'md' }),
    createKnob({ id: ID, param: 'xmod', label: 'X-MOD', min: 0, max: 1, curve: 2.2, defaultValue: 0, style: 'vp8000', size: 'md' }),
    createKnob({ id: ID, param: 'pitchEnvDepth', label: 'P.ENV AMT', min: -1, max: 1, bipolar: true, defaultValue: 0, style: 'vp8000', size: 'md' }),
    createKnob({ id: ID, param: 'pitchEnvDecay', label: 'P.ENV DEC', min: 0, max: 1, defaultValue: 0.18, style: 'vp8000', size: 'md', format: (v) => fmtExpTime(v, 0.008, 2.4, 2.2) })
  );
  secCommon.appendChild(commonGrid);

  const secOsc1 = el('div', 'jp8-section is-wide');
  secOsc1.appendChild(el('div', 'jp8-sec-title', 'OSCILLATOR 1 (HYPERSAW / FEEDBACK)'));
  const osc1Body = el('div', 'jp8-col-stack');
  const osc1WaveRow = el('div', 'jp8-sub-row');
  osc1WaveRow.appendChild(
    createSelector({
      id: ID,
      param: 'osc1Wave',
      label: 'WAVEFORM',
      options: [
        { value: 'hypersaw', label: 'SSAW' },
        { value: 'feedback', label: 'FBK' },
        { value: 'tri_mod', label: 'TRI-M' },
        { value: 'saw', label: 'SAW' },
        { value: 'pulse', label: 'PLS' },
        { value: 'tri', label: 'TRI' },
        { value: 'noise', label: 'NSE' },
      ],
      defaultValue: 'hypersaw',
    })
  );
  const osc1CtrlRow = el('div', 'jp8-sub-row');
  osc1CtrlRow.append(
    createKnob({ id: ID, param: 'osc1Ctrl1', label: 'CTRL 1 DET', min: 0, max: 1, defaultValue: 0.56, style: 'vp8000', size: 'lg', accent: '#3b9eff' }),
    createKnob({ id: ID, param: 'osc1Ctrl2', label: 'CTRL 2 MIX', min: 0, max: 1, defaultValue: 0.68, style: 'vp8000', size: 'lg', accent: '#3b9eff' })
  );
  osc1Body.append(osc1WaveRow, osc1CtrlRow);
  secOsc1.appendChild(osc1Body);

  const secOsc2 = el('div', 'jp8-section is-wide');
  secOsc2.appendChild(el('div', 'jp8-sec-title', 'OSCILLATOR 2'));
  const osc2Body = el('div', 'jp8-col-stack');
  const o2Row1 = el('div', 'jp8-sub-row');
  o2Row1.append(
    createSelector({
      id: ID,
      param: 'osc2Wave',
      label: 'WAVE',
      options: [
        { value: 'saw', label: 'SAW' },
        { value: 'pulse', label: 'PLS' },
        { value: 'tri', label: 'TRI' },
        { value: 'noise', label: 'NSE' },
      ],
      defaultValue: 'saw',
    }),
    createKnob({
      id: ID,
      param: 'osc2Range',
      label: 'RANGE',
      min: -24,
      max: 24,
      step: 1,
      defaultValue: 0,
      bipolar: true,
      style: 'vp8000',
      size: 'md',
      format: (v) => `${v >= 0 ? '+' : ''}${Math.round(v)}`,
    }),
    createKnob({ id: ID, param: 'osc2Fine', label: 'FINE', min: -1, max: 1, defaultValue: 0.08, bipolar: true, style: 'vp8000', size: 'md' })
  );
  const o2Row2 = el('div', 'jp8-sub-row');
  o2Row2.append(
    createKnob({ id: ID, param: 'osc2Pw', label: 'PW', min: 0.05, max: 0.95, defaultValue: 0.5, style: 'vp8000', size: 'md' }),
    createSwitch({ id: ID, param: 'osc2Sync', label: 'SYNC', defaultValue: false, variant: 'led-red' }),
    createSwitch({ id: ID, param: 'ringMod', label: 'RING', defaultValue: false, variant: 'led-amber' })
  );
  osc2Body.append(o2Row1, o2Row2);
  secOsc2.appendChild(osc2Body);

  const secLfo = el('div', 'jp8-section');
  secLfo.appendChild(el('div', 'jp8-sec-title', 'LFO 1 & LFO 2'));
  const lfoBody = el('div', 'jp8-col-stack');
  const lfoR1 = el('div', 'jp8-sub-row');
  lfoR1.append(
    createKnobWithSync({
      id: ID,
      param: 'lfo1Rate',
      syncParam: 'lfo1Sync',
      label: 'LFO1 RATE',
      min: 0,
      max: 1,
      defaultValue: 0.34,
      style: 'vp8000',
      size: 'md',
      format: (v) => fmtPeriodHz(0.15, 90, v),
    }),
    createSelector({
      id: ID,
      param: 'lfo1Shape',
      label: 'SHAPE',
      options: [
        { value: 'tri', label: 'TRI' },
        { value: 'saw', label: 'SAW' },
        { value: 'square', label: 'SQR' },
        { value: 'sh', label: 'S&H' },
      ],
      defaultValue: 'tri',
    })
  );
  const lfoR2 = el('div', 'jp8-sub-row');
  lfoR2.append(
    createKnob({ id: ID, param: 'lfo1PitchAmt', label: 'PITCH MOD', min: 0, max: 1, curve: 2.5, defaultValue: 0, style: 'vp8000', size: 'sm' }),
    createKnobWithSync({
      id: ID,
      param: 'lfo2Rate',
      syncParam: 'lfo2Sync',
      label: 'LFO2 RATE',
      min: 0,
      max: 1,
      defaultValue: 0.24,
      style: 'vp8000',
      size: 'sm',
      format: (v) => fmtPeriodHz(0.12, 70, v),
    }),
    createKnob({ id: ID, param: 'lfo2CtrlAmt', label: 'CTRL MOD', min: 0, max: 1, curve: 2.0, defaultValue: 0, style: 'vp8000', size: 'sm' })
  );
  lfoBody.append(lfoR1, lfoR2);
  secLfo.appendChild(lfoBody);

  row1.append(secCommon, secOsc1, secOsc2, secLfo);

  // ROW 2: FILTER | ENVELOPES | UNISON & TONE/FX
  const row2 = el('div', 'jp8-row');

  const secFlt = el('div', 'jp8-section is-wide');
  secFlt.appendChild(el('div', 'jp8-sec-title', 'FILTER (12dB / 24dB MULTIMODE SVF)'));
  const fltBody = el('div', 'jp8-col-stack');
  const fltR1 = el('div', 'jp8-sub-row');
  fltR1.append(
    createSelector({
      id: ID,
      param: 'filterType',
      label: 'TYPE',
      options: [
        { value: 'lpf', label: 'LPF' },
        { value: 'bpf', label: 'BPF' },
        { value: 'hpf', label: 'HPF' },
      ],
      defaultValue: 'lpf',
    }),
    createSwitch({ id: ID, param: 'slope24', label: '24 dB', defaultValue: true, variant: 'led-red', onLabel: '-24dB', offLabel: '-12dB' }),
    createKnob({ id: ID, param: 'cutoff', label: 'CUTOFF', min: 0, max: 1, curve: 1.5, defaultValue: 0.64, style: 'vp8000', size: 'lg', accent: '#3b9eff' }),
    createKnob({ id: ID, param: 'resonance', label: 'RESONANCE', min: 0, max: 1, defaultValue: 0.22, style: 'vp8000', size: 'lg' })
  );
  const fltR2 = el('div', 'jp8-sub-row');
  fltR2.append(
    createKnob({ id: ID, param: 'fltEnvAmt', label: 'ENV DEPTH', min: 0, max: 1, defaultValue: 0.45, style: 'vp8000', size: 'md' }),
    createKnob({ id: ID, param: 'keyFollow', label: 'KEY FOLLOW', min: 0, max: 1, defaultValue: 0.55, style: 'vp8000', size: 'md' }),
    createKnob({ id: ID, param: 'fltLfoAmt', label: 'LFO DEPTH', min: 0, max: 1, curve: 2.2, defaultValue: 0, style: 'vp8000', size: 'md' })
  );
  fltBody.append(fltR1, fltR2);
  secFlt.appendChild(fltBody);

  const secEnv = el('div', 'jp8-section is-wide');
  secEnv.appendChild(el('div', 'jp8-sec-title', 'FILTER & AMP ENVELOPES'));
  const envBody = el('div', 'jp8-grid-4x2');
  envBody.append(
    createKnob({ id: ID, param: 'fltAttack', label: 'FLT A', min: 0, max: 1, defaultValue: 0.008, style: 'vp8000', size: 'md', format: (v) => fmtExpTime(v, 0.002, 4.2, 2.3) }),
    createKnob({ id: ID, param: 'fltDecay', label: 'FLT D', min: 0, max: 1, defaultValue: 0.44, style: 'vp8000', size: 'md', format: (v) => fmtExpTime(v, 0.006, 5.8, 2.3) }),
    createKnob({ id: ID, param: 'fltSustain', label: 'FLT S', min: 0, max: 1, defaultValue: 0.36, style: 'vp8000', size: 'md' }),
    createKnob({ id: ID, param: 'fltRelease', label: 'FLT R', min: 0, max: 1, defaultValue: 0.35, style: 'vp8000', size: 'md', format: (v) => fmtExpTime(v, 0.006, 5.8, 2.3) }),
    createKnob({ id: ID, param: 'ampAttack', label: 'AMP A', min: 0, max: 1, defaultValue: 0.006, style: 'vp8000', size: 'md', format: (v) => fmtExpTime(v, 0.002, 3.8, 2.3) }),
    createKnob({ id: ID, param: 'ampDecay', label: 'AMP D', min: 0, max: 1, defaultValue: 0.38, style: 'vp8000', size: 'md', format: (v) => fmtExpTime(v, 0.006, 5.6, 2.3) }),
    createKnob({ id: ID, param: 'ampSustain', label: 'AMP S', min: 0, max: 1, defaultValue: 0.78, style: 'vp8000', size: 'md' }),
    createKnob({ id: ID, param: 'ampRelease', label: 'AMP R', min: 0, max: 1, defaultValue: 0.42, style: 'vp8000', size: 'md', format: (v) => fmtExpTime(v, 0.006, 5.8, 2.3) })
  );
  secEnv.appendChild(envBody);

  const secFx = el('div', 'jp8-section is-wide');
  secFx.appendChild(el('div', 'jp8-sec-title', 'UNISON · TONE EQ · CHORUS & DELAY'));
  const fxBody = el('div', 'jp8-col-stack');
  const fxR1 = el('div', 'jp8-sub-row');
  fxR1.append(
    createSwitch({ id: ID, param: 'unison', label: 'UNISON', defaultValue: false, variant: 'led-red' }),
    createSelector({
      id: ID,
      param: 'unisonMode',
      label: 'UNI MODE',
      options: [
        { value: 'mono', label: 'MONO' },
        { value: 'poly', label: 'POLY' },
      ],
      defaultValue: 'poly',
    }),
    createKnob({ id: ID, param: 'unisonDetune', label: 'UNI DETUNE', min: 0, max: 1, curve: 1.8, defaultValue: 0.38, style: 'vp8000', size: 'sm' }),
    createKnob({ id: ID, param: 'portamento', label: 'PORTA', min: 0, max: 1, curve: 2.0, defaultValue: 0, style: 'vp8000', size: 'sm', format: (v) => (v <= 0.005 ? 'OFF' : fmtExpTime(v, 0.004, 1.1, 2.1)) }),
    createKnob({ id: ID, param: 'toneBass', label: 'BASS EQ', min: 0, max: 1, defaultValue: 0.54, style: 'vp8000', size: 'sm' }),
    createKnob({ id: ID, param: 'toneTreble', label: 'TREBLE EQ', min: 0, max: 1, defaultValue: 0.56, style: 'vp8000', size: 'sm' })
  );
  const fxR2 = el('div', 'jp8-sub-row');
  fxR2.append(
    createKnob({ id: ID, param: 'chorusMix', label: 'CHORUS', min: 0, max: 1, defaultValue: 0.28, style: 'vp8000', size: 'sm' }),
    createKnobWithSync({
      id: ID,
      param: 'delayTime',
      syncParam: 'delaySync',
      syncKind: 'delay',
      label: 'DLY TIME',
      min: 0,
      max: 1,
      defaultValue: 0.34,
      style: 'vp8000',
      size: 'sm',
      format: (v) => fmtTimeSec(0.03 + v * 0.65),
    }),
    createKnob({ id: ID, param: 'delayFeedback', label: 'DLY FB', min: 0, max: 1, defaultValue: 0.32, style: 'vp8000', size: 'sm' }),
    createKnob({ id: ID, param: 'delayMix', label: 'DLY MIX', min: 0, max: 1, defaultValue: 0.18, style: 'vp8000', size: 'sm' }),
    createKnob({ id: ID, param: 'masterVol', label: 'VOLUME', min: 0, max: 1, defaultValue: 0.84, style: 'vp8000', size: 'md' })
  );
  fxBody.append(fxR1, fxR2);
  secFx.appendChild(fxBody);

  row2.append(secFlt, secEnv, secFx);
  chassis.append(row1, row2);
  root.appendChild(chassis);
  return root;
}
