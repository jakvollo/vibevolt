import type { InstrumentMeta } from '../../state/instruments.ts';
import { themeManager } from '../../state/themeRegistry.ts';
import { createDualDeckVisualizer, upgradeSectionTitlesToBakedCanvas } from '../bakedRenderer.ts';
import { renderCcarp2600Panel } from './carp2600Panel.ts';
import { renderXd7Panel } from './xd7Panel.ts';
import { renderVp8000Panel } from './vp8000Panel.ts';
import { renderVuno106Panel } from './vuno106Panel.ts';
import { renderLeanDrumPanel } from './leandrumPanel.ts';
import { renderModelVPanel } from './modelvPanel.ts';
import { renderMvs20Panel } from './mvs20Panel.ts';
import { renderOvXaPanel } from './ovxaPanel.ts';
import { renderProfit5Panel } from './profit5Panel.ts';
import { renderShLolPanel } from './shlolPanel.ts';
import { renderD808Panel } from './d808Panel.ts';
import { renderD909Panel } from './d909Panel.ts';
import { renderXpandaPanel } from './xpandaPanel.ts';
import { renderVdsVPanel } from './vdsvPanel.ts';

type PanelRenderer = (meta: InstrumentMeta, onRerender: () => void) => HTMLElement;

const PANEL_RENDERERS: Record<string, PanelRenderer> = {
  modelv: renderModelVPanel,
  vp8000: renderVp8000Panel,
  mvs20: renderMvs20Panel,
  profit5: renderProfit5Panel,
  vuno106: renderVuno106Panel,
  ovxa: renderOvXaPanel,
  shlol: renderShLolPanel,
  xd7: renderXd7Panel,
  carp2600: renderCcarp2600Panel,
  xpanda: renderXpandaPanel,
  d808: renderD808Panel,
  d909: renderD909Panel,
  leandrum: renderLeanDrumPanel,
  vdsv: renderVdsVPanel,
};

export function renderInstrumentPanel(meta: InstrumentMeta, onRerender: () => void): HTMLElement {
  const fn = PANEL_RENDERERS[meta.id] ?? renderModelVPanel;
  const panelEl = fn(meta, onRerender);

  upgradeSectionTitlesToBakedCanvas(panelEl, meta.id);

  const layout = themeManager.getActiveLayout();
  panelEl.classList.toggle('has-side-cheeks', layout.layout.showSideCheeks);
  panelEl.classList.toggle('is-dual-deck', layout.layout.showTopVisualizers);

  const header = panelEl.querySelector('.synth-panel-header');

  // Collect all panel body children (cabinet / faceplate) below the header
  const bodyChildren: Element[] = [];
  Array.from(panelEl.children).forEach((ch) => {
    if (ch !== header) {
      bodyChildren.push(ch);
    }
  });

  if (layout.layout.showTopVisualizers) {
    const vis = createDualDeckVisualizer(meta.id, onRerender);
    if (header && header.nextSibling) {
      panelEl.insertBefore(vis, header.nextSibling);
    } else {
      panelEl.appendChild(vis);
    }
  }

  // Fixed 1:1 Panel Stage: never dynamically rescale individual panels relative to sibling UI bars;
  // stageWrap scrolls cleanly whenever panels exceed available background viewport.
  const stageWrap = document.createElement('div');
  stageWrap.className = 'hw-faceplate-stage';
  const innerWrap = document.createElement('div');
  innerWrap.className = 'hw-faceplate-inner';
  innerWrap.style.transform = 'none';

  for (const ch of bodyChildren) {
    innerWrap.appendChild(ch);
  }
  stageWrap.appendChild(innerWrap);
  panelEl.appendChild(stageWrap);

  return panelEl;
}
