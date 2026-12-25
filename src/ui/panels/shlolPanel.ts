import { audioEngine, type StepPositions } from '../../audio/engine.ts';
import type { InstrumentMeta } from '../../state/instruments.ts';
import {
  createBpmControlWithDawSync,
  createFader,
  createFaderWithSync,
  createKnob,
  createPanelHeader,
  createSelector,
  el,
} from '../controls.ts';
import { setBtnIconLabel } from '../icons.ts';
import { fmtExpTime, fmtPeriodHz } from '../timeFormat.ts';

const ID = 'shlol';
const NOTE_NAMES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
function fmtNote(midi: number): string {
  return `${NOTE_NAMES[((midi % 12) + 12) % 12]}${Math.floor(midi / 12) - 1}`;
}

export function renderShLolPanel(meta: InstrumentMeta, onRerender: () => void): HTMLElement {
  const root = el('div', 'hw-chassis theme-shlol');
  root.appendChild(createPanelHeader(meta, onRerender));

  const chassis = el('div', 'shlol-faceplate');

  const topStrip = el('div', 'shlol-top-strip');
  topStrip.innerHTML =
    '<span class="sh-logo">SH-LOL</span><span class="sh-badge">MONOPHONIC SYNTHESIZER · CEM3340 + IR3109</span>';
  chassis.appendChild(topStrip);

  const sections = el('div', 'shlol-sections');

  // 1. MODULATOR
  const secMod = el('div', 'shlol-section is-narrow');
  secMod.appendChild(el('div', 'shlol-sec-title', 'MODULATOR'));
  const modBody = el('div', 'shlol-controls');
  modBody.append(
    createFaderWithSync({
      id: ID,
      param: 'lfoRate',
      syncParam: 'lfoSync',
      label: 'RATE',
      min: 0,
      max: 1,
      defaultValue: 0.3,
      style: 'shlol',
      heightPx: 149,
      format: (v) => fmtPeriodHz(0.15, 120, v),
    }),
    createSelector({
      id: ID,
      param: 'lfoShape',
      label: 'WAVE',
      vertical: true,
      options: [
        { value: 'tri', label: '△' },
        { value: 'square', label: '⊓' },
        { value: 'sh', label: 'RND' },
        { value: 'saw', label: '⋀╲' },
      ],
      defaultValue: 'tri',
    })
  );
  secMod.appendChild(modBody);

  // 2. VCO
  const secVco = el('div', 'shlol-section is-wide');
  secVco.appendChild(el('div', 'shlol-sec-title', 'VCO'));
  const vcoBody = el('div', 'shlol-controls');
  const vcoSubKnobs = el('div', 'shlol-vco-knobs-col');
  vcoSubKnobs.append(
    createKnob({ id: ID, param: 'tune', label: 'TUNE', min: -1, max: 1, defaultValue: 0, bipolar: true, size: 'md', style: 'acidBass303' }),
    createKnob({ id: ID, param: 'portamento', label: 'PORTA', min: 0, max: 1, defaultValue: 0.04, size: 'md', style: 'acidBass303', format: (v) => fmtExpTime(v, 0.002, 0.85, 2.2) })
  );
  vcoBody.append(
    createSelector({
      id: ID,
      param: 'range',
      label: 'RANGE',
      vertical: true,
      options: [
        { value: '16', label: "16'" },
        { value: '8', label: "8'" },
        { value: '4', label: "4'" },
        { value: '2', label: "2'" },
      ],
      defaultValue: '8',
    }),
    createFader({ id: ID, param: 'vcoMod', label: 'MOD', min: 0, max: 1, defaultValue: 0, style: 'shlol', heightPx: 168 }),
    createFader({ id: ID, param: 'pwmAmt', label: 'PW', min: 0, max: 1, defaultValue: 0.4, style: 'shlol', heightPx: 168 }),
    createSelector({
      id: ID,
      param: 'pwmSource',
      label: 'PW SRC',
      vertical: true,
      options: [
        { value: 'lfo', label: 'LFO' },
        { value: 'man', label: 'MAN' },
        { value: 'env', label: 'ENV' },
      ],
      defaultValue: 'lfo',
    }),
    vcoSubKnobs
  );
  secVco.appendChild(vcoBody);

  // 3. SOURCE MIXER
  const secMix = el('div', 'shlol-section is-wide');
  secMix.appendChild(el('div', 'shlol-sec-title', 'SOURCE MIXER'));
  const mixBody = el('div', 'shlol-controls');
  mixBody.append(
    createFader({ id: ID, param: 'pulseLevel', label: '⊓ PLS', min: 0, max: 1, defaultValue: 0.7, style: 'shlol', heightPx: 168 }),
    createFader({ id: ID, param: 'sawLevel', label: '⋀╲ SAW', min: 0, max: 1, defaultValue: 0.8, style: 'shlol', heightPx: 168 }),
    createFader({ id: ID, param: 'subLevel', label: 'SUB', min: 0, max: 1, defaultValue: 0.65, style: 'shlol', heightPx: 168 }),
    createSelector({
      id: ID,
      param: 'subMode',
      label: 'SUB OCT',
      vertical: true,
      options: [
        { value: '1oct', label: '-1 OCT' },
        { value: '2oct_sq', label: '-2 SQ' },
        { value: '2oct_pulse', label: '-2 PLS' },
      ],
      defaultValue: '1oct',
    }),
    createFader({ id: ID, param: 'noiseLevel', label: 'NOISE', min: 0, max: 1, defaultValue: 0, style: 'shlol', heightPx: 168 })
  );
  secMix.appendChild(mixBody);

  // 4. VCF
  const secVcf = el('div', 'shlol-section is-wide');
  secVcf.appendChild(el('div', 'shlol-sec-title', 'VCF'));
  const vcfBody = el('div', 'shlol-controls');
  vcfBody.append(
    createFader({ id: ID, param: 'cutoff', label: 'FREQ', min: 0, max: 1, defaultValue: 0.42, style: 'shlol', ledColor: '#ef476f', heightPx: 168 }),
    createFader({ id: ID, param: 'resonance', label: 'RES', min: 0, max: 1, defaultValue: 0.35, style: 'shlol', heightPx: 168 }),
    createFader({ id: ID, param: 'envAmt', label: 'ENV', min: 0, max: 1, defaultValue: 0.6, style: 'shlol', heightPx: 168 }),
    createFader({ id: ID, param: 'modAmt', label: 'MOD', min: 0, max: 1, defaultValue: 0.05, style: 'shlol', heightPx: 168 }),
    createFader({ id: ID, param: 'kbdTrack', label: 'KYBD', min: 0, max: 1, defaultValue: 0.5, style: 'shlol', heightPx: 168 })
  );
  secVcf.appendChild(vcfBody);

  // 5. VCA & ENV
  const secEnv = el('div', 'shlol-section is-wide');
  secEnv.appendChild(el('div', 'shlol-sec-title', 'VCA & ENV'));
  const envBody = el('div', 'shlol-controls');
  envBody.append(
    createSelector({
      id: ID,
      param: 'vcaMode',
      label: 'VCA',
      vertical: true,
      options: [
        { value: 'env', label: 'ENV' },
        { value: 'gate', label: 'GATE' },
      ],
      defaultValue: 'env',
    }),
    createFader({ id: ID, param: 'attack', label: 'A', min: 0, max: 1, defaultValue: 0.005, style: 'shlol', heightPx: 168, format: (v) => fmtExpTime(v, 0.002, 3.5, 2.4) }),
    createFader({ id: ID, param: 'decay', label: 'D', min: 0, max: 1, defaultValue: 0.32, style: 'shlol', heightPx: 168, format: (v) => fmtExpTime(v, 0.005, 5.0, 2.4) }),
    createFader({ id: ID, param: 'sustain', label: 'S', min: 0, max: 1, defaultValue: 0.35, style: 'shlol', heightPx: 168 }),
    createFader({ id: ID, param: 'release', label: 'R', min: 0, max: 1, defaultValue: 0.25, style: 'shlol', heightPx: 168, format: (v) => fmtExpTime(v, 0.005, 5.0, 2.4) }),
    createFader({ id: ID, param: 'masterVol', label: 'VOL', min: 0, max: 1, defaultValue: 0.8, style: 'shlol', heightPx: 168 })
  );
  secEnv.appendChild(envBody);

  sections.append(secMod, secVco, secMix, secVcf, secEnv);
  chassis.appendChild(sections);

  // ARPEGGIATOR & 16-STEP SEQUENCER STRIP
  const seqBar = el('div', 'shlol-seq-strip');
  const seqControls = el('div', 'shlol-seq-ctrls');
  const playBtn = el('button', 'shlol-play-btn') as HTMLButtonElement;
  playBtn.type = 'button';
  const updatePlay = () => {
    const p = audioEngine.isShLolPlaying();
    setBtnIconLabel(playBtn, p ? 'stop' : 'play', p ? 'STOP SEQ' : 'PLAY SEQ', 12);
    playBtn.classList.toggle('is-playing', p);
  };
  updatePlay();
  const unsubPlayCh = audioEngine.onChannelsChange(() => {
    if (!playBtn.isConnected) {
      unsubPlayCh();
      return;
    }
    updatePlay();
  });
  const unsubPlayParam = audioEngine.onParamChange((instId, key) => {
    if (!playBtn.isConnected) {
      unsubPlayParam();
      return;
    }
    if (instId === ID && key === 'seqPlaying') updatePlay();
  });
  playBtn.addEventListener('click', () => {
    audioEngine.ensureStarted().then(() => {
      audioEngine.setShLolPlaying(!audioEngine.isShLolPlaying());
      updatePlay();
    });
  });

  let recActive = false;
  let recStep = 0;

  const recBtn = el('button', 'shlol-rec-btn', '● REC') as HTMLButtonElement;
  recBtn.type = 'button';
  recBtn.title = 'STEP REC: włącz i graj na klawiaturze PC/MIDI/ekranowej aby wpisywać nuty krok po kroku';

  const stDnBtn = el('button', 'sh-util-btn', 'ALL −ST') as HTMLButtonElement;
  stDnBtn.type = 'button';
  stDnBtn.title = 'Transponuj całą sekwencję −1 półton';
  const stUpBtn = el('button', 'sh-util-btn', 'ALL +ST') as HTMLButtonElement;
  stUpBtn.type = 'button';
  stUpBtn.title = 'Transponuj całą sekwencję +1 półton';
  const octDnBtn = el('button', 'sh-util-btn is-oct', 'ALL −OCT') as HTMLButtonElement;
  octDnBtn.type = 'button';
  octDnBtn.title = 'Transponuj całą sekwencję −1 oktawę (−12 półtonów)';
  const octUpBtn = el('button', 'sh-util-btn is-oct', 'ALL +OCT') as HTMLButtonElement;
  octUpBtn.type = 'button';
  octUpBtn.title = 'Transponuj całą sekwencję +1 oktawę (+12 półtonów)';
  const rndBtn = el('button', 'sh-util-btn', 'RND') as HTMLButtonElement;
  rndBtn.type = 'button';
  rndBtn.title = 'Wylosuj kwaśny motyw 3003/101';

  const utilBox = el('div', 'shlol-seq-utils');
  utilBox.append(recBtn, stDnBtn, stUpBtn, octDnBtn, octUpBtn, rndBtn);

  seqControls.append(
    playBtn,
    utilBox,
    createSelector({
      id: ID,
      param: 'arpMode',
      label: 'ARPEGGIATOR',
      options: [
        { value: 'off', label: 'OFF' },
        { value: 'up', label: 'UP' },
        { value: 'down', label: 'DOWN' },
        { value: 'updown', label: 'U/D' },
      ],
      defaultValue: 'off',
    }),
    createBpmControlWithDawSync({ id: ID, label: 'CLOCK BPM', min: 40, max: 240, step: 1, defaultValue: 126, size: 'sm', style: 'acidBass303', format: (v) => `${Math.round(v)}` })
  );

  const notes = audioEngine.getShLolNotes();
  const noteStrip = el('div', 'shlol-note-strip');
  const stepCells: HTMLElement[] = [];
  const stepLabels: HTMLElement[] = [];

  const updateStepNote = (idx: number, midi: number) => {
    const clamped = Math.max(24, Math.min(72, Math.round(midi)));
    notes[idx] = clamped;
    stepLabels[idx].textContent = fmtNote(clamped);
    audioEngine.setShLolNote(idx, clamped);
  };

  const syncRecHighlight = () => {
    recBtn.classList.toggle('is-recording', recActive);
    recBtn.textContent = recActive ? `● REC ${recStep + 1}` : '● REC';
    stepCells.forEach((c, idx) => {
      c.classList.toggle('is-rec', recActive && idx === recStep);
    });
  };

  recBtn.addEventListener('click', () => {
    recActive = !recActive;
    if (recActive) recStep = 0;
    syncRecHighlight();
  });

  stDnBtn.addEventListener('click', () => {
    for (let k = 0; k < 16; k++) updateStepNote(k, (notes[k] ?? 36) - 1);
  });
  stUpBtn.addEventListener('click', () => {
    for (let k = 0; k < 16; k++) updateStepNote(k, (notes[k] ?? 36) + 1);
  });
  octDnBtn.addEventListener('click', () => {
    for (let k = 0; k < 16; k++) updateStepNote(k, (notes[k] ?? 36) - 12);
  });
  octUpBtn.addEventListener('click', () => {
    for (let k = 0; k < 16; k++) updateStepNote(k, (notes[k] ?? 36) + 12);
  });
  rndBtn.addEventListener('click', () => {
    const acidScale = [0, 0, 3, 5, 7, 10, 12, 12, 15];
    const base = 36;
    for (let k = 0; k < 16; k++) {
      const iv = acidScale[Math.floor(Math.random() * acidScale.length)];
      const oct = Math.random() < 0.25 ? 12 : 0;
      updateStepNote(k, base + iv + oct);
    }
  });

  for (let i = 0; i < 16; i++) {
    const cell = el('div', 'shlol-step-cell');
    cell.title = 'Kliknij ±STEP lub ±OCT, albo przeciągnij nutę / użyj kółka · W trybie ● REC kliknij krok';
    const lbl = el('div', 'shlol-step-note', fmtNote(notes[i] ?? 36));
    const stepBtns = el('div', 'shlol-step-btns');
    const stDn = el('button', 'sh-nbtn is-step', '−1') as HTMLButtonElement;
    stDn.type = 'button';
    stDn.title = 'Krok −1 półton';
    const stUp = el('button', 'sh-nbtn is-step', '+1') as HTMLButtonElement;
    stUp.type = 'button';
    stUp.title = 'Krok +1 półton';
    stDn.addEventListener('click', (e) => {
      e.stopPropagation();
      updateStepNote(i, (notes[i] ?? 36) - 1);
    });
    stUp.addEventListener('click', (e) => {
      e.stopPropagation();
      updateStepNote(i, (notes[i] ?? 36) + 1);
    });
    stepBtns.append(stDn, stUp);

    const octBtns = el('div', 'shlol-step-btns');
    const ocDn = el('button', 'sh-nbtn is-oct', '−O') as HTMLButtonElement;
    ocDn.type = 'button';
    ocDn.title = 'Oktawa w dół (−12 półtonów)';
    const ocUp = el('button', 'sh-nbtn is-oct', '+O') as HTMLButtonElement;
    ocUp.type = 'button';
    ocUp.title = 'Oktawa w górę (+12 półtonów)';
    ocDn.addEventListener('click', (e) => {
      e.stopPropagation();
      updateStepNote(i, (notes[i] ?? 36) - 12);
    });
    ocUp.addEventListener('click', (e) => {
      e.stopPropagation();
      updateStepNote(i, (notes[i] ?? 36) + 12);
    });
    octBtns.append(ocDn, ocUp);

    cell.addEventListener('wheel', (e) => {
      e.preventDefault();
      const delta = (e.deltaY < 0 ? 1 : -1) * (e.shiftKey ? 12 : 1);
      updateStepNote(i, (notes[i] ?? 36) + delta);
    }, { passive: false });

    cell.addEventListener('pointerdown', (e) => {
      if ((e.target as HTMLElement).closest('.sh-nbtn')) return;
      const startY = e.clientY;
      const startNote = notes[i] ?? 36;
      let dragged = false;
      cell.setPointerCapture(e.pointerId);
      const onMove = (mv: PointerEvent) => {
        const dy = startY - mv.clientY;
        if (Math.abs(dy) >= 4) dragged = true;
        if (!dragged) return;
        const stepPx = mv.shiftKey ? 18 : 7;
        const semitones = Math.round(dy / stepPx) * (mv.shiftKey ? 12 : 1);
        updateStepNote(i, startNote + semitones);
      };
      const onUp = () => {
        cell.removeEventListener('pointermove', onMove);
        cell.removeEventListener('pointerup', onUp);
        cell.removeEventListener('pointercancel', onUp);
        if (!dragged && recActive) {
          recStep = i;
          syncRecHighlight();
        }
      };
      cell.addEventListener('pointermove', onMove);
      cell.addEventListener('pointerup', onUp);
      cell.addEventListener('pointercancel', onUp);
    });

    cell.append(el('span', 'shlol-step-idx', String(i + 1)), lbl, stepBtns, octBtns);
    stepCells.push(cell);
    stepLabels.push(lbl);
    noteStrip.appendChild(cell);
  }

  const unsub = audioEngine.onSteps((pos: StepPositions) => {
    if (!root.isConnected) {
      unsub();
      return;
    }
    stepCells.forEach((c, idx) => {
      c.classList.toggle('is-active', idx === pos.shlol && audioEngine.isShLolPlaying());
    });
  });

  const unsubRec = audioEngine.onNoteTrigger((midi, activeId) => {
    if (!root.isConnected) {
      unsubRec();
      return;
    }
    if (!recActive || activeId !== ID) return;
    updateStepNote(recStep, midi);
    recStep = (recStep + 1) & 15;
    syncRecHighlight();
  });

  seqBar.append(seqControls, noteStrip);
  chassis.appendChild(seqBar);
  root.appendChild(chassis);
  return root;
}
