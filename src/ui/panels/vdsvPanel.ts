import { audioEngine, type StepPositions } from '../../audio/engine.ts';
import type { InstrumentMeta } from '../../state/instruments.ts';
import { createBpmControlWithDawSync, createKnob, createPanelHeader, el } from '../controls.ts';
import { setBtnIconLabel } from '../icons.ts';
import { fmtExpTime } from '../timeFormat.ts';

const ID = 'vdsv';

const SDS_VOICES: Array<{ id: string; short: string; name: string; color: string; row: 'top' | 'bot' }> = [
  { id: 'ht', short: 'HT', name: 'HI TOM', color: '#ffbe0b', row: 'top' },
  { id: 'mt', short: 'MT', name: 'MID TOM', color: '#fb8500', row: 'top' },
  { id: 'lt', short: 'LT', name: 'LOW TOM', color: '#ff6b35', row: 'top' },
  { id: 'hh', short: 'HH', name: 'HI-HAT', color: '#56cfe1', row: 'top' },
  { id: 'cy', short: 'CY', name: 'CYMBAL', color: '#2ec4b6', row: 'bot' },
  { id: 'sd', short: 'SD', name: 'SNARE DRUM', color: '#ff006e', row: 'bot' },
  { id: 'bd', short: 'BD', name: 'BASS DRUM', color: '#e63946', row: 'bot' },
];

export function renderVdsVPanel(meta: InstrumentMeta, onRerender: () => void): HTMLElement {
  const root = el('div', 'hw-chassis theme-vdsv');
  root.appendChild(createPanelHeader(meta, onRerender));

  const chassis = el('div', 'vdsv-faceplate');

  const topStrip = el('div', 'vdsv-top-strip');
  topStrip.innerHTML =
    '<span class="sds-logo">Lemons VDS-V</span><span class="sds-badge">ANALOG HEX DRUM BRAIN · TRI VCO + UP/DOWN BEND · 2732 EPROM CYMBALS · SSM2044</span>';
  chassis.appendChild(topStrip);

  let selectedVoice = 'bd';
  let seqEditVoice = 'bd';
  let editingAccent = false;

  // TOP DECK: LEFT (7 PLAYABLE HEXAGONAL PADS) | RIGHT (DEDICATED CHANNEL BRAIN MODULE)
  const topDeck = el('div', 'vdsv-top-deck');

  const padStage = el('div', 'vdsv-section vdsv-pads-card');
  padStage.appendChild(el('div', 'vdsv-sec-title', 'HEXAGONAL PADS (CLICK TO PLAY)'));

  const hexRackTop = el('div', 'vdsv-hex-row');
  const hexRackBot = el('div', 'vdsv-hex-row');
  const hexBtnMap = new Map<string, HTMLButtonElement>();

  const channelEditorCard = el('div', 'vdsv-section vdsv-editor-card');
  const editorHdr = el('div', 'vdsv-editor-hdr');
  const editorTitle = el('div', 'vdsv-sec-title', 'VOICE MODULE (SSM2044)');
  const editorBadge = el('span', 'vdsv-voice-badge', 'BASS DRUM (BD)');
  editorHdr.append(editorTitle, editorBadge);
  const editorKnobs = el('div', 'vdsv-editor-knobs');
  const editorHint = el('div', 'vdsv-circuit-hint', 'CARD TOPOLOGY: TRIANGLE VCO + SSM2044 TRANSISTOR NOISE');
  channelEditorCard.append(editorHdr, editorKnobs, editorHint);

  const trackBtns = new Map<string, HTMLButtonElement>();
  let refreshStepButtons = () => {};

  const renderChannelModule = (voiceId: string) => {
    const info = SDS_VOICES.find((v) => v.id === voiceId) ?? SDS_VOICES[6];
    editorBadge.textContent = `${info.name} (${info.short})`;
    editorBadge.style.setProperty('--sds-badge-color', info.color);
    const isMetal = voiceId === 'hh' || voiceId === 'cy';
    editorHint.textContent = isMetal
      ? 'CARD TOPOLOGY: 555 CLOCK → CD4516 PING-PONG → 2732 8-BIT EPROM + OUTPUT HPF'
      : voiceId === 'sd'
      ? 'CARD TOPOLOGY: TRIANGLE VCO + 400Hz HPF NOISE → RESONANT SSM2044 VCF'
      : 'CARD TOPOLOGY: TRIANGLE VCO (DIRECT) + 800Hz HPF NOISE → SWEPT SSM2044 VCF';
    editorKnobs.textContent = '';

    editorKnobs.append(
      createKnob({ id: ID, param: `${voiceId}Pitch`, label: isMetal ? '555 CLK' : 'PITCH', min: 0, max: 1, defaultValue: 0.45, style: 'Analog Poly', size: 'md', accent: info.color }),
      createKnob({ id: ID, param: `${voiceId}Bend`, label: 'SWEEP', min: -1, max: 1, defaultValue: 0.5, bipolar: true, style: 'Analog Poly', size: 'md', accent: info.color }),
      createKnob({
        id: ID,
        param: `${voiceId}Decay`,
        label: 'DECAY',
        min: 0,
        max: 1,
        defaultValue: 0.5,
        style: 'Analog Poly',
        size: 'md',
        accent: info.color,
        format: (v) =>
          voiceId === 'cy'
            ? fmtExpTime(v, 0.065, 2.6, 1.95)
            : voiceId === 'hh'
            ? fmtExpTime(v, 0.022, 0.58, 1.95)
            : fmtExpTime(v, 0.028, voiceId === 'bd' ? 1.05 : voiceId === 'sd' ? 0.88 : 1.35, 1.9),
      }),
      createKnob({ id: ID, param: `${voiceId}Tone`, label: 'FILTER', min: 0, max: 1, defaultValue: 0.6, style: 'Analog Poly', size: 'md', accent: info.color }),
      createKnob({ id: ID, param: `${voiceId}Balance`, label: isMetal ? 'ROM/NSE' : 'NOISE MIX', min: 0, max: 1, defaultValue: 0.35, style: 'Analog Poly', size: 'md', accent: info.color }),
      createKnob({ id: ID, param: `${voiceId}Click`, label: voiceId === 'cy' ? 'BELL' : 'CLICK', min: 0, max: 1, defaultValue: 0.55, style: 'Analog Poly', size: 'md', accent: info.color }),
      createKnob({ id: ID, param: `${voiceId}Level`, label: 'LEVEL', min: 0, max: 1.3, defaultValue: 0.88, style: 'Analog Poly', size: 'md', accent: info.color }),
      createKnob({ id: ID, param: `pan_${voiceId}`, label: 'PAN', min: -1, max: 1, defaultValue: 0, bipolar: true, style: 'Analog Poly', size: 'md', accent: info.color })
    );
  };

  const selectVoice = (voiceId: string) => {
    selectedVoice = voiceId;
    seqEditVoice = voiceId;
    editingAccent = false;
    hexBtnMap.forEach((b, id) => b.classList.toggle('is-selected', id === voiceId));
    trackBtns.forEach((b, id) => b.classList.toggle('is-selected', id === voiceId));
    accTrackBtn.classList.remove('is-selected');
    renderChannelModule(voiceId);
    refreshStepButtons();
  };

  for (const v of SDS_VOICES) {
    const hexBtn = el('button', 'sds-hex-pad') as HTMLButtonElement;
    hexBtn.type = 'button';
    hexBtn.style.setProperty('--hex-color', v.color);
    hexBtn.title = `Uderz ${v.name} (${v.short}) i edytuj parametry`;
    hexBtn.innerHTML = `<span class="sds-hex-inner"><span class="sds-hex-code">${v.short}</span><span class="sds-hex-name">${v.name}</span></span>`;
    if (v.id === selectedVoice) hexBtn.classList.add('is-selected');

    hexBtn.addEventListener('pointerdown', () => {
      audioEngine.triggerDrumPad(ID, v.id, 1.0);
      hexBtn.classList.add('is-hit');
      setTimeout(() => hexBtn.classList.remove('is-hit'), 120);
      selectVoice(v.id);
    });

    hexBtnMap.set(v.id, hexBtn);
    if (v.row === 'top') hexRackTop.appendChild(hexBtn);
    else hexRackBot.appendChild(hexBtn);
  }

  padStage.append(hexRackTop, hexRackBot);
  renderChannelModule(selectedVoice);
  topDeck.append(padStage, channelEditorCard);
  chassis.appendChild(topDeck);

  // MIDDLE TRANSPORT & TRACK SELECTOR
  const midBar = el('div', 'vdsv-mid-bar');
  const transport = el('div', 'vdsv-transport');

  const startBtn = el('button', 'vdsv-start-btn') as HTMLButtonElement;
  startBtn.type = 'button';
  const updateStart = () => {
    const p = audioEngine.isDrumPlaying(ID);
    setBtnIconLabel(startBtn, p ? 'stop' : 'play', p ? 'STOP SEQ' : 'START SEQ', 12);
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

  transport.append(
    startBtn,
    createBpmControlWithDawSync({
      id: ID,
      param: 'bpm',
      label: 'TEMPO',
      min: 40,
      max: 240,
      step: 1,
      defaultValue: 122,
      size: 'sm',
      style: 'Analog Poly',
      accent: '#ffbe0b',
      format: (v) => `${Math.round(v)}`,
      onChange: (v) => {
        audioEngine.setParam(ID, 'bpm', v);
        if (audioEngine.isDrumPlaying(ID)) audioEngine.setDrumPlaying(ID, true, v);
      },
    }),
    createKnob({ id: ID, param: 'shuffle', label: 'SHUFFLE', min: 0, max: 0.35, defaultValue: 0.06, size: 'sm', style: 'Analog Poly' }),
    createKnob({ id: ID, param: 'masterVol', label: 'MASTER', min: 0, max: 1.5, defaultValue: 0.88, size: 'sm', style: 'Analog Poly', accent: '#ffbe0b' })
  );

  const midUtils = el('div', 'vdsv-mid-utils');
  const hitSelBtn = el('button', 'vdsv-util-btn', 'HIT PAD') as HTMLButtonElement;
  hitSelBtn.type = 'button';
  hitSelBtn.title = 'Uderz aktualnie wybrany kanał';
  hitSelBtn.addEventListener('pointerdown', () => {
    audioEngine.triggerDrumPad(ID, selectedVoice, 1.0);
  });
  const fillBtn = el('button', 'vdsv-util-btn', 'TOM FILL') as HTMLButtonElement;
  fillBtn.type = 'button';
  fillBtn.title = 'Wstaw klasyczne przejście na tomach HT → MT → LT (kroki 11–16)';
  fillBtn.addEventListener('click', () => {
    [10, 11].forEach((s) => audioEngine.setDrumStep(ID, s, 'ht', true));
    [12, 13].forEach((s) => audioEngine.setDrumStep(ID, s, 'mt', true));
    [14, 15].forEach((s) => audioEngine.setDrumStep(ID, s, 'lt', true));
    refreshStepButtons();
  });
  const clrTrackBtn = el('button', 'vdsv-util-btn is-clr', 'CLR TRACK') as HTMLButtonElement;
  clrTrackBtn.type = 'button';
  clrTrackBtn.title = 'Wyczyść kroki aktualnej ścieżki';
  clrTrackBtn.addEventListener('click', () => {
    for (let s = 0; s < 16; s++) {
      if (editingAccent) {
        audioEngine.setDrumStep(ID, s, 'bd', Boolean(audioEngine.getDrumPattern(ID).bd?.[s]), false);
      } else {
        audioEngine.setDrumStep(ID, s, seqEditVoice, false);
      }
    }
    refreshStepButtons();
  });
  midUtils.append(hitSelBtn, fillBtn, clrTrackBtn);

  const stepBtns: HTMLButtonElement[] = [];
  refreshStepButtons = () => {
    const pat = audioEngine.getDrumPattern(ID);
    const acc = audioEngine.getDrumAccents(ID);
    const arr = editingAccent ? acc : pat[seqEditVoice] ?? [];
    stepBtns.forEach((b, i) => b.classList.toggle('is-step-on', Boolean(arr[i])));
  };

  const trackStrip = el('div', 'vdsv-track-strip');
  const accTrackBtn = el('button', 'vdsv-track-btn is-accent', 'AC') as HTMLButtonElement;
  accTrackBtn.type = 'button';
  accTrackBtn.title = 'Edytuj akcenty kroków (Accent)';
  accTrackBtn.addEventListener('click', () => {
    editingAccent = true;
    trackBtns.forEach((b) => b.classList.remove('is-selected'));
    accTrackBtn.classList.add('is-selected');
    refreshStepButtons();
  });
  trackStrip.appendChild(accTrackBtn);

  for (const v of [
    SDS_VOICES[6], // BD
    SDS_VOICES[5], // SD
    SDS_VOICES[2], // LT
    SDS_VOICES[1], // MT
    SDS_VOICES[0], // HT
    SDS_VOICES[3], // HH
    SDS_VOICES[4], // CY
  ]) {
    const b = el('button', 'vdsv-track-btn', v.short) as HTMLButtonElement;
    b.type = 'button';
    b.style.setProperty('--tr-accent', v.color);
    b.title = `Wybierz ścieżkę ${v.name}`;
    if (v.id === seqEditVoice) b.classList.add('is-selected');
    b.addEventListener('click', () => selectVoice(v.id));
    trackBtns.set(v.id, b);
    trackStrip.appendChild(b);
  }

  midBar.append(transport, midUtils, trackStrip);
  chassis.appendChild(midBar);

  // BOTTOM 16-STEP SEQUENCER
  const stepBar = el('div', 'vdsv-step-bar');
  for (let i = 0; i < 16; i++) {
    const btn = el('button', `vdsv-step-key ${i % 4 === 0 ? 'is-beat' : ''}`) as HTMLButtonElement;
    btn.type = 'button';
    btn.append(el('span', 'vdsv-step-led'), el('span', 'vdsv-step-num', String(i + 1)));
    btn.addEventListener('click', () => {
      if (editingAccent) {
        const cur = audioEngine.getDrumAccents(ID)[i];
        audioEngine.setDrumStep(ID, i, 'bd', Boolean(audioEngine.getDrumPattern(ID).bd?.[i]), !cur);
      } else {
        const cur = Boolean(audioEngine.getDrumPattern(ID)[seqEditVoice]?.[i]);
        audioEngine.setDrumStep(ID, i, seqEditVoice, !cur);
      }
      refreshStepButtons();
    });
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
    stepBtns.forEach((b, idx) => b.classList.toggle('is-playhead', playing && idx === pos.vdsv));
  });

  chassis.appendChild(stepBar);
  root.appendChild(chassis);
  return root;
}
