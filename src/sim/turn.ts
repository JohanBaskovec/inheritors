import { lookAll } from './fog';
import { player } from './factions';
import { CONFIG } from '../data/config';
import { RESOURCES, TRADE_IDS } from '../data/resources';
import { refreshOffers } from './contracts';
import { WAR } from '../data/war';
import { councilSession } from './council';
import { warSeason } from './war';
import { weaveSeason } from './weave';
import { sporeSeason } from './spores';
import { clanSeason } from './clans';
import { mysterySeason } from './mystery';
import { familySeason } from './dynasty';
import { rivalSeason } from './rivals';
import { rollRandomEvent } from './events';
import { aiMoves } from './ai';
import { blankReport, economySeason } from './economy';
import { tradePrice, updatePrices } from './market';
import { rngNext } from './rng';
import type { GameState, Stock } from './state';


/**
 * Runs one season and returns the new state; the input state is not changed.
 *
 * Order: crews are assigned (power and food first), each network runs its
 * buildings, colonists eat from any network, trade depots deliver contracts
 * and then carry out market orders, leftovers are stored at each site, then
 * the population, prices and contract offers move.
 */
export function endTurn(state: GameState): GameState {
  if (state.gameOver) return state;
  const next = structuredClone(state);
  // What everyone saw before the season moved: kept for hexes that drop out of sight.
  lookAll(next);
  // The computer's houses make their moves for the season, as you just did.
  for (const f of Object.values(next.factions)) if (f.ai && f.kind === 'house') aiMoves(next, f.id);
  const rand = () => {
    const [value, s] = rngNext(next.rngState);
    next.rngState = s;
    return value;
  };
  const report = blankReport(next, next.playerId);

  // 1–6. Every house's working season, the player's first: the same code the forecast runs.
  const sold: Stock = {};
  const bought: Stock = {};
  const status = economySeason(next, next.playerId, rand, report, sold, bought);
  for (const f of Object.values(next.factions)) {
    if (f.id === next.playerId || f.kind !== 'house') continue;
    const r = blankReport(next, f.id);
    f.status = economySeason(next, f.id, rand, r, sold, bought);
    r.creditsAfter = f.credits;
    f.builtThisTurn = [];
    f.lastReport = r;
  }

  // 7. Prices move with what was sold and bought; contracts are private deals.
  const before = Object.fromEntries(TRADE_IDS.map((r) => [r, tradePrice(next.market, r)]));
  // Wars drive up demand for alloy and parts.
  const demand = { ...bought };
  if (next.wars.length) {
    for (const r of ['alloy', 'parts'] as const) demand[r] = (demand[r] ?? 0) + Math.round(RESOURCES[r].market!.volume * WAR.warDemand);
  }
  updatePrices(next.market, sold, demand, rand);
  report.prices = TRADE_IDS.map((r) => {
    const price = tradePrice(next.market, r);
    return { resource: r, price, change: price - before[r] };
  });

  report.creditsAfter = player(next).credits;
  next.turn += 1;
  report.newOffers = refreshOffers(next, rand);
  report.family = familySeason(next, rand);
  const influenceBefore = player(next).influence;
  report.politics = rivalSeason(next, rand);
  councilSession(next, rand, report.politics);
  report.influence = player(next).influence - influenceBefore;
  if (!next.gameOver) report.war = warSeason(next, rand);
  report.weave = [...weaveSeason(next, report.pollution, rand), ...sporeSeason(next, rand)];
  report.clans = clanSeason(next);
  if (!next.gameOver) report.weave.push(...mysterySeason(next, rand));
  report.creditsAfter = player(next).credits;
  if (!next.gameOver) rollRandomEvent(next, rand);
  player(next).builtThisTurn = [];
  player(next).status = status;
  if (
    next.goalReachedTurn === null &&
    player(next).credits >= CONFIG.goalCredits &&
    next.turn <= CONFIG.goalSeasons
  ) {
    next.goalReachedTurn = next.turn;
    report.goalReachedThisSeason = true;
  }
  player(next).lastReport = report;
  lookAll(next);
  return next;
}
