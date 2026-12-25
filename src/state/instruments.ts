export type InstrumentCategory = 'synth' | 'drum';

export interface RevisionOption {
  id: string;
  label: string;
  note: string;
}

export interface InstrumentMeta {
  id: string;
  brand: string;
  parodyName: string;
  subtitle: string;
  tributeTo: string;
  year: number;
  category: InstrumentCategory;
  circuitTag: string;
  accentColor: string;
  supportsEnvImpact: boolean;
  revisions: RevisionOption[];
}

export const INSTRUMENTS: InstrumentMeta[] = [
  {
    id: 'modelv',
    brand: 'Mooo',
    parodyName: 'MOO-D',
    subtitle: '3×VCO Analog Mono',
    tributeTo: '3×VCO 24dB Ladder Mono Synth',
    year: 1970,
    category: 'synth',
    circuitTag: '3×VCO · Discrete Mixer · 24dB Ladder',
    accentColor: '#e08b38',
    supportsEnvImpact: true,
    revisions: [
      { id: 'rev1_discrete', label: 'Rev 1 (Discrete 3046)', note: 'Discrete VCO (higher thermal drift) and rich mixer saturation' },
      { id: 'rev2_ua726', label: 'Rev 2 (μA726 Heated)', note: 'Heated uA726 arrays — tighter tuning stability and cleaner top end' },
    ],
  },
  {
    id: 'vp8000',
    brand: 'Loland',
    parodyName: 'HS8000',
    subtitle: 'HyperSaw & Feedback',
    tributeTo: '7-Osc HyperSaw & Feedback Poly Synth',
    year: 1997,
    category: 'synth',
    circuitTag: 'HyperSaw (7×Saw) · Feedback Osc · 12/24dB SVF',
    accentColor: '#3b9eff',
    supportsEnvImpact: false,
    revisions: [
      { id: 'vp8000_1997', label: 'HS8000 (1997 16-bit)', note: '1997 16-bit DAC quantization with crisp upper-harmonic grit' },
      { id: 'vp8080_1998', label: 'VP-8080 (Clean Rack)', note: 'Rack edition with extra headroom and cleaner bandwidth' },
    ],
  },
  {
    id: 'mvs20',
    brand: 'Cork',
    parodyName: 'MS-XX',
    subtitle: 'Semi-Modular',
    tributeTo: 'Semi-Modular Dual Sallen-Key Mono Synth',
    year: 1978,
    category: 'synth',
    circuitTag: 'Dual Sallen-Key HPF+LPF · Patchbay',
    accentColor: '#e2b640',
    supportsEnvImpact: true,
    revisions: [
      { id: 'rev1_v35', label: 'Rev 1 (V35 Transistor)', note: 'Asymmetric transistor overdrive and screaming resonance' },
      { id: 'rev2_ota', label: 'Rev 2 (LM13600 OTA)', note: 'Cleaner passband with diode-clamped resonance feedback' },
    ],
  },
  {
    id: 'profit5',
    brand: 'Essential',
    parodyName: 'Prompt-5',
    subtitle: '5-Voice Poly-Mod',
    tributeTo: '5-Voice Analog Poly-Mod Synth',
    year: 1978,
    category: 'synth',
    circuitTag: '5-Voice · Poly-Mod · Hard Sync',
    accentColor: '#e05a3a',
    supportsEnvImpact: true,
    revisions: [
      { id: 'rev2_ssm2040', label: 'Rev 2 (SSM2040)', note: 'Warmer, darker 2040 filter and meaty triangle wave' },
      { id: 'rev3_cem3320', label: 'Rev 3 (CEM3320/3340)', note: 'Brighter, sharper 3320 filter and biting Hard Sync' },
    ],
  },
  {
    id: 'vuno106',
    brand: 'Loland',
    parodyName: 'VU106',
    subtitle: '6-Voice DCO + BBD',
    tributeTo: '6-Voice DCO + Analog BBD Chorus Synth',
    year: 1984,
    category: 'synth',
    circuitTag: '6-Voice DCO · IR3109 · MN3009 BBD',
    accentColor: '#4895ef',
    supportsEnvImpact: true,
    revisions: [
      { id: 'vuno106', label: 'VU106 (+3dB HPF)', note: 'Sub-bass boost at HPF pos 0 with smoother IR3109 filter' },
      { id: 'vuno60', label: 'VU-60 (Hot IR3109)', note: 'Hotter OTA filter drive and flat HPF response' },
    ],
  },
  {
    id: 'ovxa',
    brand: 'Overvibe',
    parodyName: 'V-Xa',
    subtitle: '8-Voice Stereo Poly',
    tributeTo: '8-Voice Stereo Analog Poly Synth',
    year: 1980,
    category: 'synth',
    circuitTag: '8-Voice · CEM3320 / Discrete SVF · Pan',
    accentColor: '#3a86ff',
    supportsEnvImpact: true,
    revisions: [
      { id: 'ovxa_12', label: 'V-Xa 12dB (CEM SVF)', note: 'Classic 2-pole 80s brass filter' },
      { id: 'ovxa_24', label: 'V-Xa 24dB (CEM 4-Pole)', note: 'Deep 4-pole slope for wide lush pads' },
      { id: 'svf_12', label: 'Discrete 12dB SVF', note: 'Continuous LP / Notch / HP morph and Bandpass mode' },
    ],
  },
  {
    id: 'shlol',
    brand: 'Loland',
    parodyName: 'SH-LOL',
    subtitle: 'CEM3340 Mono + Seq',
    tributeTo: 'CEM3340 Analog Mono Synth + Step Seq',
    year: 1982,
    category: 'synth',
    circuitTag: 'CEM3340 · Sub · IR3109 · Arp/Seq',
    accentColor: '#f34d38',
    supportsEnvImpact: true,
    revisions: [
      { id: 'stock_gray', label: 'Stock 1982', note: 'Classic IR3109 circuit with TR2 output compensation' },
      { id: 'nova_mod', label: 'NovaMod (Sub→VCF FM)', note: 'Sub-oscillator to VCF FM for aggressive basslines' },
    ],
  },
  {
    id: 'xd7',
    brand: 'Yahaha',
    parodyName: 'XD7',
    subtitle: '16-Voice 6-Op FM',
    tributeTo: '16-Voice 6-Operator Digital FM Synth',
    year: 1983,
    category: 'synth',
    circuitTag: 'YM21280 OPS · 32 Alg · Crystal Locked',
    accentColor: '#2ec4b6',
    supportsEnvImpact: false,
    revisions: [
      { id: 'mk1_12bit', label: 'Mk I (BA9221 12-bit DAC)', note: 'Classic 12-bit converter + 16 kHz Sallen-Key output filter' },
      { id: 'mk2_16bit', label: 'Mk II (16-bit Clean DAC)', note: 'Cleaner 16-bit conversion with lower noise floor' },
    ],
  },
  {
    id: 'carp2600',
    brand: 'CARP',
    parodyName: 'CARP 26',
    subtitle: 'Console + Spring Tank',
    tributeTo: 'Semi-Modular 3×VCO Console Synth',
    year: 1971,
    category: 'synth',
    circuitTag: '3×VCO · Ring Mod · S&H · 4012/4072 VCF · Spring',
    accentColor: '#fb8500',
    supportsEnvImpact: true,
    revisions: [
      { id: 'rev1_4012', label: 'Rev 1 (4012 Ladder)', note: 'Early 4-pole 4012 filter (wide bandwidth, fat low end)' },
      { id: 'rev2_4072', label: 'Rev 2 (4072 CARP)', note: 'Later 4072 module with ~11.8 kHz high-end rolloff' },
    ],
  },
  {
    id: 'xpanda',
    brand: 'Overvibe',
    parodyName: 'X-Panda',
    subtitle: '15-Mode Pole-Mix Matrix',
    tributeTo: '15-Mode Pole-Mix Analog Matrix Synth',
    year: 1984,
    category: 'synth',
    circuitTag: '2×CEM3374 Linear FM · CEM3372 15-Mode VCF · 6-Slot Matrix',
    accentColor: '#58daa4',
    supportsEnvImpact: true,
    revisions: [
      { id: 'xpanda_1984', label: 'X-Panda (6-Voice Classic)', note: 'Classic 6-voice CEM3374/3372 architecture with analog drift' },
      { id: 'vatrix12_mod', label: 'Vatrix-12 (12-Voice Spread)', note: 'Expanded 12-voice polyphony and wider stereo spread' },
    ],
  },
  {
    id: 'd808',
    brand: 'Loland',
    parodyName: '8008',
    subtitle: 'Analog Bridged-T',
    tributeTo: '100% Analog Bridged-T Rhythm Machine',
    year: 1980,
    category: 'drum',
    circuitTag: '100% Analog Bridged-T · 6-Osc Metal',
    accentColor: '#f77f00',
    supportsEnvImpact: true,
    revisions: [
      { id: 'stock_1980', label: 'Stock 1980', note: 'Pure Bridged-T resonators and full Tone/Decay range' },
      { id: 'boom_mod', label: 'Miami Boom Mod', note: 'Extended sub-bass BD tail and warmer master dynamics' },
    ],
  },
  {
    id: 'd909',
    brand: 'Loland',
    parodyName: '9009',
    subtitle: 'Hybrid Analog + PCM',
    tributeTo: 'Hybrid Analog + 6-bit PCM Drum Machine',
    year: 1983,
    category: 'drum',
    circuitTag: 'Analog Kick/Snare + 6-bit ZOH Hats',
    accentColor: '#ff6826',
    supportsEnvImpact: true,
    revisions: [
      { id: 'stock_1983', label: 'Stock 1983', note: 'Classic analog kick dynamics and 6-bit ZOH R-2R DAC' },
      { id: 'techno_clip', label: 'Overdrive Mod', note: 'Diode kick overdrive and harder master punch' },
    ],
  },
  {
    id: 'leandrum',
    brand: 'LeanDrum',
    parodyName: 'LM-V',
    subtitle: '8-bit μ-Law EPROM',
    tributeTo: '8-bit μ-Law EPROM Drum Machine',
    year: 1982,
    category: 'drum',
    circuitTag: 'AM6070 μ-Law DAC · Clock Tuning',
    accentColor: '#56cfe1',
    supportsEnvImpact: true,
    revisions: [
      { id: 'lmv_35khz', label: 'LM-V (35 kHz EPROM)', note: 'Crisper cymbal and snare top end (35 kHz EPROM clock)' },
      { id: 'lmv1_28khz', label: 'LM-V1 (28 kHz Crunch)', note: 'Grittier 28 kHz clock with stronger aliasing crunch' },
    ],
  },
  {
    id: 'vdsv',
    brand: 'Lemons',
    parodyName: 'HEX-V',
    subtitle: 'Analog Hex Drum Brain',
    tributeTo: 'Analog Hexagonal Drum Synthesizer',
    year: 1981,
    category: 'drum',
    circuitTag: 'Tri VCO + Up/Down Bend · SSM2044 · 555 Metal',
    accentColor: '#f64b3a',
    supportsEnvImpact: true,
    revisions: [
      { id: 'vdsv_1981', label: 'HEX-V 1981 (SSM2044)', note: 'Classic hex toms and kick with SSM2044 filter' },
      { id: 'vds7_mod', label: 'VDS-7/8 Hot Mod', note: 'Higher SSM2044 resonance and harder VCA overdrive' },
    ],
  },
  {
    id: 'strina',
    brand: 'Amina',
    parodyName: 'Strina',
    subtitle: 'Divide-Down Strings & Choir',
    tributeTo: '1974 Divide-Down String Machine & Vocal Choir Ensemble',
    year: 1974,
    category: 'synth',
    circuitTag: '12-TOG Divider · Triple-BBD 3-Phase Ensemble · Formant Choir',
    accentColor: '#e09f3e',
    supportsEnvImpact: true,
    revisions: [
      { id: 'strina_1974', label: 'Strina 1974 (Triple-BBD)', note: 'Warm 1974 divide-down string stops + 3-phase 120-deg BBD Ensemble' },
      { id: 'vp33v_1979', label: 'VP-33V Choir Edition', note: 'Enhanced vocal formant choir bank and wider stereo BBD chorus' },
    ],
  },
  {
    id: 'wc259',
    brand: 'Booklet',
    parodyName: 'West 259',
    subtitle: 'Wavefolder & Vactrol LPG',
    tributeTo: '1975 West-Coast Complex Oscillator + Vactrol Low-Pass Gate',
    year: 1975,
    category: 'synth',
    circuitTag: 'Thru-Zero FM · 5-Stage Diode Wavefolder · CdS Vactrol 292 LPG',
    accentColor: '#5baaff',
    supportsEnvImpact: true,
    revisions: [
      { id: 'wc259_1975', label: '259 Classic (Vactrol LPG)', note: 'Organic CdS vactrol woody pluck + 5-stage analog diode wavefolder' },
      { id: 'wc259_hot', label: '259e Hot Folder Mod', note: 'Hotter 7-stage wavefolder harmonics and snappier vactrol response' },
    ],
  },
  {
    id: 'v303', brand: 'VibeVolt', parodyName: '3003', subtitle: 'Acid Bassline',
    tributeTo: 'Monophonic acid bass sequencer', year: 1982, category: 'synth',
    circuitTag: 'Saw / Pulse · Resonant ladder · Slide & Accent',
    accentColor: '#f65335', supportsEnvImpact: true,
    revisions: [{ id: 'acid', label: 'Acid', note: 'Single oscillator bassline' }],
  },
];
