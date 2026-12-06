import { BUILDINGS, type BuildingDef, type BuildingId } from '../data/buildings';
import { CONFIG } from '../data/config';
import { FACTIONS } from '../data/factions';
import { RESOURCES, RESOURCE_IDS } from '../data/resources';
import { TERRAIN } from '../data/terrain';
import { clearGame, saveGame } from '../save/storage';
import { build, buildRoad, canBuild, canBuildRoad, demolish, demolishRefund, type ActionResult } from '../sim/actions';
import { newGame } from '../sim/mapgen';
import { networkOf } from '../sim/network';
import { randomSeed } from '../sim/rng';
import { dateLabel, seasonName, type GameState, type SeasonReport } from '../sim/state';
import { endTurn, networkStock, totalStock } from '../sim/turn';
import { h } from './dom';
import { amounts, signed } from './format';
import { createMapView } from './mapView';

export function startApp(root: HTMLElement, saved: GameState | null) {
  let state: GameState = saved ?? newGame(randomSeed());
  let selected: number | null = null;

  const canvas = h('canvas', { class: 'map' });
  const topbar = h('div', { class: 'topbar' });
  const sheetSlot = h('div');
  const overlaySlot = h('div');
  const endTurnBtn = h('button', { class: 'primary end-turn', onclick: onEndTurn });
  const controls = h(
    'div',
    { class: 'controls' },
    h('button', { 'aria-label': 'Zoom in', onclick: () => map.zoom(1.3) }, '+'),
    h('button', { 'aria-label': 'Zoom out', onclick: () => map.zoom(1 / 1.3) }, '−'),
    h('button', { 'aria-label': 'Back to landing site', onclick: () => map.centerOn(state.landingSite) }, '⌂'),
  );
  root.replaceChildren(canvas, topbar, controls, endTurnBtn, sheetSlot, overlaySlot);

  const map = createMapView(canvas, (index) => select(index));
  map.setState(state);
  map.centerOn(state.landingSite);

  function persist() {
    saveGame(state).catch((err) => console.error('Autosave failed', err));
  }

  function setState(next: GameState) {
    state = next;
    map.setState(state);
    persist();
    renderAll();
  }

  function apply(result: ActionResult) {
    if (result.ok) setState(result.state);
    else toast(result.error);
  }

  function select(index: number | null) {
    selected = index;
    map.setSelected(index);
    renderSheet();
  }

  function onEndTurn() {
    select(null);
    setState(endTurn(state));
    showReport(state.lastReport!);
  }

  // ---------- Resource bar ----------
  function renderTopbar() {
    const stock = totalStock(state);
    const report = state.lastReport;
    const power = report
      ? `${report.consumed.power ?? 0}/${report.produced.power ?? 0}`
      : '–';
    const progress = Math.min(1, state.credits / CONFIG.goalCredits);
    const left = CONFIG.goalSeasons - state.turn;
    const goalText =
      state.goalReachedTurn !== null
        ? `Goal reached in ${state.goalReachedTurn} seasons`
        : left > 0
          ? `Goal ${CONFIG.goalCredits.toLocaleString()} cr · ${left} seasons left`
          : `Goal ${CONFIG.goalCredits.toLocaleString()} cr · out of time`;
    topbar.replaceChildren(
      h(
        'div',
        { class: 'row' },
        h('div', { class: 'res' }, h('b', null, state.credits.toLocaleString()), h('span', null, 'credits')),
        ...RESOURCE_IDS.filter((r) => RESOURCES[r].storable).map((r) =>
          h('div', { class: 'res' }, h('b', null, stock[r] ?? 0), h('span', null, RESOURCES[r].name)),
        ),
        h('div', { class: 'res', title: 'Power used / made last season' }, h('b', null, power), h('span', null, 'power')),
        h('button', { class: 'menu-btn', 'aria-label': 'Menu', onclick: () => showMenu() }, '≡'),
      ),
      h(
        'div',
        { class: 'row' },
        h('div', { class: 'date' }, `${dateLabel(state.turn)} · ${FACTIONS[state.factionId].name}`),
        h(
          'div',
          { class: 'goal' },
          h('div', { class: 'bar' }, h('i', { style: `width:${progress * 100}%` })),
          h('small', null, goalText),
        ),
      ),
    );
    endTurnBtn.replaceChildren('End turn', h('small', null, seasonName(state.turn)));
  }

  // ---------- Hex panel ----------
  function optionButton(
    name: string,
    cost: number,
    detail: string,
    why: string | null,
    onclick: () => void,
  ) {
    return h(
      'button',
      { class: 'option', disabled: !!why, onclick },
      h('span', { class: 'name' }, name),
      h('span', { class: 'cost' }, `${cost} cr`),
      h('span', { class: 'detail' }, detail),
      why ? h('span', { class: 'why' }, why) : null,
    );
  }

  function buildingDetail(def: BuildingDef) {
    if (def.sells) {
      const r = RESOURCES[def.sells.resource];
      return `Sells up to ${def.sells.max} ${r.name.toLowerCase()} per season at ${r.basePrice} credits each`;
    }
    return `Needs ${amounts(def.inputs)} · makes ${amounts(def.outputs)}`;
  }

  function networkSection(index: number) {
    const net = networkOf(state, index);
    if (!net) return h('p', { class: 'muted' }, 'Not connected to any building. Roads must touch a building to carry goods.');
    const stock = networkStock(state, net.buildings);
    const stored = amounts(stock, 'nothing stored');
    return h(
      'div',
      null,
      h('h3', null, 'Network'),
      h('p', null, `${net.buildings.length} connected building${net.buildings.length === 1 ? '' : 's'} share goods and power.`),
      h('p', { class: 'muted' }, `Storage: ${stored} (max ${CONFIG.storageCap} each)`),
    );
  }

  function renderSheet() {
    if (selected === null) {
      sheetSlot.replaceChildren();
      return;
    }
    const index = selected;
    const tile = state.tiles[index];
    const terrain = TERRAIN[tile.terrain];
    const close = h('button', { class: 'close', 'aria-label': 'Close', onclick: () => select(null) }, '×');
    const parts: (Node | null)[] = [];

    if (tile.building) {
      const def = BUILDINGS[tile.building];
      const st = state.status[index];
      const isNew = !st;
      parts.push(
        h('header', null, h('h2', null, def.name), close),
        h('p', { class: 'muted' }, `On ${terrain.name.toLowerCase()} · ${def.description}`),
        isNew
          ? h('div', { class: 'status new' }, 'New: starts working when the season ends.')
          : st.running
            ? h('div', { class: 'status ok' }, 'Running last season.')
            : h('div', { class: 'status warn' }, `Stopped: ${st.reason}.`),
        h('p', null, buildingDetail(def)),
        networkSection(index),
        h(
          'div',
          { class: 'actions' },
          h('button', { class: 'danger', onclick: () => apply(demolish(state, index)) }, `Demolish (+${demolishRefund(state, index)} cr)`),
        ),
      );
    } else {
      parts.push(
        h('header', null, h('h2', null, tile.road ? `Road on ${terrain.name.toLowerCase()}` : terrain.name), close),
        h('p', { class: 'muted' }, terrain.description),
      );
      if (tile.road) {
        parts.push(
          networkSection(index),
          h(
            'div',
            { class: 'actions' },
            h('button', { class: 'danger', onclick: () => apply(demolish(state, index)) }, `Remove road (+${demolishRefund(state, index)} cr)`),
          ),
        );
      }
      const faction = FACTIONS[state.factionId];
      const options = faction.buildable
        .map((id: BuildingId) => BUILDINGS[id])
        .filter((def) => def.terrain.includes(tile.terrain))
        .map((def) =>
          optionButton(def.name, def.cost, buildingDetail(def), canBuild(state, index, def.id), () =>
            apply(build(state, index, def.id)),
          ),
        );
      if (!tile.road && faction.canBuildRoads) {
        options.push(
          optionButton('Road', CONFIG.roadCost, 'Links buildings that are not next to each other', canBuildRoad(state, index), () =>
            apply(buildRoad(state, index)),
          ),
        );
      }
      if (options.length) parts.push(h('h3', null, 'Build'), h('div', { class: 'options' }, ...options));
    }
    sheetSlot.replaceChildren(h('div', { class: 'sheet' }, ...parts));
  }

  // ---------- Overlays ----------
  function overlay(card: HTMLElement) {
    overlaySlot.replaceChildren(h('div', { class: 'overlay' }, card));
  }
  function closeOverlay() {
    overlaySlot.replaceChildren();
  }

  function showIntro() {
    const f = FACTIONS[state.factionId];
    overlay(
      h(
        'div',
        { class: 'card' },
        h(
          'div',
          { class: 'body' },
          h('h1', null, 'Inheritors'),
          h('p', { class: 'muted' }, dateLabel(state.turn)),
          h(
            'p',
            { class: 'lede' },
            'Forty ships warped into an uncharted region of space to claim new worlds. The jump succeeded. The signal home never answered.',
          ),
          h(
            'p',
            null,
            `${f.name} has landed on a world of `,
            h('span', { class: 'teal' }, 'glowing forests'),
            ` with ${f.startingCredits} credits and one generator. No reinforcements, no orders: what you build is all there will be.`,
          ),
          h('h3', null, 'Your first task'),
          h(
            'ul',
            null,
            h('li', null, 'Tap a rock hex and build a ', h('span', { class: 'amber' }, 'mine'), '.'),
            h('li', null, 'Next to it, build a ', h('span', { class: 'amber' }, 'smelter'), ' and a ', h('span', { class: 'amber' }, 'trade depot'), '.'),
            h('li', null, 'Buildings that touch share goods and power. Use roads to link distant ones.'),
            h('li', null, `Earn ${CONFIG.goalCredits.toLocaleString()} credits within ${CONFIG.goalSeasons / 4} years.`),
          ),
        ),
        h('div', { class: 'foot' }, h('button', { class: 'primary', onclick: closeOverlay }, 'Begin')),
      ),
    );
  }

  function showReport(r: SeasonReport) {
    const items: Node[] = [];
    const section = (title: string, lis: Node[]) => {
      if (lis.length) items.push(h('h3', null, title), h('ul', null, ...lis));
    };

    const counts = new Map<BuildingId, number>();
    r.finished.forEach((b) => counts.set(b, (counts.get(b) ?? 0) + 1));
    section(
      'Construction',
      [...counts].map(([b, n]) => h('li', null, `${n > 1 ? `${n} × ` : ''}${BUILDINGS[b].name} finished.`)),
    );

    section(
      'Production',
      RESOURCE_IDS.filter((res) => r.produced[res] || r.consumed[res]).map((res) =>
        h(
          'li',
          null,
          `${RESOURCES[res].name} ${signed(r.produced[res] ?? 0)}`,
          r.consumed[res] ? h('span', { class: 'muted' }, ` · used ${r.consumed[res]}`) : null,
        ),
      ),
    );

    const market: Node[] = r.sold.map((s) =>
      h('li', null, `Sold ${s.amount} ${RESOURCES[s.resource].name.toLowerCase()} at ${s.price}: `, h('span', { class: 'amber' }, `+${s.earned} credits`)),
    );
    for (const [res, price] of Object.entries(r.prices)) {
      market.push(h('li', { class: 'muted' }, `${RESOURCES[res as keyof typeof RESOURCES].name} sells at ${price} credits.`));
    }
    section('Market', market);

    const problems: Node[] = r.stopped.map((s) =>
      h(
        'li',
        { class: 'warn' },
        `${BUILDINGS[s.building].name} stopped: ${s.reason}.`,
        h('button', { onclick: () => { closeOverlay(); map.centerOn(s.index); select(s.index); } }, 'Show'),
      ),
    );
    for (const res of RESOURCE_IDS) {
      if (r.wasted[res]) {
        problems.push(h('li', { class: 'warn' }, `${r.wasted[res]} ${RESOURCES[res].name.toLowerCase()} wasted: storage full (max ${CONFIG.storageCap}).`));
      }
    }
    section('Problems', problems);

    if (!r.finished.length && !r.sold.length && !r.stopped.length && !RESOURCE_IDS.some((res) => r.produced[res])) {
      items.push(h('p', { class: 'muted' }, 'A quiet season. Nothing was built or produced.'));
    }

    const delta = r.creditsAfter - r.creditsBefore;
    items.push(
      h('h3', null, 'Credits'),
      h('p', { class: 'big' }, `${r.creditsBefore.toLocaleString()} → ${r.creditsAfter.toLocaleString()} `, h('span', { class: delta >= 0 ? 'amber' : 'muted' }, `(${signed(delta)})`)),
    );
    if (r.goalReachedThisSeason) {
      items.push(h('div', { class: 'status ok' }, `Goal reached: ${CONFIG.goalCredits.toLocaleString()} credits in ${state.goalReachedTurn} seasons. The colony will remember ${FACTIONS[state.factionId].name}.`));
    }

    overlay(
      h(
        'div',
        { class: 'card' },
        h('div', { class: 'body' }, h('h1', null, `${dateLabel(r.turn)} report`), ...items),
        h('div', { class: 'foot' }, h('button', { class: 'primary', onclick: closeOverlay }, `Continue to ${seasonName(r.turn + 1).toLowerCase()}`)),
      ),
    );
  }

  function showMenu(confirming = false) {
    const startOver = async () => {
      await clearGame().catch(() => {});
      closeOverlay();
      select(null);
      setState(newGame(randomSeed()));
      map.centerOn(state.landingSite);
      showIntro();
    };
    overlay(
      h(
        'div',
        { class: 'card' },
        h(
          'div',
          { class: 'body' },
          h('h1', null, 'Menu'),
          h('p', { class: 'muted' }, `Map seed ${state.seed} · version 0.0.1 (Phase 0 prototype)`),
          h('p', { class: 'muted' }, 'The game saves after every action.'),
          confirming
            ? h('div', { class: 'status warn' }, 'Start a new campaign on a new map? The current one will be lost.')
            : null,
        ),
        confirming
          ? h(
              'div',
              { class: 'foot' },
              h('button', { onclick: () => showMenu(false) }, 'Cancel'),
              h('button', { class: 'danger', onclick: startOver }, 'Yes, start over'),
            )
          : h(
              'div',
              { class: 'foot' },
              h('button', { onclick: closeOverlay }, 'Back'),
              h('button', { class: 'danger', onclick: () => showMenu(true) }, 'New campaign'),
            ),
      ),
    );
  }

  let toastTimer = 0;
  function toast(text: string) {
    const el = h('div', { class: 'toast' }, text);
    overlaySlot.querySelector('.toast')?.remove();
    root.append(el);
    clearTimeout(toastTimer);
    toastTimer = window.setTimeout(() => el.remove(), 2200);
  }

  function renderAll() {
    renderTopbar();
    renderSheet();
  }

  renderAll();
  if (!saved) {
    persist();
    showIntro();
  }
}
