export type IconName =
  | 'speaker'
  | 'speakerMute'
  | 'play'
  | 'stop'
  | 'mixer'
  | 'fx'
  | 'save'
  | 'download'
  | 'upload'
  | 'trash'
  | 'chevLeft'
  | 'chevRight'
  | 'chevDown'
  | 'chevUp'
  | 'chip'
  | 'env'
  | 'keyboard'
  | 'panic'
  | 'macro'
  | 'gear'
  | 'close'
  | 'check';

const ICON_PATHS: Record<IconName, string> = {
  speaker:
    '<polygon points="3,9 7,9 11,5 11,15 7,11 3,11"/><path d="M14 7.5a4 4 0 0 1 0 5"/><path d="M16.2 5.2a7 7 0 0 1 0 9.6"/>',
  speakerMute:
    '<polygon points="3,9 7,9 11,5 11,15 7,11 3,11"/><line x1="14" y1="7" x2="18" y2="13"/><line x1="18" y1="7" x2="14" y2="13"/>',
  play: '<polygon points="6,4 16,10 6,16" fill="currentColor" stroke="none"/>',
  stop: '<rect x="5" y="5" width="10" height="10" rx="1.5" fill="currentColor" stroke="none"/>',
  mixer:
    '<line x1="5" y1="3" x2="5" y2="17"/><line x1="10" y1="3" x2="10" y2="17"/><line x1="15" y1="3" x2="15" y2="17"/><rect x="3" y="6" width="4" height="3" rx="0.8" fill="currentColor"/><rect x="8" y="11" width="4" height="3" rx="0.8" fill="currentColor"/><rect x="13" y="5" width="4" height="3" rx="0.8" fill="currentColor"/>',
  fx: '<path d="M2 10c2-5 4-5 6 0s4 5 6 0 2-3 4-1"/>',
  save: '<path d="M4 3h10l3 3v11H4z"/><rect x="7" y="3" width="5" height="4"/><rect x="6.5" y="11" width="7" height="6"/>',
  download:
    '<path d="M10 3v9"/><polyline points="6,9 10,13 14,9"/><path d="M4 16h12"/>',
  upload:
    '<path d="M4 7V4h5l2 2h5v10H4z"/><path d="M10 14V9"/><polyline points="7.5,11.5 10,9 12.5,11.5"/>',
  trash:
    '<polyline points="4,5 16,5"/><path d="M6 5V3h8v2"/><path d="M5 5l1 12h8l1-12"/><line x1="8.5" y1="8" x2="8.5" y2="14"/><line x1="11.5" y1="8" x2="11.5" y2="14"/>',
  chevLeft: '<polyline points="12,5 7,10 12,15"/>',
  chevRight: '<polyline points="8,5 13,10 8,15"/>',
  chevDown: '<polyline points="5,8 10,13 15,8"/>',
  chevUp: '<polyline points="5,12 10,7 15,12"/>',
  chip:
    '<rect x="5" y="5" width="10" height="10" rx="1"/><rect x="8" y="8" width="4" height="4"/><line x1="7" y1="2" x2="7" y2="5"/><line x1="13" y1="2" x2="13" y2="5"/><line x1="7" y1="15" x2="7" y2="18"/><line x1="13" y1="15" x2="13" y2="18"/><line x1="2" y1="7" x2="5" y2="7"/><line x1="2" y1="13" x2="5" y2="13"/><line x1="15" y1="7" x2="18" y2="7"/><line x1="15" y1="13" x2="18" y2="13"/>',
  env: '<path d="M10 3a2 2 0 0 1 2 2v5.3a3.5 3.5 0 1 1-4 0V5a2 2 0 0 1 2-2z"/><line x1="10" y1="8" x2="10" y2="13"/>',
  keyboard:
    '<rect x="2" y="5" width="16" height="10" rx="1.2"/><line x1="6" y1="5" x2="6" y2="11"/><line x1="10" y1="5" x2="10" y2="11"/><line x1="14" y1="5" x2="14" y2="11"/>',
  panic:
    '<circle cx="10" cy="10" r="7"/><line x1="7" y1="7" x2="13" y2="13"/><line x1="13" y1="7" x2="7" y2="13"/>',
  macro:
    '<polygon points="11,2 4,11 10,11 9,18 16,9 10,9" fill="currentColor" stroke="none"/>',
  gear:
    '<circle cx="10" cy="10" r="3"/><path d="M10 2.5v2M10 15.5v2M2.5 10h2M15.5 10h2M4.7 4.7l1.4 1.4M13.9 13.9l1.4 1.4M15.3 4.7l-1.4 1.4M6.1 13.9l-1.4 1.4"/>',
  close:
    '<line x1="5" y1="5" x2="15" y2="15"/><line x1="15" y1="5" x2="5" y2="15"/>',
  check:
    '<polyline points="4,10.5 8,14.5 16,5.5"/>',
};

export function svgIcon(name: IconName, size = 13, className = 'vg-icon'): SVGSVGElement {
  const ns = 'http://www.w3.org/2000/svg';
  const svg = document.createElementNS(ns, 'svg');
  svg.setAttribute('viewBox', '0 0 20 20');
  svg.setAttribute('width', String(size));
  svg.setAttribute('height', String(size));
  svg.setAttribute('fill', 'none');
  svg.setAttribute('stroke', 'currentColor');
  svg.setAttribute('stroke-width', '1.75');
  svg.setAttribute('stroke-linecap', 'round');
  svg.setAttribute('stroke-linejoin', 'round');
  svg.setAttribute('aria-hidden', 'true');
  svg.classList.add(className);
  svg.innerHTML = ICON_PATHS[name] ?? '';
  return svg;
}

export function setBtnIconLabel(
  btn: HTMLElement,
  icon: IconName | null,
  label: string,
  size = 13
): void {
  btn.textContent = '';
  if (icon) {
    btn.appendChild(svgIcon(icon, size));
  }
  if (label) {
    const sp = document.createElement('span');
    sp.className = 'vg-btn-txt';
    sp.textContent = label;
    btn.appendChild(sp);
  }
}
