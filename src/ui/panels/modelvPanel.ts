import {
  createKnob,
  createPanelHeader,
  createSelector,
  createSwitch,
  el,
} from '../controls.ts';
import type { InstrumentMeta } from '../../state/instruments.ts';
import { fmtExpTime } from '../timeFormat.ts';

const ID = 'modelv';

export function renderModelVPanel(meta: InstrumentMeta, onRerender: () => void): HTMLElement {
  const root = el('div', 'hw-chassis theme-modelv');
  root.appendChild(createPanelHeader(meta, onRerender));

  const cabinet = el('div', 'Ladder-wood-cabinet');
  const faceplate = el('div', 'Ladder-faceplate');

  // 1. CONTROLLERS
  const secCtrl = el('div', 'Ladder-section');
  secCtrl.appendChild(el('div', 'Ladder-sec-title', 'CONTROLLERS'));
  const ctrlGrid = el('div', 'Ladder-grid-2');
  ctrlGrid.append(
    createKnob({ id: ID, param: 'tune', label: 'TUNE', min: -1, max: 1, defaultValue: 0, bipolar: true, style: 'Ladder', format: (v) => `${v >= 0 ? '+' : ''}${v.toFixed(2)} st` }),
    createKnob({ id: ID, param: 'glide', label: 'GLIDE', min: 0, max: 1, defaultValue: 0.05, style: 'Ladder', format: (v) => fmtExpTime(v, 0.002, 1.4, 2.2) }),
    createKnob({ id: ID, param: 'modMix', label: 'MOD MIX', min: 0, max: 1, defaultValue: 0, style: 'Ladder', format: (v) => (v < 0.2 ? 'OSC3' : v > 0.8 ? 'NOISE' : `${Math.round(v * 100)}%`) }),
    createSwitch({ id: ID, param: 'glideOn', label: 'GLIDE', defaultValue: true, variant: 'rocker-red' }),
    createSwitch({ id: ID, param: 'osc3Control', label: 'OSC 3 CTRL', defaultValue: true, variant: 'rocker-red' }),
    createSwitch({ id: ID, param: 'oscModOn', label: 'OSC MOD', defaultValue: false, variant: 'rocker-red' }),
    createSwitch({ id: ID, param: 'filterModOn', label: 'FILTER MOD', defaultValue: false, variant: 'rocker-red' })
  );
  secCtrl.appendChild(ctrlGrid);

  // 2. OSCILLATOR BANK
  const secOsc = el('div', 'Ladder-section is-wide');
  secOsc.appendChild(el('div', 'Ladder-sec-title', 'OSCILLATOR BANK'));

  const waveOpts = [
    { value: 0, label: '△' },
    { value: 1, label: '⋀' },
    { value: 2, label: '⋀╲' },
    { value: 3, label: '⊓' },
    { value: 4, label: '∏' },
    { value: 5, label: '▮' },
  ];
  const rangeOpts = [
    { value: 'LO', label: 'LO' },
    { value: '32', label: "32'" },
    { value: '16', label: "16'" },
    { value: '8', label: "8'" },
    { value: '4', label: "4'" },
    { value: '2', label: "2'" },
  ];

  const oscRows = el('div', 'Ladder-osc-rows');

  // Osc 1
  const r1 = el('div', 'Ladder-osc-row');
  const r1L = el('div', 'Ladder-osc-left');
  r1L.append(el('span', 'Ladder-osc-badge', 'OSC 1'), createSelector({ id: ID, param: 'osc1Range', label: 'RANGE', options: rangeOpts.slice(1), defaultValue: '8' }));
  const r1K = el('div', 'Ladder-osc-knobs');
  r1K.append(createKnob({ id: ID, param: 'osc1Wave', label: 'WAVEFORM', min: 0, max: 5, step: 1, defaultValue: 2, size: 'md', style: 'Ladder', format: (v) => waveOpts[Math.round(v)]?.label ?? '⋀╲' }));
  r1.append(r1L, r1K);

  // Osc 2
  const r2 = el('div', 'Ladder-osc-row');
  const r2L = el('div', 'Ladder-osc-left');
  r2L.append(el('span', 'Ladder-osc-badge', 'OSC 2'), createSelector({ id: ID, param: 'osc2Range', label: 'RANGE', options: rangeOpts.slice(1), defaultValue: '8' }));
  const r2K = el('div', 'Ladder-osc-knobs');
  r2K.append(
    createKnob({ id: ID, param: 'osc2Detune', label: 'FREQUENCY', min: -7, max: 7, defaultValue: -0.15, bipolar: true, size: 'md', style: 'Ladder', format: (v) => `${v >= 0 ? '+' : ''}${v.toFixed(2)}` }),
    createKnob({ id: ID, param: 'osc2Wave', label: 'WAVEFORM', min: 0, max: 5, step: 1, defaultValue: 2, size: 'md', style: 'Ladder', format: (v) => waveOpts[Math.round(v)]?.label ?? '⋀╲' })
  );
  r2.append(r2L, r2K);

  // Osc 3
  const r3 = el('div', 'Ladder-osc-row');
  const r3L = el('div', 'Ladder-osc-left');
  r3L.append(el('span', 'Ladder-osc-badge', 'OSC 3'), createSelector({ id: ID, param: 'osc3Range', label: 'RANGE', options: rangeOpts, defaultValue: '16' }));
  const r3K = el('div', 'Ladder-osc-knobs');
  r3K.append(
    createKnob({ id: ID, param: 'osc3Detune', label: 'FREQUENCY', min: -7, max: 7, defaultValue: 0.08, bipolar: true, size: 'md', style: 'Ladder', format: (v) => `${v >= 0 ? '+' : ''}${v.toFixed(2)}` }),
    createKnob({ id: ID, param: 'osc3Wave', label: 'WAVEFORM', min: 0, max: 5, step: 1, defaultValue: 2, size: 'md', style: 'Ladder', format: (v) => waveOpts[Math.round(v)]?.label ?? '⋀╲' })
  );
  r3.append(r3L, r3K);

  oscRows.append(r1, r2, r3);
  secOsc.appendChild(oscRows);

  // 3. MIXER
  const secMix = el('div', 'Ladder-section');
  secMix.appendChild(el('div', 'Ladder-sec-title', 'MIXER'));
  const mixGrid = el('div', 'Ladder-mixer-grid');

  const addMixRow = (volParam: string, onParam: string, label: string, defVol: number, defOn: boolean) => {
    const row = el('div', 'Ladder-mix-row');
    row.append(
      createKnob({ id: ID, param: volParam, label, min: 0, max: 1, defaultValue: defVol, size: 'md', style: 'Ladder' }),
      createSwitch({ id: ID, param: onParam, label: '', defaultValue: defOn, variant: 'rocker-blue' })
    );
    return row;
  };

  mixGrid.append(
    addMixRow('osc1Vol', 'osc1On', 'OSC 1', 0.85, true),
    addMixRow('osc2Vol', 'osc2On', 'OSC 2', 0.75, true),
    addMixRow('osc3Vol', 'osc3On', 'OSC 3', 0.6, true),
    addMixRow('noiseVol', 'noiseOn', 'NOISE', 0.25, false)
  );
  mixGrid.appendChild(
    createSelector({
      id: ID,
      param: 'noiseType',
      label: 'NOISE COLOR',
      options: [
        { value: 'white', label: 'WHITE' },
        { value: 'pink', label: 'PINK' },
      ],
      defaultValue: 'white',
    })
  );
  secMix.appendChild(mixGrid);

  // 4. MODIFIERS (FILTER + CONTOURS)
  const secMod = el('div', 'Ladder-section is-wide');
  secMod.appendChild(el('div', 'Ladder-sec-title', 'MODIFIERS (24dB LADDER & CONTOURS)'));
  const modBody = el('div', 'Ladder-mod-body');

  const fltRow = el('div', 'Ladder-knobs-row');
  const kbdCol = el('div', 'Ladder-switch-col');
  kbdCol.append(
    createSwitch({ id: ID, param: 'kbdCtrl1', label: 'KBD 1/3', defaultValue: true, variant: 'rocker-red' }),
    createSwitch({ id: ID, param: 'kbdCtrl2', label: 'KBD 2/3', defaultValue: true, variant: 'rocker-red' })
  );
  fltRow.append(
    createKnob({ id: ID, param: 'cutoff', label: 'CUTOFF FREQ', min: 0, max: 1, defaultValue: 0.55, style: 'Ladder', size: 'lg' }),
    createKnob({ id: ID, param: 'emphasis', label: 'EMPHASIS', min: 0, max: 1, defaultValue: 0.35, style: 'Ladder', size: 'md' }),
    createKnob({ id: ID, param: 'contourAmt', label: 'CONTOUR AMT', min: 0, max: 1, defaultValue: 0.65, style: 'Ladder', size: 'md' }),
    kbdCol
  );

  const envBlock = el('div', 'Ladder-env-block');
  const fltEnvWrap = el('div', 'Ladder-contour-group');
  fltEnvWrap.appendChild(el('span', 'Ladder-sub-tag', 'FILTER CONTOUR'));
  const fltEnvRow = el('div', 'Ladder-knobs-row');
  fltEnvRow.append(
    createKnob({ id: ID, param: 'fltAttack', label: 'ATTACK', min: 0, max: 1, defaultValue: 0.005, size: 'md', style: 'Ladder', format: (v) => fmtExpTime(v, 0.002, 4.5, 2.5) }),
    createKnob({ id: ID, param: 'fltDecay', label: 'DECAY', min: 0, max: 1, defaultValue: 0.35, size: 'md', style: 'Ladder', format: (v) => fmtExpTime(v, 0.005, 6.0, 2.5) }),
    createKnob({ id: ID, param: 'fltSustain', label: 'SUSTAIN', min: 0, max: 1, defaultValue: 0.25, size: 'md', style: 'Ladder' })
  );
  fltEnvWrap.appendChild(fltEnvRow);

  const ampEnvWrap = el('div', 'Ladder-contour-group');
  ampEnvWrap.appendChild(el('span', 'Ladder-sub-tag', 'LOUDNESS CONTOUR'));
  const ampEnvRow = el('div', 'Ladder-knobs-row');
  ampEnvRow.append(
    createKnob({ id: ID, param: 'ampAttack', label: 'ATTACK', min: 0, max: 1, defaultValue: 0.004, size: 'md', style: 'Ladder', format: (v) => fmtExpTime(v, 0.002, 4.0, 2.5) }),
    createKnob({ id: ID, param: 'ampDecay', label: 'DECAY', min: 0, max: 1, defaultValue: 0.38, size: 'md', style: 'Ladder', format: (v) => fmtExpTime(v, 0.006, 6.0, 2.5) }),
    createKnob({ id: ID, param: 'ampSustain', label: 'SUSTAIN', min: 0, max: 1, defaultValue: 0.75, size: 'md', style: 'Ladder' }),
    createSwitch({ id: ID, param: 'decaySwitch', label: 'DECAY SW', defaultValue: true, variant: 'rocker-white' })
  );
  ampEnvWrap.appendChild(ampEnvRow);

  envBlock.append(fltEnvWrap, ampEnvWrap);
  modBody.append(fltRow, envBlock);
  secMod.appendChild(modBody);

  // 5. OUTPUT
  const secOut = el('div', 'Ladder-section');
  secOut.appendChild(el('div', 'Ladder-sec-title', 'OUTPUT'));
  const outCol = el('div', 'Ladder-out-col');
  const badge = el('div', 'Ladder-nameplate', 'Minimooo Model V\nMODEL D');
  outCol.append(
    createKnob({ id: ID, param: 'masterVol', label: 'VOLUME', min: 0, max: 1, defaultValue: 0.8, style: 'Ladder', size: 'lg' }),
    createSwitch({ id: ID, param: 'a440On', label: 'A-440 TUNER', defaultValue: false, variant: 'rocker-white' }),
    badge
  );
  secOut.appendChild(outCol);

  faceplate.append(secCtrl, secOsc, secMix, secMod, secOut);
  cabinet.appendChild(faceplate);
  root.appendChild(cabinet);
  return root;
}
