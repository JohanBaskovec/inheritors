import { relationsSeason } from './relations';
import { lookAll } from './fog';
import { player } from './factions';
import { RESOURCES, TRADE_IDS } from '../data/resources';
import { refreshOffers } from './contracts';
import { WAR } from '../data/war';
import { councilSession } from './council';
import { warSeason } from './war';
import { weaveSeason } from './weave';
import { weaveAISeason } from './weaveAI';
import { sporeSeason } from './spores';
import { clanSeason } from './clans';
import { mysterySeason } from './mystery';
import { familySeason } from './dynasty';
import { rivalSeason } from './rivals';
import { courtSeason } from './court';
import { diplomacySeason } from './diplomacy';
import { rollRandomEvent } from './events';
import { aiMoves } from './ai';
import { blankReport, houseSeasons } from './economy';
import { tradePrice } from './market';
import { rngNext } from './rng';
import type { GameState, SeasonReport, Stock } from './state';


/**
 * Runs one season and returns the new state; the input state is not changed.
 *
 * Order: the computer's houses make their moves; on the market, contracts
 * arrive and buy orders are filled; crews are assigned (power and food
 * first), each network runs its buildings and colonists eat; contracts go
 * out and sell orders are filled; leftovers are stored at each site; then the
 * population, prices and contract offers move.
 */
export function endTurn(state: GameState): GameState {
  if (state.gameOver) return state;
  const next = structuredClone(state);
  // What everyone saw before the season moved: kept for hexes that drop out of sight.
  lookAll(next);
  // The computer's houses make their moves for the season, as you just did.
  for (const f of Object.values(next.factions)) if (f.ai && f.kind === 'house' && !f.gone) aiMoves(next, f.id);
  const rand = () => {
    const [value, s] = rngNext(next.rngState);
    next.rngState = s;
    return value;
  };
  const report = blankReport(next, next.playerId);

  // 1–7. Every house's season on the one market, the player's first: the same work the forecast runs.
  const before = Object.fromEntries(TRADE_IDS.map((r) => [r, tradePrice(next.market, r)]));
  const houses = Object.values(next.factions).filter((f) => f.kind === 'house' && f.id !== next.playerId && !f.gone);
  const fids = [next.playerId, ...houses.map((f) => f.id)];
  const reports: Record<string, SeasonReport> = { [next.playerId]: report };
  for (const f of houses) reports[f.id] = blankReport(next, f.id);
  // Wars drive up demand for alloy and parts.
  const wanted: Stock = {};
  if (next.wars.length) for (const r of ['alloy', 'parts'] as const) wanted[r] = Math.round(RESOURCES[r].market!.volume * WAR.warDemand);
  const statuses = houseSeasons(next, fids, rand, reports, wanted);
  const status = statuses[next.playerId];
  for (const f of houses) {
    f.status = statuses[f.id];
    reports[f.id].creditsAfter = f.credits;
    f.builtThisTurn = [];
    f.lastReport = reports[f.id];
  }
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
  report.family.push(...courtSeason(next, rand));
  report.politics.push(...diplomacySeason(next, rand));
  report.influence = player(next).influence - influenceBefore;
  if (!next.gameOver) report.war = warSeason(next, rand);
  relationsSeason(next);
  report.weave = [...weaveSeason(next, report.pollution, rand), ...weaveAISeason(next, rand), ...sporeSeason(next, rand)];
  report.clans = clanSeason(next, rand);
  if (!next.gameOver) report.weave.push(...mysterySeason(next, rand));
  report.creditsAfter = player(next).credits;
  if (!next.gameOver) rollRandomEvent(next, rand);
  player(next).builtThisTurn = [];
  player(next).status = status;
  player(next).lastReport = report;
  lookAll(next);
  return next;
}
