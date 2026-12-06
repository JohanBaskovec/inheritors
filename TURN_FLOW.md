# Turn flow and screens

This file describes what the player sees and taps during a turn. It complements `DESIGN.md` (the game design doc). When the two disagree, ask before building.

## The turn rhythm

Every turn follows the same loop:

1. **Look** at the World screen (map + resource bar).
2. **Act**: tap hexes to build or fix things, check tabs, answer offers. Problems show on the map as you act, and any move can be undone (↶) until End turn, except ones that reveal what chance decided.
3. **Handle event cards** that interrupt (0 to 2 per turn, usually).
4. Tap **End turn**.
5. Read the **Season report**, answer any choices in it.
6. Next turn starts on the World screen.

A typical turn takes 30 seconds to 2 minutes. One turn = one season (spring, summer, autumn, winter).

## Screen inventory

| Screen | How it opens | What it shows | Main actions |
| --- | --- | --- | --- |
| Intro card | New campaign | Setting text, the house head, the family | Begin |
| World | Default screen, World tab | Hex map, resource bar, End turn button | Tap hex, pan, zoom, End turn |
| Hex panel | Tap a hex | Slides up from the bottom: terrain, building on it, build options with cost and output | Build, upgrade, demolish, close |
| Building warning | Tap a red warning icon on a building | Why it will stop this season (e.g. "needs 3 power, has 1"), shown as soon as the problem exists | Close, pause, jump to fix |
| Season report | After End turn | Scrollable summary: construction, production, prices, family news, plus inline choices | Pick choices, continue |
| Event card | Interrupts during a turn or in the report | Situation text, 2 to 3 choices, each with its effects shown | Pick one choice |
| Family tab | Bottom nav | Family tree, portraits, traits, ancestors (uploaded = hologram style) | Tap character for details, arrange marriage, set education |
| Industry tab | Bottom nav | List of buildings and chains, what's running and what's blocked | Jump to building on map |
| Market tab | Bottom nav | Price charts per good, contract offers, active contracts | Accept or decline contracts, sell or buy |
| War tab | Bottom nav | Armies, wars, claims | Move armies, declare war, make peace |
| Council notice | Notification badge or card | Upcoming votes, requests from other houses and what they offer | Promise support, refuse |
| Succession screen | When the house head dies | New head, their traits, other houses' reactions, fate of the deceased | Let go, upload mind, robot body |

## UI rules

- Portrait layout first. Bottom nav with five tabs: World, Family, Industry, Market, War.
- Resource bar always visible at the top of the World screen.
- End turn button always reachable from the World screen.
- Tap targets at least 44 px. No precise dragging needed for any action.
- Every choice shows its effects before the player commits ("Weave attitude drops", "costs 100 credits").
- Event cards stop the game until answered. Nothing happens while the player isn't looking.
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
