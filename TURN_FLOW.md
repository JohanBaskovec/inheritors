# Flow and screens

This file describes what the player sees and taps as the game runs. It complements `DESIGN.md` (the game design doc). When the two disagree, ask before building.

## The rhythm

The game runs in real time, a day at a time, like Crusader Kings II (stage 6 in `DESIGN.md`; the first version was turn-based, a season a turn, and the examples further down still describe it).

1. **The clock**: the top bar shows the date ("14 March, year 1"). ▶ starts the days, ‖ stops them; while it runs, the speed button steps through 1× to 5× (a day lasts 1 s at 1×). On a keyboard, space stops and starts it, and 1 to 5 set the speed. A campaign starts with the clock stopped.
2. **Act at any time**: tap hexes to build or fix things, check tabs, buy and sell, answer offers, with the clock running or stopped. While it is stopped, moves can be undone until the next day passes, except ones that reveal what chance decided.
3. **The clock stops itself** for what needs you: an event card (it opens), a war on your house, enemy soldiers starting to take one of your holdings, a new head of your house, the end of the game. Press ▶ to go on once you have decided.
4. **Every day**: buildings make a day's work, colonists eat, standing market orders trade (buying in the morning, selling in the evening) and prices move. The screens follow the stores and prices as the days pass.
5. **Work takes days**: a building, an upgrade, a road, rail or a felling is paid for at once and done after its days (a building takes 15 days plus one per 5 credits, a road 10). A ring on the hex fills as the days pass, the hex panel says "6 of 31 days", and a sound plays when it is done. Nothing works until it is finished. A barracks trains a soldier in 30 days, builds a drone in 45 or a gun in 60, one at a time, shown on its hex panel.
6. **Units move over days**: each soldier or drone is a unit on its own hex. Tap one of yours to command it (or Command them all on the Houses tab), then tap a hex: an arrow shows its way, and it walks there a step at a time, two days a hex on plains, a day on a road, half a day on rail. Tapping an enemy unit first shows the attack's odds (both strengths, what helps the defender, how often it is won and what it should cost); Attack sends them, and they fight it day after day until one falls. A unit left standing for 5 days digs in and defends better. Stepping next to an enemy unit ends a unit's march for the day, and slipping past one is slow. Soldiers eat half a food a quarter from what the colonists leave; with none, they weaken day by day. Standing on an enemy building, a unit occupies it in 20 days (60 for a seat), faster with friends beside it; peace decides whether it changes hands.
7. **Reports**: every three months a report of the quarter waits in the menu (Last report), and a notice says so. Nothing waits for the report: births, deaths, birthdays, cards, contract offers and the council's session (each 1 March) come on their own days, the colonies take stock at each month's end, each house pays its wages and troops on a day of its own every 91 days, agreements, wars and contracts every 91 days from the day they began, and the Weave on the 21st of March, June, September and December. The report gathers it all as it happens.

## Screen inventory

| Screen | How it opens | What it shows | Main actions |
| --- | --- | --- | --- |
| Intro card | New campaign | Setting text, the house head, the family | Begin |
| World | Default screen, World tab | Hex map, resource bar with the date and the clock | Tap hex, pan, zoom, start and stop the clock, change its speed |
| Hex panel | Tap a hex | Slides up from the bottom: terrain, building on it, build options with cost and output | Build, upgrade, demolish, close |
| Building warning | Tap a red warning icon on a building | Why it has stopped (e.g. "needs 3 power, has 1"), shown as soon as the problem exists | Close, pause, jump to fix |
| Quarter report | Menu, Last report (a notice says when a new one is ready) | Scrollable summary: construction, production, prices, family news | Close |
| Event card | Interrupts during a turn or in the report | Situation text, 2 to 3 choices, each with its effects shown | Pick one choice |
| Family tab | Bottom nav | Family tree, portraits, traits, ancestors (uploaded = hologram style) | Tap character for details, arrange marriage, set education |
| Industry tab | Bottom nav | Today's work as a quarter at today's rates; list of buildings and chains, what's running and what's blocked | Jump to building on map |
| Market tab | Bottom nav | Price charts per good, contract offers, active contracts; an opened good's instant trades and standing orders | Accept or decline contracts, buy or sell 1 or 10 at once, set orders |
| War tab | Bottom nav | Armies, wars, claims | Move armies, declare war, make peace |
| Council notice | Notification badge or card | Upcoming votes, requests from other houses and what they offer | Promise support, refuse |
| Succession screen | When the house head dies | New head, their traits, other houses' reactions, fate of the deceased | Let go, upload mind, robot body |

## UI rules

- Portrait layout first. Bottom nav with five tabs: World, Family, Industry, Market, War.
- Resource bar always visible at the top of the World screen.
- The date and the clock always visible and reachable from the World screen.
- Tap targets at least 44 px. No precise dragging needed for any action.
- Every choice shows its effects before the player commits ("Weave attitude drops", "costs 100 credits").
- Event cards stop the clock until answered. The clock stops when the app is put away.
- Autosave after every action.

## Example: the first turns of a campaign

### Turn 1: Spring, year 1

1. **Intro card**: a short text on the expedition: the warp jump to an uncharted region, then lost contact with the home galaxy. The player meets their house head: *Mara Varga, 44, shrewd, ambitious*, with her family shown below. Tap **Begin**.
2. **World screen**: the hex map. The player's landing site glows amber in the middle; teal Weave forests glow to the west. Resources along the top, tabs along the bottom, **End turn** in the corner.
3. Tap a rock hex. The hex panel slides up: *Mine, 50 credits, makes 4 ore*. Tap **Build**.
4. Tap the plains hex next to it. Build a **Smelter**.
5. Tap **End turn**.

### Season report

A scrollable card:

- *Mine finished. Ore +4.*
- *Alloy sells at 42 credits.*
- Event, inline: *Mara's son Tomas turns 16. Who will teach him?* Three choices, each with its effect shown:
  - an engineer (industry skill)
  - a diplomat (council influence)
  - a soldier (martial skill)

The player taps one. Turn 2 starts.

### Turn 2: Summer

1. The smelter shows a red warning icon. Tap it: *needs 3 power, has 1*. The player builds a second generator.
2. **Market tab**: a price chart shows alloy dropping because rival House Okafor is flooding the market. A contract offer appears: *Supply 10 alloy per season to House Okafor at 45 credits, for 5 years.* **Accept** or **Decline**.
3. Tap **End turn**.

### Turn 3: Autumn

1. An event card interrupts: *Miners near the western forest report strange dreams.* Choices:
   - **Burn the forest edge**: the mine is safe, the Weave's attitude drops.
   - **Install air filters**: costs 100 credits.
   - **Ignore it**: miners' spore exposure rises.
2. Council notice: *Tax vote next season. House Okafor asks for your support.* Tapping it shows what they offer in return.

### Many turns later: a succession

Mara dies at 81. The **succession screen** shows:

- Tomas inheriting as the new house head, with his traits.
- How the other houses react.
- A choice for Mara: **let her go**, **upload her mind** (affordable), or **give her a robot body** (too expensive for now).

The player uploads her. From then on, her portrait appears as a flickering hologram in the Family tab, giving advice and making demands.

## What Phase 0 needs from this

Phase 0 only needs a subset of these screens:

- World screen with resource bar and End turn
- Hex panel (build only)
- Building warning
- Season report (production and prices only, no events yet)

Family, Market, War, event cards, council and succession come in later phases, as listed in the build plan in `DESIGN.md`.
