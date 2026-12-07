import { houseDef, houseDefs } from '../sim/houses';
import { explored } from '../sim/fog';
import { holdings, player } from '../sim/factions';
import { RESOURCES } from '../data/resources';
import type { Faction } from '../sim/state';
import { CHAPTERS, ENDINGS, MYSTERY } from '../data/mystery';
import type { ActionResult } from '../sim/actions';
import { clansPanel } from './clans';
import { lawPreference } from '../data/houses';
import { LAWS } from '../data/laws';
import { POLITICS } from '../data/politics';
import { TRAITS } from '../data/traits';
import { SCHEMES } from '../data/schemes';
import { canPropose, motionTitle, nextSession } from '../sim/council';
import { canScheme, schemeOdds } from '../sim/schemes';
import { canBuildDrones, canDeclareWar, canRecruit, commanders, fieldStrength, peaceTerms, warWith } from '../sim/war';
import { BUILDINGS } from '../data/buildings';
import { WAR } from '../data/war';
import { SPORES, WEAVE, sporeStage, weaveMood } from '../data/weave';
import { canCommune, hearsWeave, maskCost, pactActive, voices } from '../sim/spores';
import { forestCount, forestNeighbours, weaveHealth } from '../sim/weave';
import { ageOf, charById, effectiveSkills, findHeir, fullName, livingFamily } from '../sim/family';
import { agendaOf, aggression, beliefOf, cunning, temperWord } from '../sim/temper';
import { influenceIncome, playerSeats, rival, rivalHead, rivalSeats } from '../sim/rivals';
import { dateLabel, type GameState } from '../sim/state';
import { h } from './dom';
import { signed } from './format';
import { portrait } from './portrait';

export function opinionWord(n: number): string {
  if (n >= 40) return 'friendly';
  if (n >= 10) return 'warm';
  if (n > -10) return 'neutral';
  if (n > -40) return 'cold';
  return 'hostile';
}

function wealthWord(w: number): string {
  if (w >= 4000) return 'flush';
  if (w >= 2500) return 'rich';
  if (w >= 1200) return 'steady';
  if (w >= 400) return 'tight';
  return 'poor';
}

export interface HouseActions {
  onPropose(lawId: string, option: string): void;
  onOpenHouse(houseId: string): void;
  onOpenCharacter(id: number): void;
  onShowOnMap(index: number): void;
  onScheme(schemeId: string, houseId: string): void;
  onRecruit(n: number): void;
  onDrones(n: number): void;
  onDisband(kind: 'troops' | 'drones', n: number): void;
  onCommander(id: number | null): void;
  onRecall(): void;
  onDeclareWar(houseId: string): void;
  onPeace(houseId: string, terms: 'white' | 'tribute' | 'yield'): void;
  onMasks(who: 'colony' | 'family', on: boolean): void;
  onCommune(): void;
  onClan(result: ActionResult): void;
}

function armyPanel(state: GameState, actions: HouseActions): HTMLElement {
  const a = player(state).army;
  const target = a.target !== null ? state.tiles[a.target] : null;
  const holding = target?.owner && target.owner !== state.playerId && target.building ? { index: a.target!, kind: target.building } : undefined;
  const need = holding?.kind === 'hall' ? WAR.hallSiegeWins : WAR.siegeWins;
  const upkeep = a.troops * WAR.troopUpkeep + a.drones * WAR.droneUpkeep;
  const btn = (label: string, why: string | null, onclick: () => void) => h('button', { disabled: !!why, title: why ?? '', onclick }, label);
  const leaders = commanders(state);
  return h(
    'section',
    { class: 'panel' },
    h('h2', null, 'Army'),
    h(
      'div',
      { class: 'stats' },
      stat(`${a.troops}`, 'troops'),
      stat(`${a.drones}`, 'drones'),
      stat(`${Math.round(fieldStrength(state))}`, 'strength'),
      stat(`${upkeep}`, 'upkeep a season'),
    ),
    h(
      'div',
      { class: 'actions wrap' },
      btn(`+1 troop · ${WAR.troopCredits} cr`, canRecruit(state, 1), () => actions.onRecruit(1)),
      btn(`+5 troops · ${5 * WAR.troopCredits} cr`, canRecruit(state, 5), () => actions.onRecruit(5)),
      btn(`+1 drone · ${WAR.droneCredits} cr, ${WAR.droneParts} parts`, canBuildDrones(state, 1), () => actions.onDrones(1)),
      btn('−1 troop', a.troops ? null : 'No troops', () => actions.onDisband('troops', 1)),
      btn('−1 drone', a.drones ? null : 'No drones', () => actions.onDisband('drones', 1)),
    ),
    h(
      'label',
      { class: 'field' },
      h('span', null, 'Commander'),
      h(
        'select',
        { onchange: (e: Event) => actions.onCommander(Number((e.target as HTMLSelectElement).value) || null) },
        h('option', { value: '0', selected: a.commanderId === null }, 'No one'),
        ...leaders.map((c) =>
          h('option', { value: String(c.id), selected: c.id === a.commanderId }, `${fullName(state, c)} · war ${effectiveSkills(c).war}`),
        ),
      ),
    ),
    holding && target?.owner
      ? h(
          'div',
          { class: 'status warn' },
          `Besieging ${houseDef(state, target.owner).name}'s ${BUILDINGS[holding.kind].name.toLowerCase()}: ${a.siege} of ${need} victories.`,
        )
      : h('p', { class: 'muted' }, 'The army is home, guarding your buildings.'),
    holding ? h('div', { class: 'actions' }, h('button', { onclick: () => actions.onShowOnMap(a.target!) }, 'Show siege'), h('button', { onclick: actions.onRecall }, 'Recall the army')) : null,
    h(
      'p',
      { class: 'muted' },
      `Troops are colonists taken from work; drones need machine parts and stay home to guard when the army marches. A commander adds ${Math.round(WAR.commandPerWar * 100)}% strength per point of war skill, and can fall in battle. To attack, declare war on a house you hold a claim on, then tap one of its hexes on the map and besiege it.`,
    ),
  );
}

function warsPanel(state: GameState, actions: HouseActions): HTMLElement | null {
  if (!state.wars.length) return null;
  return h(
    'section',
    { class: 'panel' },
    h('h2', null, 'Wars'),
    ...state.wars.map((w) => {
      const house = houseDef(state, w.houseId);
      const t = peaceTerms(state, w.houseId)!;
      return h(
        'div',
        { class: 'war' },
        h('h3', null, h('span', { style: `color:${house.color}` }, house.name), ` · ${w.attacker === 'player' ? 'your war' : 'they attacked'} · ${plural(state.turn - w.since, 'season')}`),
        h('div', { class: 'score' }, h('i', { style: `left:${50 + w.score / 2}%` })),
        h('p', { class: 'muted' }, `War score ${signed(w.score)}. Taking holdings and winning battles raise it; raids on you lower it.`),
        h(
          'div',
          { class: 'actions wrap' },
          h('button', { disabled: !t.white, title: t.white ? '' : 'They think they can still win', onclick: () => actions.onPeace(w.houseId, 'white') }, 'Offer peace'),
          h(
            'button',
            { disabled: t.tribute === null, title: t.tribute === null ? `They pay once the score is +${WAR.tributeScore}` : '', onclick: () => actions.onPeace(w.houseId, 'tribute') },
            t.tribute === null ? 'Demand tribute' : `Demand ${t.tribute} cr`,
          ),
          h('button', { class: 'danger', disabled: player(state).credits < t.yieldCost, onclick: () => actions.onPeace(w.houseId, 'yield') }, `Pay ${t.yieldCost} cr for peace`),
        ),
      );
    }),
  );
}

export function housesView(state: GameState, actions: HouseActions): HTMLElement {
  const seats = playerSeats(state);
  const total = seats + houseDefs(state).reduce((sum, h) => sum + rivalSeats(state, h.id), 0);
  const council = h(
    'section',
    { class: 'panel' },
    h('h2', null, 'Council'),
    h(
      'div',
      { class: 'stats' },
      stat(`${seats}/${total}`, 'your seats'),
      stat(`${player(state).influence}`, `influence (+${influenceIncome(state)})`),
      stat(dateLabel(nextSession(state.turn)).split(',')[0], `next session, ${dateLabel(nextSession(state.turn)).split(', ')[1]}`),
    ),
    h(
      'p',
      { class: 'muted' },
      `Seats come from credits, buildings and halls. Every spring the council votes on one law. Proposing a change costs ${POLITICS.proposeCost} influence; lobbying wavering houses during a vote costs ${POLITICS.lobbyCost}.`,
    ),
    state.proposal ? h('div', { class: 'status new' }, `Your motion at the next session: ${motionTitle(state.proposal.lawId, state.proposal.option)}.`) : null,
    ...LAWS.map((law) => {
      const current = law.options.find((o) => o.id === state.laws[law.id])!;
      return h(
        'div',
        { class: 'law' },
        h('h3', null, law.name),
        h(
          'div',
          { class: 'seg' },
          ...law.options.map((o) => {
            const on = o.id === current.id;
            const why = on ? null : canPropose(state, law.id, o.id);
            return h(
              'button',
              { class: on ? 'on' : '', disabled: !on && !!why, title: why ?? o.effect, onclick: on ? null : () => actions.onPropose(law.id, o.id) },
              o.name,
            );
          }),
        ),
        h('p', { class: 'muted' }, current.effect, ' ', supporters(state, law.id, current.id)),
      );
    }),
  );

  const houses = h(
    'section',
    { class: 'panel' },
    h('h2', null, 'Houses'),
    h(
      'div',
      { class: 'people' },
      ...houseDefs(state).filter((x) => rival(state, x.id)).map((house) => {
        const lead = rivalHead(state, house.id);
        const o = state.houses[house.id]?.opinion ?? 0;
        return h(
          'button',
          { class: 'person', onclick: () => actions.onOpenHouse(house.id) },
          lead ? portrait(state, lead, 48) : null,
          h(
            'span',
            { class: 'who' },
            h('b', { style: `color:${house.color}` }, house.name),
            h('small', { class: 'muted' }, `${agendaOf(state, house.id).name} · ${plural(rivalSeats(state, house.id), 'seat')} · ${rival(state, house.id)!.army.troops} troops`),
          ),
          h('span', { class: `traits ${o <= -10 ? 'down' : o >= 10 ? 'up' : 'muted'}` }, `${opinionWord(o)} ${signed(o)}`),
        );
      }),
    ),
  );
  return h('div', { class: 'page' }, warsPanel(state, actions), weavePanel(state, actions), clansPanel(state, actions.onClan, actions.onShowOnMap), armyPanel(state, actions), council, houses, planetsPanel(state));
}

/** The worlds of the game: one for now, more once rockets fly. */
function planetsPanel(state: GameState): HTMLElement {
  return h(
    'section',
    { class: 'panel' },
    h('h2', null, 'Planets'),
    ...state.planets.map((p, k) => {
      let seen = 0;
      for (let i = 0; i < p.width * p.height; i++) if (explored(state, i, state.playerId)) seen++;
      const share = Math.round((seen / (p.width * p.height)) * 100);
      return h(
        'div',
        { class: 'law' },
        h('h3', null, `${p.name}${k === 0 ? ' · you are here' : ''}`),
        h('p', { class: 'muted' }, `${p.width} × ${p.height} hexes, ${share}% explored. Other worlds turn in the sky above it, out of reach until rockets fly.`),
      );
    }),
  );
}

const plural = (n: number, w: string) => `${n} ${n === 1 ? w : `${w}s`}`;

function supporters(state: GameState, lawId: string, option: string): string {
  const fans = houseDefs(state).filter((x) => lawPreference(agendaOf(state, x.id), lawId, option) > 0).map((x) => x.name.replace('House ', ''));
  const foes = houseDefs(state).filter((x) => lawPreference(agendaOf(state, x.id), lawId, option) < 0).map((x) => x.name.replace('House ', ''));
  return [fans.length ? `Backed by ${fans.join(', ')}.` : '', foes.length ? `Opposed by ${foes.join(', ')}.` : ''].join(' ');
}

function stat(value: string, label: string) {
  return h('div', { class: 'stat' }, h('b', null, value), h('span', null, label));
}

/** What a house's colony made last season, in a line. */
function colonyLine(r: Faction): string {
  const made = r.lastReport?.produced ?? {};
  const goods = (['alloy', 'parts', 'food', 'ore'] as const).filter((g) => (made[g] ?? 0) > 0).map((g) => `${made[g]} ${RESOURCES[g].name.toLowerCase()}`);
  return goods.length ? `Last season it made ${goods.join(', ')}.` : 'Its colony is only getting started.';
}

/** A rival house's card: its head and heir, what it wants, how it sees you. */
export function houseCard(state: GameState, houseId: string, actions: HouseActions & { onClose(): void }): HTMLElement {
  const house = houseDef(state, houseId);
  const r = rival(state, houseId)!;
  const lead = charById(state, r.headId);
  const heir = lead ? findHeir(state, lead.id) : null;
  const agenda = agendaOf(state, houseId);
  const kin = livingFamily(state, houseId).filter((c) => c.id !== lead?.id && c.id !== heir?.id).sort((a, b) => a.born - b.born);
  const o = state.houses[houseId]?.opinion ?? 0;
  const wants = LAWS.flatMap((law) =>
    law.options.filter((op) => lawPreference(agenda, law.id, op.id) > 0).map((op) => `${law.name}: ${op.name.toLowerCase()}`),
  );
  const contracts = state.contracts.filter((c) => c.houseId === houseId).length;
  const member = (c: typeof lead, role: string) =>
    c
      ? h(
          'button',
          { class: 'person', onclick: () => actions.onOpenCharacter(c.id) },
          portrait(state, c, 48),
          h('span', { class: 'who' }, h('b', null, fullName(state, c)), h('small', { class: 'muted' }, `${role} · ${ageOf(c, state.turn)} · ${beliefOf(c).name.toLowerCase()}`)),
          h('span', { class: 'traits muted' }, c.traits.map((t) => TRAITS[t]?.name ?? t).join(', ')),
        )
      : null;
  return h(
    'div',
    { class: 'card' },
    h(
      'div',
      { class: 'body' },
      h('h1', { style: `color:${house.color}` }, house.name),
      h('p', { class: 'muted' }, `${agenda.name}, as its head is: ${agenda.text.charAt(0).toLowerCase()}${agenda.text.slice(1)} Under ${lead?.name ?? 'its head'} the house is ${temperWord(aggression(state, houseId), cunning(state, houseId))}.`),
      h(
        'div',
        { class: 'stats' },
        stat(`${opinionWord(o)}`, `opinion ${signed(o)}`),
        stat(`${rivalSeats(state, houseId)}`, 'council seats'),
        stat(`${r.army.troops}`, 'troops'),
        stat(wealthWord(r.credits), 'treasury'),
      ),
      h('h3', null, 'Colony'),
      h(
        'div',
        { class: 'stats' },
        stat(`${r.population}`, 'colonists'),
        stat(`${holdings(state, houseId).length}`, 'buildings'),
        stat(`${r.mood}`, 'mood'),
      ),
      h('p', { class: 'muted' }, colonyLine(r)),
      h('h3', null, 'Family'),
      h('div', { class: 'people' }, member(lead, 'Head of the house'), member(heir ?? undefined, 'Heir'), ...kin.map((c) => member(c, c.id === lead?.spouse ? 'Spouse of the head' : c.house === houseId && c.parents.length ? 'Of the blood' : 'Married in'))),
      h('h3', null, 'Wants'),
      wants.length ? h('ul', { class: 'plain' }, ...wants.map((w) => h('li', null, w))) : h('p', null, 'Nothing in particular.'),
      h('p', { class: 'muted' }, `Trades in ${agenda.wants.join(', ')}. ${contracts ? `${plural(contracts, 'contract')} with you.` : 'No contracts with you.'}`),
      state.claims.includes(houseId) ? h('div', { class: 'status ok' }, `You hold a claim on ${house.name}: a just cause for war.`) : null,
      state.grievances.includes(houseId) ? h('div', { class: 'status warn' }, `${house.name} holds a claim on you.`) : null,
      h('h3', null, 'War'),
      warWith(state, houseId)
        ? h('p', null, `At war. Score ${signed(warWith(state, houseId)!.score)}. Besiege their hexes from the map; make peace from the Houses tab.`)
        : h(
            'div',
            { class: 'options' },
            h(
              'button',
              { class: 'option', disabled: !!canDeclareWar(state, houseId), onclick: () => actions.onDeclareWar(houseId) },
              h('span', { class: 'name' }, 'Declare war'),
              h('span', { class: 'cost' }, state.claims.includes(houseId) ? 'uses your claim' : `${WAR.noClaimInfluence} influence`),
              h('span', { class: 'detail' }, `Their opinion falls to ${WAR.warOpinion}. ${r.army.troops} troops defend them; you have ${Math.round(fieldStrength(state))} strength.`),
              canDeclareWar(state, houseId) ? h('span', { class: 'why' }, canDeclareWar(state, houseId)) : null,
            ),
          ),
      h('h3', null, 'Schemes'),
      h(
        'div',
        { class: 'options' },
        ...SCHEMES.map((sc) => {
          const odds = schemeOdds(state, sc.id, houseId);
          const cost = [sc.credits ? `${sc.credits} cr` : '', sc.influence ? `${sc.influence} influence` : ''].filter(Boolean).join(' · ');
          const chances = odds.success >= 100 ? 'Always works' : `${odds.success}% to work · ${odds.discovery}–${odds.discoveryOnFailure}% to be found out`;
          const why = canScheme(state, sc.id, houseId);
          return h(
            'button',
            { class: 'option', disabled: !!why, onclick: () => actions.onScheme(sc.id, houseId) },
            h('span', { class: 'name' }, sc.name),
            h('span', { class: 'cost' }, cost),
            h('span', { class: 'detail' }, `${sc.description} ${chances}. Can't be undone.`),
            why ? h('span', { class: 'why' }, why) : null,
          );
        }),
      ),
      r.scandal ? h('div', { class: 'status warn' }, `Disgraced by scandal: one seat fewer for ${plural(r.scandal, 'season')}.`) : null,
    ),
    h(
      'div',
      { class: 'foot' },
      h('button', { onclick: actions.onClose }, 'Close'),
      holdings(state, houseId).length ? h('button', { onclick: () => actions.onShowOnMap(holdings(state, houseId)[0].index) }, 'Show on map') : null,
    ),
  );
}

function sporesSection(state: GameState, actions: HouseActions): HTMLElement[] {
  const s = state.spores;
  const family = livingFamily(state);
  const breathing = family.filter((c) => !c.traits.includes('touched')).map((c) => `${c.name} ${Math.round(c.exposure ?? 0)}%`);
  const touched = voices(state);
  const why = canCommune(state);
  const out: (HTMLElement | null)[] = [
    h('h3', null, 'Spores'),
    h(
      'div',
      { class: 'stats' },
      stat(`${Math.round(s.colony)}%`, sporeStage(s.colony)),
      stat(`${s.touched}`, 'Touched colonists'),
    ),
    h(
      'div',
      { class: 'actions wrap' },
      h('button', { class: s.masks ? 'on' : '', onclick: () => actions.onMasks('colony', !s.masks) }, s.masks ? 'Colony masks: on' : `Colony masks: off`),
      h('button', { class: s.familyMasks ? 'on' : '', onclick: () => actions.onMasks('family', !s.familyMasks) }, s.familyMasks ? 'Family masks: on' : 'Family masks: off'),
    ),
    h(
      'p',
      { class: 'muted' },
      `Harvesters and crews at the forest's edge breathe the most. Colony masks cut it to a fifth for ${Math.ceil(player(state).population * SPORES.maskCostPerColonist)} cr a season; family masks cost ${SPORES.familyMaskCost}. A family member who breathes enough becomes Touched, and only the Touched can speak with the Weave.${maskCost(state) ? ` You pay ${maskCost(state)} cr a season.` : ''}`,
    ),
    breathing.length ? h('p', { class: 'muted' }, `Family exposure: ${breathing.join(', ')}.`) : null,
    h('h3', null, 'Communion'),
    touched.length
      ? h('p', null, `${touched.map((c) => c.name).join(', ')} ${touched.length > 1 ? 'hear' : 'hears'} the Weave.`)
      : h('p', { class: 'muted' }, 'No one in the family hears it yet.'),
    pactActive(state) ? h('div', { class: 'status ok' }, `The pact of the green holds until season ${state.weave.pactUntil}. Clearing or burning forest breaks it.`) : null,
    h(
      'div',
      { class: 'actions' },
      h('button', { class: 'teal-btn', disabled: !!why, title: why ?? '', onclick: actions.onCommune }, 'Commune with the Weave'),
    ),
    why ? h('p', { class: 'muted' }, why) : h('p', { class: 'muted small' }, "Communing can't be undone."),
  ];
  return out.filter((x): x is HTMLElement => !!x);
}

function mysterySection(state: GameState): HTMLElement[] {
  const m = state.mystery;
  if (!m || m.chapter === 0) return [];
  const path =
    m.path === 'partnership'
      ? 'It wants a partner with a Touched voice.'
      : m.path === 'atonement'
        ? 'It wants amends before it will trust you.'
        : m.path === 'reckoning'
          ? 'It means to overgrow you; its patience thins each season.'
          : null;
  const out: (HTMLElement | null)[] = [
    h('h3', null, 'The mystery'),
    m.ending
      ? h('div', { class: 'status ok' }, `${ENDINGS[m.ending].name}. ${ENDINGS[m.ending].text}`)
      : h('p', null, `Chapter ${m.chapter} of 4: ${CHAPTERS[m.chapter].toLowerCase()}.${path ? ` ${path}` : ''}`),
    !m.ending && m.chapter >= 3
      ? h('p', { class: 'muted' }, `Endings: the covenant (attitude ${m.path === 'reckoning' ? MYSTERY.covenantAttitudeReckoning : MYSTERY.covenantAttitude}+ and a Touched voice), the last fire (${MYSTERY.fireTroops} troops and ${MYSTERY.fireCredits} cr to burn its heart), or the green dream (colony spores ${MYSTERY.dreamSpores}%+).`)
      : null,
  ];
  return out.filter((x): x is HTMLElement => !!x);
}

function weavePanel(state: GameState, actions: HouseActions): HTMLElement {
  const w = state.weave;
  const edge = forestNeighbours(state).length;
  const pollution = player(state).lastReport?.pollution ?? 0;
  const trend = w.lastChange > 0.3 ? 'warming to you' : w.lastChange < -0.3 ? 'turning against you' : 'unchanged';
  const harvesters = state.tiles.filter((t) => t.building === 'harvester').length;
  return h(
    'section',
    { class: 'panel weave' },
    h('h2', null, 'The Weave'),
    h(
      'div',
      { class: 'stats' },
      stat(weaveMood(w.attitude), hearsWeave(state) ? `${signed(Math.round(w.attitude))} · ${trend}` : trend),
      stat(`${weaveHealth(state)}%`, `health · ${forestCount(state)} forest hexes`),
    ),
    h(
      'ul',
      { class: 'plain' },
      h('li', null, `Pollution last season: ${pollution}. Automation pollutes; the Weave feels it.`),
      h('li', null, `${edge ? `${edge} of your buildings stand` : 'None of your buildings stand'} at the forest's edge${edge ? ', a constant irritation' : ''}. Harvesters and bio-labs don't count.`),
      h('li', null, `Left alone, it calms a little each season, up to ${weaveMood(WEAVE.calmCap)}. Clearing a hex costs ${WEAVE.clearCost} credits and hurts it; burning costs ${WEAVE.burnCost} and hurts it more.`),
      harvesters ? h('li', null, w.attitude < WEAVE.harvestMin ? 'Your harvesters stand idle: the Weave withholds its growth.' : `Your ${harvesters} harvester${harvesters > 1 ? 's' : ''} gather while it tolerates you.`) : null,
    ),
    h(
      'p',
      { class: 'muted' },
      hearsWeave(state)
        ? `It is one mind, and it never forgets. Through the Touched you hear it plainly: it holds ${Math.round(w.memory)} harms against your house.`
        : 'It is one mind, and it never forgets what your house has done. Without the Touched, you read its mood only from the outside.',
    ),
    ...sporesSection(state, actions),
    ...mysterySection(state),
  );
}
