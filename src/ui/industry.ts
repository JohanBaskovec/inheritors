import { player } from '../sim/factions';
import { BUILDING_LIST, BUILDINGS } from '../data/buildings';
import { COLONISTS } from '../data/colonists';
import { FACTIONS } from '../data/factions';
import { RESOURCES, RESOURCE_IDS } from '../data/resources';
import { TIERS } from '../data/tiers';
import { forecast } from '../sim/forecast';
import { CONFIG } from '../data/config';
import { housing, recipeAt } from '../sim/recipe';
import type { Ctx } from './context';
import { h } from './dom';
import { plural } from './format';

/** A figure that changed since the season began shows as "before → now". */
function delta(before: number, now: number): Node | string {
  if (before === now) return `${now}`;
  return h('span', { class: 'delta' }, h('s', null, `${before}`), ' → ', h('b', null, `${now}`));
}

export function industryView(ctx: Ctx): HTMLElement {
  const state = ctx.state();
  const was = ctx.seasonStart();
  const report = player(state).lastReport;
  const homes = housing(state, FACTIONS[player(state).kind].baseHousing);
  const foodNeed = Math.ceil(player(state).population * COLONISTS.foodPerColonist);
  const c = report?.colonists;
  const now = forecast(state);
  const then = forecast(was);

  const colonists = h(
    'section',
    { class: 'panel' },
    h('h2', null, 'Colonists'),
    h(
      'div',
      { class: 'stats' },
      stat(`${player(state).population}`, `of ${homes} homes`, player(state).population > homes ? 'warn' : ''),
      stat(delta(then.employed, now.employed), `working of ${now.workers}`),
      stat(delta(then.idle, now.idle), 'free', now.idle ? 'ok' : ''),
      stat(`${player(state).mood}`, 'mood', player(state).mood < COLONISTS.strikeMood ? 'warn' : ''),
      stat(`${foodNeed}`, 'food a season'),
      stat(delta(then.pollution, now.pollution), 'pollution a season'),
    ),
    now.striking ? h('div', { class: 'status warn' }, 'Some colonists are on strike: a quarter of them refuse to work until mood improves.') : null,
    c ? h('p', { class: 'muted' }, `Mood last season: ${c.moodReasons.join(', ')}.`) : null,
    h('p', { class: 'muted' }, `Colonists grow when everyone is fed, mood is ${COLONISTS.growthMood}+ and there are free homes. Build habitats for more homes.`),
  );

  const goods = h(
    'section',
    { class: 'panel' },
    h('h2', null, 'This season'),
    h('p', { class: 'muted' }, 'What happens when you end the turn: purchases arrive first, then everyone works; sales and contract deliveries come after. Changes since the season began show as before → now.'),
    h(
      'table',
      { class: 'goods' },
      h('thead', null, h('tr', null, h('th', null, 'Good'), h('th', null, 'Stored'), h('th', null, 'Made'), h('th', null, 'Used'), h('th', null, 'Net'))),
      h(
        'tbody',
        null,
        ...RESOURCE_IDS.map((r) => {
          const storable = RESOURCES[r].storable;
          const net = (f: typeof now) => (storable ? f.net[r] ?? 0 : (f.produced[r] ?? 0) - (f.consumed[r] ?? 0));
          const n = net(now);
          return h(
            'tr',
            null,
            h('td', null, RESOURCES[r].name),
            h('td', null, storable ? now.stockNow[r] ?? 0 : '–'),
            h('td', null, delta(then.produced[r] ?? 0, now.produced[r] ?? 0)),
            h('td', null, delta(then.consumed[r] ?? 0, now.consumed[r] ?? 0)),
            h('td', { class: n < 0 ? 'neg' : n > 0 ? 'pos' : '' }, delta(net(then), n)),
          );
        }),
      ),
    ),
    h('p', { class: 'muted' }, `Power can't be stored: its net is what's spare. Goods over ${CONFIG.storageCap} per site are lost. Pollution so far: ${player(state).pollution}.`),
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
          const st = now.status[i];
          const tier = BUILDINGS[def.id].upgradable ? TIERS[state.tiles[i].tier].name : '';
          const crew = recipeAt(state, i).crew;
          const fresh = !player(state).status[i];
          const line = !st ? (fresh ? 'New' : 'Working') : st.paused ? 'Paused' : st.running ? (fresh ? 'New · works this season' : 'Working') : `Will stop: ${st.reason}`;
          const bad = st && !st.running && !st.paused;
          return h(
            'button',
            { class: `row-btn${bad ? ' warn' : ''}`, onclick: () => ctx.jumpTo(i) },
            h('span', null, line),
            h('span', { class: 'muted' }, [tier, crew ? plural(crew, 'crew', 'crew') : ''].filter(Boolean).join(' · ')),
          );
        }),
      ),
    ),
  );

  return h('div', { class: 'page' }, colonists, goods, buildings);
}

function stat(value: string | Node, label: string, cls = '') {
  return h('div', { class: `stat ${cls}` }, h('b', null, value), h('span', null, label));
}
