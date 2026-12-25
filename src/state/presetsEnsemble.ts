import type { SynthPreset, PresetSlotSpec } from './presets.ts';

const song = { name: 'Midnight Relay', patternChainEnabled: true, patternRepeatCounts: [2, 2, 3, 1] };
const slot = (i: number) => ({ label: 'ABCD'[i], populated: true });
const a = 64, s = 128, r = 268;
const bass = [
  [a+9,r,21,s+9,12,r,16,r,a+9,9,r,19,s+21,16,r,12],
  [a+5,r,17,s+5,9,r,12,r,a+5,5,r,16,s+17,12,r,9],
  [a+7,r,19,s+7,11,r,14,r,a+7,r,14,17,s+19,14,r,11],
  [a+4,r,16,s+4,8,r,11,r,a+16,14,11,r,a+8,r,11,s+8],
];
const lead = [
  [0,0,76,-1,0,72,0,69,-1,0,0,71,72,-1,0,0],
  [0,0,76,-1,0,72,0,69,-1,0,0,67,69,-1,72,0],
  [0,0,74,-1,0,71,0,67,-1,0,0,69,71,-1,0,0],
  [76,-1,0,74,0,71,-1,0,68,-1,0,71,76,0,0,0],
];
const grid = (mask: string) => Array.from(mask, x => x === 'x');
const drums: PresetSlotSpec[] = ['x...x...x...x...', 'x...x...x.x.x...', 'x...x..xx...x...', 'x...x...x.x.....'].map((bd, i) => ({
  ...slot(i),
  drumPattern: {
    bd: grid(bd), sd: grid(i === 3 ? '....x......xx.xx' : '....x.......x...'),
    cp: grid('............x...'), ch: grid(i === 0 ? '..x...x...x...x.' : 'x..xx..xx..xx..x'),
    oh: grid(i === 0 ? '................' : '..x...x...x...x.'),
    rs: grid(i === 2 ? '...x.....x...x..' : '................'),
  },
  drumAccents: grid('x.....x.x...x...'),
}));

export const ENSEMBLE: Record<string, SynthPreset[]> = {
  v303: [{ ...song, category: 'Arp & Seq',
    params: { wave: 'square', bpm: 120, shuffle: 0, cutoff: .31, resonance: .57, envMod: .51,
      decay: .43, accent: .65, overdrive: .09, glideMs: 84, masterVol: .67 },
    v303Steps: bass[0], patternSlots: bass.map((v303Steps,i) => ({ ...slot(i), v303Steps })),
  }],
  shlol: [{ ...song, category: 'Arp & Seq',
    params: { revision: 'stock_gray', range: '8', bpm: 120, sawLevel: .46, pulseLevel: .57,
      subLevel: .09, cutoff: .39, resonance: .36, envAmt: .46, kbdTrack: .38,
      attack: .012, decay: .26, sustain: .24, release: .19, masterVol: .48 },
    shlolNotes: lead[0], patternSlots: lead.map((shlolNotes,i) => ({ ...slot(i), shlolNotes })),
    channelFx: { delayEnabled: true, delayLink: true, delayTimeLSync: false, delayTimeRSync: false,
      delayTimeL: .375, delayTimeR: .375, delayFeedback: .29, delayMix: .19 },
  }],
  d909: [{ ...song, category: 'Drum Kits',
    params: { revision: 'stock_1983', bpm: 120, shuffle: 0, bdDecay: .39, bdAttack: .69 },
    drumPattern: drums[0].drumPattern, drumAccents: drums[0].drumAccents, patternSlots: drums,
  }],
  strina: [{ name: 'Frost Cathedral', category: 'Pad',
    params: { contraLevel: .1, celloLevel: .41, violaLevel: .48, violinLevel: .22, choirLevel: .69,
      choirVowel: .35, crescendo: .46, sustain: .61, brilliance: .43, ensembleMode: 'classic',
      ensDepth: .54, ensRate: .24, stereoWidth: .91, masterVol: .61 },
    channelFx: { reverbEnabled: true, reverbModel: 'ambient_space', reverbSize: .83, reverbDecay: .65, reverbMix: .29 },
  }],
  wc259: [{ name: 'Copper Raindrops', category: 'SFX & Perc',
    params: { waveMorph: .21, foldTimbre: .25, foldSymmetry: .46, modMode: 'track', modWave: 'sine',
      fmIndex: .13, lpgMode: 'both', lpgSpeed: 'med', lpgDecay: .28, strikeAmt: .81,
      f1Attack: .002, f1Decay: .31, f2Attack: .003, f2Decay: .14, f2ToFold: .61, f2ToFm: .27,
      rndToFold: .08, rndToPitch: 0, polyMode: 'poly', masterVol: .59 },
  }],
};

// Keep all parts on one bar map. The first slot doubles as the standalone phrase.
function trio(name: string, bpm: number, repeats: number[], kit: 'vdsv' | 'leandrum',
              low: number[][], high: number[][], patterns: Record<string,string>[],
              bassParams: SynthPreset['params'], leadParams: SynthPreset['params'],
              kitParams: SynthPreset['params'], space: SynthPreset['channelFx']) {
  const chain = { name, patternRepeatCounts: repeats, patternChainEnabled: true };
  const rhythm = patterns.map(({ accent, ...voices }, i) => ({
    ...slot(i), drumAccents: grid(accent),
    drumPattern: Object.fromEntries(Object.entries(voices).map(([id,line]) => [id,grid(line)])),
  }));
  ENSEMBLE.v303.push({ ...chain, category: 'Arp & Seq', params: { bpm, shuffle: 0, ...bassParams },
    v303Steps: low[0], patternSlots: low.map((v303Steps,i) => ({ ...slot(i),v303Steps })) });
  ENSEMBLE.shlol.push({ ...chain, category: 'Arp & Seq', params: { bpm, ...leadParams }, channelFx: space,
    shlolNotes: high[0], patternSlots: high.map((shlolNotes,i) => ({ ...slot(i),shlolNotes })) });
  (ENSEMBLE[kit] ??= []).push({ ...chain, category: 'Drum Kits', params: { bpm, ...kitParams },
    drumPattern: rhythm[0].drumPattern, drumAccents: rhythm[0].drumAccents, patternSlots: rhythm });
}

// Half-time D minor. The upper voice keeps E over Bb, then C# pulls the A7 turnaround home.
trio('Signal Through Fog', 96, [2,2,2,2], 'vdsv', [
  [a+14,s+14,21,r,26,r,21,r,a+14,r,r,17,s+21,24,r,21],
  [a+10,r,17,r,s+22,21,r,17,a+10,r,14,r,17,r,s+22,21],
  [a+5,r,17,r,12,r,s+17,21,a+5,r,12,17,21,r,24,r],
  [a+9,r,16,r,s+21,25,r,21,a+9,r,16,r,13,r,r,s+13],
], [
  [0,0,69,-1,-1,0,72,74,-1,-1,0,0,76,-1,0,0],
  [0,0,69,-1,-1,0,65,69,-1,0,0,72,76,-1,74,0],
  [77,-1,-1,0,76,0,72,-1,69,-1,0,0,67,0,65,0],
  [64,-1,0,67,69,-1,0,72,73,-1,0,0,76,0,73,-1],
], [0,1,2,3].map(i => ({
  bd: ['x.....x...x.....','x.....x....x..x.','x..x..x...x..x..','x.....x...x.....'][i],
  sd: i===3 ? '........x....x..' : '........x.......',
  hh: i===0 ? '..x...x...x...x.' : 'x.x...x.x.x..xx.',
  ht: i===3 ? '...........x....' : '................',
  mt: i===3 ? '............x.x.' : '.....x..........',
  lt: i===3 ? '...............x' : '..............x.',
  cy: i===2 ? 'x...............' : '................', accent:'x.......x.......',
})), { wave:'saw', cutoff:.21, resonance:.53, envMod:.46, decay:.76, accent:.56, overdrive:.045, glideMs:150, masterVol:.72 },
{ revision:'stock_gray', range:'8', sawLevel:.86, pulseLevel:.12, subLevel:.17, cutoff:.42, resonance:.32,
  envAmt:.35, attack:.07, decay:.44, sustain:.48, release:.32, kbdTrack:.44, masterVol:.94 },
{ revision:'vdsv_1981', shuffle:0, bdPitch:.27, bdBend:.45, bdDecay:.52, sdDecay:.55, masterVol:.79 },
{ delayEnabled:true, delayTimeLSync:false, delayTimeRSync:false, delayTimeL:.46875, delayTimeR:.46875,
  delayFeedback:.29, delayMix:.2, reverbEnabled:true, reverbModel:'ambient_space', reverbSize:.75, reverbDecay:.58, reverbMix:.24 });

// Short syncopated responses leave space for the sampled backbeat. C#m7 – F#9 – A – B.
trio('Velvet Circuit', 112, [3,1,2,2], 'leandrum', [
  [a+13,r,25,13,r,16,s+20,23,13,r,r,25,r,20,16,r],
  [a+6,r,18,6,r,10,13,r,a+18,r,22,18,r,16,s+13,10],
  [a+9,r,21,r,9,13,16,r,a+21,r,r,16,r,13,9,10],
  [a+11,r,23,11,r,15,s+18,21,a+11,r,18,r,23,18,r,s+12],
], [
  [0,0,0,68,71,0,73,0,0,76,-1,73,0,0,71,0],
  [0,70,0,73,76,-1,0,80,0,78,0,76,73,0,70,0],
  [0,0,0,69,73,0,76,0,0,80,-1,76,0,73,0,0],
  [0,71,0,75,78,0,75,0,71,-1,0,66,68,0,71,0],
], [0,1,2,3].map(i => ({
  bd:['x..x..x.x..x....','x.....xx..x...x.','x..x....x.x....x','x.....x.x..x.x..'][i],
  sd:i===3 ? '....x.......x..x' : '....x.......x...',
  ch:'x.x..xx.x.x..x..', oh:'..............x.', cp:i===0 ? '............x...' : '....x.......x...',
  cab:i===1 ? '...x.....x.x....' : '................', tam:'..x.......x.....', accent:'x...x...x...x...',
})), { wave:'square', cutoff:.35, resonance:.38, envMod:.48, decay:.29, accent:.74, overdrive:.11, glideMs:69, masterVol:.55 },
{ revision:'stock_gray', range:'8', sawLevel:.09, pulseLevel:.97, subLevel:.21, cutoff:.51, resonance:.2,
  envAmt:.43, attack:.004, decay:.28, sustain:.24, release:.15, kbdTrack:.34, masterVol:1 },
{ revision:'lmv_35khz', shuffle:.09, tuneBass:-.04, tuneSnare:.07 },
{ delayEnabled:true, delayTimeLSync:false, delayTimeRSync:false, delayTimeL:.267857, delayTimeR:.267857,
  delayFeedback:.15, delayMix:.115, reverbEnabled:true, reverbModel:'vrs_room', reverbMix:.11, reverbSize:.3, reverbDecay:.24 });
