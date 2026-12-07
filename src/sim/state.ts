import type { RareId, Richness } from '../data/deposits';
import type { BuildingId } from '../data/buildings';
import type { ResourceId } from '../data/resources';
import type { TerrainId } from '../data/terrain';
import type { RoadId } from '../data/transport';
import type { SkillId } from '../data/traits';
import type { JobKind } from '../data/court';
import type { Effect } from './effects';
import type { TierId } from '../data/tiers';
import type { Seen } from './fog';
import type { HouseDef } from '../data/houses';

export const SAVE_VERSION = 27;

export type Stock = Partial<Record<ResourceId, number>>;

/**
 * A world in the game. There is one for now; from Phase 9 there are more,
 * each with its own map, and the tiles move in here.
 */
export interface Planet {
  id: string;
  name: string;
  width: number;
  height: number;
}

export interface Tile {
  terrain: TerrainId;
  building: BuildingId | null;
  tier: TierId;
  road: RoadId | null;
  /** The faction that holds this hex, or null. */
  owner: string | null;
  /** Switched off by the player: no crew, no inputs, no output. */
  paused?: boolean;
  /** How rich the ground is for mines, purifiers and farms; normal if absent. Hidden until surveyed. */
  rich?: Richness;
  /** A rare deposit or a wreck, hidden until surveyed. */
  rare?: RareId;
  /** Factions that have surveyed this hex. */
  surveyed?: string[];
  /**
   * Goods stored on this tile. Each site (group of touching buildings) keeps
   * its leftovers on its first building.
   */
  stock: Stock;
}

export interface BuildingStatus {
  running: boolean;
  /** Switched off by the player. */
  paused?: boolean;
  /** Why it stopped, e.g. "needs 3 power, has 1". */
  reason?: string;
  /** Extra information that isn't a problem, e.g. "nothing to trade". */
  note?: string;
}

/**
 * A standing order for one good, carried out by trade depots each season:
 * buying before anyone works, selling after. A good can have both sides.
 */
export interface MarketOrder {
  buy?: OrderSide;
  sell?: OrderSide;
}

/** One side of a standing order. */
export interface OrderSide {
  /** Buying: the highest market price it pays. Selling: the lowest it sells at. */
  limit: number;
  /** Most units traded in a season; 0 for no limit. */
  perSeason: number;
  /** Buying: stop once this many are in store. Selling: keep at least this many. */
  stock: number;
}

export interface MarketState {
  /** Current price of each tradable good (fractional; trades use the rounded value). */
  prices: Stock;
  history: Partial<Record<ResourceId, number[]>>;
  /** What every faction made and used of each good last season: the balance prices drift toward. */
  made: Stock;
  used: Stock;
  /** Goods used up this season outside production, such as machine parts for upgrades. */
  spent: Stock;
}

export interface Trade {
  resource: ResourceId;
  /** Positive when sold, negative when bought. */
  amount: number;
  /** The average price per unit: each unit moves the price. */
  price: number;
  /** Credits gained (or, negative, paid) in all, when it differs from amount × price. */
  credits?: number;
}

/** A fixed-price deal with another house, delivered through trade depots each season. */
export interface Contract {
  id: number;
  houseId: string;
  /** Supply: you deliver goods and get paid. Purchase: you receive goods and pay. */
  kind: 'supply' | 'purchase';
  resource: ResourceId;
  /** Units per season. */
  amount: number;
  /** Credits per unit. */
  price: number;
  seasons: number;
  seasonsLeft: number;
}

export interface ContractOffer extends Contract {
  /** The offer is withdrawn when this turn starts. */
  expiresTurn: number;
}

export interface ContractResult {
  id: number;
  houseId: string;
  kind: Contract['kind'];
  resource: ResourceId;
  due: number;
  moved: number;
  credits: number;
  penalty: number;
  completed: boolean;
}

export interface FreightUse {
  /** Road tiles of the network. */
  roads: number[];
  used: number;
  capacity: number;
}

/** Inherited looks, used to draw portraits. */
export interface Genes {
  skin: number;
  hair: number;
  style: number;
  face: number;
  eyes: number;
}

export interface Character {
  id: number;
  name: string;
  sex: 'f' | 'm';
  /** House id: the player's house name in lower case, a rival house id, or 'colony'. */
  house: string;
  /** Turn of birth (negative for people born before landing). */
  born: number;
  died: number | null;
  /** After death: let go, uploaded as an AI advisor, or back in a robot body (alive again, `died` cleared). */
  fate: 'gone' | 'uploaded' | 'robot' | null;
  /** Robot bodies only: 0 to 100, failing at 100. */
  wear?: number;
  traits: string[];
  skills: Record<SkillId, number>;
  parents: number[];
  spouse: number | null;
  /** The faction whose household this person belongs to (born or married in), or null for outsiders. */
  household: string | null;
  /** An agenda id: what this person believes the colony should be. A house follows its head's. */
  belief?: string;
  educated: boolean;
  /** What the guardian taught, once educated. */
  education?: string;
  genes: Genes;
  /** 0 to 100: spores breathed. At 100 they become Touched. */
  exposure?: number;
  /** A place at a house's court: the job, the house, a wage a season (none for family) and loyalty (0–100, outsiders only). */
  post?: Post;
  employer?: string;
  wage?: number;
  loyalty?: number;
  /** A colony notable looking for a place at court: the turn they began looking. */
  seeking?: number;
  /** A colony notable who came forward for a place at court; forgotten once out of work and tied to no one. */
  notable?: boolean;
}

/** A job at court: a minister's area, the building a director or governor runs, or the faction an envoy or spy is sent to. */
export interface Post {
  kind: JobKind;
  area?: SkillId;
  index?: number;
  target?: string;
}

export interface EventChoice {
  label: string;
  effects: Effect[];
  /** Shown but not choosable, with the reason. */
  locked?: string;
}

/** An event card waiting for the player's choice. */
export interface PendingEvent {
  id: number;
  defId: string;
  title: string;
  text: string;
  subjectId: number | null;
  choices: EventChoice[];
  /** Set when the head of the house died. */
  succession?: { heirId: number; reactions: { houseId: string; delta: number }[] };
  /** Council motions: what is proposed, by whom, and how the houses will vote. */
  council?: CouncilMotion;
}

export interface CouncilVote {
  houseId: string;
  seats: number;
  vote: 'for' | 'against' | 'abstain';
  /** Close enough to undecided to be lobbied. */
  wavering: boolean;
}

export interface CouncilMotion {
  /** A law (the default), letting a house back in, or the federation going to war for a member. */
  kind?: 'law' | 'readmit' | 'war';
  /** Readmission: the house asking; war: the member attacked. */
  subject?: string;
  warId?: number;
  lawId: string;
  option: string;
  /** A rival house id, or 'player'. */
  proposer: string;
  votes: CouncilVote[];
  playerSeats: number;
}

/** A hex a rival house holds, with what stands on it. */
export interface Holding {
  index: number;
  kind: BuildingId;
}

export interface Army {
  troops: number;
  drones: number;
  /** A family member leading the army, or null. */
  commanderId: number | null;
  /** The rival holding being besieged, or null when the army is home. */
  target: number | null;
  /** Siege battles won against the current target. */
  siege: number;
}

export interface WeaveState {
  /** −100 to 100: how the Weave regards your house. */
  attitude: number;
  /** Everything your house has ever done to it. It never forgets. */
  memory: number;
  /** Forest hexes at the start, for its health. */
  initialForests: number;
  /** Harm done last season, and what eased it. */
  lastChange: number;
  /** A promise not to clear or burn its forest, until this turn. */
  pactUntil: number;
  /** Turn of the last communion. */
  communedTurn: number;
  /** The house campaign: its stores, spent on its own year's moves. */
  biomass: number;
  spores: number;
  /** How it regards each computer-run house, −100 to 100 (yours is `attitude`). */
  regard: Record<string, number>;
  /** Pacts with computer-run houses: the turn each runs out. */
  pacts: Record<string, number>;
  /** How Touched each house's colonists are, 0 to 100. */
  touched: Record<string, number>;
  /** The turn it last called you to communion. */
  calledTurn: number;
}

/** A native clan and its village. */
export interface Clan {
  id: string;
  name: string;
  leader: string;
  /** Tile index of its village, on a forest hex. */
  village: number;
  people: number;
  /** −100 to 100: how the clan feels about your house. */
  opinion: number;
  trade: boolean;
  /** Vael working for you. */
  hired: number;
  allied: boolean;
  protected: boolean;
  /** Driven out: the village is gone. */
  gone: boolean;
  giftTurn: number;
  /** The clan's leader, a character of its household (the clan's id); `leader` keeps their name. */
  headId: number | null;
  /** How the clan feels about each house other than yours (−100 to 100). */
  relations: Record<string, number>;
  /** The last season it raided. */
  raidTurn?: number;
}

/** The mystery of the Weave. */
export interface MysteryState {
  /** 0 before it begins; 1 dreams, 2 the voice, 3 the heart, 4 the choice. */
  chapter: number;
  /** Turn the current chapter began. */
  since: number;
  /** What the Weave asks, decided when its heart is found. */
  path: 'partnership' | 'atonement' | 'reckoning' | null;
  /** Tile index of the Weave's heart, once found. */
  heart: number | null;
  ending: string | null;
  endingTurn: number | null;
}

export interface SporeState {
  /** 0 to 100: how deep the spores have got into the colony. */
  colony: number;
  /** Colonists who hear the Weave. */
  touched: number;
  masks: boolean;
  familyMasks: boolean;
}

/** A war between two sides, each led by its first faction; any faction may be on either side. */
/** A standing agreement between two factions. Trade and alliances are mutual; workers are lent by `a` to `b`; protection is given by `a` to `b`, who pays tribute. */
export interface Deal {
  id: number;
  kind: 'trade' | 'workers' | 'alliance' | 'protection';
  a: string;
  b: string;
  since: number;
  /** The turn it runs out, or null for pacts that last until broken. */
  until: number | null;
  workers?: number;
}

export interface War {
  id: number;
  /** The side that declared it, its leader first, then allies who joined. */
  attackers: string[];
  /** The side attacked, its leader first, then allies who answered the call. */
  defenders: string[];
  since: number;
  /** −100 to 100: how the war is going for the attackers. */
  score: number;
}

/**
 * A player in the world: your house, a rival house, or the Weave. Every
 * faction of a kind runs the same rules; the player's faction is just the
 * one whose orders come from the screen.
 */
export interface Faction {
  id: string;
  /** Its rule set: a key into FACTIONS ('house' or 'weave'). */
  kind: string;
  name: string;
  /** Banner colour on the map and in portraits. */
  color: string;
  /** Run by the computer. */
  ai: boolean;
  credits: number;
  population: number;
  /** 0 to 100. */
  mood: number;
  influence: number;
  /** Pollution this faction has put out so far. */
  pollution: number;
  /** Tile index of its seat: the landing site, or a rival's hall. */
  capital: number;
  /** Head of the house; null only in tests without a family. */
  headId: number | null;
  army: Army;
  /** Standing market orders, by good. */
  orders: Partial<Record<ResourceId, MarketOrder>>;
  /** Buildings placed this turn, reported as finished at end of turn. */
  builtThisTurn: BuildingId[];
  /** Status of each of its buildings from the last season, by tile index. */
  status: Record<number, BuildingStatus>;
  lastReport: SeasonReport | null;
  /** Seasons left of a scandal that costs council seats. */
  scandal: number;
  /** Wrecks salvaged, to tell their stories in turn. */
  salvaged?: number;
  /** Hexes this house has seen, one bit each (32 to a number). */
  explored?: number[];
  /** The player's memory of other factions' hexes, as last seen; read by the map for hexes out of sight. */
  memory?: Record<number, Seen>;
  /** Playing the Weave: how Touched its colonists are (0–100), how much it fears and trusts the Weave, and how it ended. */
  touched?: number;
  fear?: number;
  trust?: number;
  pact?: boolean;
  absorbed?: boolean;
  fled?: boolean;
  /** A house that lost every holding and colonist: out of the game. */
  gone?: boolean;
  /** Ids of the people holding a post at its court. */
  court: number[];
  /** The turn a house left the federation, if it has. */
  leftTurn?: number;
}

export interface ChronicleEntry {
  turn: number;
  text: string;
}

export interface SeasonReport {
  turn: number;
  creditsBefore: number;
  creditsAfter: number;
  finished: BuildingId[];
  produced: Stock;
  consumed: Stock;
  trades: Trade[];
  wasted: Stock;
  stopped: { index: number; building: BuildingId; reason: string }[];
  /** Prices for next season, and the change from this one. */
  prices: { resource: ResourceId; price: number; change: number }[];
  colonists: {
    before: number;
    after: number;
    born: number;
    arrived: number;
    left: number;
    foodNeeded: number;
    foodEaten: number;
    workers: number;
    employed: number;
    striking: boolean;
    mood: number;
    moodReasons: string[];
  };
  pollution: number;
  freight: FreightUse[];
  contracts: ContractResult[];
  newOffers: number;
  /** Births, deaths, birthdays worth telling. */
  family: string[];
  /** Rival houses and council news. */
  politics: string[];
  influence: number;
  war: string[];
  weave: string[];
  /** Native clans. */
  clans: string[];
}

export interface GameState {
  version: number;
  seed: number;
  rngState: number;
  /** The faction played from the screen. */
  playerId: string;
  /** Every faction, the player's included, in turn order. */
  factions: Record<string, Faction>;
  /** Seasons played so far; 0 is spring of year 1. */
  turn: number;
  /** The worlds of the game, the one played on first. */
  planets: Planet[];
  /** The rival houses of this campaign: names, banners and agendas. */
  houseDefs: HouseDef[];
  market: MarketState;
  /** Other founding houses' opinion of you, from −100 to 100. */
  houses: Record<string, { opinion: number }>;
  contracts: Contract[];
  offers: ContractOffer[];
  nextContractId: number;
  characters: Character[];
  nextCharId: number;
  events: PendingEvent[];
  nextEventId: number;
  chronicle: ChronicleEntry[];
  /** Set when the family line has ended. */
  gameOver: { turn: number; reason: string } | null;
  /** Law id → option in force. */
  laws: Record<string, string>;
  /** A law change the player has put to the next council session. */
  proposal: { lawId: string; option: string } | null;
  /** Houses you hold a claim on: a just cause for war. */
  claims: string[];
  /** Houses that hold a claim on you. */
  grievances: string[];
  /** House id → turn you last plotted against it (one scheme a season each). */
  schemeTurn: Record<string, number>;
  wars: War[];
  nextWarId: number;
  /** Agreements between factions. */
  deals: Deal[];
  nextDealId: number;
  /** Your last offer to each faction: the season, and how it was answered. */
  offersMade: Record<string, { turn: number; text: string }>;
  /** Two factions' ids, sorted and joined by '|' → the turn their truce ends. */
  truces: Record<string, number>;
  /** The federation's members: the founding houses that have not left it. Members never fight each other. */
  federation: string[];
  /** Opinions between factions other than of you ('from>to' → −100 to 100); a house's opinion of you is in `houses`. */
  relations: Record<string, number>;
  weave: WeaveState;
  spores: SporeState;
  clans: Clan[];
  mystery: MysteryState;
  /** Playing the Weave: forest hexes of lobes that broke away. */
  wild: number[];
  /** Playing the Weave: a house marching on the heart, and the year it arrives. */
  threat: { houseId: string; turn: number } | null;
  /** Playing the Weave: last year's report, by section. */
  weaveLog: { title: string; lines: string[] }[] | null;
  width: number;
  height: number;
  tiles: Tile[];
  /** The Weave campaign: the turn every house was answered. */
  goalReachedTurn: number | null;
}

const SEASONS = ['Spring', 'Summer', 'Autumn', 'Winter'];

export function seasonName(turn: number): string {
  return SEASONS[turn % 4];
}

export function yearOf(turn: number): number {
  return Math.floor(turn / 4) + 1;
}

export function dateLabel(turn: number): string {
  return `${seasonName(turn)}, year ${yearOf(turn)}`;
}
