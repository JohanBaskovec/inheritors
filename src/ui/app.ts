import { COLONISTS } from '../data/colonists';
import { CONFIG } from '../data/config';
import { FACTIONS } from '../data/factions';
import { clearGame, saveGame } from '../save/storage';
import type { ActionResult } from '../sim/actions';
import { newGame } from '../sim/mapgen';
import { totalStock } from '../sim/network';
import { housing } from '../sim/recipe';
import { randomSeed } from '../sim/rng';
import { dateLabel, seasonName, type GameState } from '../sim/state';
import { propose } from '../sim/council';
import { resolveEvent, seekMatch } from '../sim/events';
import { planScheme } from '../sim/schemes';
import { commune, setMasks } from '../sim/spores';
import { buildDrones, declareWar, disband, makePeace, recall, recruit, setCommander } from '../sim/war';
import { fullName, head } from '../sim/family';
import { endTurn } from '../sim/turn';
import type { Ctx } from './context';
import { h } from './dom';
import { eventCard, gameOverCard } from './eventCard';
import { characterCard, familyView } from './family';
import { houseCard, housesView, type HouseActions } from './houses';
import { hexPanel } from './hexPanel';
import { industryView } from './industry';
import { createMapView } from './mapView';
import { marketView } from './market';
import { reportCard } from './report';

type Tab = 'world' | 'family' | 'industry' | 'market' | 'houses';
const TABS: { id: Tab; label: string }[] = [
  { id: 'world', label: 'World' },
  { id: 'family', label: 'Family' },
  { id: 'industry', label: 'Industry' },
  { id: 'market', label: 'Market' },
  { id: 'houses', label: 'Factions' },
];

export function startApp(root: HTMLElement, saved: GameState | null) {
  let state: GameState = saved ?? newGame(randomSeed());
  let selected: number | null = null;
  let tab: Tab = 'world';

  const canvas = h('canvas', { class: 'map' });
  const topbar = h('div', { class: 'topbar' });
  const sheetSlot = h('div');
  const pageSlot = h('div', { class: 'page-slot' });
  const overlaySlot = h('div');
  const nav = h('nav', { class: 'nav' });
  const endTurnBtn = h('button', { class: 'primary end-turn', onclick: onEndTurn });
  const controls = h(
    'div',
    { class: 'controls' },
    h('button', { 'aria-label': 'Zoom in', onclick: () => map.zoom(1.3) }, '+'),
    h('button', { 'aria-label': 'Zoom out', onclick: () => map.zoom(1 / 1.3) }, '−'),
    h('button', { 'aria-label': 'Back to landing site', onclick: () => map.centerOn(state.landingSite) }, '⌂'),
  );
  root.replaceChildren(canvas, controls, pageSlot, topbar, sheetSlot, endTurnBtn, nav, overlaySlot);

  const map = createMapView(canvas, (index) => select(index));
  map.setState(state);
  map.centerOn(state.landingSite);

  const ctx: Ctx = {
    state: () => state,
    apply,
    jumpTo(index) {
      setTab('world');
      map.centerOn(index);
      select(index);
    },
    openHouse,
  };

  const houseActions: HouseActions = {
    onPropose: (lawId, option) => {
      apply(propose(state, lawId, option));
      toast('Your motion goes to the council next spring.');
    },
    onOpenHouse: openHouse,
    onOpenCharacter: openCharacter,
    onShowOnMap: (index) => {
      closeOverlay();
      ctx.jumpTo(index);
    },
    onScheme: (schemeId, houseId) => {
      apply(planScheme(state, schemeId, houseId));
      showEvents();
    },
    onRecruit: (n) => apply(recruit(state, n)),
    onDrones: (n) => apply(buildDrones(state, n)),
    onDisband: (kind, n) => apply(disband(state, kind, n)),
    onCommander: (id) => apply(setCommander(state, id)),
    onRecall: () => apply(recall(state)),
    onDeclareWar: (houseId) => {
      apply(declareWar(state, houseId));
      openHouse(houseId);
    },
    onPeace: (houseId, terms) => apply(makePeace(state, houseId, terms)),
    onMasks: (who, on) => apply(setMasks(state, who, on)),
    onClan: (result) => apply(result),
    onCommune: () => {
      apply(commune(state));
      showEvents();
    },
  };

  function openHouse(houseId: string) {
    overlay(houseCard(state, houseId, { ...houseActions, onClose: closeOverlay }));
  }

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

  function setTab(next: Tab) {
    tab = next;
    if (tab !== 'world') select(null);
    renderAll();
  }

  function onEndTurn() {
    select(null);
    // Event cards stop the game until answered.
    if (state.gameOver || state.events.length) return showEvents();
    setState(endTurn(state));
    overlay(
      reportCard(
        state,
        state.lastReport!,
        (i) => {
          closeOverlay();
          ctx.jumpTo(i);
        },
        showEvents,
      ),
    );
  }

  /** Shows the next waiting event card, the end of the line, or nothing. */
  function showEvents() {
    if (state.gameOver) return overlay(gameOverCard(state, startOver));
    const next = state.events[0];
    if (!next) return closeOverlay();
    overlay(
      eventCard(
        state,
        next,
        (choice) => {
          apply(resolveEvent(state, next.id, choice));
          showEvents();
        },
        state.events.length,
      ),
    );
  }

  function openCharacter(id: number) {
    overlay(
      characterCard(state, id, {
        onOpen: openCharacter,
        onClose: closeOverlay,
        onMatch: (who) => {
          apply(seekMatch(state, who));
          showEvents();
        },
      }),
    );
  }

  async function startOver() {
    await clearGame().catch(() => {});
    closeOverlay();
    select(null);
    tab = 'world';
    setState(newGame(randomSeed()));
    map.centerOn(state.landingSite);
    showIntro();
  }

  // ---------- Resource bar ----------
  function res(value: string | number, label: string, cls = '') {
    return h('div', { class: `res ${cls}` }, h('b', null, value), h('span', null, label));
  }

  function renderTopbar() {
    const stock = totalStock(state);
    const homes = housing(state, FACTIONS[state.factionId].baseHousing);
    const progress = Math.min(1, state.credits / CONFIG.goalCredits);
    const left = CONFIG.goalSeasons - state.turn;
    const goalText =
      state.goalReachedTurn !== null
        ? `Goal reached in ${state.goalReachedTurn} seasons`
        : left > 0
          ? `Goal ${CONFIG.goalCredits.toLocaleString()} cr · ${left} seasons left`
          : `Goal ${CONFIG.goalCredits.toLocaleString()} cr · out of time`;
    const foodNeed = Math.ceil(state.population * COLONISTS.foodPerColonist);
    topbar.replaceChildren(
      h(
        'div',
        { class: 'row' },
        res(state.credits.toLocaleString(), 'credits'),
        res(`${state.population}/${homes}`, 'colonists', state.population > homes ? 'warn' : ''),
        res(stock.food ?? 0, 'food', (stock.food ?? 0) < foodNeed ? 'warn' : ''),
        res(state.mood, 'mood', state.mood < COLONISTS.strikeMood ? 'warn' : ''),
      ),
      h(
        'div',
        { class: 'row' },
        h('div', { class: 'date' }, dateLabel(state.turn)),
        res(state.influence, 'influence', 'small'),
        h(
          'div',
          { class: 'goal' },
          h('div', { class: 'bar' }, h('i', { style: `width:${progress * 100}%` })),
          h('small', null, goalText),
        ),
        h('button', { class: 'menu-btn', 'aria-label': 'Menu', onclick: () => showMenu() }, '≡'),
      ),
    );
    const waiting = state.events.length;
    endTurnBtn.replaceChildren(
      state.gameOver ? 'Line ended' : waiting ? 'Decide' : 'End turn',
      h('small', null, waiting ? `${waiting} waiting` : seasonName(state.turn)),
    );
  }

  function renderNav() {
    nav.replaceChildren(
      ...TABS.map(({ id, label }) => {
        const count = id === 'market' ? state.offers.length : id === 'family' ? state.events.length : 0;
        const what = id === 'market' ? 'contract offers' : 'matters waiting';
        const badge = count ? h('i', { class: 'badge', 'aria-label': `${count} ${what}` }, count) : null;
        return h('button', { class: tab === id ? 'on' : '', 'aria-current': tab === id ? 'page' : null, onclick: () => setTab(id) }, label, badge);
      }),
    );
  }

  function renderPage() {
    root.dataset.tab = tab;
    if (tab === 'world') {
      pageSlot.replaceChildren();
      map.render();
      return;
    }
    const scroll = pageSlot.firstElementChild?.scrollTop ?? 0;
    pageSlot.replaceChildren(
      tab === 'industry'
        ? industryView(ctx)
        : tab === 'family'
          ? familyView(state, openCharacter)
          : tab === 'houses'
            ? housesView(state, houseActions)
            : marketView(ctx, renderPage),
    );
    if (pageSlot.firstElementChild) pageSlot.firstElementChild.scrollTop = scroll;
  }

  function renderSheet() {
    sheetSlot.replaceChildren(selected === null || tab !== 'world' ? '' : hexPanel(ctx, selected, () => select(null)));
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
            ` with ${f.startingPopulation} colonists, ${f.startingCredits} credits, ${f.startingStock.food ?? 0} food and one generator. No reinforcements, no orders: what you build is all there will be.`,
          ),
          h('h3', null, 'Getting started'),
          h(
            'ul',
            null,
            h('li', null, 'Start with income: a ', h('span', { class: 'amber' }, 'mine'), ' on rock, a ', h('span', { class: 'amber' }, 'smelter'), ' and a ', h('span', { class: 'amber' }, 'trade depot'), ' to sell alloy. Without income you will run dry.'),
            h('li', null, `Then food: your ${f.startingStock.food ?? 0} food lasts a few seasons. A `, h('span', { class: 'amber' }, 'purifier'), ' on ice makes water; ', h('span', { class: 'amber' }, 'hydroponics'), ' turns it into food. You can also buy food in the Market.'),
            h('li', null, 'Buildings that touch share goods and power. Roads link distant ones. Every building needs a crew.'),
            h('li', null, 'Later: fabricators make machine parts to automate buildings, and habitats house more colonists.'),
            h('li', null, `You are ${fullName(state, head(state)!)}. Your skills and traits shape the colony; when you die, your heir takes over. Meet the family in the Family tab.`),
            h('li', null, 'The glowing forests are one living thing, the Weave. Pollution and buildings at its edge anger it; clearing or burning it wounds it, and it remembers.'),
            h('li', null, 'Four other houses share the planet and the council. The Factions tab holds the laws, your army, your schemes and the Weave.'),
            h('li', null, `Goal: ${CONFIG.goalCredits.toLocaleString()} credits within ${CONFIG.goalSeasons / 4} years.`),
          ),
        ),
        h('div', { class: 'foot' }, h('button', { class: 'primary', onclick: closeOverlay }, 'Begin')),
      ),
    );
  }

  function showMenu(confirming = false) {
    overlay(
      h(
        'div',
        { class: 'card' },
        h(
          'div',
          { class: 'body' },
          h('h1', null, 'Menu'),
          h('p', { class: 'muted' }, `${FACTIONS[state.factionId].name} · map seed ${state.seed} · version 0.4.0 (Phase 4)`),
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
    root.querySelector('.toast')?.remove();
    const el = h('div', { class: 'toast', role: 'status' }, text);
    root.append(el);
    clearTimeout(toastTimer);
    toastTimer = window.setTimeout(() => el.remove(), 2400);
  }

  function renderAll() {
    renderTopbar();
    renderNav();
    renderPage();
    renderSheet();
  }

  renderAll();
  if (!saved) {
    persist();
    showIntro();
  } else {
    showEvents();
  }
}
