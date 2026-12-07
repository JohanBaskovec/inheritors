import { askToRejoin, leaveFederation } from '../sim/federation';
import { beliefOf, leader, temperAggression, temperCunning, temperWord } from '../sim/temper';
import { player } from '../sim/factions';
import { COLONISTS } from '../data/colonists';
import { playerSeats, rivalSeats } from '../sim/rivals';
import { houseDefs } from '../sim/houses';
import { FACTIONS } from '../data/factions';
import { clearGame, saveGame, saveTurnStart, type SavedTurnStart } from '../save/storage';
import { canReset, canUndo, newLog, record, resetTurn, undo, type UndoLog } from '../sim/undo';
import type { ActionResult } from '../sim/actions';
import { newGame } from '../sim/mapgen';
import { totalStock } from '../sim/network';
import { housing } from '../sim/recipe';
import { randomSeed } from '../sim/rng';
import { dateLabel, seasonName, type Character, type GameState } from '../sim/state';
import { propose } from '../sim/council';
import { resolveEvent, seekMatch } from '../sim/events';
import { planScheme } from '../sim/schemes';
import { commune, setMasks } from '../sim/spores';
import { buildDrones, declareWar, disband, makePeace, recall, recruit, setCommander } from '../sim/war';
import { ageOf, fullName, head, livingFamily } from '../sim/family';
import { SKILLS, TRAITS } from '../data/traits';
import { portrait } from './portrait';
import { endTurn } from '../sim/turn';
import { forecast } from '../sim/forecast';
import { signed } from './format';
import type { Ctx } from './context';
import { h } from './dom';
import { eventCard, gameOverCard } from './eventCard';
import { characterCard, familyView } from './family';
import { appoint, dismiss } from '../sim/court';
import { cancelDeal, offerTo } from '../sim/diplomacy';
import { houseCard, housesView, type HouseActions } from './houses';
import { hexPanel } from './hexPanel';
import { industryView } from './industry';
import { createMapView } from './mapView';
import { marketView } from './market';
import { reportCard } from './report';
import { bodyView, newcomersView, weaveHexPanel, weaveReportCard } from './weave';
import { answered, endWeaveTurn, income, isWeave, yearsPlayed } from '../sim/weavePlay';
import { WEAVE_PLAY } from '../data/weavePlay';
import { describeAction, diffCues } from './feedback';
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
const home = (s: GameState) => (isWeave(s) && s.mystery.heart !== null ? s.mystery.heart : player(s).capital);

export function startApp(root: HTMLElement, saved: GameState | null, turnStart: SavedTurnStart | null = null) {
  let state: GameState = saved ?? newGame(randomSeed());
  // Undo: everything done this turn can be taken back until the turn ends.
  let log: UndoLog =
    saved && turnStart && turnStart.turn === saved.turn && turnStart.start.seed === saved.seed
      ? { turn: turnStart.turn, start: turnStart.start, steps: [], dirty: turnStart.dirty }
      : newLog(state);
  let seasonStart: GameState = (log.turn === state.turn && turnStart?.season) || log.start;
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
    seasonStart: () => seasonStart,
    apply,
    jumpTo(index) {
      setTab('world');
      map.centerOn(index);
      select(index);
    },
    openHouse,
  };

  const houseActions: HouseActions = {
    onOffer: (houseId, offer) => {
      apply(offerTo(state, houseId, offer));
      const made = state.offersMade[houseId];
      if (made) toast(made.text);
      openHouse(houseId);
    },
    onCancelDeal: (id) => {
      const d = state.deals.find((x) => x.id === id);
      const open = overlaySlot.childElementCount > 0;
      apply(cancelDeal(state, id));
      if (d && open) openHouse(d.a === state.playerId ? d.b : d.a);
    },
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
    onLeaveFederation: () => apply(leaveFederation(state)),
    onRejoin: () => apply(askToRejoin(state)),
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
    persistLog();
    renderAll();
  }

  /** A new turn or a new game: nothing before it can be undone. */
  function commit(next: GameState) {
    log = newLog(next);
    seasonStart = next;
    setState(next);
  }

  let savedLog: { start: GameState | null; dirty: boolean } = { start: null, dirty: false };
  /** Keeps the start of the turn on the device, so a reset works after reopening the app. */
  function persistLog() {
    const dirty = log.steps.length > 0 || !!log.dirty;
    if (savedLog.start === log.start && savedLog.dirty === dirty) return;
    savedLog = { start: log.start, dirty };
    saveTurnStart({ turn: log.turn, start: log.start, dirty, season: seasonStart === log.start ? undefined : seasonStart }).catch((err) => console.error('Could not keep the turn start', err));
  }

  function apply(result: ActionResult) {
    if (result.ok) {
      const prev = state;
      const rec = record(log, prev, result.state, describeAction(prev, result.state));
      log = rec.log;
      setState(result.state);
      feel(prev, state);
      if (rec.locked) toast('Locked in: that revealed what happened, so earlier moves this season stay.');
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

  function undoLast() {
    const u = undo(log);
    if (!u) return;
    log = u.log;
    setState(u.state);
    play('undo');
    vibrate(10);
    toast(`Undone: ${u.label}`);
  }

  function resetThisTurn() {
    const r = resetTurn(log, state);
    if (!r) return;
    log = r.log;
    closeOverlay();
    setState(r.state);
    play('undo');
    vibrate([10, 30, 10]);
    toast('Back to the start of the turn. Undo brings it all back.');
  }

  window.addEventListener('keydown', (e) => {
    if ((e.ctrlKey || e.metaKey) && !e.shiftKey && e.key.toLowerCase() === 'z' && !(e.target instanceof HTMLInputElement)) {
      e.preventDefault();
      undoLast();
    }
  });

  function undoButton() {
    const label = canUndo(log);
    return h(
      'button',
      { class: 'undo-btn', 'aria-label': label ? `Undo ${label}` : 'Nothing to undo', title: label ? `Undo ${label}` : 'Nothing to undo', disabled: !label, onclick: undoLast },
      '↶',
    );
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
      commit(endWeaveTurn(state));
      turnFelt(prev);
      overlay(weaveReportCard(state, showEvents));
      return;
    }
    commit(endTurn(state));
    turnFelt(prev);
    overlay(
      reportCard(
        state,
        player(state).lastReport!,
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
    const died = state.characters.some((c) => c.household === state.playerId && c.died !== null && prev.characters.find((p) => p.id === c.id)?.died === null);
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
    commit(newGame(randomSeed()));
    map.centerOn(home(state));
    chooseSide();
  }

  /** A new campaign: play a house, or the Weave. */
  function chooseSide() {
    const pick = (factionId: string) => {
      tab = 'world';
      commit(newGame(state.seed, factionId));
      map.centerOn(home(state));
      if (factionId === 'weave') showWeaveIntro();
      else showSetup();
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
          h('p', null, h('b', { class: 'amber' }, 'A house. '), 'Lead a family corporation across generations: build industry, trade, scheme on the council, and face a planet that remembers.'),
          h('p', null, h('b', { class: 'teal' }, 'The Weave. '), 'Be the planet. Grow, think in years, and answer the newcomers who cut your forests: absorb them, drive them off, or make peace.'),
        ),
        h('div', { class: 'foot' }, h('button', { class: 'primary', onclick: () => pick('house') }, 'A house'), h('button', { class: 'teal-btn', onclick: () => pick('weave') }, 'The Weave')),
      ),
    );
  }

  /** Your house, family and rivals for this campaign, made from its seed: reroll for others. */
  function showSetup() {
    const family = livingFamily(state);
    const lead = head(state)!;
    const skills = (c: Character) =>
      SKILLS.map((s) => [s.name, c.skills[s.id]] as const)
        .sort((a, b) => b[1] - a[1])
        .slice(0, 2)
        .map(([n, v]) => `${n.toLowerCase()} ${v}`)
        .join(', ');
    const traits = (c: Character) => c.traits.map((t) => TRAITS[t]?.name.toLowerCase() ?? t).join(', ');
    const reroll = () => {
      commit(newGame(randomSeed(), 'house'));
      map.centerOn(home(state));
      showSetup();
    };
    overlay(
      h(
        'div',
        { class: 'card' },
        h(
          'div',
          { class: 'body setup' },
          h('h1', { class: 'amber' }, player(state).name),
          h('p', { class: 'muted' }, `Bound for ${state.planets[0].name}, a world of glowing forests.`),
          h('h3', null, 'Your family'),
          h(
            'div',
            { class: 'setup-head' },
            portrait(state, lead, 72),
            h(
              'div',
              null,
              h('b', null, `${fullName(state, lead)}, ${ageOf(lead, state.turn)}`),
              h('p', { class: 'muted' }, `Head of the house. ${traits(lead) ? `${traits(lead)[0].toUpperCase()}${traits(lead).slice(1)}; ` : ''}best at ${skills(lead)}. Of the ${beliefOf(lead).name.toLowerCase()}: ${beliefOf(lead).text.charAt(0).toLowerCase()}${beliefOf(lead).text.slice(1)}`),
            ),
          ),
          h(
            'ul',
            { class: 'plain' },
            ...family
              .filter((c) => c.id !== lead.id)
              .map((c) => h('li', null, `${c.name}, ${ageOf(c, state.turn)}${c.id === lead.spouse ? ' (spouse)' : ''}${c.traits.length ? ` · ${traits(c)}` : ''}`)),
          ),
          h('h3', null, 'The other houses'),
          h(
            'ul',
            { class: 'plain' },
            ...houseDefs(state).map((d) => {
              const l = leader(state, d.id);
              const a = beliefOf(l);
              return h('li', null, h('b', { style: `color:${d.color}` }, d.name), ` · led by ${l ? `${l.name}, ${temperWord(temperAggression(l), temperCunning(l))}` : 'no one'} · ${a.name}: ${a.text.charAt(0).toLowerCase()}${a.text.slice(1)}`);
            }),
          ),
          h('p', { class: 'muted' }, 'Reroll for another house, family, rivals and planet.'),
        ),
        h('div', { class: 'foot' }, h('button', { onclick: reroll }, 'Reroll'), h('button', { class: 'primary', onclick: showIntro }, 'Begin')),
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
  function res(value: string | number, label: string, cls = '', extra: Node | null = null) {
    const n = typeof value === 'number' ? value : parseFloat(String(value).replace(/[^0-9.-]/g, ''));
    const was = shown.get(label);
    let tick = '';
    if (Number.isFinite(n)) {
      if (was !== undefined && n !== was) tick = n > was ? ' tick-up' : ' tick-down';
      shown.set(label, n);
    }
    return h('div', { class: `res ${cls}${tick}` }, h('b', null, value), h('span', null, label), extra);
  }

  function renderWeaveTopbar() {
    const forest = state.tiles.filter((t) => t.terrain === 'forest').length;
    const share = forest / Math.max(1, state.weave.initialForests);
    const a = answered(state);
    const years = yearsPlayed(state);
    const done = a.fled + a.absorbed + a.pacts;
    const got = income(state);
    topbar.replaceChildren(
      h(
        'div',
        { class: 'row' },
        res(player(state).credits.toLocaleString(), 'biomass', '', h('em', { class: 'up' }, `(+${got.biomass})`)),
        res(player(state).influence, 'spores', '', h('em', { class: 'up' }, `(+${got.spores})`)),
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
        undoButton(),
        h('button', { class: 'menu-btn', 'aria-label': 'Menu', onclick: () => showMenu() }, '≡'),
      ),
    );
    const waiting = state.events.length;
    endTurnBtn.replaceChildren(state.gameOver ? 'The Weave is dead' : waiting ? 'Decide' : 'End year', h('small', null, waiting ? `${waiting} waiting` : `year ${years + 1}`));
  }

  function renderTopbar() {
    if (isWeave(state)) return renderWeaveTopbar();
    const stock = totalStock(state);
    const homes = housing(state, FACTIONS[player(state).kind].baseHousing);
    // Standing on the council: your seats of all of them.
    const seats = playerSeats(state);
    const allSeats = seats + houseDefs(state).reduce((sum, d) => sum + rivalSeats(state, d.id), 0);
    const foodNeed = Math.ceil(player(state).population * COLONISTS.foodPerColonist);
    const f = forecast(state);
    const crewShort = Object.values(f.status).some((st) => st.reason?.includes('crew'));
    const food = f.net.food ?? 0;
    topbar.replaceChildren(
      h(
        'div',
        { class: 'row' },
        res(player(state).credits.toLocaleString(), 'credits'),
        res(`${player(state).population}/${homes}`, 'colonists', player(state).population > homes ? 'warn' : '', h('em', { class: f.idle ? 'up' : crewShort ? 'down' : 'flat' }, `(${f.idle})`)),
        res(stock.food ?? 0, 'food', (stock.food ?? 0) < foodNeed ? 'warn' : '', h('em', { class: food > 0 ? 'up' : food < 0 ? 'down' : 'flat' }, `(${signed(food)})`)),
        res(player(state).mood, 'mood', player(state).mood < COLONISTS.strikeMood ? 'warn' : ''),
      ),
      h(
        'div',
        { class: 'row' },
        h('div', { class: 'date' }, dateLabel(state.turn)),
        res(player(state).influence, 'influence', 'small'),
        h(
          'div',
          { class: 'goal' },
          h('div', { class: 'bar' }, h('i', { style: `width:${(seats / Math.max(1, allSeats)) * 100}%` })),
          h('small', null, `${player(state).name} · ${seats} of ${allSeats} council seats`),
        ),
        undoButton(),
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
          ? familyView(state, openCharacter, { onAppoint: (id, post) => apply(appoint(state, id, post)), onDismiss: (id) => apply(dismiss(state, id)) })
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
    const f = FACTIONS[player(state).kind];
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
            `${player(state).name} has landed on ${state.planets[0].name}, a world of `,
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
            h('li', null, `${houseDefs(state).length} other houses share the planet and the council: ${houseDefs(state).map((d) => d.name).join(', ')}. The Factions tab holds the laws, your army, your schemes and the Weave.`),
            h('li', null, 'There is no last turn: play as long as your line lasts. Grow rich, hold the council, outlast the other houses, or make peace with the planet.'),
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
          h('p', { class: 'muted' }, `${player(state).name} · map seed ${state.seed} · version 0.7.0 (forecast and undo)`),
          h('p', { class: 'muted' }, 'The game saves after every action.'),
          h('div', { class: 'toggles' }, toggle('Sound', 'sound'), toggle('Vibration', 'vibration')),
          h(
            'button',
            { class: 'wide', disabled: !canReset(log, state), onclick: resetThisTurn },
            isWeave(state) ? 'Reset this year' : 'Reset this season',
          ),
          h('p', { class: 'muted small' }, 'Undo (↶ at the top) takes back your last move. Only ending the turn commits them, except moves that reveal what chance decided, such as schemes, matches and event cards.'),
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
