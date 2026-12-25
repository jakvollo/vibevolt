import { audioEngine } from '../../audio/engine.ts';
import { formatSyncedRate } from '../../dsp/common/bpmSync.ts';
import type { InstrumentMeta } from '../../state/instruments.ts';
import {
  createBpmSyncToggle,
  createKnob,
  createPanelHeader,
  createSelect,
  createSelector,
  createSwitch,
  el,
} from '../controls.ts';
import { fmtExpTime, fmtPeriodHz, fmtTimeSec } from '../timeFormat.ts';

const ID = 'xpanda';

const FILTER_MODES: Array<{ value: string; label: string }> = [
  { value: 'lp4', label: '01 · 4-POLE LP (24 dB)' },
  { value: 'lp3', label: '02 · 3-POLE LP (18 dB)' },
  { value: 'lp2', label: '03 · 2-POLE LP (12 dB)' },
  { value: 'lp1', label: '04 · 1-POLE LP (6 dB)' },
  { value: 'hp3', label: '05 · 3-POLE HP (18 dB)' },
  { value: 'hp2', label: '06 · 2-POLE HP (12 dB)' },
  { value: 'hp1', label: '07 · 1-POLE HP (6 dB)' },
  { value: 'bp4', label: '08 · 4-POLE BP (24 dB)' },
  { value: 'bp2', label: '09 · 2-POLE BP (12 dB)' },
  { value: 'notch2', label: '10 · 2-POLE NOTCH' },
  { value: 'ap3', label: '11 · 3-POLE ALLPASS' },
  { value: 'ph3_lp1', label: '12 · PHASE + 1P LP' },
  { value: 'hp2_lp1', label: '13 · 2P HP + 1P LP' },
  { value: 'hp3_lp1', label: '14 · 3P HP + 1P LP' },
  { value: 'notch_lp1', label: '15 · NOTCH + 1P LP' },
];

const MOD_SOURCES: Array<{ value: string; label: string }> = [
  { value: 'none', label: 'OFF' },
  { value: 'env1', label: 'ENV 1' },
  { value: 'env2', label: 'ENV 2' },
  { value: 'env3', label: 'ENV 3' },
  { value: 'lfo1', label: 'LFO 1' },
  { value: 'lfo2', label: 'LFO 2' },
  { value: 'lfo3', label: 'LFO 3' },
  { value: 'ramp', label: 'RAMP' },
  { value: 'vel', label: 'VEL' },
  { value: 'kbd', label: 'KBD' },
  { value: 'wheel', label: 'WHEEL' },
];

const MOD_DESTS: Array<{ value: string; label: string }> = [
  { value: 'cutoff', label: 'CUTOFF' },
  { value: 'resonance', label: 'RESON' },
  { value: 'vco1Pitch', label: 'VCO1 PT' },
  { value: 'vco2Pitch', label: 'VCO2 PT' },
  { value: 'vco12Pitch', label: '1+2 PT' },
  { value: 'vco1Pw', label: 'VCO1 PW' },
  { value: 'vco2Pw', label: 'VCO2 PW' },
  { value: 'fmAmt', label: 'LIN FM' },
  { value: 'vca', label: 'VCA LVL' },
  { value: 'lfo1Rate', label: 'LFO1 RT' },
  { value: 'pan', label: 'PAN SPR' },
];

export function renderXpandaPanel(meta: InstrumentMeta, onRerender: () => void): HTMLElement {
  const root = el('div', 'hw-chassis theme-xpanda');
  root.appendChild(createPanelHeader(meta, onRerender));

  const chassis = el('div', 'xpanda-faceplate');

  const topStrip = el('div', 'xpanda-top-strip');
  topStrip.innerHTML =
    '<span class="xp-logo">X-Panda</span><span class="xp-badge">6/12-VOICE MATRIX ANALOG · CEM3374 LINEAR FM · CEM3372 15-MODE VCF</span>';
  chassis.appendChild(topStrip);

  // BAND 1 (TOP ROW): VCO1 | VCO2 & FM | CEM3372 15-MODE VCF (13 knobs max -> zero right-edge clipping)
  const topRow = el('div', 'xpanda-top-row');

  // 1. VCO 1 (CEM3374)
  const secVco1 = el('div', 'xpanda-section');
  secVco1.appendChild(el('div', 'xpanda-sec-title', 'VCO 1 (CEM3374)'));
  const v1Knobs = el('div', 'xp-row');
  v1Knobs.append(
    createKnob({ id: ID, param: 'vco1Pitch', label: 'FREQ', min: -24, max: 24, step: 1, defaultValue: 0, bipolar: true, style: 'Analog Poly', size: 'md', format: (v) => `${v >= 0 ? '+' : ''}${Math.round(v)}` }),
    createKnob({ id: ID, param: 'vco1Pw', label: 'PW', min: 0.05, max: 0.95, defaultValue: 0.45, style: 'Analog Poly', size: 'md' }),
    createKnob({ id: ID, param: 'vco1Level', label: 'LEVEL', min: 0, max: 1, defaultValue: 0.72, style: 'Analog Poly', size: 'md' })
  );
  const v1Sw = el('div', 'xp-row');
  v1Sw.append(
    createSwitch({ id: ID, param: 'vco1Tri', label: 'TRI', defaultValue: true, variant: 'led-amber' }),
    createSwitch({ id: ID, param: 'vco1Saw', label: 'SAW', defaultValue: true, variant: 'led-amber' }),
    createSwitch({ id: ID, param: 'vco1Pulse', label: 'PLS', defaultValue: false, variant: 'led-amber' })
  );
  secVco1.append(v1Knobs, v1Sw);

  // 2. VCO 2 + LINEAR FM
  const secVco2 = el('div', 'xpanda-section is-wide');
  secVco2.appendChild(el('div', 'xpanda-sec-title', 'VCO 2 & LINEAR FM'));
  const v2Knobs = el('div', 'xp-row');
  v2Knobs.append(
    createKnob({ id: ID, param: 'vco2Pitch', label: 'FREQ', min: -24, max: 24, step: 1, defaultValue: 0, bipolar: true, style: 'Analog Poly', size: 'md', format: (v) => `${v >= 0 ? '+' : ''}${Math.round(v)}` }),
    createKnob({ id: ID, param: 'vco2Fine', label: 'DETUNE', min: -1, max: 1, defaultValue: 0.12, bipolar: true, style: 'Analog Poly', size: 'md', format: (v) => `${v >= 0 ? '+' : ''}${v.toFixed(2)}` }),
    createKnob({ id: ID, param: 'vco2Pw', label: 'PW', min: 0.05, max: 0.95, defaultValue: 0.4, style: 'Analog Poly', size: 'md' }),
    createKnob({ id: ID, param: 'vco2Level', label: 'LEVEL', min: 0, max: 1, defaultValue: 0.68, style: 'Analog Poly', size: 'md' }),
    createKnob({ id: ID, param: 'fmAmt', label: 'LIN FM', min: 0, max: 1, curve: 1.8, defaultValue: 0, style: 'Analog Poly', size: 'md', accent: '#2ec4b6' })
  );
  const v2Sw = el('div', 'xp-row');
  v2Sw.append(
    createSwitch({ id: ID, param: 'vco2Tri', label: 'TRI', defaultValue: false, variant: 'led-amber' }),
    createSwitch({ id: ID, param: 'vco2Saw', label: 'SAW', defaultValue: true, variant: 'led-amber' }),
    createSwitch({ id: ID, param: 'vco2Pulse', label: 'PLS', defaultValue: false, variant: 'led-amber' }),
    createSwitch({ id: ID, param: 'vco2Sync', label: 'SYNC', defaultValue: false, variant: 'led-red' }),
    createSelector({
      id: ID,
      param: 'fmDest',
      label: 'FM DEST',
      options: [
        { value: 'vco1', label: 'VCO1' },
        { value: 'vcf', label: 'VCF' },
      ],
      defaultValue: 'vco1',
    })
  );
  secVco2.append(v2Knobs, v2Sw);

  // 3. CEM3372 15-MODE POLE-MIXING FILTER
  const secVcf = el('div', 'xpanda-section is-wide');
  secVcf.appendChild(el('div', 'xpanda-sec-title', 'CEM3372 15-MODE POLE-MIX VCF'));
  const modeWrap = el('div', 'xp-mode-row');
  modeWrap.appendChild(el('span', 'xp-vfd-lbl', 'MODE'));
  const modeSelect = document.createElement('select');
  modeSelect.className = 'xp-vfd-select';
  modeSelect.title = 'Wybierz jedną z 15 topologii mieszania biegunów filtra CEM3372';
  for (const m of FILTER_MODES) {
    const opt = document.createElement('option');
    opt.value = m.value;
    opt.textContent = m.label;
    modeSelect.appendChild(opt);
  }
  modeSelect.value = String(audioEngine.getParam(ID, 'filterMode', 'lp4'));
  modeSelect.addEventListener('change', () => {
    audioEngine.setParam(ID, 'filterMode', modeSelect.value);
  });
  modeWrap.appendChild(modeSelect);

  const vcfKnobs = el('div', 'xp-row');
  vcfKnobs.append(
    createKnob({ id: ID, param: 'cutoff', label: 'CUTOFF', min: 0, max: 1, defaultValue: 0.52, style: 'Analog Poly', size: 'md', accent: '#2ec4b6' }),
    createKnob({ id: ID, param: 'resonance', label: 'RESON', min: 0, max: 1, defaultValue: 0.28, style: 'Analog Poly', size: 'md', accent: '#2ec4b6' }),
    createKnob({ id: ID, param: 'fltEnvAmt', label: 'ENV1', min: -1, max: 1, defaultValue: 0.55, bipolar: true, style: 'Analog Poly', size: 'md' }),
    createKnob({ id: ID, param: 'kbdTrack', label: 'TRACK', min: 0, max: 1, defaultValue: 0.65, style: 'Analog Poly', size: 'md' }),
    createKnob({ id: ID, param: 'noiseLevel', label: 'NOISE', min: 0, max: 1, defaultValue: 0, style: 'Analog Poly', size: 'md' })
  );
  secVcf.append(modeWrap, vcfKnobs);

  topRow.append(secVco1, secVco2, secVcf);
  chassis.appendChild(topRow);

  // BAND 2 (MIDDLE FULL-WIDTH ROW): ENVELOPES 1-3
  const secEnvs = el('div', 'xpanda-section xpanda-envs-row');
  secEnvs.appendChild(el('div', 'xpanda-sec-title', 'ENVELOPES (ENV1 VCF · ENV2 VCA · ENV3 DADSR)'));
  const envGrid = el('div', 'xp-env-grid');

  const env1Col = el('div', 'xp-env-card');
  env1Col.appendChild(el('div', 'xp-mini-hdr', 'ENV 1 (FILTER)'));
  const e1Knobs = el('div', 'xp-row');
  e1Knobs.append(
    createKnob({ id: ID, param: 'env1Attack', label: 'ATK', min: 0, max: 1, curve: 2.2, defaultValue: 0.008, style: 'Analog Poly', size: 'md', format: (v) => fmtExpTime(v, 0.002, 4.5, 2.3) }),
    createKnob({ id: ID, param: 'env1Decay', label: 'DEC', min: 0, max: 1, curve: 2.2, defaultValue: 0.48, style: 'Analog Poly', size: 'md', format: (v) => fmtExpTime(v, 0.006, 6.0, 2.3) }),
    createKnob({ id: ID, param: 'env1Sustain', label: 'SUS', min: 0, max: 1, defaultValue: 0.38, style: 'Analog Poly', size: 'md' }),
    createKnob({ id: ID, param: 'env1Release', label: 'REL', min: 0, max: 1, curve: 2.2, defaultValue: 0.42, style: 'Analog Poly', size: 'md', format: (v) => fmtExpTime(v, 0.006, 6.0, 2.3) })
  );
  env1Col.appendChild(e1Knobs);

  const env2Col = el('div', 'xp-env-card');
  env2Col.appendChild(el('div', 'xp-mini-hdr', 'ENV 2 (VCA)'));
  const e2Knobs = el('div', 'xp-row');
  e2Knobs.append(
    createKnob({ id: ID, param: 'env2Attack', label: 'ATK', min: 0, max: 1, curve: 2.2, defaultValue: 0.006, style: 'Analog Poly', size: 'md', format: (v) => fmtExpTime(v, 0.002, 4.0, 2.3) }),
    createKnob({ id: ID, param: 'env2Decay', label: 'DEC', min: 0, max: 1, curve: 2.2, defaultValue: 0.42, style: 'Analog Poly', size: 'md', format: (v) => fmtExpTime(v, 0.006, 5.8, 2.3) }),
    createKnob({ id: ID, param: 'env2Sustain', label: 'SUS', min: 0, max: 1, defaultValue: 0.82, style: 'Analog Poly', size: 'md' }),
    createKnob({ id: ID, param: 'env2Release', label: 'REL', min: 0, max: 1, curve: 2.2, defaultValue: 0.45, style: 'Analog Poly', size: 'md', format: (v) => fmtExpTime(v, 0.006, 6.0, 2.3) })
  );
  env2Col.appendChild(e2Knobs);

  const env3Col = el('div', 'xp-env-card');
  env3Col.appendChild(el('div', 'xp-mini-hdr', 'ENV 3 (MOD)'));
  const e3Knobs = el('div', 'xp-row');
  e3Knobs.append(
    createKnob({ id: ID, param: 'env3Delay', label: 'DLY', min: 0, max: 1, curve: 2.0, defaultValue: 0, style: 'Analog Poly', size: 'md', format: (v) => (v <= 0.01 ? '0ms' : fmtTimeSec(v * v * 2.5)) }),
    createKnob({ id: ID, param: 'env3Attack', label: 'ATK', min: 0, max: 1, curve: 2.2, defaultValue: 0.22, style: 'Analog Poly', size: 'md', format: (v) => fmtExpTime(v, 0.002, 4.5, 2.3) }),
    createKnob({ id: ID, param: 'env3Decay', label: 'DEC', min: 0, max: 1, curve: 2.2, defaultValue: 0.55, style: 'Analog Poly', size: 'md', format: (v) => fmtExpTime(v, 0.006, 6.0, 2.3) }),
    createKnob({ id: ID, param: 'env3Sustain', label: 'SUS', min: 0, max: 1, defaultValue: 0.5, style: 'Analog Poly', size: 'md' }),
    createKnob({ id: ID, param: 'env3Release', label: 'REL', min: 0, max: 1, curve: 2.2, defaultValue: 0.48, style: 'Analog Poly', size: 'md', format: (v) => fmtExpTime(v, 0.006, 6.0, 2.3) })
  );
  env3Col.appendChild(e3Knobs);

  envGrid.append(env1Col, env2Col, env3Col);
  secEnvs.appendChild(envGrid);
  chassis.appendChild(secEnvs);

  // BAND 3 (BOTTOM ROW): VOICE & STEREO (1x4) | LFO 1-3 & RAMP (2x2) | 6-SLOT MOD MATRIX (3x2)
  const botRow = el('div', 'xpanda-bot-row');

  const secVoice = el('div', 'xpanda-section xpanda-voice-card');
  secVoice.appendChild(el('div', 'xpanda-sec-title', 'VOICE & STEREO'));
  const voiceBar = el('div', 'xp-voice-bar');
  voiceBar.append(
    createSelector({
      id: ID,
      param: 'polyMode',
      label: 'ASSIGN',
      options: [
        { value: 'poly', label: 'POLY' },
        { value: 'unison', label: 'UNISON' },
      ],
      defaultValue: 'poly',
    })
  );
  const voiceGrid = el('div', 'xp-row xp-voice-knobs');
  voiceGrid.append(
    createKnob({ id: ID, param: 'unisonDetune', label: 'UNI DET', min: 0, max: 1, curve: 1.8, defaultValue: 0.38, style: 'Analog Poly', size: 'md' }),
    createKnob({ id: ID, param: 'lagRate', label: 'LAG', min: 0, max: 1, curve: 2.0, defaultValue: 0.02, style: 'Analog Poly', size: 'md', format: (v) => fmtExpTime(v, 0.001, 1.15, 2.2) }),
    createKnob({ id: ID, param: 'panSpread', label: 'PAN SPR', min: 0, max: 1, defaultValue: 0.78, style: 'Analog Poly', size: 'md' }),
    createKnob({ id: ID, param: 'masterVol', label: 'VOLUME', min: 0, max: 1, defaultValue: 0.82, style: 'Analog Poly', size: 'md', accent: '#ffbe0b' })
  );
  secVoice.append(voiceBar, voiceGrid);

  const secLfos = el('div', 'xpanda-section');
  secLfos.appendChild(el('div', 'xpanda-sec-title', 'LFO 1–3 & RAMP GENERATOR'));
  const lfoGrid = el('div', 'xp-lfo-grid');
  const lfoShapeOpts = [
    { value: 'tri', label: 'TRI' },
    { value: 'sine', label: 'SIN' },
    { value: 'saw', label: 'SAW' },
    { value: 'square', label: 'SQR' },
    { value: 'sh', label: 'S&H' },
  ];
  const mkLfoCard = (num: 1 | 2 | 3, defRate: number, defShape: string) => {
    const card = el('div', 'xp-lfo-card');
    const syncKey = `lfo${num}Sync`;
    card.appendChild(
      createKnob({
        id: ID,
        param: `lfo${num}Rate`,
        label: 'RATE',
        min: 0,
        max: 1,
        defaultValue: defRate,
        style: 'Analog Poly',
        size: 'sm',
        refreshParams: [syncKey],
        format: (v) =>
          Boolean(audioEngine.getParam(ID, syncKey, false))
            ? formatSyncedRate(v)
            : fmtPeriodHz(0.08, 160, v),
      })
    );
    const side = el('div', 'xp-lfo-side');
    side.appendChild(el('div', 'xp-mini-hdr', `LFO ${num}`));
    side.appendChild(
      createSelect({
        id: ID,
        param: `lfo${num}Shape`,
        label: '',
        className: 'xp-lfo-select',
        options: lfoShapeOpts,
        defaultValue: defShape,
      })
    );
    side.appendChild(createBpmSyncToggle({ id: ID, param: syncKey, compact: true }));
    card.appendChild(side);
    return card;
  };
  const rampCard = el('div', 'xp-lfo-card');
  rampCard.appendChild(
    createKnob({ id: ID, param: 'rampTime', label: 'TIME', min: 0, max: 1, curve: 2.0, defaultValue: 0.35, style: 'Analog Poly', size: 'sm', accent: '#2ec4b6', format: (v) => fmtExpTime(v, 0.008, 4.2, 2.2) })
  );
  const rampSide = el('div', 'xp-lfo-side');
  rampSide.appendChild(el('div', 'xp-mini-hdr', 'RAMP'));
  rampSide.appendChild(el('div', 'xp-ramp-badge', '1-SHOT'));
  rampSide.appendChild(el('div', 'xp-ramp-sub', 'GATE'));
  rampCard.appendChild(rampSide);

  lfoGrid.append(mkLfoCard(1, 0.28, 'tri'), mkLfoCard(2, 0.42, 'sine'), mkLfoCard(3, 0.65, 'sh'), rampCard);
  secLfos.appendChild(lfoGrid);

  // RIGHT: 3x2 6-SLOT VFD MODULATION MATRIX
  const secMatrix = el('div', 'xpanda-section xpanda-matrix-card');
  secMatrix.appendChild(el('div', 'xpanda-sec-title', '6-SLOT MODULATION MATRIX'));
  const matrixGrid = el('div', 'xp-matrix-grid');

  for (let m = 1; m <= 6; m++) {
    const slotRow = el('div', 'xp-matrix-row');
    const routes = el('div', 'xp-matrix-routes');

    const srcLine = el('div', 'xp-matrix-line');
    srcLine.appendChild(el('span', 'xp-slot-num', `M${m}`));
    const srcSel = document.createElement('select');
    srcSel.className = 'xp-vfd-select is-sm';
    srcSel.title = `Źródło modulacji dla slotu ${m}`;
    for (const o of MOD_SOURCES) {
      const opt = document.createElement('option');
      opt.value = o.value;
      opt.textContent = o.label;
      srcSel.appendChild(opt);
    }
    srcSel.value = String(audioEngine.getParam(ID, `mod${m}Src`, 'none'));
    srcSel.addEventListener('change', () => {
      audioEngine.setParam(ID, `mod${m}Src`, srcSel.value);
    });
    srcLine.appendChild(srcSel);

    const dstLine = el('div', 'xp-matrix-line');
    dstLine.appendChild(el('span', 'xp-slot-arrow', '→'));
    const dstSel = document.createElement('select');
    dstSel.className = 'xp-vfd-select is-sm';
    dstSel.title = `Cel modulacji dla slotu ${m}`;
    for (const o of MOD_DESTS) {
      const opt = document.createElement('option');
      opt.value = o.value;
      opt.textContent = o.label;
      dstSel.appendChild(opt);
    }
    dstSel.value = String(audioEngine.getParam(ID, `mod${m}Dst`, 'cutoff'));
    dstSel.addEventListener('change', () => {
      audioEngine.setParam(ID, `mod${m}Dst`, dstSel.value);
    });
    dstLine.appendChild(dstSel);

    routes.append(srcLine, dstLine);

    const amtKnob = createKnob({
      id: ID,
      param: `mod${m}Amt`,
      label: 'AMT',
      min: -1,
      max: 1,
      defaultValue: 0,
      bipolar: true,
      style: 'Analog Poly',
      size: 'sm',
      accent: '#2ec4b6',
    });

    slotRow.append(routes, amtKnob);
    matrixGrid.appendChild(slotRow);
  }
  secMatrix.appendChild(matrixGrid);

  botRow.append(secVoice, secLfos, secMatrix);
  chassis.appendChild(botRow);
  root.appendChild(chassis);
  return root;
}
