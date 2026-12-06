import { mkdirSync, rmSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { serializeVoltPresetFile, toVoltPresetFile } from '../src/state/presetFiles.ts';
import { SYNTH_PRESETS } from '../src/state/presets.ts';

const PRESETS_DIR = join(process.cwd(), 'presets');

rmSync(PRESETS_DIR, { recursive: true, force: true });
mkdirSync(PRESETS_DIR, { recursive: true });

let totalFiles = 0;
for (const [instId, list] of Object.entries(SYNTH_PRESETS)) {
  list.forEach((preset, idx) => {
    const file = toVoltPresetFile(instId, preset, { index: idx, author: 'Factory' });
    const flatName = file.filename.startsWith(`${instId}_`) ? file.filename : `${instId}_${file.filename}`;
    const flatFile = { ...file, filename: flatName };
    writeFileSync(join(PRESETS_DIR, flatName), serializeVoltPresetFile(flatFile), 'utf8');
    totalFiles++;
  });
}

console.log(`Generated ${totalFiles} flat .vgpreset files across ${Object.keys(SYNTH_PRESETS).length} instruments in presets/`);
