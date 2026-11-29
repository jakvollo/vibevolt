import { audioEngine } from '../../audio/engine.ts';
import type { InstrumentMeta } from '../../state/instruments.ts';
import {
  createFader,
  createFaderWithSync,
  createKnob,
  createPanelHeader,
  createSelector,
  createSwitch,
  el,
} from '../controls.ts';
import { fmtExpTime, fmtPeriodHz } from '../timeFormat.ts';

const ID = 'vuno106';

export function renderVuno106Panel(meta: InstrumentMeta, onRerender: () => void): HTMLElement {
  const root = el('div', 'hw-chassis theme-vuno106');
  root.appendChild(createPanelHeader(meta, onRerender));

  const chassis = el('div', 'Vuno-faceplate');

  // Iconic Vintage Red / Cyan header stripe
  const stripe = el('div', 'Vuno-stripe-bar');
  stripe.innerHTML =
    '<span class="Vuno-brand-txt">Vuno-106</span><span class="Vuno-sub-txt">PROGRAMMABLE POLYPHONIC SYNTHESIZER · 6-VOICE DCO</span>';
  chassis.appendChild(stripe);

  const sections = el('div', 'Vuno-sections');

  // 1. LFO
  const secLfo = el('div', 'Vuno-section');
  secLfo.appendChild(el('div', 'Vuno-sec-title', 'LFO'));
  const lfoFaders = el('div', 'Vuno-faders');
  lfoFaders.append(
    createFaderWithSync({
      id: ID,
      param: 'lfoRate',
      syncParam: 'lfoSync',
      label: 'RATE',
      min: 0,
      max: 1,
      defaultValue: 0.35,
      style: 'Vuno',
      heightPx: 128,
      format: (v) => fmtPeriodHz(0.2, 80, v),
    }),
    createFader({ id: ID, param: 'lfoDelay', label: 'DELAY', min: 0, max: 1, defaultValue: 0.1, style: 'Vuno', heightPx: 145, format: (v) => fmtExpTime(v, 0.005, 2.5, 2.0) })
  );
  secLfo.appendChild(lfoFaders);

  // 2. DCO
  const secDco = el('div', 'Vuno-section is-wide');
  secDco.appendChild(el('div', 'Vuno-sec-title', 'DCO'));
  const dcoRow = el('div', 'Vuno-dco-row');
  const dcoSelectors = el('div', 'Vuno-mini-col');
  dcoSelectors.append(
    createSelector({
      id: ID,
      param: 'range',
      label: 'RANGE',
      options: [
        { value: '16', label: "16'" },
        { value: '8', label: "8'" },
        { value: '4', label: "4'" },
      ],
      defaultValue: '8',
    }),
    createSwitch({ id: ID, param: 'pulseOn', label: '⊓ PULSE', defaultValue: true, variant: 'led-amber' }),
    createSwitch({ id: ID, param: 'sawOn', label: '⋀╲ SAW', defaultValue: true, variant: 'led-amber' }),
    createSelector({
      id: ID,
      param: 'pwmMode',
      label: 'PWM MODE',
      options: [
        { value: 'lfo', label: 'LFO' },
        { value: 'man', label: 'MAN' },
        { value: 'env', label: 'ENV' },
      ],
      defaultValue: 'lfo',
    })
  );
  const dcoFaders = el('div', 'Vuno-faders');
  dcoFaders.append(
    createFader({ id: ID, param: 'lfoPitchAmt', label: 'LFO', min: 0, max: 1, curve: 2.2, defaultValue: 0.04, style: 'Vuno', heightPx: 145 }),
    createFader({ id: ID, param: 'pwmAmt', label: 'PWM', min: 0, max: 1, defaultValue: 0.45, style: 'Vuno', heightPx: 145 }),
    createFader({ id: ID, param: 'subLevel', label: 'SUB', min: 0, max: 1, defaultValue: 0.45, style: 'Vuno', heightPx: 145 }),
    createFader({ id: ID, param: 'noiseLevel', label: 'NOISE', min: 0, max: 1, defaultValue: 0.03, style: 'Vuno', heightPx: 145 })
  );
  dcoRow.append(dcoSelectors, dcoFaders);
  secDco.appendChild(dcoRow);

  // 3. HPF
  const secHpf = el('div', 'Vuno-section');
  secHpf.appendChild(el('div', 'Vuno-sec-title', 'HPF'));
  const hpfBox = el('div', 'Vuno-faders');
  hpfBox.appendChild(
    createFader({
      id: ID,
      param: 'hpfMode',
      label: 'FREQ',
      min: 0,
      max: 3,
      step: 1,
      defaultValue: 0,
      style: 'Vuno',
      heightPx: 145,
      format: (v) => ['0 (+3dB)', '1 (170Hz)', '2 (350Hz)', '3 (720Hz)'][Math.round(v)] ?? '0',
    })
  );
  secHpf.appendChild(hpfBox);

  // 4. VCF (IR3109)
  const secVcf = el('div', 'Vuno-section is-wide');
  secVcf.appendChild(el('div', 'Vuno-sec-title', 'VCF (IR3109)'));
  const vcfRow = el('div', 'Vuno-dco-row');
  const vcfFaders = el('div', 'Vuno-faders');
  vcfFaders.append(
    createFader({ id: ID, param: 'cutoff', label: 'FREQ', min: 0, max: 1, defaultValue: 0.48, style: 'Vuno', ledColor: '#ef476f', heightPx: 145 }),
    createFader({ id: ID, param: 'resonance', label: 'RES', min: 0, max: 1, defaultValue: 0.25, style: 'Vuno', heightPx: 145 }),
    createFader({ id: ID, param: 'envAmt', label: 'ENV', min: 0, max: 1, defaultValue: 0.45, style: 'Vuno', heightPx: 145 }),
    createFader({ id: ID, param: 'lfoFilterAmt', label: 'LFO', min: 0, max: 1, curve: 2.2, defaultValue: 0.05, style: 'Vuno', heightPx: 145 }),
    createFader({ id: ID, param: 'kbdTrack', label: 'KYBD', min: 0, max: 1, defaultValue: 0.5, style: 'Vuno', heightPx: 145 })
  );
  const vcfPol = createSelector({
    id: ID,
    param: 'envPolarity',
    label: 'ENV POL',
    vertical: true,
    options: [
      { value: 1, label: '+' },
      { value: -1, label: '−' },
    ],
    defaultValue: 1,
  });
  vcfRow.append(vcfFaders, vcfPol);
  secVcf.appendChild(vcfRow);

  // 5. VCA
  const secVca = el('div', 'Vuno-section');
  secVca.appendChild(el('div', 'Vuno-sec-title', 'VCA'));
  const vcaBox = el('div', 'Vuno-dco-row');
  vcaBox.append(
    createSelector({
      id: ID,
      param: 'vcaMode',
      label: 'MODE',
      vertical: true,
      options: [
        { value: 'env', label: 'ENV' },
        { value: 'gate', label: 'GATE' },
      ],
      defaultValue: 'env',
    }),
    createFader({ id: ID, param: 'vcaLevel', label: 'LEVEL', min: 0, max: 1, defaultValue: 0.82, style: 'Vuno', heightPx: 145 })
  );
  secVca.appendChild(vcaBox);

  // 6. ENV (ADSR)
  const secEnv = el('div', 'Vuno-section');
  secEnv.appendChild(el('div', 'Vuno-sec-title', 'ENV'));
  const envFaders = el('div', 'Vuno-faders');
  envFaders.append(
    createFader({ id: ID, param: 'attack', label: 'A', min: 0, max: 1, defaultValue: 0.08, style: 'Vuno', heightPx: 145, format: (v) => fmtExpTime(v, 0.002, 3.5, 2.5) }),
    createFader({ id: ID, param: 'decay', label: 'D', min: 0, max: 1, defaultValue: 0.45, style: 'Vuno', heightPx: 145, format: (v) => fmtExpTime(v, 0.005, 5.5, 2.5) }),
    createFader({ id: ID, param: 'sustain', label: 'S', min: 0, max: 1, defaultValue: 0.65, style: 'Vuno', heightPx: 145 }),
    createFader({ id: ID, param: 'release', label: 'R', min: 0, max: 1, defaultValue: 0.4, style: 'Vuno', heightPx: 145, format: (v) => fmtExpTime(v, 0.005, 5.5, 2.5) })
  );
  secEnv.appendChild(envFaders);

  // 7. CHORUS (MN3009 BBD) & UNISON
  const secChor = el('div', 'Vuno-section');
  secChor.appendChild(el('div', 'Vuno-sec-title', 'CHORUS & UNISON'));
  const chorBody = el('div', 'Vuno-chorus-box');
  let mode = Number(audioEngine.getParam(ID, 'chorusMode', 3));

  const btnOff = el('button', 'Vuno-chor-btn is-brown', 'OFF') as HTMLButtonElement;
  const btn1 = el('button', 'Vuno-chor-btn is-cream', 'I') as HTMLButtonElement;
  const btn2 = el('button', 'Vuno-chor-btn is-blue', 'II') as HTMLButtonElement;
  const btn12 = el('button', 'Vuno-chor-btn is-dual', 'I+II') as HTMLButtonElement;

  const updateChor = () => {
    btnOff.classList.toggle('is-active', mode === 0);
    btn1.classList.toggle('is-active', mode === 1);
    btn2.classList.toggle('is-active', mode === 2);
    btn12.classList.toggle('is-active', mode === 3);
  };
  const setMode = (m: number) => {
    mode = m;
    audioEngine.setParam(ID, 'chorusMode', m);
    updateChor();
  };
  btnOff.addEventListener('click', () => setMode(0));
  btn1.addEventListener('click', () => setMode(1));
  btn2.addEventListener('click', () => setMode(2));
  btn12.addEventListener('click', () => setMode(3));
  updateChor();

  const btnRow = el('div', 'Vuno-chor-btns');
  btnRow.append(btnOff, btn1, btn2, btn12);
  const uniRow = el('div', 'Vuno-unison-row');
  uniRow.append(
    createSwitch({ id: ID, param: 'unison', label: 'UNISON', defaultValue: false, variant: 'led-red' }),
    createSelector({
      id: ID,
      param: 'unisonMode',
      label: 'MODE',
      options: [
        { value: 'mono', label: 'MONO' },
        { value: 'poly', label: 'POLY' },
      ],
      defaultValue: 'poly',
    }),
    createKnob({ id: ID, param: 'unisonDetune', label: 'DETUNE', min: 0, max: 1, curve: 1.8, defaultValue: 0.35, style: 'vp8000', size: 'sm' })
  );
  chorBody.append(
    btnRow,
    createSwitch({ id: ID, param: 'bbdNoise', label: 'BBD HISS', defaultValue: true, variant: 'led-amber' }),
    uniRow
  );
  secChor.appendChild(chorBody);

  const row1 = el('div', 'Vuno-row');
  row1.append(secLfo, secDco, secHpf, secVcf);

  const row2 = el('div', 'Vuno-row');
  secChor.classList.add('is-wide');
  row2.append(secVca, secEnv, secChor);

  sections.append(row1, row2);
  chassis.appendChild(sections);
  root.appendChild(chassis);
  return root;
}
