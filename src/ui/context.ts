import type { ActionResult } from '../sim/actions';
import type { GameState } from '../sim/state';

/** What screens need from the app shell. */
export interface Ctx {
  state(): GameState;
  /** The state when this season (or year) began. */
  seasonStart(): GameState;
  apply(result: ActionResult): void;
  /** Switch to the map, center on a tile and open its panel. */
  jumpTo(index: number): void;
  /** Open a rival house's card. */
  openHouse(houseId: string): void;
}
