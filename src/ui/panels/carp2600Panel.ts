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

const ID = 'carp2600';

export function renderCcarp2600Panel(meta: InstrumentMeta, onRerender: () => void): HTMLElement {
  const root = el('div', 'hw-chassis theme-carp2600');
  root.appendChild(createPanelHeader(meta, onRerender));

  const faceplate = el('div', 'arp-faceplate');

  // Authentic Dark Charcoal + Orange CARP 2600 Top Strip
  const stripe = el('div', 'arp-stripe-bar');
  stripe.innerHTML =
    '<span class="arp-logo">CARP 2600</span><span class="arp-sub">SEMI-MODULAR ANALOG CONSOLE · 4012/4072 VCF · MECHANICAL SPRING TANK</span>';
  faceplate.appendChild(stripe);

  const modulesGrid = el('div', 'arp-modules-grid');

  // 1. VCO 1
  const secVco1 = el('div', 'arp-module');
  secVco1.appendChild(el('div', 'arp-mod-hdr', 'VCO 1'));
  const v1Row = el('div', 'arp-ctrls');
  v1Row.append(
    createFader({ id: ID, param: 'vco1Coarse', label: 'COARSE', min: -24, max: 24, step: 1, defaultValue: 0, style: 'carp2600', heightPx: 126, format: (v) => `${v >= 0 ? '+' : ''}${Math.round(v)}` }),
    createFader({ id: ID, param: 'vco1Fine', label: 'FINE', min: -1, max: 1, defaultValue: 0, style: 'carp2600', heightPx: 126, format: (v) => `${v >= 0 ? '+' : ''}${v.toFixed(2)}` }),
    createSelector({
      id: ID,
      param: 'vco1Wave',
      label: 'WAVE',
      vertical: true,
      options: [
        { value: 0, label: '⋀╲ SAW' },
        { value: 1, label: '⊓ SQR' },
        { value: 2, label: '▮ PLS' },
      ],
      defaultValue: 0,
    }),
    createSwitch({ id: ID, param: 'vco1LfMode', label: 'LF', defaultValue: false, variant: 'led-amber' })
  );
  secVco1.appendChild(v1Row);

  // 2. VCO 2
  const secVco2 = el('div', 'arp-module');
  secVco2.appendChild(el('div', 'arp-mod-hdr', 'VCO 2 (FM / PWM / SYNC)'));
  const v2Row = el('div', 'arp-ctrls');
  v2Row.append(
    createFader({ id: ID, param: 'vco2Coarse', label: 'COARSE', min: -24, max: 24, step: 1, defaultValue: 0, style: 'carp2600', heightPx: 126, format: (v) => `${v >= 0 ? '+' : ''}${Math.round(v)}` }),
    createFader({ id: ID, param: 'vco2Fine', label: 'FINE', min: -1, max: 1, defaultValue: 0.14, style: 'carp2600', heightPx: 126, format: (v) => `${v >= 0 ? '+' : ''}${v.toFixed(2)}` }),
    createFader({ id: ID, param: 'vco2Pw', label: 'PW', min: 0.1, max: 0.9, defaultValue: 0.45, style: 'carp2600', heightPx: 126 }),
    createFader({ id: ID, param: 'vco2FmAmt', label: 'ADSR FM', min: 0, max: 1, defaultValue: 0, style: 'carp2600', heightPx: 126 }),
    createSelector({
      id: ID,
      param: 'vco2Wave',
      label: 'WAVE',
      vertical: true,
      options: [
        { value: 0, label: '⋀╲' },
        { value: 1, label: '△' },
        { value: 2, label: '▮' },
        { value: 3, label: '⊓' },
      ],
      defaultValue: 0,
    }),
    createSwitch({ id: ID, param: 'vco2Sync', label: 'SYNC', defaultValue: false, variant: 'led-red' })
  );
  secVco2.appendChild(v2Row);

  // 3. VCO 3 + S&H / Ring Mod
  const secVco3 = el('div', 'arp-module');
  secVco3.appendChild(el('div', 'arp-mod-hdr', 'VCO 3 & S&H / NOISE'));
  const v3Row = el('div', 'arp-ctrls');
  v3Row.append(
    createFader({ id: ID, param: 'vco3Coarse', label: 'COARSE', min: -24, max: 24, step: 1, defaultValue: -12, style: 'carp2600', heightPx: 126, format: (v) => `${v >= 0 ? '+' : ''}${Math.round(v)}` }),
    createFader({ id: ID, param: 'vco3Fine', label: 'FINE', min: -1, max: 1, defaultValue: -0.08, style: 'carp2600', heightPx: 126, format: (v) => `${v >= 0 ? '+' : ''}${v.toFixed(2)}` }),
    createSelector({
      id: ID,
      param: 'vco3Wave',
      label: 'WAVE',
      vertical: true,
      options: [
        { value: 0, label: '⋀╲' },
        { value: 1, label: '▮' },
        { value: 2, label: '△' },
      ],
      defaultValue: 1,
    }),
    createSwitch({ id: ID, param: 'vco3LfMode', label: 'LF / CLK', defaultValue: false, variant: 'led-amber' }),
    createFaderWithSync({
      id: ID,
      param: 'shRate',
      syncParam: 'shSync',
      label: 'S&H CLK',
      min: 0,
      max: 1,
      defaultValue: 0.35,
      style: 'carp2600',
      heightPx: 109,
      format: (v) => fmtPeriodHz(0.25, 80, v),
    }),
    createFader({ id: ID, param: 'shVcoMod', label: 'S&H→VCO', min: 0, max: 1, defaultValue: 0, style: 'carp2600', heightPx: 126 }),
    createFader({ id: ID, param: 'shFilterMod', label: 'S&H→VCF', min: 0, max: 1, defaultValue: 0, style: 'carp2600', heightPx: 126 }),
    createSelector({
      id: ID,
      param: 'noiseColor',
      label: 'NOISE',
      vertical: true,
      options: [
        { value: 'white', label: 'WHT' },
        { value: 'pink', label: 'PNK' },
      ],
      defaultValue: 'white',
    })
  );
  secVco3.appendChild(v3Row);

  // 4. VCF MIXER + 24dB LADDER FILTER (4012 / 4072)
  const secVcf = el('div', 'arp-module is-wide');
  secVcf.appendChild(el('div', 'arp-mod-hdr', 'AUDIO MIXER & VOLTAGE CONTROLLED FILTER (4012 / 4072)'));
  const vcfRow = el('div', 'arp-ctrls');
  vcfRow.append(
    createFader({ id: ID, param: 'vco1Level', label: 'VCO 1', min: 0, max: 1, defaultValue: 0.78, style: 'carp2600', heightPx: 130 }),
    createFader({ id: ID, param: 'vco2Level', label: 'VCO 2', min: 0, max: 1, defaultValue: 0.75, style: 'carp2600', heightPx: 130 }),
    createFader({ id: ID, param: 'vco3Level', label: 'VCO 3', min: 0, max: 1, defaultValue: 0.62, style: 'carp2600', heightPx: 130 }),
    createFader({ id: ID, param: 'ringModLevel', label: 'RING MOD', min: 0, max: 1, defaultValue: 0, style: 'carp2600', heightPx: 130, ledColor: '#fb8500' }),
    createFader({ id: ID, param: 'noiseLevel', label: 'NOISE', min: 0, max: 1, defaultValue: 0, style: 'carp2600', heightPx: 130 }),
    createFader({ id: ID, param: 'cutoff', label: 'INIT FREQ', min: 0, max: 1, defaultValue: 0.64, style: 'carp2600', heightPx: 130, ledColor: '#fb8500' }),
    createFader({ id: ID, param: 'resonance', label: 'RESONANCE', min: 0, max: 1, defaultValue: 0.42, style: 'carp2600', heightPx: 130, ledColor: '#ef476f' }),
    createFader({ id: ID, param: 'vcfAdsrAmt', label: 'ADSR', min: 0, max: 1, defaultValue: 0.58, style: 'carp2600', heightPx: 130 }),
    createFader({ id: ID, param: 'vcfVco2Fm', label: 'VCO2 FM', min: 0, max: 1, defaultValue: 0, style: 'carp2600', heightPx: 130 }),
    createFader({ id: ID, param: 'kbdTrack', label: 'KYBD', min: 0, max: 1, defaultValue: 0.85, style: 'carp2600', heightPx: 130 })
  );
  secVcf.appendChild(vcfRow);

  // 5. ENVELOPES (ADSR + AR) & SPRING REVERB TANK / VCA
  const secEnv = el('div', 'arp-module is-wide is-extra-wide');
  secEnv.appendChild(el('div', 'arp-mod-hdr', 'ADSR · AR ENVELOPES · VCA · SPRING REVERB TANK'));
  const envRow = el('div', 'arp-ctrls');
  const outKnobs = el('div', 'arp-out-row');
  outKnobs.append(
    createKnob({ id: ID, param: 'portamento', label: 'PORTA', min: 0, max: 1, defaultValue: 0.14, size: 'md', style: 'carp2600', format: (v) => fmtExpTime(v, 0.002, 1.1, 2.2) }),
    createKnob({ id: ID, param: 'springMix', label: 'SPRING TANK', min: 0, max: 1, defaultValue: 0.24, size: 'md', style: 'carp2600', accent: '#fb8500' }),
    createKnob({ id: ID, param: 'masterVol', label: 'OUTPUT VOL', min: 0, max: 1, defaultValue: 0.82, style: 'carp2600', size: 'lg' })
  );
  envRow.append(
    createFader({ id: ID, param: 'adsrAttack', label: 'A', min: 0, max: 1, defaultValue: 0.01, style: 'carp2600', heightPx: 126, format: (v) => fmtExpTime(v, 0.002, 3.5, 2.4) }),
    createFader({ id: ID, param: 'adsrDecay', label: 'D', min: 0, max: 1, defaultValue: 0.35, style: 'carp2600', heightPx: 126, format: (v) => fmtExpTime(v, 0.006, 5.0, 2.4) }),
    createFader({ id: ID, param: 'adsrSustain', label: 'S', min: 0, max: 1, defaultValue: 0.62, style: 'carp2600', heightPx: 126 }),
    createFader({ id: ID, param: 'adsrRelease', label: 'R', min: 0, max: 1, defaultValue: 0.28, style: 'carp2600', heightPx: 126, format: (v) => fmtExpTime(v, 0.006, 5.0, 2.4) }),
    createFader({ id: ID, param: 'arAttack', label: 'AR ATK', min: 0, max: 1, defaultValue: 0.008, style: 'carp2600', heightPx: 126, format: (v) => fmtExpTime(v, 0.002, 3.0, 2.3) }),
    createFader({ id: ID, param: 'arRelease', label: 'AR REL', min: 0, max: 1, defaultValue: 0.32, style: 'carp2600', heightPx: 126, format: (v) => fmtExpTime(v, 0.006, 4.5, 2.3) }),
    createSelector({
      id: ID,
      param: 'vcaSource',
      label: 'VCA ENV',
      vertical: true,
      options: [
        { value: 'adsr', label: 'ADSR' },
        { value: 'ar', label: 'AR' },
      ],
      defaultValue: 'adsr',
    }),
    outKnobs
  );
  secEnv.appendChild(envRow);

  modulesGrid.append(secVco1, secVco2, secVco3, secVcf, secEnv);
  faceplate.appendChild(modulesGrid);
  root.appendChild(faceplate);
  return root;
}
