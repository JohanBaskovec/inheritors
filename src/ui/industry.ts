import { BUILDING_LIST, BUILDINGS } from '../data/buildings';
import { COLONISTS } from '../data/colonists';
import { FACTIONS } from '../data/factions';
import { RESOURCES, RESOURCE_IDS } from '../data/resources';
import { TIERS } from '../data/tiers';
import { totalStock } from '../sim/network';
import { housing, recipeAt } from '../sim/recipe';
import type { Ctx } from './context';
import { h } from './dom';
import { plural } from './format';

export function industryView(ctx: Ctx): HTMLElement {
  const state = ctx.state();
  const report = state.lastReport;
  const homes = housing(state, FACTIONS[state.factionId].baseHousing);
  const foodNeed = Math.ceil(state.population * COLONISTS.foodPerColonist);
  const c = report?.colonists;

  const colonists = h(
    'section',
    { class: 'panel' },
    h('h2', null, 'Colonists'),
    h(
      'div',
      { class: 'stats' },
      stat(`${state.population}`, `of ${homes} homes`, state.population > homes ? 'warn' : ''),
      stat(c ? `${c.employed}/${c.workers}` : '–', 'working'),
      stat(`${state.mood}`, 'mood', state.mood < COLONISTS.strikeMood ? 'warn' : ''),
      stat(`${foodNeed}`, 'food a season'),
    ),
    c?.striking ? h('div', { class: 'status warn' }, 'Some colonists are on strike: a quarter of them refuse to work until mood improves.') : null,
    c ? h('p', { class: 'muted' }, `Mood last season: ${c.moodReasons.join(', ')}.`) : h('p', { class: 'muted' }, 'Mood and work figures appear after the first season.'),
    h('p', { class: 'muted' }, `Colonists grow when everyone is fed, mood is ${COLONISTS.growthMood}+ and there are free homes. Build habitats for more homes.`),
  );

  const stock = totalStock(state);
  const goods = h(
    'section',
    { class: 'panel' },
    h('h2', null, 'Goods last season'),
    h(
      'table',
      { class: 'goods' },
      h('thead', null, h('tr', null, h('th', null, 'Good'), h('th', null, 'Stored'), h('th', null, 'Made'), h('th', null, 'Used'))),
      h(
        'tbody',
        null,
        ...RESOURCE_IDS.map((r) =>
          h(
            'tr',
            null,
            h('td', null, RESOURCES[r].name),
            h('td', null, RESOURCES[r].storable ? stock[r] ?? 0 : '–'),
            h('td', null, report?.produced[r] ?? 0),
            h('td', null, report?.consumed[r] ?? 0),
          ),
        ),
      ),
    ),
    h('p', { class: 'muted' }, `Pollution so far: ${state.pollution}. Mechanized and automated buildings pollute.`),
  );

  const groups = BUILDING_LIST.map((def) => ({
    def,
    tiles: state.tiles.flatMap((t, i) => (t.building === def.id ? [i] : [])),
  })).filter((g) => g.tiles.length);
  const buildings = h(
    'section',
    { class: 'panel' },
    h('h2', null, 'Buildings'),
    groups.length ? null : h('p', { class: 'muted' }, 'Nothing built yet. Tap a hex on the World map to build.'),
    ...groups.map(({ def, tiles }) =>
      h(
        'div',
        { class: 'group' },
        h('h3', null, `${def.name} × ${tiles.length}`),
        ...tiles.map((i) => {
          const st = state.status[i];
          const tier = BUILDINGS[def.id].upgradable ? TIERS[state.tiles[i].tier].name : '';
          const crew = recipeAt(state, i).crew;
          const line = !st ? 'New' : st.running ? st.note ?? 'Running' : `Stopped: ${st.reason}`;
          return h(
            'button',
            { class: `row-btn${st && !st.running ? ' warn' : ''}`, onclick: () => ctx.jumpTo(i) },
            h('span', null, line),
            h('span', { class: 'muted' }, [tier, crew ? plural(crew, 'crew', 'crew') : ''].filter(Boolean).join(' · ')),
          );
        }),
      ),
    ),
  );

  return h('div', { class: 'page' }, colonists, goods, buildings);
}

function stat(value: string, label: string, cls = '') {
  return h('div', { class: `stat ${cls}` }, h('b', null, value), h('span', null, label));
}
