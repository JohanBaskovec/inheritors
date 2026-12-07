import { player } from '../sim/factions';
import { CLANS, NATIVES } from '../data/clans';
import { hiredWorkers, livingClans, wages } from '../sim/clans';
import { weaveMood } from '../data/weave';
import { BUILDINGS, type BuildingId } from '../data/buildings';
import { CONFIG } from '../data/config';
import { FACTIONS } from '../data/factions';
import { HOUSE_BY_ID } from '../data/houses';
import { RESOURCES, RESOURCE_IDS } from '../data/resources';
import { dateLabel, seasonName, type GameState, type SeasonReport } from '../sim/state';
import { h } from './dom';
import { plural, signed } from './format';

/** The season report card. `onShow` jumps to a building; `onClose` continues. */
export function reportCard(state: GameState, r: SeasonReport, onShow: (index: number) => void, onClose: () => void) {
  const items: Node[] = [];
  const section = (title: string, lis: (Node | null)[]) => {
    const real = lis.filter((x): x is Node => x !== null);
    if (real.length) items.push(h('h3', null, title), h('ul', null, ...real));
  };
  const lower = (res: keyof typeof RESOURCES) => RESOURCES[res].name.toLowerCase();

  const counts = new Map<BuildingId, number>();
  r.finished.forEach((b) => counts.set(b, (counts.get(b) ?? 0) + 1));
  section('Family', r.family.map((line) => h('li', null, line)));
  section('War', (r.war ?? []).map((line) => h('li', null, line)));
  section('The Weave', [
    ...(r.weave ?? []).map((line) => h('li', null, line)),
    r.weave ? h('li', null, `It seems ${weaveMood(state.weave.attitude)}${state.weave.lastChange < -0.3 ? ', and angrier than last season' : state.weave.lastChange > 0.3 ? ', and calmer than last season' : ''}.`) : null,
  ]);
  section('Native clans', [
    ...(r.clans ?? []).map((line) => h('li', null, line)),
    hiredWorkers(state) ? h('li', null, `${hiredWorkers(state)} hired ${NATIVES.plural} worked for ${wages(state)} cr.`) : null,
    ...livingClans(state).filter((c) => c.trade).map((c) => h('li', null, `${c.name} brought ${CLANS.tradeBiomass} biomass and ${CLANS.tradeMedicine} medicine.`)),
  ]);
  section('Houses and council', [
    ...(r.politics ?? []).map((line) => h('li', null, line)),
    r.influence ? h('li', null, `Influence +${r.influence}.`) : null,
  ]);

  section(
    'Construction',
    [...counts].map(([b, n]) => h('li', null, `${n > 1 ? `${n} × ` : ''}${BUILDINGS[b].name} finished.`)),
  );

  section(
    'Production',
    RESOURCE_IDS.filter((res) => r.produced[res] || r.consumed[res]).map((res) =>
      h(
        'li',
        null,
        `${RESOURCES[res].name} ${signed(r.produced[res] ?? 0)}`,
        r.consumed[res] ? h('span', { class: 'muted' }, ` · used ${r.consumed[res]}`) : null,
      ),
    ),
  );

  const c = r.colonists;
  section('Colonists', [
    h('li', null, `Ate ${c.foodEaten} of ${c.foodNeeded} food needed.`),
    c.born ? h('li', null, `${plural(c.born, 'child', 'children')} born.`) : null,
    c.arrived ? h('li', { class: 'teal' }, `A survivor pod from the lost expedition landed: ${plural(c.arrived, 'colonist')} joined.`) : null,
    c.left ? h('li', { class: 'warn' }, `${plural(c.left, 'colonist')} left the colony or died.`) : null,
    c.striking ? h('li', { class: 'warn' }, 'Colonists are striking: only three quarters work.') : null,
    h('li', null, `Mood ${c.mood} (${c.moodReasons.join(', ')}). Colonists: ${c.before} → ${c.after}.`),
  ]);

  section(
    'Contracts',
    [
      ...r.contracts.map((c) => {
        const house = HOUSE_BY_ID[c.houseId].name;
        const good = lower(c.resource);
        const what = c.kind === 'supply' ? `Delivered ${c.moved} of ${c.due} ${good} to ${house}` : `Received ${c.moved} of ${c.due} ${good} from ${house}`;
        const money = c.credits ? `: ${signed(c.credits)} credits` : '';
        const penalty = c.penalty ? `, penalty −${c.penalty}` : '';
        return h('li', { class: c.moved < c.due ? 'warn' : '' }, `${what}${money}${penalty}.${c.completed ? ' Contract completed.' : ''}`);
      }),
      r.newOffers ? h('li', { class: 'amber' }, 'A house has offered you a contract: see the Market tab.') : null,
    ],
  );

  section('Market', [
    ...r.trades.map((t) =>
      t.amount > 0
        ? h('li', null, `Sold ${t.amount} ${lower(t.resource)} at ${t.credits === undefined ? '' : 'about '}${t.price}: `, h('span', { class: 'amber' }, `+${t.credits ?? t.amount * t.price} credits`))
        : h('li', null, `Bought ${-t.amount} ${lower(t.resource)} at ${t.credits === undefined ? '' : 'about '}${t.price}: −${-(t.credits ?? t.amount * t.price)} credits`),
    ),
    h(
      'li',
      { class: 'muted' },
      'Next season: ',
      r.prices.map((p) => `${lower(p.resource)} ${p.price}${p.change ? ` (${signed(p.change)})` : ''}`).join(', '),
      '.',
    ),
  ]);

  const problems: Node[] = r.stopped.map((s) =>
    h(
      'li',
      { class: 'warn' },
      `${BUILDINGS[s.building].name} stopped: ${s.reason}.`,
      h('button', { onclick: () => onShow(s.index) }, 'Show'),
    ),
  );
  for (const res of RESOURCE_IDS) {
    if (r.wasted[res]) {
      problems.push(h('li', { class: 'warn' }, `${r.wasted[res]} ${lower(res)} wasted: storage full (max ${CONFIG.storageCap}).`));
    }
  }
  for (const f of r.freight) {
    if (f.used >= f.capacity) {
      problems.push(h('li', { class: 'warn' }, `Roads full: ${f.used} of ${f.capacity} goods moved between sites. Upgrade the weakest roads to rail, or build closer together.`));
    }
  }
  section('Problems', problems);

  const delta = r.creditsAfter - r.creditsBefore;
  items.push(
    h('h3', null, 'Credits'),
    h(
      'p',
      { class: 'big' },
      `${r.creditsBefore.toLocaleString()} → ${r.creditsAfter.toLocaleString()} `,
      h('span', { class: delta >= 0 ? 'amber' : 'muted' }, `(${signed(delta)})`),
    ),
  );
  if (r.goalReachedThisSeason) {
    items.push(
      h(
        'div',
        { class: 'status ok' },
        `Goal reached: ${CONFIG.goalCredits.toLocaleString()} credits in ${state.goalReachedTurn} seasons. The colony will remember ${FACTIONS[player(state).kind].name}.`,
      ),
    );
  }

  return h(
    'div',
    { class: 'card' },
    h('div', { class: 'body' }, h('h1', null, `${dateLabel(r.turn)} report`), ...items),
    h('div', { class: 'foot' }, h('button', { class: 'primary', onclick: onClose }, `Continue to ${seasonName(r.turn + 1).toLowerCase()}`)),
  );
}
