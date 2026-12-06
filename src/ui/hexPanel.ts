import { BUILDINGS, type BuildingDef } from '../data/buildings';
import { CONFIG } from '../data/config';
import { HOUSE_BY_ID } from '../data/houses';
import { ROADS } from '../data/transport';
import { FACTIONS } from '../data/factions';
import { TERRAIN } from '../data/terrain';
import { TIERS, nextTier } from '../data/tiers';
import {
  build,
  buildCost,
  buildRoad,
  roadCost,
  canBuild,
  canBuildRoad,
  canUpgrade,
  canUpgradeRoad,
  demolish,
  demolishRefund,
  upgrade,
  upgradeCost,
  upgradeRoad,
} from '../sim/actions';
import { fullName } from '../sim/family';
import { networkOf, networkStock } from '../sim/network';
import { rivalHead } from '../sim/rivals';
import { besiege, canBesiege, fieldStrength, warWith } from '../sim/war';
import { WAR } from '../data/war';
import { WEAVE } from '../data/weave';
import { buildingHarm, canClear, clearForest, forestNeighbours } from '../sim/weave';
import { recipeAt } from '../sim/recipe';
import type { GameState } from '../sim/state';
import type { Ctx } from './context';
import { h } from './dom';
import { amounts, plural, signed } from './format';
import { opinionWord } from './houses';
import { clanCard } from './clans';
import { clanAt } from '../sim/clans';

/** One line on what a building type needs and makes, at the manual tier. */
export function buildingSummary(def: BuildingDef): string {
  const crew = def.crew ? `Crew ${def.crew} · ` : '';
  if (def.housing) return `Houses ${def.housing} colonists`;
  if (def.tradeCapacity) return `${crew}Trades up to ${def.tradeCapacity} goods per season`;
  return `${crew}Needs ${amounts(def.inputs)} · makes ${amounts(def.outputs)}`;
}

function optionButton(name: string, cost: string, detail: string, why: string | null, onclick: () => void) {
  return h(
    'button',
    { class: 'option', disabled: !!why, onclick },
    h('span', { class: 'name' }, name),
    h('span', { class: 'cost' }, cost),
    h('span', { class: 'detail' }, detail),
    why ? h('span', { class: 'why' }, why) : null,
  );
}

function networkSection(state: GameState, index: number) {
  const net = networkOf(state, index);
  if (!net) {
    return h('p', { class: 'muted' }, 'Not connected to any building. Roads must touch a building to carry goods.');
  }
  const stored = amounts(networkStock(state, net.buildings), 'nothing stored');
  const lines: Node[] = [h('h3', null, 'Network')];
  if (net.sites.length > 1) {
    lines.push(
      h(
        'p',
        null,
        `${plural(net.buildings.length, 'building')} in ${plural(net.sites.length, 'site')}. Touching buildings share freely; goods between sites travel by road, up to ${net.capacity} per season (set by the weakest road).`,
      ),
    );
    const freight = state.lastReport?.freight.find((f) => f.roads.some((r) => net.tiles.has(r)));
    if (freight) {
      const full = freight.used >= freight.capacity;
      lines.push(h('p', { class: full ? 'warn' : 'muted' }, `Freight last season: ${freight.used} of ${freight.capacity} goods${full ? ' (roads full)' : ''}.`));
    }
  } else {
    lines.push(h('p', null, `${plural(net.buildings.length, 'connected building')} share goods and power.`));
  }
  lines.push(h('p', { class: 'muted' }, `Storage: ${stored} (max ${CONFIG.storageCap} of each per site)`));
  return h('div', null, ...lines);
}

function buildingView(ctx: Ctx, index: number, close: HTMLElement): Node[] {
  const state = ctx.state();
  const tile = state.tiles[index];
  const def = BUILDINGS[tile.building!];
  const st = state.status[index];
  const recipe = recipeAt(state, index);
  const tier = TIERS[tile.tier];
  const parts: (Node | null)[] = [
    h('header', null, h('h2', null, def.name), close),
    h(
      'p',
      { class: 'muted' },
      def.upgradable ? `${tier.name} · ` : '',
      `On ${TERRAIN[tile.terrain].name.toLowerCase()} · ${def.description}`,
    ),
    !st
      ? h('div', { class: 'status new' }, 'New: starts working when the season ends.')
      : st.running
        ? h('div', { class: 'status ok' }, st.note ? `Running last season: ${st.note}.` : 'Running last season.')
        : h('div', { class: 'status warn' }, `Stopped: ${st.reason}.`),
  ];
  const facts: string[] = [];
  if (recipe.crew) facts.push(`Crew ${recipe.crew}`);
  if (def.housing) facts.push(`Houses ${def.housing} colonists`);
  if (def.tradeCapacity) facts.push(`Trades up to ${recipe.tradeCapacity} goods per season (see Market)`);
  if (Object.keys(recipe.inputs).length) facts.push(`Needs ${amounts(recipe.inputs)}`);
  if (Object.keys(recipe.outputs).length) facts.push(`Makes ${amounts(recipe.outputs)}`);
  parts.push(h('p', null, facts.join(' · ') || 'No upkeep.'));
  const harm = buildingHarm(state, index);
  if (harm > 0) parts.push(h('p', { class: 'teal' }, `Troubles the Weave: −${Math.round(harm * 100) / 100} attitude a season${forestNeighbours(state).includes(index) ? ' (it stands at the forest edge)' : ''}.`));
  if (Object.keys(recipe.bonus).length) {
    parts.push(h('p', { class: 'amber' }, `Includes +${amounts(recipe.bonus)} from neighbours.`));
  } else if (def.bonus) {
    parts.push(h('p', { class: 'muted' }, `Tip: +${amounts(def.bonus.perNeighbor)} next to a ${BUILDINGS[def.bonus.neighbor].name.toLowerCase()}.`));
  }

  if (def.upgradable) {
    const next = nextTier(tile.tier);
    const cost = upgradeCost(state, index);
    if (next && cost) {
      parts.push(
        h('h3', null, 'Automation'),
        optionButton(
          `Upgrade to ${next.name}`,
          `${cost.credits} cr + ${cost.parts} parts`,
          next.description,
          canUpgrade(state, index),
          () => ctx.apply(upgrade(state, index)),
        ),
      );
    } else {
      parts.push(h('p', { class: 'muted' }, 'Fully automated.'));
    }
  }
  parts.push(
    networkSection(state, index),
    h(
      'div',
      { class: 'actions' },
      h('button', { class: 'danger', onclick: () => ctx.apply(demolish(state, index)) }, `Demolish (+${demolishRefund(state, index)} cr)`),
    ),
  );
  return parts.filter((p): p is Node => p !== null);
}

function emptyView(ctx: Ctx, index: number, close: HTMLElement): Node[] {
  const state = ctx.state();
  const tile = state.tiles[index];
  const terrain = TERRAIN[tile.terrain];
  const parts: Node[] = [
    h('header', null, h('h2', null, tile.road ? `${ROADS[tile.road].name} on ${terrain.name.toLowerCase()}` : terrain.name), close),
    h('p', { class: 'muted' }, terrain.description),
  ];
  if (state.mystery?.heart === index && state.mystery.chapter >= 3 && !state.mystery.ending) {
    parts.push(h('div', { class: 'status ok' }, 'The heart of the Weave lies under this forest, glowing with slow thought.'));
  }
  if (tile.road) {
    const road = ROADS[tile.road];
    const to = road.upgradesTo ? ROADS[road.upgradesTo] : null;
    parts.push(h('p', null, road.description));
    if (to) {
      parts.push(
        h('h3', null, 'Upgrade'),
        optionButton(`Upgrade to ${to.name.toLowerCase()}`, `${roadCost(state, road.upgradesTo!)} cr`, to.description, canUpgradeRoad(state, index), () =>
          ctx.apply(upgradeRoad(state, index)),
        ),
      );
    }
    parts.push(
      networkSection(state, index),
      h(
        'div',
        { class: 'actions' },
        h('button', { class: 'danger', onclick: () => ctx.apply(demolish(state, index)) }, `Remove ${road.name.toLowerCase()} (+${demolishRefund(state, index)} cr)`),
      ),
    );
  }
  const faction = FACTIONS[state.factionId];
  const options = faction.buildable
    .map((id) => BUILDINGS[id])
    .filter((def) => def.terrain.includes(tile.terrain))
    .map((def) =>
      optionButton(def.name, `${buildCost(state, def.id)} cr`, buildingSummary(def), canBuild(state, index, def.id), () =>
        ctx.apply(build(state, index, def.id)),
      ),
    );
  if (!tile.road && faction.canBuildRoads && tile.terrain !== 'forest') {
    options.push(
      optionButton('Road', `${roadCost(state, 'road')} cr`, ROADS.road.description, canBuildRoad(state, index), () =>
        ctx.apply(buildRoad(state, index)),
      ),
    );
  }
  if (tile.terrain === 'forest') {
    options.push(
      optionButton('Clear the forest', `${WEAVE.clearCost} cr`, 'Cut it down to plains. The Weave feels it.', canClear(state, index, false), () =>
        ctx.apply(clearForest(state, index, false)),
      ),
      optionButton('Burn the forest', `${WEAVE.burnCost} cr`, 'Cheap and quick. The Weave feels it far more, and remembers.', canClear(state, index, true), () =>
        ctx.apply(clearForest(state, index, true)),
      ),
    );
  }
  if (options.length) parts.push(h('h3', null, 'Build'), h('div', { class: 'options' }, ...options));
  return parts;
}

function villageView(ctx: Ctx, index: number, close: HTMLElement): Node[] {
  const state = ctx.state();
  const clan = clanAt(state, index)!;
  return [
    h('header', null, h('h2', null, `Village of ${clan.name}`), close),
    h('p', { class: 'muted' }, `Huts grown from living stalks, deep in the Weave's forest. Nothing of yours can be built here${clan.protected ? ' or next to it' : ''}.`),
    clanCard(state, clan, ctx.apply),
  ];
}

function rivalView(ctx: Ctx, index: number, close: HTMLElement): Node[] {
  const state = ctx.state();
  const tile = state.tiles[index];
  const house = HOUSE_BY_ID[tile.owner!];
  const holding = state.rivals[house.id]?.holdings.find((x) => x.index === index);
  const def = holding ? BUILDINGS[holding.kind] : null;
  const lead = rivalHead(state, house.id);
  const opinion = state.houses[house.id]?.opinion ?? 0;
  return [
    h('header', null, h('h2', null, def ? `${house.name}: ${def.name.toLowerCase()}` : house.name), close),
    h('p', { class: 'muted' }, `On ${TERRAIN[tile.terrain].name.toLowerCase()} · held by ${house.name}, ${house.agenda.toLowerCase()}.`),
    h('p', null, `Led by ${lead ? fullName(state, lead) : 'no one'}. Opinion of you: ${opinionWord(opinion)} (${signed(opinion)}).`),
    h('p', { class: 'muted' }, holding?.kind === 'hall' ? 'The seat of the house. Taken in war, it houses colonists and brings influence.' : 'Taken in war, it becomes yours and runs like your own buildings.'),
    siege(ctx, index),
    h('div', { class: 'actions' }, h('button', { onclick: () => ctx.openHouse(house.id) }, `About ${house.name}`)),
  ];
}

function siege(ctx: Ctx, index: number): Node {
  const state = ctx.state();
  const owner = state.tiles[index].owner!;
  const holding = state.rivals[owner].holdings.find((x) => x.index === index);
  if (state.army.target === index) {
    const need = holding?.kind === 'hall' ? WAR.hallSiegeWins : WAR.siegeWins;
    return h('div', { class: 'status warn' }, `Your army besieges it: ${state.army.siege} of ${need} victories. Defended by ${state.rivals[owner].troops} troops.`);
  }
  if (!warWith(state, owner)) return h('p', { class: 'muted' }, 'You are at peace with them.');
  return optionButton(
    'Besiege',
    `strength ${Math.round(fieldStrength(state))}`,
    `Each season your army fights its ${state.rivals[owner].troops} defenders. Win ${holding?.kind === 'hall' ? WAR.hallSiegeWins : WAR.siegeWins} battles to take it. Your drones stay home.`,
    canBesiege(state, index),
    () => ctx.apply(besiege(state, index)),
  );
}

export function hexPanel(ctx: Ctx, index: number, onClose: () => void): HTMLElement {
  const close = h('button', { class: 'close', 'aria-label': 'Close', onclick: onClose }, '×');
  const tile = ctx.state().tiles[index];
  const view = tile.owner ? rivalView : clanAt(ctx.state(), index) ? villageView : tile.building ? buildingView : emptyView;
  return h('div', { class: 'sheet' }, ...view(ctx, index, close));
}
