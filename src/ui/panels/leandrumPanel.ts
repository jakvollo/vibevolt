import { audioEngine, type StepPositions } from '../../audio/engine.ts';
import type { InstrumentMeta } from '../../state/instruments.ts';
import { createBpmControlWithDawSync, createFader, createKnob, createPanelHeader, el } from '../controls.ts';
import { setBtnIconLabel } from '../icons.ts';
import { fmtExpTime } from '../timeFormat.ts';

const ID = 'leandrum';

const LEAN_CHANNELS: { id: string; label: string; padColor: 'blue' | 'orange' | 'ivory' }[] = [
  { id: 'bd', label: 'BASS', padColor: 'orange' },
  { id: 'sd', label: 'SNARE', padColor: 'orange' },
  { id: 'ss', label: 'SIDESTK', padColor: 'ivory' },
  { id: 'ch', label: 'CL HAT', padColor: 'blue' },
  { id: 'oh', label: 'OP HAT', padColor: 'blue' },
  { id: 'lt', label: 'LO TOM', padColor: 'ivory' },
  { id: 'mt', label: 'MD TOM', padColor: 'ivory' },
  { id: 'ht', label: 'HI TOM', padColor: 'ivory' },
  { id: 'cr', label: 'CRASH', padColor: 'blue' },
  { id: 'rd', label: 'RIDE', padColor: 'blue' },
  { id: 'cb', label: 'COWBEL', padColor: 'ivory' },
  { id: 'cp', label: 'CLAP', padColor: 'orange' },
  { id: 'cab', label: 'CABASA', padColor: 'ivory' },
  { id: 'tam', label: 'TAMB', padColor: 'ivory' },
  { id: 'cga', label: 'CONGA', padColor: 'ivory' },
];

export function renderLeanDrumPanel(meta: InstrumentMeta, onRerender: () => void): HTMLElement {
  const root = el('div', 'hw-chassis theme-leandrum');
  root.appendChild(createPanelHeader(meta, onRerender));

  const cabinet = el('div', 'LeanDrum-wood-cabinet');
  const faceplate = el('div', 'LeanDrum-faceplate');

  // Top Strip: Tuning Knobs + Transport + Branding
  const topBar = el('div', 'LeanDrum-top-bar');

  const tuningSection = el('div', 'LeanDrum-tuning-box');
  tuningSection.appendChild(el('div', 'LeanDrum-sec-title', 'CLOCK TUNING (VARIABLE-RATE EPROM)'));
  const tuneRow = el('div', 'LeanDrum-knobs-row');
  tuneRow.append(
    createKnob({ id: ID, param: 'tuneBass', label: 'BASS TUNE', min: -1, max: 1, defaultValue: 0, bipolar: true, size: 'md', style: 'LeanDrum' }),
    createKnob({ id: ID, param: 'tuneSnare', label: 'SNARE TUNE', min: -1, max: 1, defaultValue: 0, bipolar: true, size: 'md', style: 'LeanDrum' }),
    createKnob({ id: ID, param: 'tuneTom', label: 'TOM TUNE', min: -1, max: 1, defaultValue: 0, bipolar: true, size: 'md', style: 'LeanDrum' }),
    createKnob({ id: ID, param: 'tuneConga', label: 'CONGA TUNE', min: -1, max: 1, defaultValue: 0, bipolar: true, size: 'md', style: 'LeanDrum' }),
    createKnob({ id: ID, param: 'hiHatDecay', label: 'HIHAT DECAY', min: 0, max: 1, defaultValue: 0.45, size: 'md', style: 'LeanDrum', format: (v) => fmtExpTime(v, 0.016, 0.22, 1.8) })
  );
  tuningSection.appendChild(tuneRow);

  const transBox = el('div', 'LeanDrum-transport-box');
  const logo = el('div', 'LeanDrum-logo');
  logo.innerHTML = '<div class="ln-main">LeanDrum LM-V</div><div class="ln-sub">8-BIT μ-LAW AM6070 · EPROM Drum</div>';

  const playBtn = el('button', 'LeanDrum-play-btn') as HTMLButtonElement;
  const updatePlay = () => {
    const p = audioEngine.isDrumPlaying(ID);
    setBtnIconLabel(playBtn, p ? 'stop' : 'play', p ? 'STOP' : 'PLAY', 12);
    playBtn.classList.toggle('is-playing', p);
  };
  updatePlay();
  playBtn.addEventListener('click', () => {
    audioEngine.ensureStarted().then(() => {
      const bpm = audioEngine.getEffectiveInstrumentBpm(ID);
      audioEngine.setDrumPlaying(ID, !audioEngine.isDrumPlaying(ID), bpm);
      updatePlay();
    });
  });

  transBox.append(
    logo,
    playBtn,
    createBpmControlWithDawSync({
      id: ID,
      param: 'bpm',
      label: 'TEMPO',
      min: 40,
      max: 240,
      step: 1,
      defaultValue: 114,
      size: 'md',
      style: 'LeanDrum',
      format: (v) => `${Math.round(v)}`,
      onChange: (v) => {
        audioEngine.setParam(ID, 'bpm', v);
        if (audioEngine.isDrumPlaying(ID)) audioEngine.setDrumPlaying(ID, true, v);
      },
    }),
    createKnob({ id: ID, param: 'shuffle', label: 'SHUFFLE', min: 0, max: 0.35, defaultValue: 0.14, size: 'md', style: 'LeanDrum' }),
    createKnob({ id: ID, param: 'masterVol', label: 'MASTER', min: 0, max: 1, defaultValue: 0.9, size: 'md', style: 'LeanDrum' })
  );

  topBar.append(tuningSection, transBox);
  faceplate.appendChild(topBar);

  // Middle: 15-Channel Console Mixer (Pan Knob + Level Fader + Active Channel Selector + Playable Pad!)
  let activeVoice = 'bd';
  const mixerStrip = el('div', 'LeanDrum-mixer-strip');
  const chSelectBtns: HTMLButtonElement[] = [];
  const stepBtns: HTMLButtonElement[] = [];

  const refreshSteps = () => {
    const pat = audioEngine.getDrumPattern(ID);
    const arr = pat[activeVoice] ?? [];
    stepBtns.forEach((b, i) => b.classList.toggle('is-step-on', Boolean(arr[i])));
  };

  for (const ch of LEAN_CHANNELS) {
    const stripCol = el('div', 'LeanDrum-ch-col');

    const panKnob = createKnob({
      id: ID,
      param: `pan_${ch.id}`,
      label: 'PAN',
      min: -1,
      max: 1,
      defaultValue: 0,
      bipolar: true,
      size: 'sm',
      style: 'LeanDrum',
      format: (v) => (Math.abs(v) < 0.08 ? 'C' : v < 0 ? `L${Math.round(-v * 10)}` : `R${Math.round(v * 10)}`),
    });

    const lvlFader = createFader({
      id: ID,
      param: `lvl_${ch.id}`,
      label: 'GAIN',
      min: 0,
      max: 1.2,
      defaultValue: 0.85,
      style: 'LeanDrum',
      heightPx: 112,
    });

    const selBtn = el('button', 'LeanDrum-seq-sel', ch.label) as HTMLButtonElement;
    if (ch.id === activeVoice) selBtn.classList.add('is-selected');
    selBtn.addEventListener('click', () => {
      activeVoice = ch.id;
      chSelectBtns.forEach((b) => b.classList.remove('is-selected'));
      selBtn.classList.add('is-selected');
      refreshSteps();
    });
    chSelectBtns.push(selBtn);

    const pad = el('button', `LeanDrum-drum-pad color-${ch.padColor}`, ch.label) as HTMLButtonElement;
    pad.addEventListener('pointerdown', () => {
      pad.classList.add('is-hit');
      audioEngine.triggerDrumPad(ID, ch.id, 1.0);
      setTimeout(() => pad.classList.remove('is-hit'), 110);
    });

    stripCol.append(panKnob, lvlFader, selBtn, pad);
    mixerStrip.appendChild(stripCol);
  }
  faceplate.appendChild(mixerStrip);

  // Bottom: 16-Step Sequencer Strip
  const stepBar = el('div', 'LeanDrum-step-bar');
  for (let i = 0; i < 16; i++) {
    const b = el('button', 'LeanDrum-step-btn') as HTMLButtonElement;
    if (i % 4 === 0) b.classList.add('is-quarter');
    b.append(el('span', 'LeanDrum-step-led'), el('span', 'LeanDrum-step-num', String(i + 1)));
    b.addEventListener('click', () => {
      const cur = Boolean(audioEngine.getDrumPattern(ID)[activeVoice]?.[i]);
      audioEngine.setDrumStep(ID, i, activeVoice, !cur);
      refreshSteps();
    });
    stepBtns.push(b);
    stepBar.appendChild(b);
  }

  refreshSteps();

  const unsub = audioEngine.onSteps((pos: StepPositions) => {
    if (!root.isConnected) {
      unsub();
      return;
    }
    const playing = audioEngine.isDrumPlaying(ID);
    stepBtns.forEach((b, idx) => b.classList.toggle('is-playhead', playing && idx === pos.leandrum));
  });

  faceplate.appendChild(stepBar);
  cabinet.appendChild(faceplate);
  root.appendChild(cabinet);
  return root;
}
