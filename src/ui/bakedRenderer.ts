import { audioEngine } from '../audio/engine.ts';
import { themeManager, type ColorThemeSpec, type LayoutThemeSpec } from '../state/themeRegistry.ts';

function isDarkColor(hexOrCss: string): boolean {
  const m = /^#([0-9a-f]{3,6})$/i.exec(hexOrCss.trim());
  if (!m) return false;
  let hex = m[1];
  if (hex.length === 3) {
    hex = hex[0] + hex[0] + hex[1] + hex[1] + hex[2] + hex[2];
  }
  const r = parseInt(hex.slice(0, 2), 16);
  const g = parseInt(hex.slice(2, 4), 16);
  const b = parseInt(hex.slice(4, 6), 16);
  const lum = (0.299 * r + 0.587 * g + 0.114 * b) / 255;
  return lum < 0.36;
}

export interface BakedTextOptions {
  mono?: boolean;
  weight?: number;
  uppercase?: boolean;
}

function resolveCanvasFontFamily(mono = false): string {
  return themeManager.getCanvasFontFamily(mono);
}

/**
 * Clean studio vector typography renderer (replaces legacy wireframe EuroSilk / pixel glyphs).
 */
export function drawBakedSilkText(
  g: CanvasRenderingContext2D,
  rawText: string,
  cx: number,
  cy: number,
  size: number,
  color: string,
  align: 'center' | 'left' | 'right' = 'center',
  _typo: LayoutThemeSpec['typography'] = themeManager.getActiveLayout().typography,
  maxWidth?: number,
  withBgPlate = false,
  opts?: BakedTextOptions
): void {
  const text = opts?.uppercase ? String(rawText).toUpperCase() : String(rawText);
  if (!text) return;

  const darkInk = isDarkColor(color);
  const pxSize = Math.max(9.6, size * 1.94);
  const weight = opts?.weight ?? 500;
  const family = resolveCanvasFontFamily(Boolean(opts?.mono));

  g.save();
  g.font = `${weight} ${pxSize.toFixed(1)}px ${family}`;
  g.textAlign = align;
  g.textBaseline = 'top';

  const measuredW = g.measureText(text).width;
  const useMaxW = maxWidth !== undefined && measuredW > maxWidth ? maxWidth : undefined;
  const actualW = useMaxW !== undefined ? useMaxW : measuredW;

  if (withBgPlate && !darkInk) {
    const plateW = actualW + 6;
    const plateX =
      align === 'center' ? cx - plateW / 2 : align === 'right' ? cx - plateW + 3 : cx - 3;
    g.fillStyle = 'rgba(7, 10, 15, 0.72)';
    g.beginPath();
    g.roundRect(plateX, cy - 1.2, plateW, pxSize + 2.2, 2.5);
    g.fill();
  }

  g.fillStyle = color;
  if (useMaxW !== undefined) {
    g.fillText(text, cx, cy, useMaxW);
  } else {
    g.fillText(text, cx, cy);
  }
  g.restore();
}

/**
 * Title renderer for Instrument Titles ("Minimooo Model V", "X-Panda") and "VIBEVOLT" logo.
 */
export function drawRichTitleText(
  g: CanvasRenderingContext2D,
  rawText: string,
  x0: number,
  y0: number,
  dotHeight: number,
  mainColor: string,
  highlightColor = '#f8fafc',
  maxWidth?: number
): void {
  const cleanStr = String(rawText).toUpperCase();
  if (!cleanStr) return;

  g.save();
  const pxSize = Math.max(13.5, dotHeight * 8.2);
  const family = resolveCanvasFontFamily(false);
  g.font = `700 ${pxSize.toFixed(1)}px ${family}`;
  g.textAlign = 'left';
  g.textBaseline = 'top';

  const grad = g.createLinearGradient(x0, y0, x0, y0 + pxSize);
  grad.addColorStop(0, highlightColor);
  grad.addColorStop(0.45, mainColor);
  grad.addColorStop(1, mainColor);

  g.shadowColor = 'rgba(0, 0, 0, 0.55)';
  g.shadowBlur = 2.5;
  g.shadowOffsetY = 1;
  g.fillStyle = grad;

  if (maxWidth !== undefined) {
    g.fillText(cleanStr, x0, y0 - 0.5, maxWidth);
  } else {
    g.fillText(cleanStr, x0, y0 - 0.5);
  }
  g.restore();
}

export interface BakedModVisualRange {
  baseUiNorm: number; // 0..1
  winUiLo: number; // 0..1
  winUiHi: number; // 0..1
  sweepUiLo: number; // 0..1
  sweepUiHi: number; // 0..1
}

export interface BakedKnobRenderParams {
  uiNorm: number; // 0..1
  bipolar: boolean;
  label: string;
  valueText: string;
  size: 'sm' | 'md' | 'lg';
  instrumentId?: string;
  accentOverride?: string;
  isActive: boolean;
  mod?: BakedModVisualRange;
  fontBoost?: number;
}

function drawKnobModRangeArc(
  g: CanvasRenderingContext2D,
  cx: number,
  cy: number,
  modR: number,
  startA: number,
  sweepA: number,
  mod: BakedModVisualRange
): void {
  const winLo = Math.max(0, Math.min(1, Math.min(mod.winUiLo, mod.winUiHi)));
  const winHi = Math.max(0, Math.min(1, Math.max(mod.winUiLo, mod.winUiHi)));
  const swLo = Math.max(0, Math.min(1, Math.min(mod.sweepUiLo, mod.sweepUiHi)));
  const swHi = Math.max(0, Math.min(1, Math.max(mod.sweepUiLo, mod.sweepUiHi)));
  const baseA = startA + Math.max(0, Math.min(1, mod.baseUiNorm)) * sweepA;
  const wLoA = startA + winLo * sweepA;
  const wHiA = startA + winHi * sweepA;
  const sLoA = startA + swLo * sweepA;
  const sHiA = startA + swHi * sweepA;

  g.save();
  g.beginPath();
  g.arc(cx, cy, modR, wLoA, wHiA);
  g.strokeStyle = 'rgba(56, 189, 248, 0.42)';
  g.lineWidth = 2.2;
  g.lineCap = 'round';
  g.stroke();

  if (Math.abs(sHiA - sLoA) > 0.015) {
    g.beginPath();
    g.arc(cx, cy, modR, sLoA, sHiA);
    g.strokeStyle = '#fbbf24';
    g.lineWidth = 2.4;
    g.lineCap = 'round';
    g.stroke();
  }

  g.strokeStyle = '#38bdf8';
  g.lineWidth = 1.25;
  for (const boundA of [wLoA, wHiA]) {
    g.beginPath();
    g.moveTo(cx + Math.cos(boundA) * (modR - 1.5), cy + Math.sin(boundA) * (modR - 1.5));
    g.lineTo(cx + Math.cos(boundA) * (modR + 1.5), cy + Math.sin(boundA) * (modR + 1.5));
    g.stroke();
  }

  g.beginPath();
  g.moveTo(cx + Math.cos(baseA) * (modR - 2.2), cy + Math.sin(baseA) * (modR - 2.2));
  g.lineTo(cx + Math.cos(baseA) * (modR + 2.2), cy + Math.sin(baseA) * (modR + 2.2));
  g.strokeStyle = '#ffffff';
  g.lineWidth = 1.6;
  g.stroke();
  g.restore();
}

export function getKnobDimensions(size: 'sm' | 'md' | 'lg'): { w: number; h: number; r: number; cy: number } {
  if (size === 'sm') return { w: 58, h: 63, r: 15, cy: 19 };
  if (size === 'lg') return { w: 72, h: 74, r: 20.5, cy: 24.5 };
  return { w: 64, h: 67, r: 17.5, cy: 21.5 };
}

export function renderBakedKnobCanvas(canvas: HTMLCanvasElement, p: BakedKnobRenderParams): void {
  const layout = themeManager.getActiveLayout();
  const theme = themeManager.getColorTheme(p.instrumentId);
  const accent = p.accentOverride || theme.accent;
  const { w, h, r, cy } = getKnobDimensions(p.size);
  const cx = w / 2;
  const isXpanda = p.instrumentId === 'xpanda';
  const isLightPanel = false;
  const boost = p.fontBoost ?? (isXpanda ? 1.07 : 1.0);
  const valFontSize = 5.0 * boost;
  const lblFontSize = 5.15 * boost;
  const txtPad = isXpanda ? 2 : 4;

  const dpr = 3;
  if (canvas.width !== Math.round(w * dpr) || canvas.height !== Math.round(h * dpr)) {
    canvas.width = Math.round(w * dpr);
    canvas.height = Math.round(h * dpr);
    canvas.style.width = `${w}px`;
    canvas.style.height = `${h}px`;
  }

  const g = canvas.getContext('2d');
  if (!g) return;
  g.setTransform(dpr, 0, 0, dpr, 0, 0);
  g.clearRect(0, 0, w, h);

  const startA = Math.PI * 0.75;
  const sweepA = Math.PI * 1.5;
  const valA = startA + p.uiNorm * sweepA;
  const zeroA = p.bipolar ? startA + 0.5 * sweepA : startA;

  if (layout.knob.geometry === 'skirted-cap-3d') {
    // =========================================================================
    // MOTYW A: Tonal Matte Studio — Smooth 270deg Track Arc + Anodized Cap
    // =========================================================================
    const trackR = r + 3.0;
    g.lineCap = 'round';
    g.lineWidth = 2.6;
    g.beginPath();
    g.arc(cx, cy, trackR, startA, startA + sweepA);
    g.strokeStyle = isLightPanel ? 'rgba(15, 23, 42, 0.20)' : 'rgba(255, 255, 255, 0.11)';
    g.stroke();

    if (p.bipolar) {
      g.beginPath();
      g.moveTo(cx + Math.cos(zeroA) * (trackR - 1.6), cy + Math.sin(zeroA) * (trackR - 1.6));
      g.lineTo(cx + Math.cos(zeroA) * (trackR + 1.8), cy + Math.sin(zeroA) * (trackR + 1.8));
      g.strokeStyle = isLightPanel ? 'rgba(15, 23, 42, 0.35)' : 'rgba(255, 255, 255, 0.28)';
      g.lineWidth = 1.1;
      g.stroke();

      if (Math.abs(valA - zeroA) > 0.025) {
        g.beginPath();
        g.arc(cx, cy, trackR, Math.min(zeroA, valA), Math.max(zeroA, valA));
        g.strokeStyle = accent;
        g.lineWidth = 2.6;
        g.stroke();
      }
    } else if (p.uiNorm > 0.008) {
      g.beginPath();
      g.arc(cx, cy, trackR, startA, valA);
      g.strokeStyle = accent;
      g.lineWidth = 2.6;
      g.stroke();
    }

    // Soft cast shadow under knob body
    g.beginPath();
    g.arc(cx, cy + 2.0, r, 0, Math.PI * 2);
    g.fillStyle = isLightPanel ? 'rgba(0, 0, 0, 0.24)' : 'rgba(0, 0, 0, 0.50)';
    g.fill();

    // Matte anodized skirt body
    const skirtG = g.createLinearGradient(cx - r, cy - r, cx + r, cy + r);
    skirtG.addColorStop(0, '#2a323f');
    skirtG.addColorStop(0.55, '#191f28');
    skirtG.addColorStop(1, '#10141b');
    g.beginPath();
    g.arc(cx, cy, r, 0, Math.PI * 2);
    g.fillStyle = skirtG;
    g.fill();
    g.strokeStyle = p.isActive ? accent : p.mod ? '#38bdf8' : 'rgba(255, 255, 255, 0.13)';
    g.lineWidth = p.isActive || p.mod ? 1.25 : 0.9;
    g.stroke();

    // Brushed dark-slate anodized inner crown
    const capR = r * 0.71;
    const capG = g.createLinearGradient(cx - capR, cy - capR, cx + capR, cy + capR);
    capG.addColorStop(0, '#363f4e');
    capG.addColorStop(0.52, '#222833');
    capG.addColorStop(1, '#151921');
    g.beginPath();
    g.arc(cx, cy, capR, 0, Math.PI * 2);
    g.fillStyle = capG;
    g.fill();
    g.strokeStyle = 'rgba(255, 255, 255, 0.14)';
    g.lineWidth = 0.75;
    g.stroke();

    // Clean crisp position pointer
    g.beginPath();
    g.moveTo(cx + Math.cos(valA) * (r * 0.24), cy + Math.sin(valA) * (r * 0.24));
    g.lineTo(cx + Math.cos(valA) * (r * 0.92), cy + Math.sin(valA) * (r * 0.92));
    g.strokeStyle = p.isActive ? accent : '#f1f5f9';
    g.lineWidth = 2.15;
    g.lineCap = 'round';
    g.stroke();

    if (p.mod) {
      drawKnobModRangeArc(g, cx, cy, r + 1.9, startA, sweepA, p.mod);
    }

    // Concave matte value readout slot
    const pillW = Math.min(w - (isXpanda ? 2 : 4), Math.max(40, Math.ceil(p.valueText.length * 6.4 * boost + 10)));
    const pillH = 13.5;
    const pillY = Math.round(cy + r - 3.5);
    g.fillStyle = isLightPanel ? 'rgba(15, 23, 42, 0.86)' : 'rgba(7, 10, 15, 0.58)';
    g.strokeStyle = p.isActive ? accent : p.mod ? '#38bdf8' : 'rgba(255, 255, 255, 0.045)';
    g.lineWidth = p.isActive || p.mod ? 1.0 : 0.75;
    g.beginPath();
    g.roundRect(Math.round(cx - pillW / 2), pillY, pillW, pillH, 2.5);
    g.fill();
    g.stroke();

    const valInk = p.isActive ? '#ffffff' : isLightPanel ? '#f1f5f9' : '#b7c4d6';
    const lblInk = p.isActive ? (isLightPanel ? '#c2410c' : accent) : isLightPanel ? '#111827' : '#d5dde8';

    drawBakedSilkText(g, p.valueText, cx, pillY + 1.8, valFontSize, valInk, 'center', layout.typography, pillW - txtPad, false, { weight: 500 });
    drawBakedSilkText(g, p.label, cx, pillY + pillH + 1.6, lblFontSize, lblInk, 'center', layout.typography, w - txtPad, false, { weight: 600 });
  } else {
    // =========================================================================
    // MOTYW B: Dual-Deck Ring — Flat Vector Ring + Value Inside
    // =========================================================================
    const ringR = r + 0.5;

    g.beginPath();
    g.arc(cx, cy, ringR, 0, Math.PI * 2);
    g.fillStyle = theme.lcdBg;
    g.fill();

    g.beginPath();
    g.arc(cx, cy, ringR, startA, startA + sweepA);
    g.strokeStyle = 'rgba(255,255,255,0.14)';
    g.lineWidth = 3.2;
    g.lineCap = 'round';
    g.stroke();

    g.beginPath();
    if (p.bipolar) {
      g.arc(cx, cy, ringR, Math.min(zeroA, valA), Math.max(zeroA, valA));
    } else {
      g.arc(cx, cy, ringR, startA, valA);
    }
    g.strokeStyle = p.isActive ? theme.accent2 : accent;
    g.lineWidth = 3.2;
    g.lineCap = 'round';
    g.stroke();

    if (p.mod) {
      drawKnobModRangeArc(g, cx, cy, r + 2.3, startA, sweepA, p.mod);
    }

    const tipX = cx + Math.cos(valA) * ringR;
    const tipY = cy + Math.sin(valA) * ringR;
    g.beginPath();
    g.arc(tipX, tipY, 2.2, 0, Math.PI * 2);
    g.fillStyle = '#ffffff';
    g.fill();

    const valLen = p.valueText.length;
    const inSize = (valLen >= 6 ? 4.35 : valLen >= 4 ? 4.75 : 5.25) * (isXpanda ? 1.05 : 1.0);
    const valPx = Math.max(9.6, inSize * 1.94);
    drawBakedSilkText(
      g,
      p.valueText,
      cx,
      Math.round(cy - valPx / 2),
      inSize,
      '#f8fafc',
      'center',
      layout.typography,
      ringR * 1.54,
      false,
      { weight: 500 }
    );

    const lblInk = p.isActive ? (isLightPanel ? '#c2410c' : accent) : isLightPanel ? '#111827' : '#d5dde8';
    drawBakedSilkText(
      g,
      p.label,
      cx,
      Math.round(cy + ringR + 4.2),
      lblFontSize,
      lblInk,
      'center',
      layout.typography,
      w - txtPad,
      false,
      { weight: 600 }
    );
  }
}

export interface BakedFaderRenderParams {
  uiNorm: number; // 0..1
  label: string;
  valueText: string;
  orientation: 'vertical' | 'horizontal';
  heightPx?: number;
  instrumentId?: string;
  ledColor?: string;
  isActive: boolean;
  mod?: BakedModVisualRange;
}

export function renderBakedFaderCanvas(canvas: HTMLCanvasElement, p: BakedFaderRenderParams): void {
  const layout = themeManager.getActiveLayout();
  const theme = themeManager.getColorTheme(p.instrumentId);
  const accent = p.ledColor || theme.accent;
  const accentTop = theme.accent2 && theme.accent2 !== accent ? theme.accent2 : '#fde047';
  const isLightPanel = false;

  const isVert = p.orientation === 'vertical';
  const trackLen = p.heightPx ? Math.min(240, Math.max(46, p.heightPx - 14)) : 52;
  const w = isVert ? 40 : 96;
  const h = isVert ? trackLen + 28 : 34;

  const dpr = 3;
  if (canvas.width !== Math.round(w * dpr) || canvas.height !== Math.round(h * dpr)) {
    canvas.width = Math.round(w * dpr);
    canvas.height = Math.round(h * dpr);
    canvas.style.width = `${w}px`;
    canvas.style.height = `${h}px`;
  }

  const g = canvas.getContext('2d');
  if (!g) return;
  g.setTransform(dpr, 0, 0, dpr, 0, 0);
  g.clearRect(0, 0, w, h);

  if (isVert) {
    const cx = Math.round(w / 2);
    const topY = 4;
    const botY = topY + trackLen - 12;
    const span = botY - topY;
    const thumbY = Math.round(botY - p.uiNorm * span);

    g.fillStyle = isLightPanel ? 'rgba(15, 23, 42, 0.25)' : 'rgba(255,255,255,0.16)';
    for (let i = 0; i <= 5; i++) {
      const ty = Math.round(topY + (i / 5) * span);
      g.fillRect(cx - 11, ty, 4, 1);
      g.fillRect(cx + 7, ty, 4, 1);
    }

    // Recessed slot
    g.fillStyle = '#06090f';
    g.strokeStyle = 'rgba(255,255,255,0.11)';
    g.lineWidth = 0.85;
    g.beginPath();
    g.roundRect(cx - 3.2, topY - 2, 6.4, span + 4, 2.5);
    g.fill();
    g.stroke();

    // Colored Gradient Track Fill (from Styl 2)
    const trackGrad = g.createLinearGradient(0, botY, 0, topY);
    trackGrad.addColorStop(0, accent);
    trackGrad.addColorStop(1, accentTop);
    g.fillStyle = trackGrad;
    g.beginPath();
    g.roundRect(cx - 2.0, thumbY, 4.0, Math.max(2, botY - thumbY + 1), 1.6);
    g.fill();

    // Matte Block Rectangular Cap (Styl A) + Colored RimHalo Border (Styl B)
    const capW = layout.controls.faderStyle === 'sculpted-cap' ? 21 : 17;
    const capH = layout.controls.faderStyle === 'sculpted-cap' ? 9.5 : 8;
    const capG = g.createLinearGradient(cx - capW / 2, thumbY - capH / 2, cx - capW / 2, thumbY + capH / 2);
    capG.addColorStop(0, '#4b5563');
    capG.addColorStop(0.52, '#1e2430');
    capG.addColorStop(1, '#334155');
    g.save();
    g.shadowColor = accent;
    g.shadowBlur = p.isActive ? 7 : 3.5;
    g.fillStyle = capG;
    g.strokeStyle = p.isActive ? '#ffffff' : accent;
    g.lineWidth = p.isActive ? 1.55 : 1.25;
    g.beginPath();
    g.roundRect(cx - capW / 2, thumbY - capH / 2, capW, capH, 2);
    g.fill();
    g.stroke();
    g.restore();

    // Crisp center hairline stripe
    g.fillStyle = '#ffffff';
    g.fillRect(cx - capW / 2 + 2.5, thumbY - 0.75, capW - 5, 1.5);

    if (p.mod) {
      const modX = cx + 13;
      const winLoY = Math.round(botY - Math.max(0, Math.min(1, p.mod.winUiLo)) * span);
      const winHiY = Math.round(botY - Math.max(0, Math.min(1, p.mod.winUiHi)) * span);
      const swLoY = Math.round(botY - Math.max(0, Math.min(1, p.mod.sweepUiLo)) * span);
      const swHiY = Math.round(botY - Math.max(0, Math.min(1, p.mod.sweepUiHi)) * span);
      const baseY = Math.round(botY - Math.max(0, Math.min(1, p.mod.baseUiNorm)) * span);
      const wyT = Math.min(winLoY, winHiY);
      const wyB = Math.max(winLoY, winHiY);
      g.fillStyle = 'rgba(56, 189, 248, 0.42)';
      g.fillRect(modX, wyT, 3, Math.max(2, wyB - wyT));
      const syT = Math.min(swLoY, swHiY);
      const syB = Math.max(swLoY, swHiY);
      if (syB - syT >= 1) {
        g.fillStyle = '#fbbf24';
        g.fillRect(modX, syT, 3, Math.max(2, syB - syT));
      }
      g.fillStyle = '#38bdf8';
      g.fillRect(modX - 1, wyT, 5, 1.2);
      g.fillRect(modX - 1, wyB, 5, 1.2);
      g.fillStyle = '#ffffff';
      g.fillRect(cx + 8, baseY, 7, 1.5);
    }

    const valInk = p.isActive ? '#ffffff' : isLightPanel ? '#111827' : '#b7c4d6';
    const lblInk = p.isActive ? accent : isLightPanel ? '#111827' : '#d5dde8';
    drawBakedSilkText(g, p.valueText, cx, botY + 3.2, 4.95, valInk, 'center', layout.typography, w - 3, false, { weight: 500 });
    drawBakedSilkText(g, p.label, cx, botY + 15.8, 5.05, lblInk, 'center', layout.typography, w - 3, false, { weight: 600 });
  } else {
    const leftX = 8;
    const rightX = w - 8;
    const span = rightX - leftX;
    const cy = 11;
    const thumbX = Math.round(leftX + p.uiNorm * span);

    g.fillStyle = '#06090f';
    g.strokeStyle = 'rgba(255,255,255,0.11)';
    g.lineWidth = 0.85;
    g.beginPath();
    g.roundRect(leftX - 2, cy - 3.2, span + 4, 6.4, 2.5);
    g.fill();
    g.stroke();

    const hGrad = g.createLinearGradient(leftX, 0, rightX, 0);
    hGrad.addColorStop(0, accent);
    hGrad.addColorStop(1, accentTop);
    g.fillStyle = hGrad;
    g.beginPath();
    g.roundRect(leftX, cy - 2, Math.max(2, thumbX - leftX), 4, 1.5);
    g.fill();

    // Matte Block Rectangular Cap + Colored RimHalo Border
    const hCapG = g.createLinearGradient(0, cy - 6.5, 0, cy + 6.5);
    hCapG.addColorStop(0, '#4b5563');
    hCapG.addColorStop(0.52, '#1e2430');
    hCapG.addColorStop(1, '#334155');
    g.save();
    g.shadowColor = accent;
    g.shadowBlur = p.isActive ? 7 : 3.5;
    g.fillStyle = hCapG;
    g.strokeStyle = p.isActive ? '#ffffff' : accent;
    g.lineWidth = p.isActive ? 1.55 : 1.25;
    g.beginPath();
    g.roundRect(thumbX - 4.8, cy - 6.5, 9.6, 13, 2);
    g.fill();
    g.stroke();
    g.restore();
    g.fillStyle = '#ffffff';
    g.fillRect(thumbX - 0.75, cy - 4.5, 1.5, 9);

    if (p.mod) {
      const modY = cy - 9;
      const winLoX = Math.round(leftX + Math.max(0, Math.min(1, p.mod.winUiLo)) * span);
      const winHiX = Math.round(leftX + Math.max(0, Math.min(1, p.mod.winUiHi)) * span);
      const swLoX = Math.round(leftX + Math.max(0, Math.min(1, p.mod.sweepUiLo)) * span);
      const swHiX = Math.round(leftX + Math.max(0, Math.min(1, p.mod.sweepUiHi)) * span);
      const baseX = Math.round(leftX + Math.max(0, Math.min(1, p.mod.baseUiNorm)) * span);
      const wxL = Math.min(winLoX, winHiX);
      const wxR = Math.max(winLoX, winHiX);
      g.fillStyle = 'rgba(56, 189, 248, 0.42)';
      g.fillRect(wxL, modY, Math.max(2, wxR - wxL), 2.5);
      const sxL = Math.min(swLoX, swHiX);
      const sxR = Math.max(swLoX, swHiX);
      if (sxR - sxL >= 1) {
        g.fillStyle = '#fbbf24';
        g.fillRect(sxL, modY, Math.max(2, sxR - sxL), 2.5);
      }
      g.fillStyle = '#ffffff';
      g.fillRect(baseX, modY - 1, 1.5, 5);
    }

    drawBakedSilkText(g, `${p.label} ${p.valueText}`, w / 2, 21.5, 5.1, '#d5dde8', 'center', layout.typography, w - 4, false, { weight: 600 });
  }
}

export function renderBakedControlLabelCanvas(
  canvas: HTMLCanvasElement,
  label: string,
  _instrumentId?: string,
  maxWidth = 62
): void {
  const layout = themeManager.getActiveLayout();
  const isLightPanel = false;
  const dpr = 3;
  const h = 15;
  const estW = Math.min(maxWidth, Math.max(36, Math.ceil(label.length * 6.0 + 8)));

  if (canvas.width !== Math.round(estW * dpr) || canvas.height !== Math.round(h * dpr)) {
    canvas.width = Math.round(estW * dpr);
    canvas.height = Math.round(h * dpr);
    canvas.style.width = `${estW}px`;
    canvas.style.height = `${h}px`;
  }
  const g = canvas.getContext('2d');
  if (!g) return;
  g.setTransform(dpr, 0, 0, dpr, 0, 0);
  g.clearRect(0, 0, estW, h);
  drawBakedSilkText(
    g,
    label,
    estW / 2,
    2.5,
    5.05,
    isLightPanel ? '#111827' : '#cbd5e1',
    'center',
    layout.typography,
    estW - 3,
    false,
    { weight: 600 }
  );
}

export function renderBakedSelectorBtnCanvas(
  canvas: HTMLCanvasElement,
  rawLabel: string,
  isActive: boolean,
  instrumentId?: string,
  fgColorOverride?: string
): void {
  const layout = themeManager.getActiveLayout();
  const theme = themeManager.getColorTheme(instrumentId);
  const dpr = 3;

  const trimmed = rawLabel.trim();
  const isPureWave = ['∿', '△', '⋀', '⋀╲', '⊓', '∏', '▮'].includes(trimmed);
  const w = isPureWave ? 22 : Math.max(18, Math.ceil(trimmed.length * 5.8 + 7));
  const h = 16;

  if (canvas.width !== Math.round(w * dpr) || canvas.height !== Math.round(h * dpr)) {
    canvas.width = Math.round(w * dpr);
    canvas.height = Math.round(h * dpr);
    canvas.style.width = `${w}px`;
    canvas.style.height = `${h}px`;
  }

  const g = canvas.getContext('2d');
  if (!g) return;
  g.setTransform(dpr, 0, 0, dpr, 0, 0);
  g.clearRect(0, 0, w, h);

  const fg = fgColorOverride ?? (isActive ? '#ffffff' : '#e2e8f0');

  if (isPureWave) {
    const xL = 3.5;
    const xR = w - 3.5;
    const yT = 3.5;
    const yB = h - 3.5;
    const xM = w / 2;
    const yM = (yT + yB) / 2;

    g.save();
    g.strokeStyle = isActive ? '#ffffff' : theme.accent;
    g.lineWidth = 2.0;
    g.lineCap = 'round';
    g.lineJoin = 'round';
    g.beginPath();
    if (trimmed === '∿') {
      g.moveTo(xL, yM);
      g.bezierCurveTo(xL + 3, yT - 2, xM - 3, yT - 2, xM, yM);
      g.bezierCurveTo(xM + 3, yB + 2, xR - 3, yB + 2, xR, yM);
    } else if (trimmed === '△') {
      g.moveTo(xL, yB); g.lineTo(xM, yT); g.lineTo(xR, yB);
    } else if (trimmed === '⋀') {
      g.moveTo(xL, yB); g.lineTo(xM + 2, yT); g.lineTo(xR - 2, (yT + yB) * 0.55); g.lineTo(xR, yB);
    } else if (trimmed === '⋀╲') {
      g.moveTo(xL, yB); g.lineTo(xR - 2, yT); g.lineTo(xR - 2, yB); g.lineTo(xR, yB);
    } else if (trimmed === '⊓') {
      g.moveTo(xL, yB); g.lineTo(xL, yT); g.lineTo(xM, yT); g.lineTo(xM, yB); g.lineTo(xR, yB);
    } else if (trimmed === '∏') {
      const xW = xL + (xR - xL) * 0.72;
      g.moveTo(xL, yB); g.lineTo(xL, yT); g.lineTo(xW, yT); g.lineTo(xW, yB); g.lineTo(xR, yB);
    } else if (trimmed === '▮') {
      const xN = xL + (xR - xL) * 0.28;
      g.moveTo(xL, yB); g.lineTo(xL, yT); g.lineTo(xN, yT); g.lineTo(xN, yB); g.lineTo(xR, yB);
    }
    g.stroke();
    g.restore();
    return;
  }

  drawBakedSilkText(g, trimmed, w / 2, 3.0, 5.05, fg, 'center', layout.typography, w - 3, false, { weight: 600 });
}

const SECTION_TITLE_SELECTORS = [
  '.Ladder-sec-title',
  '.jp8-sec-title',
  '.mvs20-mod-title',
  '.p5-sec-title',
  '.Vuno-sec-title',
  '.ob-sec-title',
  '.ovxa-sec-title',
  '.sh-sec-title',
  '.shlol-sec-title',
  '.xd7-sec-title',
  '.xd7-op-badge',
  '.arp-mod-hdr',
  '.d808-col-hdr',
  '.d909-sec-title',
  '.d909-col-hdr',
  '.LeanDrum-sec-title',
  '.xpanda-sec-title',
  '.vdsv-sec-title',
  '.fx-mod-title',
  '.Ladder-osc-badge',
  '.Ladder-sub-tag',
].join(',');

export function upgradeSectionTitlesToBakedCanvas(root: HTMLElement, instrumentId?: string): void {
  const nodes = root.querySelectorAll<HTMLElement>(SECTION_TITLE_SELECTORS);
  nodes.forEach((node) => {
    const rawText = (node.dataset.bakedTitle || node.textContent || '').trim();
    if (!rawText) return;
    node.dataset.bakedTitle = rawText;
    node.textContent = '';
    node.classList.add('baked-sec-title-host');

    const canvas = document.createElement('canvas');
    canvas.className = 'baked-sec-title-canvas';
    node.appendChild(canvas);

    const isSubBadge = node.classList.contains('Ladder-osc-badge') || node.classList.contains('Ladder-sub-tag');
    const isXpanda = instrumentId === 'xpanda' || node.classList.contains('xpanda-sec-title');
    const isLightPanel = false;

    const draw = () => {
      const layout = themeManager.getActiveLayout();
      const theme = themeManager.getColorTheme(instrumentId);
      const dpr = 3;
      const fontSize = isSubBadge ? 5.0 : node.classList.contains('d808-col-hdr') ? 5.15 : isXpanda ? 5.85 : 5.45;
      const pxSize = Math.max(9.6, fontSize * 1.94);

      const g = canvas.getContext('2d');
      if (!g) return;
      g.font = `700 ${pxSize.toFixed(1)}px ${resolveCanvasFontFamily(false)}`;
      const measuredW = Math.ceil(g.measureText(rawText).width);
      const estW = isSubBadge ? Math.max(44, measuredW + 12) : Math.max(64, measuredW + 20);
      const estH = isSubBadge ? 15 : isXpanda ? 19 : 17;

      canvas.width = Math.round(estW * dpr);
      canvas.height = Math.round(estH * dpr);
      canvas.style.width = `${estW}px`;
      canvas.style.height = `${estH}px`;

      g.setTransform(dpr, 0, 0, dpr, 0, 0);
      g.clearRect(0, 0, estW, estH);

      if (isSubBadge) {
        drawBakedSilkText(g, rawText, 4, 2.8, fontSize, isLightPanel ? '#111827' : '#dbe4f0', 'left', layout.typography, estW - 8, false, { weight: 700 });
      } else {
        g.beginPath();
        g.arc(6.5, estH / 2, 2.3, 0, Math.PI * 2);
        g.fillStyle = theme.accent;
        g.fill();
        drawBakedSilkText(
          g,
          rawText,
          13,
          isXpanda ? 3.8 : 3.2,
          fontSize,
          isLightPanel ? '#111827' : '#c5d1e0',
          'left',
          layout.typography,
          estW - 15,
          false,
          { weight: 700 }
        );
      }
    };

    draw();
  });
}

// ============================================================================
// DUAL-DECK LIVE 3-SCREEN INTERACTIVE HARDWARE VISUALIZER (Motyw B)
// ============================================================================
const FILTER_KEY_MAP: Record<string, { cut: string; res: string; env?: string }> = {
  modelv: { cut: 'cutoff', res: 'emphasis', env: 'contourAmt' },
  vp8000:   { cut: 'cutoff', res: 'resonance', env: 'fltEnvDepth' },
  mvs20:     { cut: 'lpfCutoff', res: 'lpfPeak', env: 'eg2FilterAmt' },
  profit5: { cut: 'cutoff', res: 'resonance', env: 'fltEnvAmt' },
  vuno106:  { cut: 'cutoff', res: 'resonance', env: 'envAmt' },
  ovxa:     { cut: 'cutoff', res: 'resonance', env: 'fltEnvAmt' },
  shlol:    { cut: 'cutoff', res: 'resonance', env: 'envAmt' },
  xd7:      { cut: 'brightness', res: 'feedback' },
  carp2600:  { cut: 'cutoff', res: 'resonance', env: 'adsrFilterAmt' },
  xpanda:  { cut: 'cutoff', res: 'resonance', env: 'fltEnvAmt' },
  d808:    { cut: 'bdTone', res: 'bdDecay' },
  d909:    { cut: 'bdTune', res: 'bdAttack' },
  leandrum: { cut: 'sdTune', res: 'bdLevel' },
  vdsv:     { cut: 'bdTone', res: 'bdDecay' },
};

const ENV_KEY_MAP: Record<string, { a: string; d: string; s: string; r?: string }> = {
  modelv: { a: 'fltAttack', d: 'fltDecay', s: 'fltSustain' },
  vp8000:   { a: 'ampA', d: 'ampD', s: 'ampS', r: 'ampR' },
  mvs20:     { a: 'eg2Attack', d: 'eg2Decay', s: 'eg2Sustain', r: 'eg2Release' },
  profit5: { a: 'ampA', d: 'ampD', s: 'ampS', r: 'ampR' },
  vuno106:  { a: 'envA', d: 'envD', s: 'envS', r: 'envR' },
  ovxa:     { a: 'ampA', d: 'ampD', s: 'ampS', r: 'ampR' },
  shlol:    { a: 'envA', d: 'envD', s: 'envS', r: 'envR' },
  xd7:      { a: 'op1.attack', d: 'op1.decay', s: 'op2.level' },
  carp2600:  { a: 'adsrA', d: 'adsrD', s: 'adsrS', r: 'adsrR' },
  xpanda:  { a: 'env2Attack', d: 'env2Decay', s: 'env2Sustain', r: 'env2Release' },
  d808:    { a: 'bdTone', d: 'bdDecay', s: 'sdSnappy' },
  d909:    { a: 'bdAttack', d: 'bdDecay', s: 'sdSnappy' },
  leandrum: { a: 'bdLevel', d: 'sdLevel', s: 'chDecay' },
};

export function createDualDeckVisualizer(instrumentId: string, onFilterDragChange?: () => void): HTMLElement {
  const wrap = document.createElement('div');
  wrap.className = 'dual-deck-visualizer';

  const canvas = document.createElement('canvas');
  canvas.className = 'dual-deck-canvas';
  wrap.appendChild(canvas);

  const fltKeys = FILTER_KEY_MAP[instrumentId] ?? FILTER_KEY_MAP.modelv;
  const envKeys = ENV_KEY_MAP[instrumentId] ?? ENV_KEY_MAP.modelv;

  const draw = () => {
    if (!wrap.isConnected) return;
    const layout = themeManager.getActiveLayout();
    const t: ColorThemeSpec = themeManager.getColorTheme(instrumentId);
    const W = 1090;
    const H = 76;
    const dpr = 3;

    if (canvas.width !== Math.round(W * dpr) || canvas.height !== Math.round(H * dpr)) {
      canvas.width = Math.round(W * dpr);
      canvas.height = Math.round(H * dpr);
      canvas.style.height = `${H}px`;
    }

    const g = canvas.getContext('2d');
    if (!g) return;
    g.setTransform(dpr, 0, 0, dpr, 0, 0);
    g.clearRect(0, 0, W, H);

    const gap = 8;
    const boxW = Math.floor((W - gap * 2) / 3);
    const boxH = H - 4;

    const rawCut = Number(audioEngine.getParam(instrumentId, fltKeys.cut, 0.58));
    const rawRes = Number(audioEngine.getParam(instrumentId, fltKeys.res, 0.35));
    const cutVal = Math.max(0, Math.min(1, audioEngine.getEffectiveModValue(`${instrumentId}.${fltKeys.cut}`, rawCut)));
    const resVal = Math.max(0, Math.min(1, audioEngine.getEffectiveModValue(`${instrumentId}.${fltKeys.res}`, rawRes)));

    // SCREEN 1: OSCILLATOR WAVEFORM
    const s1x = 0;
    drawScreenFrame(g, s1x, 2, boxW, boxH, t, '01 // OSCILLATOR WAVEFORM', layout);
    const waveY = 2 + boxH * 0.57;
    const waveAmp = boxH * 0.27;

    g.save();
    g.beginPath();
    for (let px = 10; px < boxW - 10; px += 1.5) {
      const normX = (px - 10) / (boxW - 20);
      const cycles = 3.0 + cutVal * 1.5;
      const ph = normX * cycles * Math.PI * 2;
      const saw = 2 * ((normX * cycles) - Math.floor(0.5 + normX * cycles));
      const pulse = Math.sin(ph) >= (resVal - 0.5) * 0.8 ? 0.85 : -0.85;
      const sub = Math.sin(ph * 0.5);
      const y = waveY + (saw * 0.5 + pulse * 0.3 + sub * 0.2) * waveAmp;
      if (px === 10) g.moveTo(s1x + px, y);
      else g.lineTo(s1x + px, y);
    }
    g.strokeStyle = t.accent2;
    g.lineWidth = 1.8;
    g.stroke();
    g.restore();

    // SCREEN 2: INTERACTIVE FILTER RESPONSE
    const s2x = boxW + gap;
    const hz = Math.round(20 * Math.pow(900, cutVal));
    const hzTxt = hz >= 1000 ? `${(hz / 1000).toFixed(1)}kHz` : `${hz}Hz`;
    drawScreenFrame(g, s2x, 2, boxW, boxH, t, `02 // FILTER (${hzTxt} / ${Math.round(resVal * 100)}%)`, layout);

    const cutX = s2x + 16 + cutVal * (boxW - 36);
    const baseY = 2 + boxH * 0.62;

    g.save();
    g.beginPath();
    for (let px = 4; px <= boxW - 4; px += 2) {
      const cx = s2x + px;
      const dx = (cx - cutX) / Math.max(10, boxW * 0.13);
      const peak = Math.exp(-dx * dx * 3.1) * (resVal * (boxH * 0.42));
      let cy = cx <= cutX ? baseY - peak : baseY - peak + Math.pow(dx, 1.75) * (boxH * 0.34);
      cy = Math.max(18, Math.min(boxH - 4, cy));
      if (px === 4) g.moveTo(cx, cy);
      else g.lineTo(cx, cy);
    }
    g.strokeStyle = t.accent;
    g.lineWidth = 2;
    g.stroke();
    g.lineTo(s2x + boxW - 4, boxH);
    g.lineTo(s2x + 4, boxH);
    g.closePath();
    g.fillStyle = `${t.accent}28`;
    g.fill();

    const handleY = Math.max(20, Math.min(boxH - 8, baseY - resVal * (boxH * 0.42)));
    g.beginPath();
    g.arc(cutX, handleY, 4, 0, Math.PI * 2);
    g.fillStyle = '#ffffff';
    g.fill();
    g.restore();

    // SCREEN 3: CONTOUR ENVELOPE ADSR
    const s3x = (boxW + gap) * 2;
    drawScreenFrame(g, s3x, 2, boxW, boxH, t, '03 // CONTOUR ADSR ENVELOPE', layout);

    const rawA = Number(audioEngine.getParam(instrumentId, envKeys.a, 0.08));
    const rawD = Number(audioEngine.getParam(instrumentId, envKeys.d, 0.42));
    const rawS = Number(audioEngine.getParam(instrumentId, envKeys.s, 0.65));
    const rawR = envKeys.r ? Number(audioEngine.getParam(instrumentId, envKeys.r, 0.35)) : 0.32;
    const aVal = Math.max(0.01, Math.min(1, audioEngine.getEffectiveModValue(`${instrumentId}.${envKeys.a}`, rawA)));
    const dVal = Math.max(0.05, Math.min(1, audioEngine.getEffectiveModValue(`${instrumentId}.${envKeys.d}`, rawD)));
    let sVal = audioEngine.getEffectiveModValue(`${instrumentId}.${envKeys.s}`, rawS);
    if (sVal > 1) sVal = sVal / 100;
    sVal = Math.max(0.05, Math.min(1, sVal));
    const rVal = envKeys.r ? Math.max(0.05, Math.min(1, audioEngine.getEffectiveModValue(`${instrumentId}.${envKeys.r}`, rawR))) : 0.32;

    const p0x = s3x + 12, p0y = boxH - 6;
    const p1x = p0x + 8 + aVal * (boxW * 0.24), p1y = 20;
    const p2x = p1x + 10 + dVal * (boxW * 0.26), p2y = boxH - 6 - sVal * (boxH - 26);
    const p3x = s3x + boxW - 22 - (1 - rVal) * (boxW * 0.16), p3y = p2y;
    const p4x = s3x + boxW - 10, p4y = boxH - 6;

    g.save();
    g.beginPath();
    g.moveTo(p0x, p0y);
    g.lineTo(p1x, p1y);
    g.lineTo(p2x, p2y);
    g.lineTo(p3x, p3y);
    g.lineTo(p4x, p4y);
    g.strokeStyle = t.accent;
    g.lineWidth = 2;
    g.stroke();
    g.lineTo(p0x, p0y);
    g.closePath();
    g.fillStyle = `${t.accent}22`;
    g.fill();
    g.restore();
  };

  let draggingFilter = false;
  const updateFilterFromPointer = (e: PointerEvent) => {
    const rect = canvas.getBoundingClientRect();
    const W = rect.width || 1090;
    const gap = 8;
    const boxW = (W - gap * 2) / 3;
    const s2x = boxW + gap;
    const localX = e.clientX - rect.left - s2x;
    const localY = e.clientY - rect.top;
    const nextCut = Math.max(0, Math.min(1, (localX - 16) / Math.max(20, boxW - 36)));
    const nextRes = Math.max(0, Math.min(1, 1 - (localY - 16) / 52));
    audioEngine.setParam(instrumentId, fltKeys.cut, Number(nextCut.toFixed(4)));
    audioEngine.setParam(instrumentId, fltKeys.res, Number(nextRes.toFixed(4)));
    themeManager.notifyParamTouched(fltKeys.cut, `${Math.round(nextCut * 100)}%`, instrumentId);
    draw();
    onFilterDragChange?.();
  };

  canvas.addEventListener('pointerdown', (e) => {
    const rect = canvas.getBoundingClientRect();
    const W = rect.width || 1090;
    const boxW = (W - 16) / 3;
    const mx = e.clientX - rect.left;
    if (mx >= boxW + 8 && mx <= boxW * 2 + 8) {
      draggingFilter = true;
      canvas.setPointerCapture(e.pointerId);
      updateFilterFromPointer(e);
    }
  });
  canvas.addEventListener('pointermove', (e) => {
    if (draggingFilter) updateFilterFromPointer(e);
  });
  canvas.addEventListener('pointerup', () => {
    draggingFilter = false;
  });

  const unsubTouched = themeManager.onLastTouchedParam(() => draw());
  const unsubTheme = themeManager.onChange(() => draw());
  const unsubMod = audioEngine.onModChange(() => draw());

  const observer = new MutationObserver(() => {
    if (!wrap.isConnected) {
      unsubTouched();
      unsubTheme();
      unsubMod();
      observer.disconnect();
    }
  });
  observer.observe(document.body, { childList: true, subtree: true });

  requestAnimationFrame(draw);
  return wrap;
}

function drawScreenFrame(
  g: CanvasRenderingContext2D,
  x: number,
  y: number,
  w: number,
  h: number,
  t: ColorThemeSpec,
  title: string,
  layout: LayoutThemeSpec
): void {
  g.fillStyle = t.lcdBg;
  g.strokeStyle = t.border;
  g.lineWidth = 1.1;
  g.beginPath();
  g.roundRect(x, y, w, h, 4);
  g.fill();
  g.stroke();

  g.strokeStyle = 'rgba(255,255,255,0.04)';
  g.lineWidth = 1;
  for (let i = 1; i < 4; i++) {
    const gy = Math.round(y + (h / 4) * i);
    g.beginPath(); g.moveTo(x, gy); g.lineTo(x + w, gy); g.stroke();
    const gx = Math.round(x + (w / 4) * i);
    g.beginPath(); g.moveTo(gx, y); g.lineTo(gx, y + h); g.stroke();
  }

  drawBakedSilkText(g, title, x + 8, y + 4.0, 5.1, t.accent, 'left', layout.typography, w - 16, false, { weight: 600 });
}
