import { agendaOf } from '../sim/temper';
import { houseDef } from '../sim/houses';
import { player } from '../sim/factions';
import { rival } from '../sim/rivals';
import { BUILDINGS, type BuildingDef } from '../data/buildings';
import { CONFIG } from '../data/config';

import { ROADS } from '../data/transport';
import { FACTIONS } from '../data/factions';
import { TERRAIN } from '../data/terrain';
import { TIERS, nextTier } from '../data/tiers';
import {
  build,
  buildPrice,
  canSalvage,
  canSurvey,
  salvage,
  survey,
  buildRoad,
  canClaim,
  claim,
  roadCost,
  roadPrice,
  canBuild,
  canBuildRoad,
  canPause,
  setPaused,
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
import { WEAVE, WEAVE_AI } from '../data/weave';
import { buildingHarm, canClear, clearForest, forestNeighbours } from '../sim/weave';
import { isOrgan } from '../sim/weaveAI';
import { recipeAt } from '../sim/recipe';
import { forecast, produce, type NetSeason } from '../sim/forecast';
import { neighbors } from '../sim/hex';
import { RESOURCES, RESOURCE_IDS } from '../data/resources';
import type { BuildingId } from '../data/buildings';
import type { GameState } from '../sim/state';
import type { Ctx } from './context';
import { h } from './dom';
import { amounts, plural, signed } from './format';
import { opinionWord } from './houses';
import { clanCard } from './clans';
import { clanAt } from '../sim/clans';
import { LAND } from '../data/land';
import { DEPOSITS, type Richness } from '../data/deposits';
import { knows, rareGood } from '../sim/deposits';
import { fogged, sightOf } from '../sim/fog';
import { centreDistance, claimCost, claimPrice, claimsLand, holderName } from '../sim/land';

/** One line on what a building type needs and makes, at the manual tier. */
export function buildingSummary(def: BuildingDef): string {
  const crew = def.crew ? `Crew ${def.crew} · ` : '';
  if (def.housing) return `Houses ${def.housing} colonists`;
  if (def.tradeCapacity) return `${crew}Trades up to ${def.tradeCapacity} goods per season`;
  return `${crew}Uses ${amounts(def.inputs)} per season · makes ${amounts(def.outputs)} per season`;
}

/** The networks a building on this hex would join (several merge into one). */
function joinedNets(state: GameState, index: number): NetSeason[] {
  const f = forecast(state);
  const found = new Set<NetSeason>();
  for (const n of [index, ...neighbors(index, state.width, state.height)]) {
    const t = state.tiles[n];
    if (n !== index && t.building) {
      const ns = f.netOf.get(n);
      if (ns) found.add(ns);
    } else if (t.road) {
      const ns = f.nets.find((x) => x.net.tiles.has(n));
      if (ns) found.add(ns);
    }
  }
  return [...found];
}

const lower = (r: string) => RESOURCES[r as keyof typeof RESOURCES].name.toLowerCase();

/**
 * What a new building would need, against what is free where it would stand:
 * "Crew 2 (3 free) · Uses 3 power (2 available!) per season · Makes 2 alloy
 * per season", short figures in red. Also warns when it would not run, or
 * would stop buildings that run now.
 */
function needsView(state: GameState, index: number, id: BuildingId): Node {
  const def = BUILDINGS[id];
  const f = forecast(state);
  const nets = joinedNets(state, index);
  const spare = (r: string) => nets.reduce((sum, ns) => sum + ns.flow.total(r as never), 0);
  // The season as it would be with this building standing here.
  // Ground you haven't surveyed is reckoned as ordinary.
  const known = knows(state, index, state.playerId);
  const tiles = state.tiles.map((t, i) =>
    i === index ? { ...t, building: id, tier: 'manual' as const, stock: {}, rich: known ? t.rich : undefined, rare: known ? t.rare : undefined } : t,
  );
  const after = produce({ ...state, tiles });
  const recipe = recipeAt({ ...state, tiles }, index);
  const bits: (Node | string)[] = [];
  const short = (text: string, bad: boolean) => h('span', { class: bad ? 'short' : '' }, text);
  if (recipe.crew) bits.push(short(`Crew ${recipe.crew} (${f.idle} free${recipe.crew > f.idle ? '!' : ''})`, recipe.crew > f.idle));
  if (def.housing) bits.push(`Houses ${def.housing} colonists`);
  if (def.tradeCapacity) bits.push(`Trades up to ${recipe.tradeCapacity} goods per season`);
  const inputs = RESOURCE_IDS.filter((r) => recipe.inputs[r]);
  if (inputs.length) {
    const list: (Node | string)[] = ['Uses '];
    inputs.forEach((r, k) => {
      const need = recipe.inputs[r]!;
      const have = spare(r);
      if (k) list.push(', ');
      list.push(short(`${need} ${lower(r)} (${have} available${need > have ? '!' : ''})`, need > have));
    });
    list.push(' per season');
    bits.push(h('span', null, ...list));
  }
  const outputs = RESOURCE_IDS.filter((r) => recipe.outputs[r]);
  if (outputs.length) bits.push(`Makes ${amounts(recipe.outputs)} per season`);
  const line: (Node | string)[] = [];
  bits.forEach((b, k) => line.push(...(k ? [' · ', b] : [b])));
  const self = after.status[index];
  const broken = Object.entries(f.status)
    .filter(([i, st]) => st.running && Number(i) !== index && after.status[Number(i)] && !after.status[Number(i)].running)
    .map(([i]) => BUILDINGS[state.tiles[Number(i)].building!].name.toLowerCase());
  const names = [...new Set(broken)];
  return h(
    'span',
    null,
    ...line,
    self && !self.running && !def.housing ? h('span', { class: 'short block' }, `Wouldn't run this season: ${self.reason}.`) : null,
    names.length ? h('span', { class: 'short block' }, `Would stop your ${names.join(', ')}.`) : null,
  );
}

function optionButton(name: string, cost: string, detail: string | Node, why: string | null, onclick: () => void) {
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
  // This season, as forecast: power and goods made and used here.
  const f = forecast(state);
  const ns = f.nets.find((x) => x.net.tiles.has(index));
  if (ns) {
    const powerShort = ns.net.buildings.some((i) => f.status[i]?.reason?.includes('power'));
    const made = ns.made.power ?? 0;
    const used = ns.used.power ?? 0;
    lines.push(
      h(
        'p',
        { class: 'power-line' },
        h('b', { class: powerShort ? 'short' : 'amber' }, `Power ${made - used} spare`),
        ` · ${made} made, ${used} used per season${powerShort ? ' · not enough for everything' : ''}`,
      ),
    );
    const goods = RESOURCE_IDS.filter((r) => r !== 'power' && (ns.made[r] || ns.used[r]));
    if (goods.length) {
      lines.push(h('p', { class: 'muted' }, goods.map((r) => `${RESOURCES[r].name} ${ns.made[r] ?? 0} made, ${ns.used[r] ?? 0} used`).join(' · ') + ' per season'));
    }
  }
  if (net.sites.length > 1) {
    lines.push(
      h(
        'p',
        null,
        `${plural(net.buildings.length, 'building')} in ${plural(net.sites.length, 'site')}. Touching buildings share freely; goods between sites travel by road, up to ${net.capacity} per season (set by the weakest road).`,
      ),
    );
    const freight = player(state).lastReport?.freight.find((f) => f.roads.some((r) => net.tiles.has(r)));
    if (freight) {
      const full = freight.used >= freight.capacity;
      lines.push(h('p', { class: full ? 'warn' : 'muted' }, `Freight last season: ${freight.used} of ${freight.capacity} goods${full ? ' (roads full)' : ''}.`));
    }
  } else {
    lines.push(h('p', null, net.buildings.length === 1 ? 'Standing alone: build next to it, or link it by road, to share goods and power.' : `${net.buildings.length} connected buildings share goods and power.`));
  }
  lines.push(h('p', { class: 'muted' }, `Storage: ${stored} (max ${CONFIG.storageCap} of each per site)`));
  return h('div', null, ...lines);
}

function buildingView(ctx: Ctx, index: number, close: HTMLElement): Node[] {
  const state = ctx.state();
  const tile = state.tiles[index];
  const def = BUILDINGS[tile.building!];
  const st = forecast(state).status[index];
  const isNew = !player(state).status[index];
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
    !st || def.housing
      ? null
      : st.paused
        ? h('div', { class: 'status paused' }, 'Paused: no crew, no inputs, no output.')
        : st.running
          ? h('div', { class: isNew ? 'status new' : 'status ok' }, isNew ? 'New: works from the end of this season.' : 'Working this season.')
          : h('div', { class: 'status warn' }, `Will stop this season: ${st.reason}.`),
  ];
  const facts: string[] = [];
  if (recipe.crew) facts.push(`Crew ${recipe.crew}`);
  if (def.housing) facts.push(`Houses ${def.housing} colonists`);
  if (def.tradeCapacity) facts.push(`Trades up to ${recipe.tradeCapacity} goods per season (see Market)`);
  if (Object.keys(recipe.inputs).length) facts.push(`Uses ${amounts(recipe.inputs)} per season`);
  if (Object.keys(recipe.outputs).length) facts.push(`Makes ${amounts(recipe.outputs)} per season`);
  parts.push(h('p', null, facts.join(' · ') || 'No upkeep.'));
  if (DEPOSITS.appliesTo.includes(def.id) && knows(state, index, state.playerId) && tile.rich) parts.push(h('p', { class: tile.rich === 'rich' ? 'amber' : 'muted' }, richnessLine(tile.rich)));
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
      canPause(state, index) ? null : h('button', { onclick: () => ctx.apply(setPaused(state, index, !tile.paused)) }, tile.paused ? 'Resume' : 'Pause'),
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
  const faction = FACTIONS[player(state).kind];
  const land = landSection(ctx, index);
  if (land) parts.push(land);
  const ground = groundSection(ctx, index);
  if (ground) parts.push(ground);
  // On open land the price includes the claim.
  const withClaim = claimCost(state, index, state.playerId) ? ' with the land' : '';
  const options = faction.buildable
    .map((id) => BUILDINGS[id])
    .filter((def) => def.terrain.includes(tile.terrain) && (!def.deposit || (rareGood(state, index) && knows(state, index, state.playerId))))
    .map((def) =>
      optionButton(def.name, `${buildPrice(state, index, def.id)} cr${withClaim}`, needsView(state, index, def.id), canBuild(state, index, def.id), () =>
        ctx.apply(build(state, index, def.id)),
      ),
    );
  if (!tile.road && faction.canBuildRoads && tile.terrain !== 'forest') {
    options.push(
      optionButton('Road', `${roadPrice(state, index)} cr${withClaim}`, ROADS.road.description, canBuildRoad(state, index), () =>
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

/** What you know of the ground: its richness and any rare find, or a Survey button; Salvage for a wreck. */
function groundSection(ctx: Ctx, index: number): Node | null {
  const state = ctx.state();
  if (!claimsLand(state, state.playerId)) return null;
  const tile = state.tiles[index];
  if (tile.terrain === 'forest') return null;
  const parts: (Node | null)[] = [h('h3', null, 'Ground')];
  if (!knows(state, index, state.playerId)) {
    parts.push(
      optionButton(
        'Survey',
        `${DEPOSITS.surveyCost} cr`,
        'Find out how rich the ground is here and around it, and whether anything rare lies under it.',
        canSurvey(state, index),
        () => ctx.apply(survey(state, index)),
      ),
    );
    return h('div', null, ...parts);
  }
  parts.push(h('p', null, richnessLine(tile.rich)));
  if (tile.rare) {
    const def = DEPOSITS.rare[tile.rare];
    parts.push(h('p', { class: 'amber' }, `${def.name}: ${def.description}`));
    if (tile.rare === 'wreck') {
      parts.push(
        optionButton(
          'Salvage the wreck',
          `${DEPOSITS.salvageCost} cr`,
          `Strip it once: ${DEPOSITS.salvageCredits} credits and ${DEPOSITS.salvageParts} machine parts, and whatever its log still tells.`,
          canSalvage(state, index),
          () => ctx.apply(salvage(state, index)),
        ),
      );
    } else if (!tile.building) {
      parts.push(h('p', { class: 'muted' }, `An extractor here would make ${DEPOSITS.extractorOutput} ${def.name.toLowerCase()} a season (more on rich ground).`));
    }
  }
  return h('div', null, ...parts);
}

export function richnessLine(rich: Richness | undefined): string {
  const pct = (f: number) => Math.round(Math.abs(f - 1) * 100);
  if (rich === 'rich') return `Rich ground: mines, purifiers, farms and extractors here make ${pct(DEPOSITS.richness.rich)}% more.`;
  if (rich === 'poor') return `Poor ground: mines, purifiers, farms and extractors here make ${pct(DEPOSITS.richness.poor)}% less.`;
  return 'Ordinary ground.';
}

/** Whose land a hex is, and the claim button if it is open land you could take. */
function landSection(ctx: Ctx, index: number): Node | null {
  const state = ctx.state();
  if (!claimsLand(state, state.playerId)) return null;
  const tile = state.tiles[index];
  if (tile.owner === state.playerId) return tile.road ? null : h('p', { class: 'muted' }, 'Your land.');
  const d = centreDistance(state, index, state.playerId);
  const forest = tile.terrain === 'forest' ? ` Claiming the Weave's forest angers it (−${LAND.forestHarm} attitude).` : '';
  return h(
    'div',
    null,
    h('h3', null, 'Land'),
    optionButton(
      'Claim this hex',
      `${claimPrice(state, index, state.playerId)} cr`,
      `Open land, ${plural(d, 'hex', 'hexes')} from your capital or nearest outpost: ${LAND.claimBase} credits plus ${LAND.claimPerHex} per hex. Claims must touch your land. Building here claims it too.${forest}`,
      canClaim(state, index),
      () => ctx.apply(claim(state, index)),
    ),
  );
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
  const house = houseDef(state, tile.owner!);
  const holding = tile.building ? { index, kind: tile.building } : undefined;
  const def = holding ? BUILDINGS[holding.kind] : null;
  const lead = rivalHead(state, house.id);
  const opinion = state.houses[house.id]?.opinion ?? 0;
  const what = tile.road ? ROADS[tile.road].name.toLowerCase() : 'land';
  return [
    h('header', null, h('h2', null, def ? `${house.name}: ${def.name.toLowerCase()}` : `${house.name}: ${what}`), close),
    h('p', { class: 'muted' }, `On ${TERRAIN[tile.terrain].name.toLowerCase()} · held by ${house.name}, ${agendaOf(state, house.id).name.toLowerCase()}.`),
    h('p', null, `Led by ${lead ? fullName(state, lead) : 'no one'}. Opinion of you: ${opinionWord(opinion)} (${signed(opinion)}).`),
    def
      ? h('p', { class: 'muted' }, holding?.kind === 'hall' ? 'The seat of the house. Taken in war, it houses colonists and brings influence.' : 'Taken in war, it becomes yours and runs like your own buildings.')
      : h('p', { class: 'muted' }, 'Their land: no one else may claim it or build on it.'),
    ...(def ? [siege(ctx, index)] : []),
    h('div', { class: 'actions' }, h('button', { onclick: () => ctx.openHouse(house.id) }, `About ${house.name}`)),
  ];
}

function siege(ctx: Ctx, index: number): Node {
  const state = ctx.state();
  const owner = state.tiles[index].owner!;
  const r = rival(state, owner)!;
  const holding = state.tiles[index].building ? { index, kind: state.tiles[index].building } : undefined;
  if (player(state).army.target === index) {
    const need = holding?.kind === 'hall' ? WAR.hallSiegeWins : WAR.siegeWins;
    return h('div', { class: 'status warn' }, `Your army besieges it: ${player(state).army.siege} of ${need} victories. Defended by ${r.army.troops} troops.`);
  }
  if (!warWith(state, owner)) return h('p', { class: 'muted' }, 'You are at peace with them.');
  return optionButton(
    'Besiege',
    `strength ${Math.round(fieldStrength(state))}`,
    `Each season your army fights its ${r.army.troops} defenders. Win ${holding?.kind === 'hall' ? WAR.hallSiegeWins : WAR.siegeWins} battles to take it. Your drones stay home.`,
    canBesiege(state, index),
    () => ctx.apply(besiege(state, index)),
  );
}

/** What each of the Weave's organs does, seen from a house. */
const ORGAN_TEXT: Record<string, string> = {
  spore_tower: `A tall stalk shedding spores. Colonists within ${WEAVE_AI.towerRadius} hexes breathe them, and the Weave earns spores to spend on storms and whispers.`,
  digester: 'Curled stalks that break down the forest floor into biomass for the Weave to grow with.',
  den: `A maw in the roots where creatures grow. With dens within ${WEAVE_AI.denRadius} hexes, the Weave's creatures can overgrow holdings at the forest's edge. Houses that cut the forest next to one lose troops.`,
};

/** One of the Weave's organs, on its forest. */
function organView(ctx: Ctx, index: number, close: HTMLElement): Node[] {
  const state = ctx.state();
  const def = BUILDINGS[state.tiles[index].building!];
  return [
    h('header', null, h('h2', null, def.name), close),
    h('p', { class: 'muted' }, `An organ of the Weave, grown on its forest. ${ORGAN_TEXT[def.id] ?? ''}`),
    h('h3', null, 'Forest'),
    optionButton('Cut it down', `${WEAVE.clearCost} cr`, 'Clear the hex to plains and kill the organ. The Weave feels it twice over.', canClear(state, index, false), () =>
      ctx.apply(clearForest(state, index, false)),
    ),
    optionButton('Burn it', `${WEAVE.burnCost} cr`, 'Cheap and quick, and the Weave never forgets it.', canClear(state, index, true), () => ctx.apply(clearForest(state, index, true))),
  ];
}

/** A hex nobody of yours has seen. */
function unknownView(close: HTMLElement): Node[] {
  return [
    h('header', null, h('h2', null, 'Unexplored'), close),
    h('p', { class: 'muted' }, `No one of your house has seen this ground. You see ${LAND.sight} hexes past your land, and ${LAND.centreSight} from your capital and outposts: claim land or build an outpost toward it.`),
  ];
}

/** A hex you have seen but can't see now: as it was when last seen. */
function rememberedView(ctx: Ctx, index: number, close: HTMLElement): Node[] {
  const state = ctx.state();
  const tile = fogged(state).tiles[index];
  const terrain = TERRAIN[tile.terrain];
  const what = tile.building ? BUILDINGS[tile.building].name : tile.road ? ROADS[tile.road].name : null;
  const holder = tile.owner ? holderName(state, tile.owner) : null;
  const seen = holder ? `${holder}${what ? `: ${what.toLowerCase()}` : "'s land"}` : what ?? 'Nothing anyone holds';
  const parts: (Node | null)[] = [
    h('header', null, h('h2', null, terrain.name), close),
    h('p', { class: 'muted' }, terrain.description),
    h('h3', null, 'Out of sight'),
    h('p', null, `When you last saw it: ${seen}.`),
  ];
  if (knows(state, index, state.playerId)) {
    parts.push(h('p', null, richnessLine(tile.rich)));
    if (tile.rare) parts.push(h('p', { class: 'amber' }, `${DEPOSITS.rare[tile.rare].name}: ${DEPOSITS.rare[tile.rare].description}`));
  }
  return parts.filter((p): p is Node => p !== null);
}

export function hexPanel(ctx: Ctx, index: number, onClose: () => void): HTMLElement {
  const close = h('button', { class: 'close', 'aria-label': 'Close', onclick: onClose }, '×');
  const sight = sightOf(ctx.state(), index, ctx.state().playerId);
  if (sight !== 'visible') return h('div', { class: 'sheet' }, ...(sight === 'unknown' ? unknownView(close) : rememberedView(ctx, index, close)));
  const tile = ctx.state().tiles[index];
  const view = tile.owner && tile.owner !== ctx.state().playerId && houseDef(ctx.state(), tile.owner) ? rivalView : clanAt(ctx.state(), index) ? villageView : isOrgan(tile.building) && !tile.owner ? organView : tile.building ? buildingView : emptyView;
  return h('div', { class: 'sheet' }, ...view(ctx, index, close));
}
