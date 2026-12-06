import { HOUSES, HOUSE_BY_ID, lawPreference } from '../data/houses';
import { LAWS } from '../data/laws';
import { POLITICS } from '../data/politics';
import { TRAITS } from '../data/traits';
import { SCHEMES } from '../data/schemes';
import { canPropose, motionTitle, nextSession } from '../sim/council';
import { canScheme, schemeOdds } from '../sim/schemes';
import { canBuildDrones, canDeclareWar, canRecruit, commanders, fieldStrength, peaceTerms, warWith } from '../sim/war';
import { BUILDINGS } from '../data/buildings';
import { WAR } from '../data/war';
import { WEAVE, weaveMood } from '../data/weave';
import { forestCount, forestNeighbours, weaveHealth } from '../sim/weave';
import { ageOf, charById, effectiveSkills, fullName } from '../sim/family';
import { influenceIncome, playerSeats, rivalHead, rivalSeats } from '../sim/rivals';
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
}

function armyPanel(state: GameState, actions: HouseActions): HTMLElement {
  const a = state.army;
  const target = a.target !== null ? state.tiles[a.target] : null;
  const holding = target?.owner ? state.rivals[target.owner]?.holdings.find((x) => x.index === a.target) : undefined;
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
          `Besieging ${HOUSE_BY_ID[target.owner].name}'s ${BUILDINGS[holding.kind].name.toLowerCase()}: ${a.siege} of ${need} victories.`,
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
      const house = HOUSE_BY_ID[w.houseId];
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
          h('button', { class: 'danger', disabled: state.credits < t.yieldCost, onclick: () => actions.onPeace(w.houseId, 'yield') }, `Pay ${t.yieldCost} cr for peace`),
        ),
      );
    }),
  );
}

export function housesView(state: GameState, actions: HouseActions): HTMLElement {
  const seats = playerSeats(state);
  const total = seats + HOUSES.reduce((sum, h) => sum + rivalSeats(state, h.id), 0);
  const council = h(
    'section',
    { class: 'panel' },
    h('h2', null, 'Council'),
    h(
      'div',
      { class: 'stats' },
      stat(`${seats}/${total}`, 'your seats'),
      stat(`${state.influence}`, `influence (+${influenceIncome(state)})`),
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
        h('p', { class: 'muted' }, current.effect, ' ', supporters(law.id, current.id)),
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
      ...HOUSES.filter((x) => state.rivals[x.id]).map((house) => {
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
            h('small', { class: 'muted' }, `${house.agenda} · ${plural(rivalSeats(state, house.id), 'seat')} · ${state.rivals[house.id].troops} troops`),
          ),
          h('span', { class: `traits ${o <= -10 ? 'down' : o >= 10 ? 'up' : 'muted'}` }, `${opinionWord(o)} ${signed(o)}`),
        );
      }),
    ),
  );
  return h('div', { class: 'page' }, warsPanel(state, actions), weavePanel(state), armyPanel(state, actions), council, houses);
}

const plural = (n: number, w: string) => `${n} ${n === 1 ? w : `${w}s`}`;

function supporters(lawId: string, option: string): string {
  const fans = HOUSES.filter((x) => lawPreference(x, lawId, option) > 0).map((x) => x.name.replace('House ', ''));
  const foes = HOUSES.filter((x) => lawPreference(x, lawId, option) < 0).map((x) => x.name.replace('House ', ''));
  return [fans.length ? `Backed by ${fans.join(', ')}.` : '', foes.length ? `Opposed by ${foes.join(', ')}.` : ''].join(' ');
}

function stat(value: string, label: string) {
  return h('div', { class: 'stat' }, h('b', null, value), h('span', null, label));
}

/** A rival house's card: its head and heir, what it wants, how it sees you. */
export function houseCard(state: GameState, houseId: string, actions: HouseActions & { onClose(): void }): HTMLElement {
  const house = HOUSE_BY_ID[houseId];
  const r = state.rivals[houseId];
  const lead = charById(state, r.headId);
  const heir = charById(state, r.heirId);
  const o = state.houses[houseId]?.opinion ?? 0;
  const wants = LAWS.flatMap((law) =>
    law.options.filter((op) => lawPreference(house, law.id, op.id) > 0).map((op) => `${law.name}: ${op.name.toLowerCase()}`),
  );
  const contracts = state.contracts.filter((c) => c.houseId === houseId).length;
  const member = (c: typeof lead, role: string) =>
    c
      ? h(
          'button',
          { class: 'person', onclick: () => actions.onOpenCharacter(c.id) },
          portrait(state, c, 48),
          h('span', { class: 'who' }, h('b', null, fullName(state, c)), h('small', { class: 'muted' }, `${role} · ${ageOf(c, state.turn)}`)),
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
      h('p', { class: 'muted' }, `${house.agenda}. ${house.agendaText}`),
      h(
        'div',
        { class: 'stats' },
        stat(`${opinionWord(o)}`, `opinion ${signed(o)}`),
        stat(`${rivalSeats(state, houseId)}`, 'council seats'),
        stat(`${r.troops}`, 'troops'),
        stat(wealthWord(r.wealth), 'treasury'),
      ),
      h('h3', null, 'Family'),
      h('div', { class: 'people' }, member(lead, 'Head of the house'), member(heir, 'Heir')),
      h('h3', null, 'Wants'),
      wants.length ? h('ul', { class: 'plain' }, ...wants.map((w) => h('li', null, w))) : h('p', null, 'Nothing in particular.'),
      h('p', { class: 'muted' }, `Trades in ${house.wants.join(', ')}. ${contracts ? `${plural(contracts, 'contract')} with you.` : 'No contracts with you.'}`),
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
              h('span', { class: 'detail' }, `Their opinion falls to ${WAR.warOpinion}. ${r.troops} troops defend them; you have ${Math.round(fieldStrength(state))} strength.`),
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
            h('span', { class: 'detail' }, `${sc.description} ${chances}.`),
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
      r.holdings.length ? h('button', { onclick: () => actions.onShowOnMap(r.holdings[0].index) }, 'Show on map') : null,
    ),
  );
}

function weavePanel(state: GameState): HTMLElement {
  const w = state.weave;
  const edge = forestNeighbours(state).length;
  const pollution = state.lastReport?.pollution ?? 0;
  const trend = w.lastChange > 0.3 ? 'warming to you' : w.lastChange < -0.3 ? 'turning against you' : 'unchanged';
  const harvesters = state.tiles.filter((t) => t.building === 'harvester').length;
  return h(
    'section',
    { class: 'panel weave' },
    h('h2', null, 'The Weave'),
    h(
      'div',
      { class: 'stats' },
      stat(weaveMood(w.attitude), trend),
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
    h('p', { class: 'muted' }, 'It is one mind, and it never forgets what your house has done. You read its mood only from the outside.'),
  );
}
