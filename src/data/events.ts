import { cunning } from '../sim/temper';
import { houseDef, houseDefs } from '../sim/houses';
import { player } from '../sim/factions';
import { rival } from '../sim/rivals';
import { BUILDINGS } from './buildings';
import { SPORES, WEAVE } from './weave';
import { neighbors } from '../sim/hex';
import { CLANS, NATIVES } from './clans';
import { livingClans } from '../sim/clans';
// Event cards. Each event says when it can happen and builds its card:
// title, text and choices whose effects are shown before the player picks.
// Random outcomes are rolled when the card is made, so the game stays
// deterministic for a seed.


import { ageOf, advisors, effectiveSkills, findHeir, fullName, livingFamily } from '../sim/family';
import { ROBOTS } from './undying';
import { MYSTERY } from './mystery';
import { covenantBlocked, dreamBlocked } from '../sim/mystery';
import type { Effect } from '../sim/effects';
import { makeSuitor } from '../sim/people';
import type { EventChoice, GameState } from '../sim/state';
import { DYNASTY } from './dynasty';
import type { ResourceId } from './resources';
import { TRAITS, type SkillId } from './traits';

export interface EventContext {
  subjectId?: number;
  houseId?: string;
  /** A hex the event is about. */
  index?: number;
  /** A native clan the event is about. */
  clanId?: string;
}

export interface EventDef {
  id: string;
  /** Random events only: relative chance among those that can happen. */
  weight?: number;
  /** Random events only: returns who or what it is about, or null if it can't happen now. */
  pick?(state: GameState, rand: () => number): EventContext | null;
  make(state: GameState, ctx: EventContext, rand: () => number): { title: string; text: string; choices: EventChoice[] };
}

const pickOne = <T>(items: T[], rand: () => number): T | undefined => items[Math.floor(rand() * items.length)];
const roll = (rand: () => number) => Math.round(rand() * 1000) / 1000;

/** Guardians a child can be taught by at 16. */
export const EDUCATION: { id: string; label: string; skill: SkillId; trait: string }[] = [
  { id: 'engineer', label: 'An engineer', skill: 'industry', trait: 'cautious' },
  { id: 'merchant', label: 'A merchant', skill: 'trade', trait: 'shrewd' },
  { id: 'diplomat', label: 'A diplomat', skill: 'diplomacy', trait: 'charismatic' },
  { id: 'soldier', label: 'A soldier', skill: 'war', trait: 'ruthless' },
  { id: 'scholar', label: 'A scholar', skill: 'science', trait: 'brilliant' },
  { id: 'spymaster', label: 'A spymaster', skill: 'intrigue', trait: 'paranoid' },
];
export const EDUCATION_SKILL = 4;
export const EDUCATION_TRAIT_PERCENT = 25;

export const EVENT_DEFS: EventDef[] = [
  {
    id: 'education',
    make(state, ctx, rand) {
      const c = state.characters.find((x) => x.id === ctx.subjectId)!;
      const they = c.sex === 'f' ? 'her' : 'him';
      return {
        title: `${c.name} comes of age`,
        text: `${fullName(state, c)} turns ${DYNASTY.adultAge}. Who will teach ${they}?`,
        choices: EDUCATION.map((e) => ({
          label: e.label,
          effects: [
            { kind: 'educate', who: c.id, path: e.id },
            { kind: 'skill', who: c.id, skill: e.skill, amount: EDUCATION_SKILL },
            {
              kind: 'chance',
              percent: EDUCATION_TRAIT_PERCENT,
              roll: roll(rand),
              success: [{ kind: 'trait', who: c.id, trait: e.trait }],
              failure: [],
              successText: `${c.name} becomes ${TRAITS[e.trait].name.toLowerCase()}`,
              failureText: 'no new trait',
            },
          ] as Effect[],
        })),
      };
    },
  },
  {
    id: 'illness',
    weight: 3,
    pick(state, rand) {
      // Older people fall ill more often.
      const adults = livingFamily(state).filter((c) => ageOf(c, state.turn) >= 30);
      const weighted = adults.flatMap((c) => Array(Math.max(1, Math.floor(ageOf(c, state.turn) / 15))).fill(c));
      const c = pickOne(weighted, rand);
      return c ? { subjectId: c.id } : null;
    },
    make(state, ctx, rand) {
      const c = state.characters.find((x) => x.id === ctx.subjectId)!;
      const r = roll(rand);
      const age = ageOf(c, state.turn);
      const doctors = age > 70 ? 75 : 95;
      const rest = age > 70 ? 45 : 75;
      const outcome = (percent: number): Effect => ({
        kind: 'chance',
        percent,
        roll: r,
        success: [],
        failure: [{ kind: 'die', who: c.id }],
        successText: `${c.name} recovers`,
        failureText: `${c.name} dies`,
      });
      return {
        title: `${c.name} falls ill`,
        text: `A fever has taken ${fullName(state, c)}, ${age}. The colony's doctors are few and expensive.`,
        choices: [
          { label: 'Hire the best doctors', effects: [{ kind: 'credits', amount: -150 }, outcome(doctors)] },
          { label: 'Rest and hope', effects: [outcome(rest)] },
        ],
      };
    },
  },
  {
    id: 'proposal',
    weight: 3,
    pick(state, rand) {
      const single = livingFamily(state).filter((c) => c.spouse === null && ageOf(c, state.turn) >= 18 && ageOf(c, state.turn) <= 45);
      const c = pickOne(single, rand);
      const house = pickOne(houseDefs(state), rand);
      return c && house ? { subjectId: c.id, houseId: house.id } : null;
    },
    make(state, ctx, rand) {
      const c = state.characters.find((x) => x.id === ctx.subjectId)!;
      const house = houseDef(state, ctx.houseId!);
      // One of their own family if they have someone to spare, else a cousin from the wider house.
      const head = state.factions[house.id]?.headId ?? null;
      const heir = head !== null ? findHeir(state, head) : null;
      const own = livingFamily(state, house.id).filter(
        (x) => x.sex !== c.sex && x.spouse === null && x.id !== head && x.id !== heir?.id && ageOf(x, state.turn) >= 18 && ageOf(x, state.turn) <= 50,
      );
      if (own.length) {
        const s = own[Math.floor(rand() * own.length)];
        const traits = s.traits.map((t) => TRAITS[t].name.toLowerCase()).join(', ') || 'unremarkable';
        return {
          title: `A match from ${house.name}`,
          text: `${house.name} proposes ${fullName(state, s)}, ${ageOf(s, state.turn)}, ${traits}, of their own family, as a spouse for ${fullName(state, c)}. A marriage would bind the houses: kin warm to each other, and are slow to fight.`,
          choices: [
            { label: 'Accept the match', effects: [{ kind: 'wed', who: c.id, spouse: s.id }, { kind: 'opinion', houseId: house.id, amount: 20 }] },
            { label: 'Decline politely', effects: [{ kind: 'opinion', houseId: house.id, amount: -5 }] },
          ],
        };
      }
      const suitor = makeSuitor(state, c, house.id, rand);
      const traits = suitor.traits.map((t) => TRAITS[t].name.toLowerCase()).join(', ') || 'unremarkable';
      const age = Math.floor((state.turn - suitor.born) / 4);
      return {
        title: `A match from ${house.name}`,
        text: `${house.name} proposes ${suitor.name}, ${age}, ${traits}, as a spouse for ${fullName(state, c)}. A marriage would bind the houses.`,
        choices: [
          { label: 'Accept the match', effects: [{ kind: 'marry', who: c.id, spouse: suitor }, { kind: 'opinion', houseId: house.id, amount: 15 }] },
          { label: 'Decline politely', effects: [{ kind: 'opinion', houseId: house.id, amount: -5 }] },
        ],
      };
    },
  },
  {
    id: 'strike',
    weight: 2,
    pick(state) {
      const mines = state.tiles.filter((t) => t.building === 'mine' && t.owner === state.playerId).length;
      return mines >= 2 && player(state).population >= 10 ? {} : null;
    },
    make() {
      return {
        title: 'Miners demand better pay',
        text: 'The mine crews put down their tools. They want a share of what the alloy sells for.',
        choices: [
          { label: 'Pay them', effects: [{ kind: 'credits', amount: -120 }, { kind: 'mood', amount: 12 }] },
          { label: 'Refuse', effects: [{ kind: 'mood', amount: -12 }] },
        ],
      };
    },
  },
  {
    id: 'festival',
    weight: 2,
    pick(state) {
      const food = state.tiles.reduce((sum, t) => sum + (t.owner === state.playerId ? (t.stock.food ?? 0) : 0), 0);
      return food >= 20 && state.turn % 4 === 2 ? {} : null; // after the summer harvest
    },
    make() {
      return {
        title: 'A harvest festival',
        text: 'The colonists ask to mark the season with a feast under the alien sky.',
        choices: [
          { label: 'Hold the festival', effects: [{ kind: 'goods', resource: 'food', amount: -15 }, { kind: 'mood', amount: 15 }] },
          { label: 'Save the food', effects: [{ kind: 'mood', amount: -3 }] },
        ],
      };
    },
  },
  {
    id: 'gift',
    weight: 2,
    pick(state, rand) {
      const friends = houseDefs(state).filter((h) => (state.houses[h.id]?.opinion ?? 0) >= 10);
      const h = pickOne(friends, rand);
      return h ? { houseId: h.id } : null;
    },
    make(state, ctx) {
      const house = houseDef(state, ctx.houseId!);
      return {
        title: `A gift from ${house.name}`,
        text: `${house.name} sends a crate of credits chips "in friendship". Accepting puts you in their debt; returning it honours them.`,
        choices: [
          { label: 'Accept the gift', effects: [{ kind: 'credits', amount: 100 }, { kind: 'opinion', houseId: house.id, amount: 3 }] },
          { label: 'Return it with thanks', effects: [{ kind: 'opinion', houseId: house.id, amount: 10 }] },
        ],
      };
    },
  },
  {
    id: 'insult',
    weight: 2,
    pick(state, rand) {
      const rivals = houseDefs(state).filter((h) => (state.houses[h.id]?.opinion ?? 0) <= -10);
      const h = pickOne(rivals, rand);
      return h ? { houseId: h.id } : null;
    },
    make(state, ctx) {
      const house = houseDef(state, ctx.houseId!);
      return {
        title: `${house.name} mocks your house`,
        text: `At the council table, ${house.name} calls your family "squatters with a generator".`,
        choices: [
          { label: 'Send compensation for old grievances', effects: [{ kind: 'credits', amount: -100 }, { kind: 'opinion', houseId: house.id, amount: 15 }] },
          { label: 'Answer in kind', effects: [{ kind: 'opinion', houseId: house.id, amount: -5 }, { kind: 'mood', amount: 4 }] },
        ],
      };
    },
  },
  {
    id: 'prodigy',
    weight: 2,
    pick(state, rand) {
      const kids = livingFamily(state).filter((c) => !c.educated && ageOf(c, state.turn) >= 6);
      const c = pickOne(kids, rand);
      return c ? { subjectId: c.id } : null;
    },
    make(state, ctx, rand) {
      const c = state.characters.find((x) => x.id === ctx.subjectId)!;
      const skills = effectiveSkills(c);
      const best = (Object.keys(skills) as SkillId[]).reduce((a, b) => (skills[b] > skills[a] ? b : a));
      const skill = rand() < 0.5 ? best : (['industry', 'trade', 'diplomacy', 'science'] as SkillId[])[Math.floor(rand() * 4)];
      return {
        title: `${c.name} shows promise`,
        text: `${c.name}, ${ageOf(c, state.turn)}, has a gift for ${skill}. A tutor from the colony could nurture it.`,
        choices: [
          { label: 'Hire a tutor', effects: [{ kind: 'credits', amount: -60 }, { kind: 'skill', who: c.id, skill, amount: 2 }] },
          { label: 'Let them play', effects: [{ kind: 'note', text: 'Nothing changes' }] },
        ],
      };
    },
  },
  {
    id: 'inventor',
    weight: 1,
    pick(state) {
      return state.turn > 8 && state.tiles.some((t) => t.building === 'smelter' && t.owner === state.playerId) ? {} : null;
    },
    make(state) {
      const h = state.characters.find((x) => x.id === player(state).headId)!;
      return {
        title: 'A colonist with ideas',
        text: 'A smelter hand has sketched a better furnace on the back of a ration card. She asks to work for the house directly.',
        choices: [
          { label: 'Take her on', effects: [{ kind: 'credits', amount: -80 }, { kind: 'skill', who: h.id, skill: 'industry', amount: 1 }] },
          { label: 'Send her back to work', effects: [{ kind: 'mood', amount: -2 }] },
        ],
      };
    },
  },
  {
    id: 'ancestor',
    weight: 2,
    pick(state, rand) {
      if (state.laws.ai === 'banned') return null;
      const a = pickOne(advisors(state), rand);
      return a ? { subjectId: a.id } : null;
    },
    make(state, ctx) {
      const a = state.characters.find((x) => x.id === ctx.subjectId)!;
      const skills = effectiveSkills(a);
      const best = (Object.keys(skills) as SkillId[]).reduce((x, y) => (skills[y] > skills[x] ? y : x));
      return {
        title: `${a.name} wants more`,
        text: `The uploaded mind of ${fullName(state, a)} complains that its servers run hot and slow. "I gave this house my life. Give me memory."`,
        choices: [
          { label: 'Buy more processing power', effects: [{ kind: 'credits', amount: -70 }] },
          { label: 'Refuse', effects: [{ kind: 'skill', who: a.id, skill: best, amount: -1 }, { kind: 'note', text: `${a.name}'s mind degrades a little` }] },
        ],
      };
    },
  },
  {
    id: 'smear',
    weight: 3,
    pick: hostileSchemer,
    make(state, ctx) {
      const house = houseDef(state, ctx.houseId!);
      return {
        title: 'Whispers in the colony',
        text: `Agents of ${house.name} are telling the colonists your family hoards food while they go hungry.`,
        choices: [
          { label: 'Answer with a feast', effects: [{ kind: 'credits', amount: -60 }, { kind: 'mood', amount: 4 }] },
          { label: 'Ignore it', effects: [{ kind: 'mood', amount: -8 }] },
          {
            label: 'Pay them back in kind',
            effects: [{ kind: 'influence', amount: -8 }, { kind: 'rival', houseId: house.id, scandal: 4 }, { kind: 'opinion', houseId: house.id, amount: -10 }],
          },
        ],
      };
    },
  },
  {
    id: 'arson',
    weight: 2,
    pick(state, rand) {
      const ctx = hostileSchemer(state, rand);
      const stores = state.tiles.reduce((sum, t) => sum + (t.owner === state.playerId ? Object.values(t.stock).reduce((a, b) => a + (b ?? 0), 0) : 0), 0);
      return ctx && stores >= 10 ? ctx : null;
    },
    make(state, ctx, rand) {
      const house = houseDef(state, ctx.houseId!);
      // The fire takes a third of the good you hold most of.
      const totals: Record<string, number> = {};
      for (const t of state.tiles) if (t.owner === state.playerId) for (const [k, v] of Object.entries(t.stock)) totals[k] = (totals[k] ?? 0) + (v ?? 0);
      const [res, held] = Object.entries(totals).sort((a, b) => b[1] - a[1])[0];
      const lost = Math.max(1, Math.round(held / 3));
      const burn: Effect = { kind: 'goods', resource: res as ResourceId, amount: -lost };
      return {
        title: 'Fire in the stores',
        text: `A fire has burned ${lost} ${res} in your stores. The guards saw a ${house.name} badge in the smoke.`,
        choices: [
          {
            label: 'Investigate',
            effects: [
              burn,
              { kind: 'credits', amount: -40 },
              {
                kind: 'chance',
                percent: 50,
                roll: roll(rand),
                success: [
                  { kind: 'claim', houseId: house.id, on: 'them' },
                  ...houseDefs(state).filter((h) => h.id !== house.id).map((h): Effect => ({ kind: 'opinion', houseId: h.id, amount: 3 })),
                  { kind: 'chronicle', text: `Proof was found that ${house.name} burned your stores.` },
                ],
                failure: [],
                successText: `proof: a claim on ${house.name}`,
                failureText: 'the trail goes cold',
              },
            ],
          },
          { label: 'Rebuild and move on', effects: [burn] },
        ],
      };
    },
  },
  // ---------- The Weave ----------
  {
    id: 'spore_storm',
    weight: 3,
    pick: (state) => (state.weave.attitude <= WEAVE.hostileAt ? {} : null),
    make() {
      return {
        title: 'A spore storm',
        text: 'The forest exhales. A glittering fog rolls over the colony, and the colonists cough and dream strange dreams.',
        choices: [
          { label: 'Seal the habitats', effects: [{ kind: 'credits', amount: -60 }] },
          { label: 'Ride it out', effects: [{ kind: 'mood', amount: -8 }, { kind: 'spores', amount: SPORES.stormExposure }] },
        ],
      };
    },
  },
  {
    id: 'toxic_bloom',
    weight: 2,
    pick(state, rand) {
      if (state.weave.attitude > WEAVE.hostileAt) return null;
      const i = pickOne(edgeBuildings(state), rand);
      return i === undefined ? null : { index: i };
    },
    make(state, ctx) {
      const name = BUILDINGS[state.tiles[ctx.index!].building!].name.toLowerCase();
      const forest = neighbors(ctx.index!, state.width, state.height).find((n) => state.tiles[n].terrain === 'forest')!;
      return {
        title: 'A toxic bloom',
        text: `Caps the size of doors have burst from the forest beside your ${name}, weeping something that eats metal.`,
        choices: [
          { label: 'Burn back the bloom', effects: [{ kind: 'credits', amount: -20 }, { kind: 'clear', index: forest, harm: WEAVE.burnHarm }] },
          { label: `Abandon the ${name}`, effects: [{ kind: 'destroy', index: ctx.index! }] },
        ],
      };
    },
  },
  {
    id: 'creatures',
    weight: 2,
    pick(state, rand) {
      if (state.weave.attitude > WEAVE.dangerousAt) return null;
      const i = pickOne(edgeBuildings(state), rand);
      return i === undefined ? null : { index: i };
    },
    make(state, ctx) {
      const name = BUILDINGS[state.tiles[ctx.index!].building!].name.toLowerCase();
      return {
        title: 'Grown beasts',
        text: `Things the forest grew in a single night, all claws and glowing gills, are tearing at your ${name}.`,
        choices: [
          { label: 'Send the troops', effects: [{ kind: 'troops', amount: -2 }, { kind: 'weave', amount: -3 }] },
          { label: 'Hire hunters', effects: [{ kind: 'credits', amount: -150 }, { kind: 'weave', amount: -3 }] },
          { label: 'Let it fall', effects: [{ kind: 'destroy', index: ctx.index! }] },
        ],
      };
    },
  },
  {
    id: 'blight',
    weight: 2,
    pick(state) {
      const food = state.tiles.reduce((sum, t) => sum + (t.owner === state.playerId ? (t.stock.food ?? 0) : 0), 0);
      return state.weave.attitude <= WEAVE.hostileAt && food >= 10 && state.tiles.some((t) => t.building === 'hydroponics' && t.owner === state.playerId) ? {} : null;
    },
    make(state) {
      const food = state.tiles.reduce((sum, t) => sum + (t.owner === state.playerId ? (t.stock.food ?? 0) : 0), 0);
      const lost = Math.round(food / 2);
      return {
        title: 'Blight in the vats',
        text: 'Grey threads are spreading through the hydroponic racks. The spores got in.',
        choices: [
          { label: 'Burn the infected stock', effects: [{ kind: 'goods', resource: 'food', amount: -lost }] },
          { label: 'Buy fungicide', effects: [{ kind: 'credits', amount: -80 }, { kind: 'weave', amount: -2 }] },
        ],
      };
    },
  },
  {
    id: 'weave_gift',
    weight: 2,
    pick: (state) => (state.weave.attitude >= WEAVE.friendlyAt ? {} : null),
    make() {
      return {
        title: 'Gifts at the forest edge',
        text: 'At dawn the harvest crews find bundles of soft, glowing flesh laid out in rows where the forest meets your land.',
        choices: [
          { label: 'Take them', effects: [{ kind: 'goods', resource: 'biomass', amount: 12 }] },
          { label: 'Leave them where they lie', effects: [{ kind: 'weave', amount: 4 }] },
        ],
      };
    },
  },
  {
    id: 'healing_spores',
    weight: 2,
    pick: (state) => (state.weave.attitude >= WEAVE.friendlyAt ? {} : null),
    make() {
      return {
        title: 'A gentle bloom',
        text: 'A warm wind carries a sweet-smelling dust over the colony. Old aches fade; people sleep well.',
        choices: [{ label: 'Breathe deep', effects: [{ kind: 'mood', amount: 6 }] }],
      };
    },
  },
  {
    id: 'forest_recedes',
    weight: 1,
    pick(state, rand) {
      if (state.weave.attitude < WEAVE.friendlyAt) return null;
      const near = edgeBuildings(state, true).flatMap((i) => neighbors(i, state.width, state.height).filter((n) => state.tiles[n].terrain === 'forest'));
      const i = pickOne(near, rand);
      return i === undefined ? null : { index: i };
    },
    make(_state, ctx) {
      return {
        title: 'The forest draws back',
        text: 'Overnight, the stalks beside your buildings have withered back into the soil, leaving clean ground. An offering?',
        choices: [
          { label: 'Build on it', effects: [{ kind: 'clear', index: ctx.index!, harm: 0 }] },
          { label: 'Let it grow back', effects: [{ kind: 'weave', amount: 3 }] },
        ],
      };
    },
  },
  {
    id: 'touched_vision',
    weight: 2,
    pick(state, rand) {
      const c = pickOne(livingFamily(state).filter((x) => x.traits.includes('touched')), rand);
      return c ? { subjectId: c.id } : null;
    },
    make(state, ctx) {
      const c = state.characters.find((x) => x.id === ctx.subjectId)!;
      return {
        title: `${c.name} walks into the forest`,
        text: `${fullName(state, c)} was found at dawn among the glowing stalks, eyes open, humming. "It wants to show me something," ${c.sex === 'f' ? 'she' : 'he'} says.`,
        choices: [
          { label: 'Let them listen', effects: [{ kind: 'weave', amount: 4 }, { kind: 'skill', who: c.id, skill: 'science', amount: 1 }] },
          { label: 'Keep them from the forest', effects: [{ kind: 'credits', amount: -40 }, { kind: 'weave', amount: -2 }] },
        ],
      };
    },
  },
  {
    id: 'mystery_dreams',
    make(state) {
      const kind = state.weave.memory < 30;
      const lead = state.characters.find((x) => x.id === player(state).headId);
      return {
        title: 'Dreams',
        text: kind
          ? 'Every colonist woke from the same dream: a forest singing in a language with no words, and a slow, enormous attention turning toward the landing site.'
          : 'Every colonist woke from the same dream: the forest burning, and something vast counting each stalk that fell. In the dream, it knew the name of your house.',
        choices: [
          {
            label: 'Record the dreams',
            effects: [...(lead ? [{ kind: 'skill' as const, who: lead.id, skill: 'science' as const, amount: 1 }] : []), { kind: 'note', text: 'Your scholars begin a dream archive' }],
          },
          { label: 'Hand out sedatives', effects: [{ kind: 'credits', amount: -40 }, { kind: 'mood', amount: 3 }] },
        ],
      };
    },
  },
  {
    id: 'mystery_voice',
    make(state) {
      const voice = livingFamily(state).find((x) => x.traits.includes('touched'));
      return {
        title: 'The voice',
        text: `Through ${voice ? voice.name : 'a Touched colonist'}, the Weave speaks in words for the first time. It is one mind, under the whole continent. It remembers your ship coming down: "a burning seed". It asks what your house is.`,
        choices: [
          { label: '"We are here to stay"', effects: [{ kind: 'weave', amount: -3 }] },
          { label: '"We came to learn"', effects: [{ kind: 'weave', amount: 3 }] },
          { label: 'Say nothing', effects: [{ kind: 'note', text: 'It waits' }] },
        ],
      };
    },
  },
  {
    id: 'mystery_heart',
    make(state) {
      const m = state.mystery;
      const wants =
        m.path === 'partnership'
          ? 'It wants a partner: a house that speaks with a Touched voice and keeps its trust.'
          : m.path === 'atonement'
            ? `It remembers every cut. It wants amends: earn back its trust (attitude ${MYSTERY.covenantAttitude}) before it binds itself to you.`
            : 'It remembers your house as a fire that walks. It means to overgrow you, and each season its patience thins.';
      return {
        title: 'The heart',
        text: `${m.heart === null ? 'Under the ash of the forests you cleared' : 'Deep under the farthest forest'}, the Touched have found the heart of the Weave: a root mass the size of a mountain, glowing with slow thought. ${wants} In two years it will ask for your answer.`,
        choices: [
          { label: 'Promise to answer', effects: [{ kind: 'weave', amount: 2 }] },
          { label: 'Mark it on the map', effects: [{ kind: 'note', text: 'Your surveyors chart the way to the heart' }] },
        ],
      };
    },
  },
  {
    id: 'mystery_choice',
    make(state) {
      const m = state.mystery;
      const heart = m.heart !== null;
      return {
        title: 'The choice',
        text: `The Weave is asking. ${m.path === 'reckoning' ? 'It has all but run out of patience.' : 'It has waited a long time for this.'} What will your house be to it?`,
        choices: [
          { label: 'Make the covenant', effects: [{ kind: 'ending', id: 'covenant' }], locked: covenantBlocked(state) ?? undefined },
          {
            label: heart ? 'Burn the heart' : 'Let it die',
            effects: heart
              ? [{ kind: 'troops', amount: -MYSTERY.fireTroops }, { kind: 'credits', amount: -MYSTERY.fireCredits }, { kind: 'ending', id: 'last_fire' }]
              : [{ kind: 'ending', id: 'last_fire' }],
          },
          { label: 'Breathe with it', effects: [{ kind: 'ending', id: 'green_dream' }], locked: dreamBlocked(state) ?? undefined },
          { label: 'Not yet', effects: [{ kind: 'note', text: 'It will ask again in a year' }] },
        ],
      };
    },
  },
  {
    id: 'heir_impatient',
    weight: 4,
    pick(state) {
      const lead = state.characters.find((x) => x.id === player(state).headId);
      if (!lead || lead.fate !== 'robot') return null;
      const heir = findHeir(state, lead.id);
      return heir && ageOf(heir, state.turn) >= ROBOTS.impatientAge ? { subjectId: heir.id } : null;
    },
    make(state, ctx) {
      const heir = state.characters.find((x) => x.id === ctx.subjectId)!;
      const lead = state.characters.find((x) => x.id === player(state).headId)!;
      const again = heir.traits.includes('resentful');
      return {
        title: 'The heir waits',
        text: again
          ? `${heir.name} is ${ageOf(heir, state.turn)} and no longer hides it: "You died. The house is mine." The other houses are watching.`
          : `${heir.name}, ${ageOf(heir, state.turn)}, asks ${lead.name} when the house will pass on. ${lead.name}'s metal face shows nothing.`,
        choices: [
          { label: `${lead.name} steps down`, effects: [{ kind: 'head', who: heir.id }] },
          { label: 'Buy their patience', effects: [{ kind: 'credits', amount: -150 }] },
          {
            label: 'Refuse',
            effects: again
              ? [{ kind: 'influence', amount: -5 }, ...houseDefs(state).map((h): Effect => ({ kind: 'opinion', houseId: h.id, amount: -4 }))]
              : [{ kind: 'trait', who: heir.id, trait: 'resentful' }],
          },
        ],
      };
    },
  },
  {
    id: 'mind_glitch',
    weight: 2,
    pick(state, rand) {
      // Old uploads and worn robot bodies glitch more often.
      const minds = state.characters.filter((x) => x.household === state.playerId && ((x.fate === 'uploaded' && state.laws.ai !== 'banned') || (x.fate === 'robot' && x.died === null)));
      const weighted = minds.flatMap((x) => Array(1 + Math.floor((x.wear ?? 0) / 25)).fill(x));
      const c = pickOne(weighted, rand);
      return c ? { subjectId: c.id } : null;
    },
    make(state, ctx, rand) {
      const c = state.characters.find((x) => x.id === ctx.subjectId)!;
      const robot = c.fate === 'robot';
      const r = roll(rand);
      return {
        title: `${c.name} glitches`,
        text: robot
          ? `${c.name}'s body froze mid-sentence for an hour. When it moved again, ${c.sex === 'f' ? 'she' : 'he'} called the servants by the names of people long dead.`
          : `The uploaded mind of ${c.name} gave advice no one could follow, then insisted it was a different year.`,
        choices: [
          {
            label: 'Restore from a backup',
            effects: [
              { kind: 'credits', amount: -ROBOTS.restoreCost },
              { kind: 'note', text: robot ? `The body is serviced too: wear −${ROBOTS.restoreWear}` : 'Some recent memories are lost' },
              ...(robot ? [{ kind: 'wear' as const, who: c.id, amount: -ROBOTS.restoreWear }] : []),
            ],
          },
          {
            label: 'Let it run',
            effects: [
              {
                kind: 'chance',
                percent: 50,
                roll: r,
                success: [],
                failure: [{ kind: 'trait', who: c.id, trait: 'diverged' }],
                successText: 'it settles',
                failureText: `${c.name} diverges from who ${c.sex === 'f' ? 'she' : 'he'} was`,
              },
            ],
          },
          {
            label: 'Shut it down',
            effects: robot ? [{ kind: 'die', who: c.id }] : [{ kind: 'fate', who: c.id, fate: 'gone' }, { kind: 'note', text: 'The advisor falls silent for good' }],
          },
        ],
      };
    },
  },
  {
    id: 'clan_raid',
    weight: 3,
    pick(state, rand) {
      const c = pickOne(livingClans(state).filter((x) => x.opinion <= CLANS.hostileAt), rand);
      return c ? { clanId: c.id } : null;
    },
    make(state, ctx, rand) {
      const c = state.clans.find((x) => x.id === ctx.clanId)!;
      const food = state.tiles.reduce((sum, t) => sum + (t.owner === state.playerId ? (t.stock.food ?? 0) : 0), 0);
      const taken = Math.min(food, 15);
      const odds = Math.min(85, 40 + player(state).army.troops * 5);
      return {
        title: `Raiders from ${c.name}`,
        text: `${NATIVES.plural} from ${c.name} came out of the forest at night and are carrying off your stores. Their leader ${c.leader} has sent no word.`,
        choices: [
          {
            label: 'Drive them off',
            effects: [
              { kind: 'troops', amount: -1 },
              {
                kind: 'chance',
                percent: odds,
                roll: roll(rand),
                success: [{ kind: 'clan', clanId: c.id, amount: -5 }],
                failure: [{ kind: 'goods', resource: 'food', amount: -taken }, { kind: 'clan', clanId: c.id, amount: -5 }],
                successText: 'they flee empty-handed',
                failureText: `they get away with ${taken} food`,
              },
            ],
          },
          { label: 'Pay them to leave', effects: [{ kind: 'credits', amount: -80 }, { kind: 'clan', clanId: c.id, amount: 8 }] },
          { label: 'Let them take it', effects: [{ kind: 'goods', resource: 'food', amount: -taken }, { kind: 'clan', clanId: c.id, amount: 3 }] },
        ],
      };
    },
  },
  {
    id: 'clan_beasts',
    weight: 2,
    pick(state, rand) {
      const c = pickOne(livingClans(state).filter((x) => x.opinion > CLANS.hostileAt), rand);
      return c ? { clanId: c.id } : null;
    },
    make(state, ctx) {
      const c = state.clans.find((x) => x.id === ctx.clanId)!;
      return {
        title: `${c.name} asks for help`,
        text: `Beasts the Weave did not grow are hunting near the village of ${c.name}. ${c.leader} asks whether your house will stand with them.`,
        choices: [
          { label: 'Send troops', effects: [{ kind: 'troops', amount: -2 }, { kind: 'clan', clanId: c.id, amount: 20 }, { kind: 'weave', amount: 2 }] },
          { label: 'Send weapons', effects: [{ kind: 'credits', amount: -70 }, { kind: 'clan', clanId: c.id, amount: 10 }] },
          { label: 'It is not our fight', effects: [{ kind: 'clan', clanId: c.id, amount: -10 }] },
        ],
      };
    },
  },
  {
    id: 'clan_teacher',
    weight: 2,
    pick(state, rand) {
      const c = pickOne(livingClans(state).filter((x) => x.opinion >= CLANS.friendlyAt), rand);
      const young = livingFamily(state).filter((x) => {
        const age = ageOf(x, state.turn);
        return age >= 10 && age < 30;
      });
      const pupil = pickOne(young, rand);
      return c && pupil ? { clanId: c.id, subjectId: pupil.id } : null;
    },
    make(state, ctx) {
      const c = state.clans.find((x) => x.id === ctx.clanId)!;
      const p = state.characters.find((x) => x.id === ctx.subjectId)!;
      return {
        title: `An elder of ${c.name}`,
        text: `An elder of ${c.name} offers to take ${p.name} into the forest for a season, to learn how the ${NATIVES.plural} live with the Weave. They will come back changed.`,
        choices: [
          {
            label: 'Let them go',
            effects: [
              { kind: 'skill', who: p.id, skill: 'science', amount: 1 },
              { kind: 'skill', who: p.id, skill: 'diplomacy', amount: 1 },
              { kind: 'clan', clanId: c.id, amount: 10 },
            ],
          },
          { label: 'Thank them, and refuse', effects: [{ kind: 'clan', clanId: c.id, amount: -3 }] },
        ],
      };
    },
  },
  {
    id: 'clan_healers',
    weight: 2,
    pick(state, rand) {
      const c = pickOne(livingClans(state).filter((x) => x.opinion >= CLANS.friendlyAt), rand);
      return c && player(state).mood < 70 ? { clanId: c.id } : null;
    },
    make(state, ctx) {
      const c = state.clans.find((x) => x.id === ctx.clanId)!;
      return {
        title: `Healers from ${c.name}`,
        text: `${c.leader} has sent healers with baskets of glowing caps. "For your sick," they say. "The forest offers."`,
        choices: [
          { label: 'Welcome them', effects: [{ kind: 'mood', amount: 6 }, { kind: 'goods', resource: 'medicine', amount: 3 }, { kind: 'clan', clanId: c.id, amount: 5 }, { kind: 'spores', amount: 4 }] },
          { label: 'Accept the medicine only', effects: [{ kind: 'goods', resource: 'medicine', amount: 3 }] },
        ],
      };
    },
  },
];

/** Buildings next to the forest; by default only those that hurt it. */
function edgeBuildings(state: GameState, all = false): number[] {
  return state.tiles.flatMap((t, i) => {
    if (!t.building || t.owner !== state.playerId || (!all && WEAVE.gentle.includes(t.building))) return [];
    return neighbors(i, state.width, state.height).some((n) => state.tiles[n].terrain === 'forest') ? [i] : [];
  });
}

/** A house that dislikes you and is cunning enough to act on it. */
function hostileSchemer(state: GameState, rand: () => number): EventContext | null {
  const foes = houseDefs(state).filter((h) => rival(state, h.id) && (state.houses[h.id]?.opinion ?? 0) <= -20 && rand() < 0.4 + cunning(state, h.id));
  const h = pickOne(foes, rand);
  return h ? { houseId: h.id } : null;
}

export const EVENTS = Object.fromEntries(EVENT_DEFS.map((e) => [e.id, e])) as Record<string, EventDef>;

/** Chance per season of a random event, if any can happen. */
export const RANDOM_EVENT_CHANCE = 0.3;
