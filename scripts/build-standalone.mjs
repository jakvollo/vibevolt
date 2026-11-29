import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { execFileSync } from 'node:child_process';

const rootDir = path.resolve(import.meta.dirname, '..');
const distDir = path.join(rootDir, 'dist');
const outStandalone = path.join(distDir, 'vibevolt-standalone.html');
const artifactHtml = process.argv[2] || '';

const tmpWorklet = path.join(os.tmpdir(), 'vg-worklet.iife.js');
const tmpApp = path.join(os.tmpdir(), 'vg-app.iife.js');
const npxCmd = process.platform === 'win32' ? 'npx.cmd' : 'npx';
const execOpts = { cwd: rootDir, stdio: 'inherit', shell: process.platform === 'win32' };

execFileSync(
  npxCmd,
  ['rolldown', 'src/worklet/synth-processor.ts', '-o', tmpWorklet, '-f', 'iife', '--minify'],
  execOpts,
);
execFileSync(
  npxCmd,
  ['rolldown', 'src/main.ts', '-o', tmpApp, '-f', 'iife', '--minify', '--external', './style.css'],
  execOpts,
);

const cssFiles = fs.readdirSync(path.join(distDir, 'assets')).filter((f) => f.endsWith('.css'));
if (cssFiles.length === 0) throw new Error('No built CSS asset found in dist/assets');
const css = fs.readFileSync(path.join(distDir, 'assets', cssFiles[0]), 'utf8');
const workletCode = fs.readFileSync(tmpWorklet, 'utf8');
const appCode = fs.readFileSync(tmpApp, 'utf8');

const safeCss = css.replace(/<\/style>/gi, '<\\/style>');
const safeWorkletJson = JSON.stringify(workletCode).replace(/</g, '\\u003c');
const safeApp = appCode.replace(/<\/script>/gi, '<\\/script>');

const html = `<!doctype html>
<html lang="pl">
  <head>
    <meta charset="UTF-8" />
    <meta name="viewport" content="width=device-width, initial-scale=1.0" />
    <title>VibeVolt — Studio Syntezatorów (Standalone WebUI)</title>
    <style>${safeCss}</style>
  </head>
  <body>
    <div id="app"></div>
    <script>window.__VOLT_WORKLET_CODE__ = ${safeWorkletJson};</script>
    <script>${safeApp}</script>
  </body>
</html>
`;

fs.writeFileSync(outStandalone, html, 'utf8');
console.log(`Built standalone studio HTML: ${outStandalone} (${(html.length / 1024).toFixed(1)} kB)`);

if (artifactHtml) {
  fs.writeFileSync(artifactHtml, html, 'utf8');
  console.log(`Updated artifact studio HTML: ${artifactHtml}`);
}
