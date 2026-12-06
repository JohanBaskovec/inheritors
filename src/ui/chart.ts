import { h } from './dom';

const NS = 'http://www.w3.org/2000/svg';

function svgEl<K extends keyof SVGElementTagNameMap>(tag: K, attrs: Record<string, string | number>) {
  const el = document.createElementNS(NS, tag);
  for (const [k, v] of Object.entries(attrs)) el.setAttribute(k, String(v));
  return el;
}

/**
 * A small single-series line chart of a price history, drawn at real pixel
 * size. Tap or hover shows the value for a season.
 */
export function priceChart(values: number[], firstTurn: number, label: (turn: number) => string): HTMLElement {
  const svg = svgEl('svg', { class: 'chart-svg', role: 'img', 'aria-label': 'Price history' });
  const tip = h('div', { class: 'chart-tip', hidden: true });
  const box = h('div', { class: 'chart' }, svg, tip);
  const pad = { l: 4, r: 40, t: 10, b: 8 };

  let scaleX = (i: number) => i;
  let scaleY = (v: number) => v;

  function draw() {
    const W = box.clientWidth;
    const H = box.clientHeight;
    if (!W || !H) return;
    svg.setAttribute('viewBox', `0 0 ${W} ${H}`);
    svg.replaceChildren();
    const lo = Math.min(...values);
    const hi = Math.max(...values);
    const span = hi - lo || Math.max(1, hi * 0.1);
    const min = lo - span * 0.15;
    const max = hi + span * 0.15;
    const n = Math.max(values.length - 1, 1);
    scaleX = (i) => pad.l + ((W - pad.l - pad.r) * i) / n;
    scaleY = (v) => pad.t + (H - pad.t - pad.b) * (1 - (v - min) / (max - min));
    // Recessive gridlines at the low and high values seen.
    for (const v of [lo, hi]) {
      svg.append(svgEl('line', { x1: pad.l, x2: W - pad.r, y1: scaleY(v), y2: scaleY(v), class: 'chart-grid' }));
    }
    const d = values.map((v, i) => `${i ? 'L' : 'M'}${scaleX(i).toFixed(1)},${scaleY(v).toFixed(1)}`).join('');
    svg.append(svgEl('path', { d, class: 'chart-line' }));
    const last = values.length - 1;
    const x = scaleX(last);
    const y = scaleY(values[last]);
    svg.append(svgEl('circle', { cx: x, cy: y, r: 4, class: 'chart-dot' }));
    const text = svgEl('text', { x: x + 8, y: y + 4, class: 'chart-label' });
    text.textContent = String(Math.round(values[last]));
    svg.append(text);
  }

  function show(clientX: number) {
    const r = box.getBoundingClientRect();
    const n = values.length - 1;
    let best = 0;
    for (let i = 1; i <= n; i++) {
      if (Math.abs(scaleX(i) - (clientX - r.left)) < Math.abs(scaleX(best) - (clientX - r.left))) best = i;
    }
    svg.querySelector('.chart-cross')?.remove();
    svg.append(svgEl('line', { x1: scaleX(best), x2: scaleX(best), y1: 0, y2: r.height, class: 'chart-cross' }));
    tip.hidden = false;
    tip.textContent = `${label(firstTurn + best)}: ${Math.round(values[best])} cr`;
    tip.style.left = `${Math.min(Math.max(scaleX(best), 50), r.width - 50)}px`;
  }
  function hide() {
    tip.hidden = true;
    svg.querySelector('.chart-cross')?.remove();
  }
  box.addEventListener('pointermove', (e) => show(e.clientX));
  box.addEventListener('pointerdown', (e) => show(e.clientX));
  box.addEventListener('pointerleave', hide);

  const observer = new ResizeObserver(draw);
  observer.observe(box);
  return box;
}
