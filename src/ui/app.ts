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
import { bodyView, newcomersView, weaveHexPanel, weaveReportCard } from './weave';
import { answered, endWeaveTurn, isWeave, yearsPlayed } from '../sim/weavePlay';
import { WEAVE_PLAY } from '../data/weavePlay';
import { diffCues } from './feedback';
import { getSettings, play, saveSettings, unlockAudio, vibrate, type SoundId } from './sfx';

type Tab = 'world' | 'family' | 'industry' | 'market' | 'houses' | 'newcomers' | 'body';
const TABS: { id: Tab; label: string }[] = [
  { id: 'world', label: 'World' },
  { id: 'family', label: 'Family' },
  { id: 'industry', label: 'Industry' },
  { id: 'market', label: 'Market' },
  { id: 'houses', label: 'Factions' },
];
const WEAVE_TABS: { id: Tab; label: string }[] = [
  { id: 'world', label: 'World' },
  { id: 'newcomers', label: 'Newcomers' },
  { id: 'body', label: 'The Weave' },
];
const home = (s: GameState) => (isWeave(s) && s.mystery.heart !== null ? s.mystery.heart : s.landingSite);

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
    h('button', { 'aria-label': 'Back to landing site', onclick: () => map.centerOn(home(state)) }, '⌂'),
  );
  root.replaceChildren(canvas, controls, pageSlot, topbar, sheetSlot, endTurnBtn, nav, overlaySlot);
  // Browsers start audio only after a gesture.
  root.addEventListener('pointerdown', unlockAudio, { capture: true });
  root.addEventListener('keydown', unlockAudio, { capture: true });

  const map = createMapView(canvas, (index) => select(index));
  map.setState(state);
  map.centerOn(home(state));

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
    if (result.ok) {
      const prev = state;
      setState(result.state);
      feel(prev, state);
    } else {
      play('error');
      vibrate([10, 30, 10]);
      toast(result.error);
    }
  }

  // ---------- Feel: sound, effects, shake ----------
  const playAll = (ids: SoundId[]) => ids.forEach((id, k) => (k ? setTimeout(() => play(id), k * 140) : play(id)));

  function shake(strength: 'soft' | 'hard' = 'hard') {
    root.classList.remove('shake', 'shake-soft');
    void root.offsetWidth; // restart the animation
    root.classList.add(strength === 'hard' ? 'shake' : 'shake-soft');
  }
  root.addEventListener('animationend', (e) => {
    if (e.target === root) root.classList.remove('shake', 'shake-soft', 'turn-flash');
  });

  /** Makes an action felt: what it sounds like and what it does on the map. */
  function feel(prev: GameState, next: GameState) {
    const cues = diffCues(prev, next, selected);
    playAll(cues.sounds);
    for (const b of cues.bursts) map.burst(b.index, b.kind);
    for (const f of cues.floats) map.floatText(f.index, f.text, f.color);
    if (cues.heavy) {
      shake();
      vibrate([30, 40, 30]);
    } else if (cues.light) vibrate(15);
  }

  function select(index: number | null) {
    if (index !== null && index !== selected) play('tap');
    selected = index;
    map.setSelected(index);
    if (index !== null && tab === 'world') map.reveal(index);
    renderSheet();
  }

  function setTab(next: Tab) {
    if (next !== tab) play('tap');
    tab = next;
    if (tab !== 'world') select(null);
    renderAll();
  }

  function onEndTurn() {
    select(null);
    // Event cards stop the game until answered.
    if (state.gameOver || state.events.length) return showEvents();
    const prev = state;
    if (isWeave(state)) {
      setState(endWeaveTurn(state));
      turnFelt(prev);
      overlay(weaveReportCard(state, showEvents));
      return;
    }
    setState(endTurn(state));
    turnFelt(prev);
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

  /** The turn passing: a sweep over the map and a sound for how it went. */
  function turnFelt(prev: GameState) {
    root.classList.remove('turn-flash');
    void root.offsetWidth;
    root.classList.add('turn-flash');
    if (state.gameOver && !prev.gameOver) {
      play('gameover');
      shake();
      vibrate([60, 60, 120]);
    } else if (state.goalReachedTurn !== null && prev.goalReachedTurn === null) {
      play('goal');
      vibrate([20, 40, 20, 40, 60]);
    } else {
      play(isWeave(state) ? 'heartbeat' : 'turn');
      vibrate(20);
    }
    const died = state.characters.some((c) => c.family && c.died !== null && prev.characters.find((p) => p.id === c.id)?.died === null);
    if (died) setTimeout(() => play('death'), 500);
  }

  /** Shows the next waiting event card, the end of the line, or nothing. */
  let lastCard = -1;
  function showEvents() {
    if (state.gameOver) return overlay(gameOverCard(state, startOver));
    const next = state.events[0];
    if (!next) return closeOverlay();
    if (next.id !== lastCard) {
      lastCard = next.id;
      setTimeout(() => play('card'), 150);
    }
    overlay(
      eventCard(
        state,
        next,
        (choice) => {
          play('choose');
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
    map.centerOn(home(state));
    chooseSide();
  }

  /** A new campaign: play a house, or the Weave. */
  function chooseSide() {
    const pick = (factionId: string) => {
      tab = 'world';
      setState(newGame(state.seed, factionId));
      map.centerOn(home(state));
      if (factionId === 'weave') showWeaveIntro();
      else showIntro();
    };
    overlay(
      h(
        'div',
        { class: 'card' },
        h(
          'div',
          { class: 'body' },
          h('h1', null, 'Inheritors'),
          h('p', { class: 'lede' }, 'Forty ships warped into an uncharted region of space. On one world, the forests are a single living mind.'),
          h('h3', null, 'Choose your side'),
          h('p', null, h('b', { class: 'amber' }, 'House Varga. '), 'Lead a family corporation across generations: build industry, trade, scheme on the council, and face a planet that remembers.'),
          h('p', null, h('b', { class: 'teal' }, 'The Weave. '), 'Be the planet. Grow, think in years, and answer the newcomers who cut your forests: absorb them, drive them off, or make peace.'),
        ),
        h('div', { class: 'foot' }, h('button', { class: 'primary', onclick: () => pick('house') }, 'House Varga'), h('button', { class: 'teal-btn', onclick: () => pick('weave') }, 'The Weave')),
      ),
    );
  }

  function showWeaveIntro() {
    overlay(
      h(
        'div',
        { class: 'card' },
        h(
          'div',
          { class: 'body' },
          h('h1', { class: 'teal' }, 'The Weave'),
          h('p', { class: 'lede' }, 'For an age you were the only mind on this continent. Then fire fell out of the sky, and strangers began to cut.'),
          h('h3', null, 'How the Weave plays'),
          h(
            'ul',
            null,
            h('li', null, `One turn is a year. Your forest feeds you biomass; your spores carry your will. Keep the forest joined to your `, h('span', { class: 'teal' }, 'heart'), '.'),
            h('li', null, 'Tap open plains next to your forest to grow into them. Tap your forest to grow organs: spore towers, digesting stalks, creature dens.'),
            h('li', null, 'Four houses have landed. Each year they build, clear your forest, and pollute. Some will march on your heart: dens near it are its guard.'),
            h('li', null, 'Answer every house to win: overgrow its holdings until it flees, make its colonists Touched until it is yours, or send dreams until it trusts you enough for a pact.'),
            h('li', null, `Cut-off lobes of forest may break away and follow their own will. If your heart burns, or your forest falls below ${Math.round(WEAVE_PLAY.loseForestShare * 100)}%, the Weave dies.`),
            h('li', null, `You have ${WEAVE_PLAY.years} years.`),
          ),
        ),
        h('div', { class: 'foot' }, h('button', { class: 'primary', onclick: closeOverlay }, 'Begin')),
      ),
    );
  }

  // ---------- Resource bar ----------
  /** Last shown value of each topbar figure, so changes can pulse. */
  const shown = new Map<string, number>();
  function res(value: string | number, label: string, cls = '') {
    const n = typeof value === 'number' ? value : parseFloat(String(value).replace(/[^0-9.-]/g, ''));
    const was = shown.get(label);
    let tick = '';
    if (Number.isFinite(n)) {
      if (was !== undefined && n !== was) tick = n > was ? ' tick-up' : ' tick-down';
      shown.set(label, n);
    }
    return h('div', { class: `res ${cls}${tick}` }, h('b', null, value), h('span', null, label));
  }

  function renderWeaveTopbar() {
    const forest = state.tiles.filter((t) => t.terrain === 'forest').length;
    const share = forest / Math.max(1, state.weave.initialForests);
    const a = answered(state);
    const years = yearsPlayed(state);
    const done = a.fled + a.absorbed + a.pacts;
    topbar.replaceChildren(
      h(
        'div',
        { class: 'row' },
        res(state.credits.toLocaleString(), 'biomass'),
        res(state.influence, 'spores'),
        res(`${Math.round(share * 100)}%`, 'forest', share < 0.4 ? 'warn' : ''),
        res(`${done}/${a.total}`, 'answered'),
      ),
      h(
        'div',
        { class: 'row' },
        h('div', { class: 'date' }, `Year ${years + 1}`),
        state.threat ? res('!', 'march on the heart', 'small warn') : null,
        h(
          'div',
          { class: 'goal' },
          h('div', { class: 'bar' }, h('i', { style: `width:${Math.min(1, done / Math.max(1, a.total)) * 100}%` })),
          h('small', null, state.goalReachedTurn !== null ? 'The newcomers are answered' : `Answer the newcomers · ${Math.max(0, WEAVE_PLAY.years - years)} years left`),
        ),
        h('button', { class: 'menu-btn', 'aria-label': 'Menu', onclick: () => showMenu() }, '≡'),
      ),
    );
    const waiting = state.events.length;
    endTurnBtn.replaceChildren(state.gameOver ? 'The Weave is dead' : waiting ? 'Decide' : 'End year', h('small', null, waiting ? `${waiting} waiting` : `year ${years + 1}`));
  }

  function renderTopbar() {
    if (isWeave(state)) return renderWeaveTopbar();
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
      ...(isWeave(state) ? WEAVE_TABS : TABS).map(({ id, label }) => {
        const count = id === 'market' ? state.offers.length : id === 'family' ? state.events.length : 0;
        const what = id === 'market' ? 'contract offers' : 'matters waiting';
        const badge = count ? h('i', { class: 'badge', 'aria-label': `${count} ${what}` }, count) : null;
        return h('button', { class: tab === id ? 'on' : '', 'aria-current': tab === id ? 'page' : null, onclick: () => setTab(id) }, label, badge);
      }),
    );
  }

  function renderPage() {
    root.dataset.tab = tab;
    root.dataset.faction = isWeave(state) ? 'weave' : 'house';
    if (tab === 'world') {
      pageSlot.replaceChildren();
      map.render();
      return;
    }
    const scroll = pageSlot.firstElementChild?.scrollTop ?? 0;
    const onShow = (index: number) => ctx.jumpTo(index);
    pageSlot.replaceChildren(
      tab === 'newcomers'
        ? newcomersView(state, apply, onShow)
        : tab === 'body'
          ? bodyView(state, onShow)
          : tab === 'industry'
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
    if (selected === null || tab !== 'world') return sheetSlot.replaceChildren('');
    const close = h('button', { class: 'close', 'aria-label': 'Close', onclick: () => select(null) }, '×');
    sheetSlot.replaceChildren(isWeave(state) ? weaveHexPanel(ctx, selected, close) : hexPanel(ctx, selected, () => select(null)));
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

  function toggle(label: string, key: 'sound' | 'vibration') {
    const on = getSettings()[key];
    return h(
      'button',
      {
        class: `toggle ${on ? 'on' : ''}`,
        role: 'switch',
        'aria-checked': on ? 'true' : 'false',
        onclick: () => {
          saveSettings({ ...getSettings(), [key]: !on });
          if (!on && key === 'sound') play('choose');
          if (!on && key === 'vibration') vibrate(20);
          showMenu();
        },
      },
      label,
      h('i', null, on ? 'On' : 'Off'),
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
          h('p', { class: 'muted' }, `${FACTIONS[state.factionId].name} · map seed ${state.seed} · version 0.6.0 (sound and feel)`),
          h('p', { class: 'muted' }, 'The game saves after every action.'),
          h('div', { class: 'toggles' }, toggle('Sound', 'sound'), toggle('Vibration', 'vibration')),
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
    chooseSide();
  } else {
    showEvents();
  }
}
