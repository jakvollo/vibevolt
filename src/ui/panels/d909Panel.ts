import { audioEngine, type StepPositions } from '../../audio/engine.ts';
import type { InstrumentMeta } from '../../state/instruments.ts';
import { createBpmControlWithDawSync, createKnob, createPanelHeader, el } from '../controls.ts';
import { setBtnIconLabel } from '../icons.ts';
import { fmtExpTime, fmtTimeSec } from '../timeFormat.ts';

const ID = 'd909';

const VOICES_909 = [
  { id: 'bd', short: 'BD', name: 'BASS DRUM' },
  { id: 'sd', short: 'SD', name: 'SNARE DRUM' },
  { id: 'lt', short: 'LT', name: 'LOW TOM' },
  { id: 'mt', short: 'MT', name: 'MID TOM' },
  { id: 'ht', short: 'HT', name: 'HI TOM' },
  { id: 'rs', short: 'RS', name: 'RIM SHOT' },
  { id: 'cp', short: 'CP', name: 'HAND CLAP' },
  { id: 'ch', short: 'CH', name: 'CLOSED HAT' },
  { id: 'oh', short: 'OH', name: 'OPEN HAT' },
  { id: 'cr', short: 'CR', name: 'CRASH' },
  { id: 'rd', short: 'RD', name: 'RIDE' },
];

export function renderD909Panel(meta: InstrumentMeta, onRerender: () => void): HTMLElement {
  const root = el('div', 'hw-chassis theme-d909');
  root.appendChild(createPanelHeader(meta, onRerender));

  const chassis = el('div', 'd909-faceplate');

  // Top Voice Strip (Analog Kick/Snare/Toms + 6-bit PCM Hats/Crash/Ride)
  const voiceStrip = el('div', 'd909-voice-strip');

  const mkHitPad = (voiceId: string, label = 'HIT') => {
    const pad = el('button', 'd909-col-trig', label) as HTMLButtonElement;
    pad.title = `Uderz ${voiceId.toUpperCase()}`;
    pad.addEventListener('pointerdown', () => audioEngine.triggerDrumPad(ID, voiceId, 1.0));
    return pad;
  };

  const mkCol = (title: string, knobs: HTMLElement[], wrapClass = '') => {
    const col = el('div', 'd909-col');
    const hdr = el('div', 'd909-col-hdr', title);
    const wrap = el('div', `d909-knobs-wrap${wrapClass ? ` ${wrapClass}` : ''}`);
    wrap.append(...knobs);
    col.append(hdr, wrap);
    return col;
  };

  voiceStrip.append(
    mkCol('BASS DRUM', [
      createKnob({ id: ID, param: 'bdTune', label: 'TUNE', min: 0, max: 1, defaultValue: 0.5, size: 'sm', style: 'd909' }),
      createKnob({ id: ID, param: 'bdLevel', label: 'LEVEL', min: 0, max: 1, defaultValue: 0.92, size: 'sm', style: 'd909', accent: '#ff6b35' }),
      createKnob({ id: ID, param: 'bdAttack', label: 'ATTACK', min: 0, max: 1, defaultValue: 0.6, size: 'sm', style: 'd909' }),
      createKnob({ id: ID, param: 'bdDecay', label: 'DECAY', min: 0, max: 1, defaultValue: 0.52, size: 'sm', style: 'd909', format: (v) => fmtExpTime(v, 0.08, 0.56, 1.9) }),
    ]),
    mkCol('SNARE DRUM', [
      createKnob({ id: ID, param: 'sdTune', label: 'TUNE', min: 0, max: 1, defaultValue: 0.5, size: 'sm', style: 'd909' }),
      createKnob({ id: ID, param: 'sdLevel', label: 'LEVEL', min: 0, max: 1, defaultValue: 0.88, size: 'sm', style: 'd909', accent: '#ff6b35' }),
      createKnob({ id: ID, param: 'sdTone', label: 'TONE', min: 0, max: 1, defaultValue: 0.5, size: 'sm', style: 'd909' }),
      createKnob({ id: ID, param: 'sdSnappy', label: 'SNAPPY', min: 0, max: 1, defaultValue: 0.72, size: 'sm', style: 'd909' }),
    ]),
    mkCol('LOW TOM', [
      createKnob({ id: ID, param: 'ltTune', label: 'TUNE', min: 0, max: 1, defaultValue: 0.5, size: 'sm', style: 'd909' }),
      createKnob({ id: ID, param: 'ltLevel', label: 'LEVEL', min: 0, max: 1, defaultValue: 0.8, size: 'sm', style: 'd909', accent: '#ff6b35' }),
      createKnob({ id: ID, param: 'ltDecay', label: 'DECAY', min: 0, max: 1, defaultValue: 0.5, size: 'sm', style: 'd909', format: (v) => fmtTimeSec(0.06 + v * 0.26) }),
      mkHitPad('lt', 'HIT LT'),
    ]),
    mkCol('MID TOM', [
      createKnob({ id: ID, param: 'mtTune', label: 'TUNE', min: 0, max: 1, defaultValue: 0.5, size: 'sm', style: 'd909' }),
      createKnob({ id: ID, param: 'mtLevel', label: 'LEVEL', min: 0, max: 1, defaultValue: 0.8, size: 'sm', style: 'd909', accent: '#ff6b35' }),
      createKnob({ id: ID, param: 'mtDecay', label: 'DECAY', min: 0, max: 1, defaultValue: 0.5, size: 'sm', style: 'd909', format: (v) => fmtTimeSec(0.06 + v * 0.26) }),
      mkHitPad('mt', 'HIT MT'),
    ]),
    mkCol('HI TOM', [
      createKnob({ id: ID, param: 'htTune', label: 'TUNE', min: 0, max: 1, defaultValue: 0.5, size: 'sm', style: 'd909' }),
      createKnob({ id: ID, param: 'htLevel', label: 'LEVEL', min: 0, max: 1, defaultValue: 0.8, size: 'sm', style: 'd909', accent: '#ff6b35' }),
      createKnob({ id: ID, param: 'htDecay', label: 'DECAY', min: 0, max: 1, defaultValue: 0.5, size: 'sm', style: 'd909', format: (v) => fmtTimeSec(0.06 + v * 0.26) }),
      mkHitPad('ht', 'HIT HT'),
    ]),
    mkCol('RIM / CLAP', [
      createKnob({ id: ID, param: 'rsLevel', label: 'RS LVL', min: 0, max: 1, defaultValue: 0.75, size: 'md', style: 'd909' }),
      createKnob({ id: ID, param: 'cpLevel', label: 'CP LVL', min: 0, max: 1, defaultValue: 0.82, size: 'md', style: 'd909', accent: '#ff6b35' }),
    ], 'is-stack'),
    mkCol('HI-HATS (6-BIT)', [
      createKnob({ id: ID, param: 'chLevel', label: 'CH LVL', min: 0, max: 1, defaultValue: 0.78, size: 'sm', style: 'd909', accent: '#ff6b35' }),
      createKnob({ id: ID, param: 'chDecay', label: 'CH DEC', min: 0, max: 1, defaultValue: 0.35, size: 'sm', style: 'd909', format: (v) => fmtExpTime(v, 0.016, 0.085, 1.4) }),
      createKnob({ id: ID, param: 'ohLevel', label: 'OH LVL', min: 0, max: 1, defaultValue: 0.78, size: 'sm', style: 'd909', accent: '#ff6b35' }),
      createKnob({ id: ID, param: 'ohDecay', label: 'OH DEC', min: 0, max: 1, defaultValue: 0.55, size: 'sm', style: 'd909', format: (v) => fmtExpTime(v, 0.08, 0.56, 1.3) }),
    ]),
    mkCol('CRASH / RIDE', [
      createKnob({ id: ID, param: 'crLevel', label: 'CR LVL', min: 0, max: 1, defaultValue: 0.72, size: 'sm', style: 'd909', accent: '#ff6b35' }),
      createKnob({ id: ID, param: 'crTune', label: 'CR TUNE', min: 0, max: 1, defaultValue: 0.5, size: 'sm', style: 'd909' }),
      createKnob({ id: ID, param: 'rdLevel', label: 'RD LVL', min: 0, max: 1, defaultValue: 0.72, size: 'sm', style: 'd909', accent: '#ff6b35' }),
      createKnob({ id: ID, param: 'rdTune', label: 'RD TUNE', min: 0, max: 1, defaultValue: 0.5, size: 'sm', style: 'd909' }),
    ])
  );

  chassis.appendChild(voiceStrip);

  // Mid Transport & Track Selector
  let activeVoice = 'bd';
  let editingAccent = false;

  const midBar = el('div', 'd909-mid-bar');
  const brand = el('div', 'd909-brand-plate');
  brand.innerHTML =
    '<div class="tr9-title">9009</div><div class="tr9-sub">RHYTHM COMPOSER · ANALOG + 6-BIT PCM</div>';

  const startBtn = el('button', 'd909-start-btn') as HTMLButtonElement;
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
    defaultValue: 124,
    style: 'd909',
    accent: '#ff6b35',
    compact: true,
    format: (v) => `${Math.round(v)}`,
    onChange: (v) => {
      audioEngine.setParam(ID, 'bpm', v);
      if (audioEngine.isDrumPlaying(ID)) audioEngine.setDrumPlaying(ID, true, v);
    },
  });
  const shuffleKnob = createKnob({ id: ID, param: 'shuffle', label: 'SHUFFLE', min: 0, max: 0.35, defaultValue: 0.14, size: 'md', style: 'd909' });
  const accKnob = createKnob({ id: ID, param: 'accentLevel', label: 'ACCENT', min: 0, max: 1, defaultValue: 0.8, size: 'md', style: 'd909' });
  const volKnob = createKnob({ id: ID, param: 'masterVol', label: 'VOLUME', min: 0, max: 1, defaultValue: 0.9, size: 'md', style: 'd909' });

  const trackSel = el('div', 'd909-track-row');
  const trackBtns: HTMLButtonElement[] = [];
  const stepBtns: HTMLButtonElement[] = [];

  const refreshSteps = () => {
    const pat = audioEngine.getDrumPattern(ID);
    const acc = audioEngine.getDrumAccents(ID);
    const arr = editingAccent ? acc : pat[activeVoice] ?? [];
    stepBtns.forEach((b, i) => b.classList.toggle('is-step-on', Boolean(arr[i])));
  };

  const accBtn = el('button', 'd909-track-btn is-acc', 'ACC') as HTMLButtonElement;
  accBtn.addEventListener('click', () => {
    editingAccent = true;
    trackBtns.forEach((b) => b.classList.remove('is-selected'));
    accBtn.classList.add('is-selected');
    refreshSteps();
  });
  trackSel.appendChild(accBtn);

  for (const v of VOICES_909) {
    const cell = el('div', 'd909-track-cell');
    const btn = el('button', 'd909-track-btn', v.short) as HTMLButtonElement;
    btn.title = `Wybierz ścieżkę ${v.name} do edycji sekwencera`;
    if (v.id === activeVoice) btn.classList.add('is-selected');
    btn.addEventListener('click', () => {
      editingAccent = false;
      activeVoice = v.id;
      accBtn.classList.remove('is-selected');
      trackBtns.forEach((b) => b.classList.remove('is-selected'));
      btn.classList.add('is-selected');
      refreshSteps();
    });
    trackBtns.push(btn);

    const pad = el('button', 'd909-pad-btn', 'TRIG') as HTMLButtonElement;
    pad.addEventListener('pointerdown', () => audioEngine.triggerDrumPad(ID, v.id, 1.0));
    cell.append(btn, pad);
    trackSel.appendChild(cell);
  }

  midBar.append(brand, startBtn, tempoKnob, shuffleKnob, accKnob, volKnob, trackSel);
  chassis.appendChild(midBar);

  // Bottom 16-Step Clear-Cap Red-LED Sequencer
  const stepBar = el('div', 'd909-step-bar');
  for (let i = 0; i < 16; i++) {
    const b = el('button', 'd909-step-key') as HTMLButtonElement;
    if (i % 4 === 0) b.classList.add('is-quarter');
    b.append(el('span', 'd909-step-led'), el('span', 'd909-step-num', String(i + 1)));
    b.addEventListener('click', () => {
      if (editingAccent) {
        const cur = audioEngine.getDrumAccents(ID)[i];
        audioEngine.setDrumStep(ID, i, 'bd', Boolean(audioEngine.getDrumPattern(ID).bd?.[i]), !cur);
      } else {
        const cur = Boolean(audioEngine.getDrumPattern(ID)[activeVoice]?.[i]);
        audioEngine.setDrumStep(ID, i, activeVoice, !cur);
      }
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
    stepBtns.forEach((b, idx) => b.classList.toggle('is-playhead', playing && idx === pos.d909));
  });

  chassis.appendChild(stepBar);
  root.appendChild(chassis);
  return root;
}
