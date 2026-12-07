import { canLeave, isMember, members, rejoinBlocked } from '../sim/federation';
import { houseDef, houseDefs } from '../sim/houses';
import { explored, fogged } from '../sim/fog';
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
import { canBuildDrones, canDeclareWar, canRecruit, commanders, fieldStrength, foesIn, inWar, opponentOf, peaceTerms, reasonsForWar, scoreFor, warsOf, warWith } from '../sim/war';
import { opinion } from '../sim/relations';
import { BUILDINGS } from '../data/buildings';
import { WAR } from '../data/war';
import { SPORES, WEAVE, WEAVE_AI, sporeStage, weaveMood } from '../data/weave';
import { isOrgan, weavePact, weaveRegard } from '../sim/weaveAI';
import { canCommune, hearsWeave, maskCost, pactActive, voices } from '../sim/spores';
import { forestCount, forestNeighbours, weaveHealth } from '../sim/weave';
import { ageOf, charById, effectiveSkills, findHeir, fullName, livingFamily } from '../sim/family';
import { agendaOf, aggression, beliefOf, cunning, temperWord } from '../sim/temper';
import { agentIn, courtiers, postName } from '../sim/court';
import { answerHint, canOffer, dealLine, dealsOf, kin, type Offer } from '../sim/diplomacy';
import { DIPLOMACY } from '../data/diplomacy';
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
  onLeaveFederation(): void;
  onRejoin(): void;
  onPeace(houseId: string, terms: 'white' | 'tribute' | 'yield'): void;
  onMasks(who: 'colony' | 'family', on: boolean): void;
  onCommune(): void;
  onClan(result: ActionResult): void;
  onOffer(houseId: string, offer: Offer): void;
  onCancelDeal(dealId: number): void;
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
      `Troops are colonists taken from work; drones need machine parts and stay home to guard when the army marches. A commander adds ${Math.round(WAR.commandPerWar * 100)}% strength per point of war skill, and can fall in battle. To attack, declare war on a house (a fellow member of the federation only once one of you has left it), then tap one of its buildings on the map and besiege it. Houses at war besiege and raid your buildings the same way.`,
    ),
  );
}

function warsPanel(state: GameState, actions: HouseActions): HTMLElement | null {
  if (!state.wars.length) return null;
  const mine = warsOf(state, state.playerId);
  const others = state.wars.filter((w) => !inWar(w, state.playerId));
  const side = (ids: string[]) => ids.map((id) => (id === state.playerId ? 'you' : state.factions[id].name)).join(', ');
  return h(
    'section',
    { class: 'panel' },
    h('h2', null, 'Wars'),
    ...mine.map((w) => {
      const foe = opponentOf(w, state.playerId);
      const f = state.factions[foe];
      const t = peaceTerms(state, foe)!;
      const score = scoreFor(w, state.playerId);
      const allies = foesIn(w, foe).filter((x) => x !== state.playerId);
      const theirs = foesIn(w, state.playerId).filter((x) => x !== foe);
      return h(
        'div',
        { class: 'war' },
        h('h3', null, h('span', { style: `color:${f.color}` }, f.name), ` · ${w.attackers[0] === state.playerId ? 'your war' : w.defenders[0] === state.playerId ? 'they attacked' : 'you joined'} · ${plural(state.turn - w.since, 'season')}`),
        allies.length || theirs.length ? h('p', { class: 'muted' }, [allies.length ? `With you: ${side(allies)}.` : '', theirs.length ? `With them: ${side(theirs)}.` : ''].join(' ')) : null,
        h('div', { class: 'score' }, h('i', { style: `left:${50 + score / 2}%` })),
        h('p', { class: 'muted' }, `War score ${signed(score)}. Taking holdings and winning battles raise it; raids on you lower it.${t.whole ? '' : ' You are not leading this war: peace is a separate peace, and the war goes on without you.'}`),
        h(
          'div',
          { class: 'actions wrap' },
          h('button', { disabled: !t.white, title: t.white ? '' : 'They think they can still win', onclick: () => actions.onPeace(foe, 'white') }, 'Offer peace'),
          h(
            'button',
            { disabled: t.tribute === null, title: t.tribute === null ? `They pay once the score is +${WAR.tributeScore}` : '', onclick: () => actions.onPeace(foe, 'tribute') },
            t.tribute === null ? 'Demand tribute' : `Demand ${t.tribute} cr`,
          ),
          h('button', { class: 'danger', disabled: player(state).credits < t.yieldCost, onclick: () => actions.onPeace(foe, 'yield') }, `Pay ${t.yieldCost} cr for peace`),
        ),
      );
    }),
    others.length ? h('h3', null, 'Elsewhere on the planet') : null,
    ...others.map((w) =>
      h('p', { class: 'muted' }, `${side(w.attackers)} against ${side(w.defenders)}, ${plural(state.turn - w.since, 'season')}; ${w.score > 20 ? 'the attackers are winning' : w.score < -20 ? 'the defenders are winning' : 'neither side is winning'}.`),
    ),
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
      `Seats come from credits, land, influence and halls taken (up to ${POLITICS.seatCap}). Every spring the council votes on one law; it also votes on letting a house that left come back, and on going to war as one when an outsider attacks a member. Proposing a change costs ${POLITICS.proposeCost} influence; lobbying wavering houses during a vote costs ${POLITICS.lobbyCost}.`,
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

  const inside = isMember(state, state.playerId);
  const rejoinWhy = inside ? null : rejoinBlocked(state, state.playerId);
  const federation = h(
    'section',
    { class: 'panel' },
    h('h2', null, 'Federation'),
    h(
      'p',
      { class: 'muted' },
      `The founding houses' democratic alliance: its members sit on the council, share its taxes and laws, and never fight each other. Members: ${members(state).map((id) => (id === state.playerId ? 'you' : state.factions[id].name)).join(', ')}.`,
    ),
    ...houseDefs(state)
      .filter((d) => rival(state, d.id) && !isMember(state, d.id))
      .map((d) => h('div', { class: 'status warn' }, `${d.name} has left the federation: it may fight anyone, and anyone may fight it.`)),
    inside
      ? h(
          'div',
          { class: 'actions' },
          h('button', { class: 'danger', disabled: !!canLeave(state), title: canLeave(state) ?? '', onclick: actions.onLeaveFederation }, 'Leave the federation'),
        )
      : h('div', { class: 'actions' }, h('button', { disabled: !!rejoinWhy, title: rejoinWhy ?? '', onclick: actions.onRejoin }, 'Ask to come back')),
    h(
      'p',
      { class: 'muted' },
      inside
        ? `Leaving frees you to fight its members, but costs your council seats, its tax share and ${-POLITICS.federation.leaveOpinion} opinion with every member.`
        : `Outside the federation, you have no seat and pay no trade tax, and its law of war doesn't bind you. You may ask to come back after ${POLITICS.federation.rejoinAfter} seasons at peace with every member, if most members think well of you.${rejoinWhy ? ` ${rejoinWhy}.` : ''}`,
    ),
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
            h('small', { class: 'muted' }, `${agendaOf(state, house.id).name} · ${isMember(state, house.id) ? plural(rivalSeats(state, house.id), 'seat') : 'left the federation'} · ${rival(state, house.id)!.army.troops} troops${warsOf(state, house.id).length ? ' · at war' : ''}`),
          ),
          h('span', { class: `traits ${o <= -10 ? 'down' : o >= 10 ? 'up' : 'muted'}` }, `${opinionWord(o)} ${signed(o)}`),
        );
      }),
    ),
  );
  return h('div', { class: 'page' }, warsPanel(state, actions), weavePanel(state, actions), clansPanel(state, actions.onClan, actions.onShowOnMap, actions.onOpenCharacter), armyPanel(state, actions), federation, council, houses, planetsPanel(state));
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
      ...courtSection(state, houseId, actions),
      h('h3', null, 'Wants'),
      wants.length ? h('ul', { class: 'plain' }, ...wants.map((w) => h('li', null, w))) : h('p', null, 'Nothing in particular.'),
      h('p', { class: 'muted' }, `Trades in ${agenda.wants.join(', ')}. ${contracts ? `${plural(contracts, 'contract')} with you.` : 'No contracts with you.'}`),
      !isMember(state, houseId) ? h('div', { class: 'status warn' }, `Left the federation in ${dateLabel(r.leftTurn ?? state.turn).toLowerCase()}: no seat, and free to fight anyone.`) : null,
      ...warsOf(state, houseId)
        .filter((w) => !inWar(w, state.playerId))
        .map((w) => h('div', { class: 'status warn' }, `At war with ${foesIn(w, houseId).map((id) => state.factions[id].name).join(', ')}.`)),
      state.claims.includes(houseId) ? h('div', { class: 'status ok' }, `You hold a claim on ${house.name}: a just cause for war.`) : null,
      state.grievances.includes(houseId) ? h('div', { class: 'status warn' }, `${house.name} holds a claim on you.`) : null,
      ...diplomacySection(state, houseId, actions),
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
              h('span', { class: 'cost' }, state.claims.includes(houseId) ? 'uses your claim' : isMember(state, state.playerId) ? `${WAR.noClaimInfluence} influence` : 'no claim needed'),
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

/** Offers you can put to a house, what you know of how it would answer, and your agreements with it. */
function diplomacySection(state: GameState, houseId: string, actions: HouseActions): (HTMLElement | null)[] {
  const you = state.playerId;
  const made = state.offersMade[houseId];
  const option = (name: string, cost: string, detail: string, offer: Offer) => {
    const why = canOffer(state, houseId, offer);
    return h(
      'button',
      { class: 'option', disabled: !!why, onclick: () => actions.onOffer(houseId, offer) },
      h('span', { class: 'name' }, name),
      h('span', { class: 'cost' }, cost),
      h('span', { class: 'detail' }, `${detail} ${why ? '' : answerHint(state, houseId, offer) + '.'}`),
      why ? h('span', { class: 'why' }, why) : null,
    );
  };
  // Matches: your unmarried grown family with theirs; theirs joins your house.
  const single = (fid: string) => livingFamily(state, fid).filter((c) => !offerBlockPerson(state, c));
  const pairs = single(you).flatMap((a) => single(houseId).filter((b) => b.sex !== a.sex).map((b) => ({ a, b })));
  let pair = 0;
  const D = DIPLOMACY;
  const mine = dealsOf(state, you).filter((d) => d.a === houseId || d.b === houseId);
  return [
    h('h3', null, 'Diplomacy'),
    made && made.turn === state.turn ? h('div', { class: 'status' }, made.text) : null,
    ...mine.map((d) => h('div', { class: 'court-row' }, h('span', { style: 'flex:1' }, dealLine(state, d, you)), h('button', { class: 'small', onclick: () => actions.onCancelDeal(d.id) }, 'End'))),
    kin(state, you, houseId) ? h('p', { class: 'muted' }, 'Your houses are joined by marriage: kin warm to each other, and are slow to fight.') : null,
    h(
      'div',
      { class: 'options' },
      ...D.gifts.map((credits) => option(`Send a gift of ${credits}`, `${credits} cr`, `Their opinion of you rises by ${Math.min(D.giftCap, (credits / 10) * D.giftPer10)}.`, { kind: 'gift', credits })),
      option('Trade agreement', `${D.tradeSeasons / 4} years`, `Both houses earn ${D.tradeIncome} credits a season.`, { kind: 'trade' }),
      option(`Lend ${D.workers} workers`, `${D.workerSeasons} seasons`, `They pay ${D.workerPay} credits a season for each.`, { kind: 'workers', lend: true }),
      option(`Borrow ${D.workers} workers`, `${D.workers * D.workerPay} cr a season`, `For ${D.workerSeasons} seasons.`, { kind: 'workers', lend: false }),
      option('Alliance', 'until broken', 'Each defends the other when attacked; either may call the other to its wars. Breaking it by war is remembered.', { kind: 'alliance' }),
      option('Offer protection', `+${D.tribute} cr a season`, 'They pay you tribute; you defend them when attacked.', { kind: 'protection', protect: true }),
      option('Ask for protection', `${D.tribute} cr a season`, 'You pay tribute; they defend you when attacked.', { kind: 'protection', protect: false }),
    ),
    pairs.length
      ? h(
          'div',
          { class: 'court-pick' },
          h(
            'select',
            { 'aria-label': 'Match', onchange: (e: Event) => (pair = Number((e.target as HTMLSelectElement).value)) },
            ...pairs.map((p, i) => h('option', { value: String(i) }, `${p.a.name} & ${fullName(state, p.b)}`)),
          ),
          h('button', { class: 'small', disabled: !!canOffer(state, houseId, { kind: 'marriage', who: pairs[0].a.id, spouse: pairs[0].b.id }), onclick: () => actions.onOffer(houseId, { kind: 'marriage', who: pairs[pair].a.id, spouse: pairs[pair].b.id }) }, 'Propose a match'),
        )
      : null,
    pairs.length ? h('p', { class: 'muted small' }, 'The spouse joins your house. Kin warm to each other and are slow to fight.') : null,
  ];
}

/** Whether someone is free to marry, as far as you can see. */
function offerBlockPerson(state: GameState, c: { spouse: number | null; born: number; died: number | null; fate: string | null }): boolean {
  const age = Math.floor((state.turn - c.born) / 4);
  return c.died !== null || (c.spouse !== null && charById(state, c.spouse)?.died === null) || age < 18 || (age > 50 && c.fate !== 'robot');
}

/** A house's court as the colony sees it, and what your envoy and spy there report. */
function courtSection(state: GameState, houseId: string, actions: HouseActions): HTMLElement[] {
  const out: HTMLElement[] = [];
  const theirs = courtiers(state, houseId).filter((c) => c.post!.kind !== 'spy');
  if (theirs.length) {
    out.push(
      h('h3', null, 'Court'),
      h(
        'div',
        { class: 'people' },
        ...theirs.map((c) =>
          h(
            'button',
            { class: 'person', onclick: () => actions.onOpenCharacter(c.id) },
            portrait(state, c, 40),
            h('span', { class: 'who' }, h('b', null, fullName(state, c)), h('small', { class: 'muted' }, postName(state, c.post!))),
          ),
        ),
      ),
    );
  }
  const envoy = agentIn(state, state.playerId, 'envoy', houseId);
  const spy = agentIn(state, state.playerId, 'spy', houseId);
  if (!envoy && !spy) return out;
  out.push(h('h3', null, 'Word from your people'));
  if (envoy) {
    const plans = Object.values(state.factions)
      .filter((f) => f.id !== houseId && !f.gone && f.kind === 'house')
      .map((f) => ({ f, why: reasonsForWar(state, houseId, f.id) }))
      .filter((x) => x.why.length);
    const views = Object.values(state.factions)
      .filter((f) => f.id !== houseId && !f.gone && f.kind === 'house')
      .map((f) => `${f.id === state.playerId ? 'you' : f.name} ${signed(opinion(state, houseId, f.id))}`);
    out.push(
      h('p', null, h('b', null, `${envoy.name}, your envoy: `), plans.length ? plans.map((x) => `they have cause against ${x.f.id === state.playerId ? 'you' : x.f.name} (${x.why.join(', ')})`).join('; ') + '.' : 'they have no cause for war against anyone.'),
      h('p', { class: 'muted' }, `What they think of the others: ${views.join(', ')}.`),
    );
  }
  if (spy) {
    const agents = courtiers(state, houseId).filter((c) => c.post!.kind === 'spy');
    out.push(
      h(
        'p',
        null,
        h('b', null, `${spy.name}, your spy: `),
        `${r(state, houseId).credits} credits in their treasury; ${agents.length ? `they keep spies in ${agents.map((c) => (c.post!.target === state.playerId ? 'your house' : state.factions[c.post!.target!].name)).join(', ')}` : 'they keep no spies'}. You see around their seat, and your schemes against them go better.`,
      ),
    );
  }
  return out;
}

const r = (state: GameState, id: string) => state.factions[id];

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
    ...weaveTurnSection(state),
    ...sporesSection(state, actions),
    ...mysterySection(state),
  );
}

/** The Weave's own year: what it does, what you have seen of its organs, and how it regards the other houses. */
function weaveTurnSection(state: GameState): HTMLElement[] {
  const seen = fogged(state).tiles.filter((t) => isOrgan(t.building) && !t.owner);
  const count = (id: string) => seen.filter((t) => t.building === id).length;
  const others = Object.values(state.factions).filter((f) => f.kind === 'house' && f.id !== state.playerId && !f.gone);
  const pacts = others.filter((f) => weavePact(state, f.id));
  return [
    h('h3', null, 'Its year'),
    h(
      'p',
      { class: 'muted' },
      `Each spring the Weave takes its turn, as a house does. It grows forest and organs with biomass, and spends spores on storms and whispers. It sees what touches its forest. A house it hates (${signed(WEAVE_AI.stormAt)} or worse) gets spore storms. Below ${signed(WEAVE_AI.overgrowAt)}, its creatures overgrow that house's works at the forest's edge, though never its seat or what keeps its people alive (homes, food, water and power), and the most automated first. Houses it likes (${signed(WEAVE_AI.whisperAt)} or better) hear its whispers and receive its gifts. It calls you to communion when it has something to say.`,
    ),
    h(
      'p',
      null,
      seen.length
        ? `Organs you have seen: ${count('spore_tower')} spore towers, ${count('digester')} digesting stalks, ${count('den')} creature dens.`
        : 'You have seen none of its organs yet.',
      pacts.length ? ` Bound by pacts with it: ${pacts.map((f) => f.name).join(', ')}.` : '',
    ),
    hearsWeave(state)
      ? h('p', null, `The Touched say it is ${others.map((f) => `${weaveMood(weaveRegard(state, f.id))} toward ${f.name}`).join(', ')}.`)
      : h('p', { class: 'muted' }, 'Without the Touched, you can only guess how it regards the other houses.'),
  ];
}
