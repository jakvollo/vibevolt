import { audioEngine, type StepPositions } from '../../audio/engine.ts';
import type { InstrumentMeta } from '../../state/instruments.ts';
import { createBpmControlWithDawSync, createKnob, createPanelHeader, createSwitch, el } from '../controls.ts';
import { setBtnIconLabel } from '../icons.ts';
import { fmtExpTime, fmtTimeSec } from '../timeFormat.ts';

const ID = 'd808';

const VOICE_TRACKS: { id: string; label: string; short: string }[] = [
  { id: 'bd', label: 'BASS DRUM', short: 'BD' },
  { id: 'sd', label: 'SNARE DRUM', short: 'SD' },
  { id: 'lt', label: 'LOW TOM', short: 'LT' },
  { id: 'mt', label: 'MID TOM', short: 'MT' },
  { id: 'ht', label: 'HI TOM', short: 'HT' },
  { id: 'rs', label: 'RIM SHOT', short: 'RS' },
  { id: 'cp', label: 'HAND CLAP', short: 'CP' },
  { id: 'cb', label: 'COW BELL', short: 'CB' },
  { id: 'cy', label: 'CYMBAL', short: 'CY' },
  { id: 'oh', label: 'OPEN HAT', short: 'OH' },
  { id: 'ch', label: 'CLOSED HAT', short: 'CH' },
];

export function renderD808Panel(meta: InstrumentMeta, onRerender: () => void): HTMLElement {
  const root = el('div', 'hw-chassis theme-d808');
  root.appendChild(createPanelHeader(meta, onRerender));

  const chassis = el('div', 'd808-faceplate');

  // Top Charcoal Voice Strip
  const strip = el('div', 'd808-voice-strip');

  const makeStripCol = (title: string, children: HTMLElement[], accent = '#f77f00', trigPad?: string) => {
    const col = el('div', 'd808-col');
    const hdr = el('div', 'd808-col-hdr', title);
    hdr.style.borderBottomColor = accent;
    const body = el('div', 'd808-col-knobs');
    body.append(...children);
    col.append(hdr, body);
    if (trigPad) {
      const trig = el('button', 'd808-col-trig', 'HIT') as HTMLButtonElement;
      trig.title = `Uderz ${title}`;
      trig.style.borderTopColor = accent;
      trig.addEventListener('pointerdown', () => audioEngine.triggerDrumPad(ID, trigPad, 1.0));
      col.appendChild(trig);
    } else {
      col.appendChild(el('div', 'd808-col-foot', 'DYN'));
    }
    return col;
  };

  strip.append(
    makeStripCol('AC', [
      createKnob({ id: ID, param: 'accentLevel', label: 'LEVEL', min: 0, max: 1, defaultValue: 0.8, size: 'md', style: 'd808', accent: '#d9483b' }),
    ], '#d9483b'),
    makeStripCol('BD', [
      createKnob({ id: ID, param: 'bdLevel', label: 'LEVEL', min: 0, max: 1, defaultValue: 0.9, size: 'sm', style: 'd808', accent: '#f77f00' }),
      createKnob({ id: ID, param: 'bdTone', label: 'TONE', min: 0, max: 1, defaultValue: 0.45, size: 'sm', style: 'd808' }),
      createKnob({ id: ID, param: 'bdDecay', label: 'DECAY', min: 0, max: 1, defaultValue: 0.65, size: 'sm', style: 'd808', format: (v) => fmtExpTime(v, 0.065, 1.18, 2.1) }),
    ], '#d9483b', 'bd'),
    makeStripCol('SD', [
      createKnob({ id: ID, param: 'sdLevel', label: 'LEVEL', min: 0, max: 1, defaultValue: 0.85, size: 'sm', style: 'd808', accent: '#f77f00' }),
      createKnob({ id: ID, param: 'sdTone', label: 'TONE', min: 0, max: 1, defaultValue: 0.5, size: 'sm', style: 'd808' }),
      createKnob({ id: ID, param: 'sdSnappy', label: 'SNAPPY', min: 0, max: 1, defaultValue: 0.72, size: 'sm', style: 'd808' }),
    ], '#f77f00', 'sd'),
    makeStripCol('LT/LC', [
      createKnob({ id: ID, param: 'ltLevel', label: 'LEVEL', min: 0, max: 1, defaultValue: 0.8, size: 'sm', style: 'd808', accent: '#f77f00' }),
      createKnob({ id: ID, param: 'ltTuning', label: 'TUNING', min: 0, max: 1, defaultValue: 0.45, size: 'sm', style: 'd808' }),
      createSwitch({ id: ID, param: 'ltConga', label: 'CONGA', defaultValue: false, variant: 'led-amber' }),
    ], '#f77f00', 'lt'),
    makeStripCol('MT/MC', [
      createKnob({ id: ID, param: 'mtLevel', label: 'LEVEL', min: 0, max: 1, defaultValue: 0.8, size: 'sm', style: 'd808', accent: '#f77f00' }),
      createKnob({ id: ID, param: 'mtTuning', label: 'TUNING', min: 0, max: 1, defaultValue: 0.5, size: 'sm', style: 'd808' }),
      createSwitch({ id: ID, param: 'mtConga', label: 'CONGA', defaultValue: false, variant: 'led-amber' }),
    ], '#eab308', 'mt'),
    makeStripCol('HT/HC', [
      createKnob({ id: ID, param: 'htLevel', label: 'LEVEL', min: 0, max: 1, defaultValue: 0.8, size: 'sm', style: 'd808', accent: '#f77f00' }),
      createKnob({ id: ID, param: 'htTuning', label: 'TUNING', min: 0, max: 1, defaultValue: 0.55, size: 'sm', style: 'd808' }),
      createSwitch({ id: ID, param: 'htConga', label: 'CONGA', defaultValue: false, variant: 'led-amber' }),
    ], '#eab308', 'ht'),
    makeStripCol('RS/CL', [
      createKnob({ id: ID, param: 'rsLevel', label: 'LEVEL', min: 0, max: 1, defaultValue: 0.75, size: 'md', style: 'd808', accent: '#f77f00' }),
      createSwitch({ id: ID, param: 'rsClaves', label: 'CLAVES', defaultValue: false, variant: 'led-amber' }),
    ], '#e5e7eb', 'rs'),
    makeStripCol('CP', [
      createKnob({ id: ID, param: 'cpLevel', label: 'LEVEL', min: 0, max: 1, defaultValue: 0.8, size: 'md', style: 'd808', accent: '#f77f00' }),
    ], '#e5e7eb', 'cp'),
    makeStripCol('CB', [
      createKnob({ id: ID, param: 'cbLevel', label: 'LEVEL', min: 0, max: 1, defaultValue: 0.7, size: 'md', style: 'd808', accent: '#f77f00' }),
    ], '#e5e7eb', 'cb'),
    makeStripCol('CY', [
      createKnob({ id: ID, param: 'cyLevel', label: 'LEVEL', min: 0, max: 1, defaultValue: 0.7, size: 'sm', style: 'd808', accent: '#f77f00' }),
      createKnob({ id: ID, param: 'cyTone', label: 'TONE', min: 0, max: 1, defaultValue: 0.5, size: 'sm', style: 'd808' }),
      createKnob({ id: ID, param: 'cyDecay', label: 'DECAY', min: 0, max: 1, defaultValue: 0.55, size: 'sm', style: 'd808', format: (v) => fmtTimeSec(0.35 + v * 0.95) }),
    ], '#eab308', 'cy'),
    makeStripCol('OH', [
      createKnob({ id: ID, param: 'ohLevel', label: 'LEVEL', min: 0, max: 1, defaultValue: 0.75, size: 'md', style: 'd808', accent: '#f77f00' }),
      createKnob({ id: ID, param: 'ohDecay', label: 'DECAY', min: 0, max: 1, defaultValue: 0.5, size: 'md', style: 'd808', format: (v) => fmtTimeSec(0.09 + v * 0.51) }),
    ], '#eab308', 'oh'),
    makeStripCol('CH', [
      createKnob({ id: ID, param: 'chLevel', label: 'LEVEL', min: 0, max: 1, defaultValue: 0.8, size: 'md', style: 'd808', accent: '#f77f00' }),
    ], '#e5e7eb', 'ch')
  );

  chassis.appendChild(strip);

  // Middle Transport & Track Selector Bar
  let activeVoice = 'bd';
  let editingAccent = false;

  const midBar = el('div', 'd808-mid-bar');
  const transport = el('div', 'd808-transport');

  const startBtn = el('button', 'd808-start-btn') as HTMLButtonElement;
  const updateStart = () => {
    const p = audioEngine.isDrumPlaying(ID);
    setBtnIconLabel(startBtn, p ? 'stop' : 'play', p ? 'STOP' : 'START', 12);
    startBtn.classList.toggle('is-playing', p);
  };
  updateStart();
  startBtn.addEventListener('click', () => {
    audioEngine.ensureStarted().then(() => {
      const bpm = audioEngine.getEffectiveInstrumentBpm(ID);
      audioEngine.setDrumPlaying(ID, !audioEngine.isDrumPlaying(ID), bpm);
      updateStart();
    });
  });

  const tempoKnob = createBpmControlWithDawSync({
    id: ID,
    param: 'bpm',
    label: 'TEMPO',
    min: 40,
    max: 240,
    step: 1,
    defaultValue: 126,
    style: 'd808',
    accent: '#d9483b',
    format: (v) => `${Math.round(v)}`,
    onChange: (v) => {
      audioEngine.setParam(ID, 'bpm', v);
      if (audioEngine.isDrumPlaying(ID)) audioEngine.setDrumPlaying(ID, true, v);
    },
  });
  const swingKnob = createKnob({ id: ID, param: 'swing', label: 'SWING', min: 0, max: 0.35, defaultValue: 0, size: 'md', style: 'd808' });
  const volKnob = createKnob({ id: ID, param: 'masterVol', label: 'MASTER VOL', min: 0, max: 1, defaultValue: 0.9, size: 'md', style: 'd808' });

  const brandBadge = el('div', 'd808-brand-badge');
  brandBadge.innerHTML = '<span class="tr8-rhythm">Rhythm Composer</span> <span class="tr8-model">8008</span>';

  transport.append(startBtn, tempoKnob, swingKnob, volKnob, brandBadge);

  // Track selector + Instant Trigger Pads
  const trackRow = el('div', 'd808-track-selector');
  const trackBtns: HTMLButtonElement[] = [];
  const stepLeds: HTMLElement[] = [];
  const stepBtns: HTMLButtonElement[] = [];

  const refreshStepButtons = () => {
    const pat = audioEngine.getDrumPattern(ID);
    const acc = audioEngine.getDrumAccents(ID);
    const arr = editingAccent ? acc : pat[activeVoice] ?? [];
    stepBtns.forEach((b, i) => {
      b.classList.toggle('is-step-on', Boolean(arr[i]));
    });
  };

  const accTrackBtn = el('button', 'd808-track-btn is-accent', 'AC') as HTMLButtonElement;
  accTrackBtn.title = 'Edytuj kroki akcentu (Accent)';
  accTrackBtn.addEventListener('click', () => {
    editingAccent = true;
    trackBtns.forEach((b) => b.classList.remove('is-selected'));
    accTrackBtn.classList.add('is-selected');
    refreshStepButtons();
  });
  trackRow.appendChild(accTrackBtn);

  for (const vt of VOICE_TRACKS) {
    const cell = el('div', 'd808-track-cell');
    const selBtn = el('button', 'd808-track-btn', vt.short) as HTMLButtonElement;
    selBtn.title = `Wybierz ścieżkę ${vt.label} do edycji sekwencera`;
    if (vt.id === activeVoice) selBtn.classList.add('is-selected');
    selBtn.addEventListener('click', () => {
      editingAccent = false;
      activeVoice = vt.id;
      accTrackBtn.classList.remove('is-selected');
      trackBtns.forEach((b) => b.classList.remove('is-selected'));
      selBtn.classList.add('is-selected');
      refreshStepButtons();
    });
    trackBtns.push(selBtn);

    const hitBtn = el('button', 'd808-hit-btn', 'HIT') as HTMLButtonElement;
    hitBtn.title = `Uderz ${vt.label}`;
    hitBtn.addEventListener('pointerdown', () => audioEngine.triggerDrumPad(ID, vt.id, 1.0));

    cell.append(selBtn, hitBtn);
    trackRow.appendChild(cell);
  }

  midBar.append(transport, trackRow);
  chassis.appendChild(midBar);

  // Bottom Iconic 16-Step Color Sequencer (4 Red, 4 Orange, 4 Yellow, 4 Ivory)
  const stepBar = el('div', 'd808-step-bar');
  const colors = ['is-red', 'is-orange', 'is-yellow', 'is-ivory'];

  for (let i = 0; i < 16; i++) {
    const colorCls = colors[Math.floor(i / 4)];
    const btn = el('button', `d808-step-key ${colorCls}`) as HTMLButtonElement;
    const led = el('span', 'd808-step-led');
    const num = el('span', 'd808-step-num', String(i + 1));
    btn.append(led, num);
    btn.addEventListener('click', () => {
      if (editingAccent) {
        const cur = audioEngine.getDrumAccents(ID)[i];
        audioEngine.setDrumStep(ID, i, 'bd', Boolean(audioEngine.getDrumPattern(ID).bd?.[i]), !cur);
      } else {
        const cur = Boolean(audioEngine.getDrumPattern(ID)[activeVoice]?.[i]);
        audioEngine.setDrumStep(ID, i, activeVoice, !cur);
      }
      refreshStepButtons();
    });
    stepLeds.push(led);
    stepBtns.push(btn);
    stepBar.appendChild(btn);
  }

  refreshStepButtons();

  const unsub = audioEngine.onSteps((pos: StepPositions) => {
    if (!root.isConnected) {
      unsub();
      return;
    }
    const playing = audioEngine.isDrumPlaying(ID);
    stepBtns.forEach((b, idx) => {
      b.classList.toggle('is-playhead', playing && idx === pos.d808);
    });
  });

  chassis.appendChild(stepBar);
  root.appendChild(chassis);
  return root;
}
