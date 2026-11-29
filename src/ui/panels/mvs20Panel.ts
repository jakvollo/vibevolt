import { audioEngine } from '../../audio/engine.ts';
import type { Mvs20PatchCable } from '../../dsp/synths/mvs20.ts';
import type { InstrumentMeta } from '../../state/instruments.ts';
import { createKnob, createKnobWithSync, createPanelHeader, createSelector, el } from '../controls.ts';
import { fmtExpTime, fmtPeriodHz, fmtTimeSec } from '../timeFormat.ts';

const ID = 'mvs20';

const PATCH_SOURCES: { id: Mvs20PatchCable['from']; label: string }[] = [
  { id: 'mg_tri', label: 'MG △' },
  { id: 'mg_sq', label: 'MG ⊓' },
  { id: 'eg1', label: 'EG1 OUT' },
  { id: 'eg2', label: 'EG2 REV' },
  { id: 'kbd_cv', label: 'KBD CV' },
  { id: 'noise', label: 'PINK NOISE' },
  { id: 'wheel', label: 'WHEEL' },
  { id: 'button', label: 'MOM SW' },
];

const PATCH_DESTS: { id: Mvs20PatchCable['to']; label: string }[] = [
  { id: 'total', label: 'TOTAL IN' },
  { id: 'vco_freq', label: 'VCO 1+2 FREQ' },
  { id: 'vco2_freq', label: 'VCO 2 FREQ' },
  { id: 'hpf_cut', label: 'HPF CUTOFF' },
  { id: 'lpf_cut', label: 'LPF CUTOFF' },
  { id: 'vca_gain', label: 'VCA GAIN' },
];

const CABLE_COLORS = ['#ef476f', '#ffd166', '#06d6a0', '#4cc9f0', '#f77f00', '#e0aaff'];

export function renderMvs20Panel(meta: InstrumentMeta, onRerender: () => void): HTMLElement {
  const root = el('div', 'hw-chassis theme-mvs20');
  root.appendChild(createPanelHeader(meta, onRerender));

  const panel = el('div', 'mvs20-faceplate');

  // LEFT SIDE: Synth Controls
  const controlsSide = el('div', 'mvs20-controls-side');

  // Row 1: VCO 1, VCO 2, Master + Mixer
  const topRow = el('div', 'mvs20-row');

  const vco1Box = el('div', 'mvs20-module');
  vco1Box.appendChild(el('div', 'mvs20-mod-title', 'VCO 1'));
  const vco1Knobs = el('div', 'mvs20-knobs');
  vco1Knobs.append(
    createKnob({ id: ID, param: 'vco1Wave', label: 'WAVE', min: 0, max: 3, step: 1, defaultValue: 1, style: 'mvs20', format: (v) => ['△', '⋀╲', '▮', 'NOISE'][Math.round(v)] ?? '⋀╲' }),
    createKnob({ id: ID, param: 'vco1Pw', label: 'PW', min: 0.08, max: 0.5, defaultValue: 0.35, style: 'mvs20' }),
    createSelector({ id: ID, param: 'vco1Scale', label: 'SCALE', options: [{ value: '32', label: "32'" }, { value: '16', label: "16'" }, { value: '8', label: "8'" }, { value: '4', label: "4'" }], defaultValue: '8' })
  );
  vco1Box.appendChild(vco1Knobs);

  const vco2Box = el('div', 'mvs20-module');
  vco2Box.appendChild(el('div', 'mvs20-mod-title', 'VCO 2'));
  const vco2Knobs = el('div', 'mvs20-knobs');
  vco2Knobs.append(
    createKnob({ id: ID, param: 'vco2Wave', label: 'WAVE', min: 0, max: 3, step: 1, defaultValue: 0, style: 'mvs20', format: (v) => ['⋀╲', '⊓', '▮', 'RING'][Math.round(v)] ?? '⋀╲' }),
    createKnob({ id: ID, param: 'vco2Pitch', label: 'PITCH', min: -12, max: 12, defaultValue: 0, bipolar: true, style: 'mvs20', format: (v) => `${v >= 0 ? '+' : ''}${v.toFixed(1)}` }),
    createSelector({ id: ID, param: 'vco2Scale', label: 'SCALE', options: [{ value: '16', label: "16'" }, { value: '8', label: "8'" }, { value: '4', label: "4'" }, { value: '2', label: "2'" }], defaultValue: '4' })
  );
  vco2Box.appendChild(vco2Knobs);

  const mixBox = el('div', 'mvs20-module');
  mixBox.appendChild(el('div', 'mvs20-mod-title', 'VCO MIX & PORTA'));
  const mixKnobs = el('div', 'mvs20-knobs');
  mixKnobs.append(
    createKnob({ id: ID, param: 'vco1Level', label: 'VCO 1 LVL', min: 0, max: 1, defaultValue: 0.8, style: 'mvs20' }),
    createKnob({ id: ID, param: 'vco2Level', label: 'VCO 2 LVL', min: 0, max: 1, defaultValue: 0.75, style: 'mvs20' }),
    createKnob({ id: ID, param: 'portamento', label: 'PORTA', min: 0, max: 1, defaultValue: 0.05, style: 'mvs20', size: 'sm', format: (v) => fmtExpTime(v, 0.002, 0.9, 2.2) }),
    createKnob({ id: ID, param: 'masterTune', label: 'TUNE', min: -1, max: 1, defaultValue: 0, bipolar: true, style: 'mvs20', size: 'sm' })
  );
  mixBox.appendChild(mixKnobs);

  topRow.append(vco1Box, vco2Box, mixBox);

  // Row 2: Dual Sallen-Key Filters + MG
  const midRow = el('div', 'mvs20-row');

  const hpfBox = el('div', 'mvs20-module');
  hpfBox.appendChild(el('div', 'mvs20-mod-title', 'HIGHPASS FILTER (SALLEN-KEY)'));
  const hpfKnobs = el('div', 'mvs20-knobs');
  hpfKnobs.append(
    createKnob({ id: ID, param: 'hpfCutoff', label: 'CUTOFF', min: 0, max: 1, defaultValue: 0.14, style: 'mvs20', size: 'md' }),
    createKnob({ id: ID, param: 'hpfPeak', label: 'PEAK', min: 0, max: 1, defaultValue: 0.42, style: 'mvs20', size: 'md', accent: '#e2b640' }),
    createKnob({ id: ID, param: 'hpfMgAmt', label: 'MG→HPF', min: 0, max: 1, defaultValue: 0.0, style: 'mvs20', size: 'sm' }),
    createKnob({ id: ID, param: 'hpfEg2Amt', label: 'EG2→HPF', min: 0, max: 1, defaultValue: 0.0, style: 'mvs20', size: 'sm' })
  );
  hpfBox.appendChild(hpfKnobs);

  const lpfBox = el('div', 'mvs20-module');
  lpfBox.appendChild(el('div', 'mvs20-mod-title', 'LOWPASS FILTER (SALLEN-KEY)'));
  const lpfKnobs = el('div', 'mvs20-knobs');
  lpfKnobs.append(
    createKnob({ id: ID, param: 'lpfCutoff', label: 'CUTOFF', min: 0, max: 1, defaultValue: 0.48, style: 'mvs20', size: 'md' }),
    createKnob({ id: ID, param: 'lpfPeak', label: 'PEAK', min: 0, max: 1, defaultValue: 0.78, style: 'mvs20', size: 'md', accent: '#e2b640' }),
    createKnob({ id: ID, param: 'mgFilterAmt', label: 'MG→LPF', min: 0, max: 1, defaultValue: 0.06, style: 'mvs20', size: 'sm' }),
    createKnob({ id: ID, param: 'eg2FilterAmt', label: 'EG2→LPF', min: 0, max: 1, defaultValue: 0.65, style: 'mvs20', size: 'sm' })
  );
  lpfBox.appendChild(lpfKnobs);

  const mgBox = el('div', 'mvs20-module');
  mgBox.appendChild(el('div', 'mvs20-mod-title', 'MODULATION GENERATOR'));
  const mgKnobs = el('div', 'mvs20-knobs');
  mgKnobs.append(
    createKnobWithSync({
      id: ID,
      param: 'mgRate',
      syncParam: 'mgSync',
      label: 'FREQ',
      min: 0,
      max: 1,
      defaultValue: 0.35,
      style: 'mvs20',
      size: 'sm',
      format: (v) => fmtPeriodHz(0.15, 160, v),
    }),
    createKnob({ id: ID, param: 'mgShape', label: 'WAVE', min: 0, max: 1, defaultValue: 0.5, style: 'mvs20', size: 'sm' }),
    createKnob({ id: ID, param: 'modAmt', label: 'MOD AMT', min: 0, max: 1.5, defaultValue: 1.0, style: 'mvs20', size: 'sm', accent: '#e2b640', format: (v) => `${Math.round(v * 100)}%` }),
    createKnob({ id: ID, param: 'mgPitchAmt', label: 'MG→PITCH', min: 0, max: 1, defaultValue: 0.0, style: 'mvs20', size: 'sm' })
  );
  mgBox.appendChild(mgKnobs);

  midRow.append(hpfBox, lpfBox, mgBox);

  // Row 3: EG1, EG2, Output + Momentary Switch
  const botRow = el('div', 'mvs20-row');

  const eg1Box = el('div', 'mvs20-module');
  eg1Box.appendChild(el('div', 'mvs20-mod-title', 'ENVELOPE GEN 1'));
  const eg1Knobs = el('div', 'mvs20-knobs');
  eg1Knobs.append(
    createKnob({ id: ID, param: 'eg1Attack', label: 'ATTACK', min: 0, max: 1, defaultValue: 0.02, style: 'mvs20', size: 'sm', format: (v) => fmtExpTime(v, 0.002, 3.0, 2.3) }),
    createKnob({ id: ID, param: 'eg1Release', label: 'RELEASE', min: 0, max: 1, defaultValue: 0.35, style: 'mvs20', size: 'sm', format: (v) => fmtExpTime(v, 0.005, 4.0, 2.3) }),
    createKnob({ id: ID, param: 'eg1PitchAmt', label: 'EG1→PITCH', min: 0, max: 1, defaultValue: 0, style: 'mvs20', size: 'sm' })
  );
  eg1Box.appendChild(eg1Knobs);

  const eg2Box = el('div', 'mvs20-module is-wide');
  eg2Box.appendChild(el('div', 'mvs20-mod-title', 'ENVELOPE GEN 2 (HADSR)'));
  const eg2Knobs = el('div', 'mvs20-knobs');
  eg2Knobs.append(
    createKnob({ id: ID, param: 'eg2Hold', label: 'HOLD', min: 0, max: 1, defaultValue: 0, style: 'mvs20', size: 'sm', format: (v) => fmtTimeSec(v * 0.85) }),
    createKnob({ id: ID, param: 'eg2Attack', label: 'ATTACK', min: 0, max: 1, defaultValue: 0.01, style: 'mvs20', size: 'sm', format: (v) => fmtExpTime(v, 0.002, 3.0, 2.3) }),
    createKnob({ id: ID, param: 'eg2Decay', label: 'DECAY', min: 0, max: 1, defaultValue: 0.35, style: 'mvs20', size: 'sm', format: (v) => fmtExpTime(v, 0.005, 4.5, 2.3) }),
    createKnob({ id: ID, param: 'eg2Sustain', label: 'SUSTAIN', min: 0, max: 1, defaultValue: 0.5, style: 'mvs20', size: 'sm' }),
    createKnob({ id: ID, param: 'eg2Release', label: 'RELEASE', min: 0, max: 1, defaultValue: 0.25, style: 'mvs20', size: 'sm', format: (v) => fmtExpTime(v, 0.005, 4.5, 2.3) })
  );
  eg2Box.appendChild(eg2Knobs);

  const outBox = el('div', 'mvs20-module is-narrow');
  outBox.appendChild(el('div', 'mvs20-mod-title', 'OUTPUT & SW'));
  const outKnobs = el('div', 'mvs20-knobs');
  const momBtn = el('button', 'mvs20-momentary-btn', 'TRIG SW') as HTMLButtonElement;
  momBtn.addEventListener('pointerdown', () => {
    momBtn.classList.add('is-on');
    audioEngine.setParam(ID, 'momentaryPressed', true);
  });
  const releaseMom = () => {
    momBtn.classList.remove('is-on');
    audioEngine.setParam(ID, 'momentaryPressed', false);
  };
  momBtn.addEventListener('pointerup', releaseMom);
  momBtn.addEventListener('pointerleave', releaseMom);

  outKnobs.append(
    createKnob({ id: ID, param: 'masterVol', label: 'VOLUME', min: 0, max: 1, defaultValue: 0.8, size: 'lg', style: 'mvs20' }),
    momBtn
  );
  outBox.appendChild(outKnobs);

  botRow.append(eg1Box, eg2Box, outBox);
  controlsSide.append(topRow, midRow, botRow);

  // RIGHT SIDE: INTERACTIVE SVG PATCHBAY
  const patchSide = el('div', 'mvs20-patchbay');
  const pbHead = el('div', 'mvs20-pb-head');
  pbHead.appendChild(el('span', 'mvs20-mod-title', 'SEMI-MODULAR PATCHBAY'));
  const clearBtn = el('button', 'mvs20-clear-cables', 'Wypnij kable') as HTMLButtonElement;
  pbHead.appendChild(clearBtn);

  const pbHint = el('div', 'mvs20-pb-hint', 'Kliknij gniazdo WYJŚCIA → potem WEJŚCIA (kliknij kabel by usunąć)');

  const pbStage = el('div', 'mvs20-pb-stage');
  const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
  svg.classList.add('mvs20-cable-svg');

  const jacksGrid = el('div', 'mvs20-jacks-cols');
  const srcCol = el('div', 'mvs20-jack-col');
  srcCol.appendChild(el('div', 'mvs20-col-cap', 'OUTPUTS (MOD)'));
  const dstCol = el('div', 'mvs20-jack-col');
  dstCol.appendChild(el('div', 'mvs20-col-cap', 'INPUTS (DEST)'));

  let pendingSource: Mvs20PatchCable['from'] | null = null;
  const srcJacks = new Map<Mvs20PatchCable['from'], HTMLButtonElement>();
  const dstJacks = new Map<Mvs20PatchCable['to'], HTMLButtonElement>();

  const drawCables = () => {
    while (svg.firstChild) svg.removeChild(svg.firstChild);
    const stageRect = pbStage.getBoundingClientRect();
    if (stageRect.width === 0) return;

    const cables = audioEngine.getMvs20Cables();
    cables.forEach((c, idx) => {
      const sBtn = srcJacks.get(c.from);
      const dBtn = dstJacks.get(c.to);
      if (!sBtn || !dBtn) return;
      const sr = sBtn.getBoundingClientRect();
      const dr = dBtn.getBoundingClientRect();
      const x1 = sr.left - stageRect.left + sr.width / 2;
      const y1 = sr.top - stageRect.top + sr.height / 2;
      const x2 = dr.left - stageRect.left + dr.width / 2;
      const y2 = dr.top - stageRect.top + dr.height / 2;
      const sag = 35 + (idx % 3) * 18;
      const cx = (x1 + x2) / 2;
      const cy = Math.max(y1, y2) + sag;

      const path = document.createElementNS('http://www.w3.org/2000/svg', 'path');
      path.setAttribute('d', `M ${x1} ${y1} Q ${cx} ${cy} ${x2} ${y2}`);
      path.setAttribute('stroke', CABLE_COLORS[idx % CABLE_COLORS.length]);
      path.setAttribute('stroke-width', '4.5');
      path.setAttribute('fill', 'none');
      path.setAttribute('stroke-linecap', 'round');
      path.style.cursor = 'pointer';
      path.style.pointerEvents = 'stroke';
      path.addEventListener('click', () => {
        const next = audioEngine.getMvs20Cables().filter((_, k) => k !== idx);
        audioEngine.setMvs20Cables(next);
        renderCableList();
        requestAnimationFrame(drawCables);
      });
      svg.appendChild(path);
    });
  };

  const cableList = el('div', 'mvs20-cable-list');
  const renderCableList = () => {
    cableList.innerHTML = '';
    const cables = audioEngine.getMvs20Cables();
    if (cables.length === 0) {
      cableList.appendChild(el('span', 'mvs20-no-cables', 'Brak wpiętych kabli'));
      return;
    }
    cables.forEach((c, idx) => {
      const chip = el('button', 'mvs20-cable-chip', `${c.from} → ${c.to} ×`) as HTMLButtonElement;
      chip.style.borderColor = CABLE_COLORS[idx % CABLE_COLORS.length];
      chip.addEventListener('click', () => {
        const next = audioEngine.getMvs20Cables().filter((_, k) => k !== idx);
        audioEngine.setMvs20Cables(next);
        renderCableList();
        requestAnimationFrame(drawCables);
      });
      cableList.appendChild(chip);
    });
  };

  for (const s of PATCH_SOURCES) {
    const row = el('div', 'mvs20-jack-row');
    const jack = el('button', 'mvs20-jack-socket is-out') as HTMLButtonElement;
    jack.title = `Wyjście ${s.label}`;
    jack.addEventListener('click', () => {
      srcJacks.forEach((b) => b.classList.remove('is-selected'));
      if (pendingSource === s.id) {
        pendingSource = null;
      } else {
        pendingSource = s.id;
        jack.classList.add('is-selected');
      }
    });
    srcJacks.set(s.id, jack);
    row.append(el('span', 'mvs20-jack-lbl', s.label), jack);
    srcCol.appendChild(row);
  }

  for (const d of PATCH_DESTS) {
    const row = el('div', 'mvs20-jack-row');
    const jack = el('button', 'mvs20-jack-socket is-in') as HTMLButtonElement;
    jack.title = `Wejście ${d.label}`;
    jack.addEventListener('click', () => {
      if (!pendingSource) return;
      const current = audioEngine.getMvs20Cables();
      const exists = current.some((c) => c.from === pendingSource && c.to === d.id);
      if (!exists) {
        audioEngine.setMvs20Cables([...current, { from: pendingSource, to: d.id }]);
      }
      pendingSource = null;
      srcJacks.forEach((b) => b.classList.remove('is-selected'));
      renderCableList();
      requestAnimationFrame(drawCables);
    });
    dstJacks.set(d.id, jack);
    row.append(jack, el('span', 'mvs20-jack-lbl', d.label));
    dstCol.appendChild(row);
  }

  clearBtn.addEventListener('click', () => {
    audioEngine.setMvs20Cables([]);
    pendingSource = null;
    srcJacks.forEach((b) => b.classList.remove('is-selected'));
    renderCableList();
    requestAnimationFrame(drawCables);
  });

  jacksGrid.append(srcCol, dstCol);
  pbStage.append(jacksGrid, svg);
  patchSide.append(pbHead, pbHint, pbStage, cableList);

  panel.append(controlsSide, patchSide);
  root.appendChild(panel);

  renderCableList();
  requestAnimationFrame(drawCables);
  return root;
}
