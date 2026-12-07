import { agendaOf } from '../sim/temper';
import { houseDef } from '../sim/houses';
import { holdings, player, rivalHouses } from '../sim/factions';
// Screens for playing the Weave.
import { BUILDINGS, type BuildingId } from '../data/buildings';

import { NATIVES } from '../data/clans';
import { TERRAIN } from '../data/terrain';
import { WEAVE_PLAY as W } from '../data/weavePlay';
import type { ActionResult } from '../sim/actions';
import { fullName } from '../sim/family';
import { rival, rivalHead } from '../sim/rivals';
import type { Faction, GameState } from '../sim/state';
import {
  answered,
  canGrow,
  canGrowOrgan,
  canOvergrow,
  core,
  grow,
  growOrgan,
  heartDefence,
  holdingDefence,
  houseName,
  income,
  lobes,
  offerPact,
  overgrow,
  overgrowOdds,
  overgrowStrength,
  pactBlocked,
  storm,
  whisper,
  yearsPlayed,
} from '../sim/weavePlay';
import type { Ctx } from './context';
import { h } from './dom';

const ORGANS: BuildingId[] = ['spore_tower', 'digester', 'den'];

function option(name: string, cost: string, detail: string, why: string | null, onclick: () => void, danger = false) {
  return h(
    'button',
    { class: danger ? 'option danger' : 'option', disabled: !!why, onclick },
    h('span', { class: 'name' }, name),
    h('span', { class: 'cost' }, cost),
    h('span', { class: 'detail' }, detail),
    why ? h('span', { class: 'why' }, why) : null,
  );
}

function stat(value: string, label: string) {
  return h('div', { class: 'stat' }, h('b', null, value), h('span', null, label));
}

function standing(r: Faction): string {
  if (r.fled) return 'fled the surface';
  if (r.absorbed) return 'absorbed: part of you now';
  if (r.pact) return 'bound by a pact';
  return 'cutting the forest';
}

export function threatLine(state: GameState): string | null {
  if (!state.threat) return null;
  const r = rival(state, state.threat.houseId);
  return `${houseName(state, state.threat.houseId)} is marching on your heart with ${r?.army.troops ?? 0} troops. They arrive at the end of this year. Your heart's defence: ${heartDefence(state)}.`;
}

/** The hex panel when playing the Weave. */
export function weaveHexPanel(ctx: Ctx, index: number, close: HTMLElement): HTMLElement {
  const state = ctx.state();
  const tile = state.tiles[index];
  const parts: Node[] = [];
  const clan = state.clans.find((c) => !c.gone && c.village === index);
  const r = tile.owner ? rival(state, tile.owner) : undefined;
  if (tile.owner && r) {
    const hold = tile.building ? { index, kind: tile.building } : undefined;
    const lead = rivalHead(state, tile.owner);
    parts.push(
      h('header', null, h('h2', null, `${houseName(state, tile.owner)}: ${hold ? BUILDINGS[hold.kind].name.toLowerCase() : 'land'}`), close),
      h('p', { class: 'muted' }, `${agendaOf(state, tile.owner).name}, led by ${lead ? fullName(state, lead) : 'no one'}. ${standing(r)[0].toUpperCase()}${standing(r).slice(1)}.`),
      h('p', null, `Touched ${Math.round(r.touched ?? 0)}% · fear ${Math.round(r.fear ?? 0)} · trust ${Math.round(r.trust ?? 0)} · ${r.army.troops} troops.`),
      option(
        'Overgrow it',
        `${W.overgrowCost} biomass`,
        `Roots and creatures (strength ${overgrowStrength(state, index)}, more from dens within ${W.denRadius}) against ${holdingDefence(state, index)} defenders: ${overgrowOdds(state, index)}% chance. Taken, it becomes forest.${hold?.kind === 'hall' ? ` A frightened house (fear ${W.fleeFear}+) that loses its hall flees.` : ''} Can't be undone.`,
        canOvergrow(state, index),
        () => ctx.apply(overgrow(state, index)),
        true,
      ),
    );
  } else if (tile.building === 'heart') {
    parts.push(
      h('header', null, h('h2', null, 'The heart'), close),
      h('p', null, 'A root mass the size of a mountain, glowing with slow thought. If the newcomers burn it, the Weave dies.'),
      h('p', { class: 'muted' }, `Defence ${heartDefence(state)}: ${W.heartDefence}, +${W.denStrength} for each creature den within ${W.denRadius} hexes, +${W.heartPerClan} for each ${NATIVES.name} clan.`),
    );
    const t = threatLine(state);
    if (t) parts.push(h('div', { class: 'status warn' }, t));
  } else if (clan) {
    parts.push(
      h('header', null, h('h2', null, `Village of ${clan.name}`), close),
      h('p', null, `${clan.people} ${NATIVES.plural}, led by ${clan.leader}. Every one of them is Touched: your hands among the stalks. Each clan brings ${W.sporesPerClan} spore a year and guards your heart.`),
    );
  } else if (tile.terrain === 'forest') {
    const wild = state.wild.includes(index);
    const joined = core(state).has(index);
    parts.push(
      h('header', null, h('h2', null, tile.building ? BUILDINGS[tile.building].name : 'Your forest'), close),
      h(
        'p',
        { class: 'muted' },
        wild
          ? 'This lobe broke away and grew its own will. Reach it with your forest again and it rejoins you.'
          : joined
            ? 'Joined to your heart through the forest.'
            : `Cut off from your heart: it yields half, and a lobe of ${W.lobeBreakSize}+ hexes without a spore tower may break away.`,
      ),
    );
    if (tile.building) parts.push(h('p', null, BUILDINGS[tile.building].description));
    else if (!wild) {
      parts.push(
        h('h3', null, 'Grow an organ'),
        h(
          'div',
          { class: 'options' },
          ...ORGANS.map((id) => option(BUILDINGS[id].name, `${BUILDINGS[id].cost} biomass`, BUILDINGS[id].description, canGrowOrgan(state, index, id), () => ctx.apply(growOrgan(state, index, id)))),
        ),
      );
    }
  } else {
    parts.push(h('header', null, h('h2', null, TERRAIN[tile.terrain].name), close));
    if (tile.terrain === 'plains') {
      parts.push(
        h('p', { class: 'muted' }, 'Open ground the newcomers want.'),
        option('Grow into it', `${W.growCost} biomass`, 'The forest spreads here. Join cut-off lobes back to your heart, or hem the newcomers in.', canGrow(state, index), () => ctx.apply(grow(state, index))),
      );
    } else parts.push(h('p', { class: 'muted' }, 'The Weave cannot grow here.'));
  }
  return h('div', { class: 'sheet' }, ...parts);
}

/** The newcomers, and what the Weave can do to them. */
export function newcomersView(state: GameState, apply: (r: ActionResult) => void, onShowOnMap: (index: number) => void): HTMLElement {
  const a = answered(state);
  const t = threatLine(state);
  return h(
    'div',
    { class: 'page' },
    h(
      'section',
      { class: 'panel weave' },
      h('h2', null, 'The newcomers'),
      h('p', { class: 'muted' }, `Answer every house to win: drive it off (overgrow its hall once it fears you), absorb it (its colonists all Touched), or bind it with a pact. You have answered ${a.fled + a.absorbed + a.pacts} of ${a.total}.`),
      t ? h('div', { class: 'status warn' }, t) : null,
    ),
    ...rivalHouses(state).map((r) => {
      const id = r.id;
      const lead = rivalHead(state, id);
      const held = holdings(state, id);
      const hall = held.find((x) => x.kind === 'hall');
      const active = !r.fled && !r.absorbed;
      return h(
        'section',
        { class: 'panel weave' },
        h('div', { class: 'clan-head' }, h('b', { style: `color:${houseDef(state, id).color}` }, houseName(state, id)), h('span', { class: 'muted' }, standing(r))),
        h('p', { class: 'muted' }, `${agendaOf(state, id).name}${lead && !r.fled ? `, led by ${fullName(state, lead)}` : ''}. ${held.length} holdings, ${r.army.troops} troops.`),
        r.fled
          ? null
          : h('div', { class: 'stats' }, stat(`${Math.round(r.touched ?? 0)}%`, 'Touched'), stat(`${Math.round(r.fear ?? 0)}`, 'fear'), stat(`${Math.round(r.trust ?? 0)}`, 'trust'), stat(r.pact ? 'yes' : 'no', 'pact')),
        active
          ? h(
              'div',
              { class: 'options' },
              option('Spore storm', `${W.stormCost} spores`, `They lose ${W.stormWealth} wealth and ${Math.round(W.stormTroops * 100)}% of their troops. Fear +${W.stormFear}, Touched +${W.stormTouched}, trust ${W.stormTrust}.`, player(state).influence < W.stormCost ? `Needs ${W.stormCost} spores` : null, () => apply(storm(state, id))),
              option('Send dreams', `${W.whisperCost} spores`, `Whisper to their heirs in their sleep. Trust +${W.whisperTrust}, Touched +${W.whisperTouched}. Trust fades by ${W.trustDrift} a year.`, player(state).influence < W.whisperCost ? `Needs ${W.whisperCost} spores` : null, () => apply(whisper(state, id))),
              r.pact ? null : option('Offer a pact', `${W.pactCost} spores`, 'They swear never to cut your forest again, and count as answered.', pactBlocked(r) ?? (player(state).influence < W.pactCost ? `Needs ${W.pactCost} spores` : null), () => apply(offerPact(state, id))),
            )
          : null,
        hall ? h('div', { class: 'actions' }, h('button', { onclick: () => onShowOnMap(hall.index) }, 'Show their hall')) : null,
      );
    }),
  );
}

/** The Weave itself: its body, its income, its chronicle. */
export function bodyView(state: GameState, onShowOnMap: (index: number) => void): HTMLElement {
  const forest = state.tiles.filter((t) => t.terrain === 'forest').length;
  const joined = core(state).size;
  const cut = lobes(state);
  const got = income(state);
  const count = (id: BuildingId) => state.tiles.filter((t) => t.building === id).length;
  const heart = state.mystery.heart;
  return h(
    'div',
    { class: 'page' },
    h(
      'section',
      { class: 'panel weave' },
      h('h2', null, 'The Weave'),
      h(
        'div',
        { class: 'stats' },
        stat(`${forest}`, `forest hexes (${Math.round((100 * forest) / Math.max(1, state.weave.initialForests))}%)`),
        stat(`${joined}`, 'joined to the heart'),
        stat(`+${got.biomass}`, 'biomass a year'),
        stat(`+${got.spores}`, 'spores a year'),
      ),
      h('p', { class: 'muted' }, `Every forest hex joined to the heart yields ${W.biomassPerForest} biomass a year; cut-off lobes yield half. Below ${Math.round(W.loseForestShare * 100)}% of your first forest, the Weave dies.`),
      cut.length ? h('p', null, `${cut.length} cut-off ${cut.length === 1 ? 'lobe' : 'lobes'}: ${cut.map((g) => g.length).join(', ')} hexes. Grow forest to join them back, or a spore tower keeps a lobe loyal.`) : null,
      state.wild.length ? h('p', { class: 'muted' }, `${state.wild.length} hexes broke away and follow their own will.`) : null,
      h('h3', null, 'Organs'),
      h('p', null, `${count('spore_tower')} spore towers, ${count('digester')} digesting stalks, ${count('den')} creature dens. Tap a forest hex to grow one.`),
      h('h3', null, 'The heart'),
      h('p', null, `Defence ${heartDefence(state)}.`),
      threatLine(state) ? h('div', { class: 'status warn' }, threatLine(state)!) : null,
      heart !== null ? h('div', { class: 'actions' }, h('button', { onclick: () => onShowOnMap(heart) }, 'Show the heart')) : null,
    ),
    h(
      'section',
      { class: 'panel' },
      h('h2', null, 'Memory'),
      h('p', { class: 'muted' }, `Year ${yearsPlayed(state) + 1} of the newcomers. The Weave remembers:`),
      h('ul', { class: 'plain' }, ...state.chronicle.slice(-12).reverse().map((c) => h('li', null, c.text))),
    ),
  );
}

export function weaveReportCard(state: GameState, onClose: () => void): HTMLElement {
  const items: Node[] = [];
  for (const s of state.weaveLog ?? []) {
    if (!s.lines.length) continue;
    items.push(h('h3', null, s.title), h('ul', null, ...s.lines.map((l) => h('li', { class: /march|burned|cleared|killed|broken away/.test(l) ? 'warn' : '' }, l))));
  }
  const t = threatLine(state);
  if (t) items.push(h('div', { class: 'status warn' }, t));
  return h(
    'div',
    { class: 'card' },
    h('div', { class: 'body' }, h('h1', null, `Year ${yearsPlayed(state)} report`), ...items),
    h('div', { class: 'foot' }, h('button', { class: 'primary', onclick: onClose }, `Into year ${yearsPlayed(state) + 1}`)),
  );
}
