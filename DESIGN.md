# Inheritors: game design doc (draft)

Dec 7, 2026

## Vision

Inheritors is a deep, turn-based sci-fi dynasty game for mobile and desktop: you lead a family corporation colonizing a living alien world across centuries, and later the worlds around it. You claim land, build industry, trade on a market every faction moves, scheme for power, go to war and face a planet that remembers what you did to it. Every other faction is a real player with goals of its own. The dead live on as AIs, and the richest return in robot bodies.

**Setting:** your house belongs to an expedition that warped into an uncharted region of space to conquer new territory, then lost contact with its home galaxy. No reinforcements and no orders: the colony and its founding houses are on their own.

**Inspirations:** Crusader Kings 2 (dynasty, politics), Civilization 6 (units on the map, one per hex; land and expansion), Stellaris (alien life, mystery), Factorio and Captain of Industry (production and automation), Offworld Trading Company (markets), RimWorld and Oxygen Not Included (emergent stories, a world that pushes back), Anno and Settlers (supply chains).

**What makes it different:**

- The planet is a character: the Weave, a planet-wide fungus, is one connected living network that reacts, remembers and slowly reveals that it thinks.
- Death doesn't end a character: ancestors become AI advisors, and the wealthy keep acting in robot bodies, which creates succession crises no other dynasty game has.
- Every faction is a player: rival houses, native tribes, the Weave and whoever comes later each pursue their own goals with their own personality and systems, and act every turn. No faction is a prop that waits for you to act on it.
- Depth on a phone: long campaigns (tens of hours) built for pause-anytime play, not ads and timers.

## Design pillars

**Goal:** build a house that outlives every heir. Seven connected systems serve it:

| Pillar | What it covers |
| --- | --- |
| Family | Heirs, traits, marriages; AI and robot ancestors |
| Land | Claiming hexes, terrain and deposits, surveying, fog of war, outposts; later other planets |
| Politics | The federation council, laws and diplomacy between any factions; schemes, causes for war, influence |
| Combat | Civilization-style units on the map, one per hex; razing in war, conquest only through peace terms |
| Production | Hex-map supply chains; from crews to automation |
| Trade | One market moved by every faction's orders; contracts |
| Living world | The Weave, a fungus that thinks; native tribes and other alien factions |

The player fantasy: you are not one ruler but a bloodline. You build an industrial empire on an alien world, outmaneuver rival houses and decide, generation after generation, whether your family conquers the planet or learns to live with it.

The pillars matter most where they collide: a war moves market prices, a marriage opens a trade route, a factory angers the Weave, a robot ancestor blocks a succession.

## Core loop and time

One turn is one season (4 per year), and a full campaign runs roughly 150 to 250 in-game years. That's about 5 to 8 generations of your family and tens of hours of play. Every campaign starts on a new, procedurally generated planet, as in Civilization.

**Each turn the player:**

1. Reads the season report: production, prices, family news, the Weave's mood.
2. Handles events: births, deaths, schemes, spore outbreaks, offers from rival houses.
3. Makes decisions: claim land, build, set market orders, sign contracts, arrange marriages, move units.
4. Ends the turn; the AI factions take their turns with the same actions, then the simulation runs the season for everyone and reports back.

**The longer arcs:**

- **Generation:** each heir inherits the empire with different traits, so the same colony plays differently under a ruthless versus a cautious leader.
- **Technology:** manual crews, then machines, then full automation and biotech.
- **Mystery:** over the campaign, the Weave reveals more of what it is.

**How it ends:** it doesn't, as in Crusader Kings: the campaign is open-ended and continues as long as the dynasty survives. Game over comes only if the family line dies out or the house is destroyed. There is no win condition for now (the early credits goal is removed in Phase 6); milestones may come later.

## Every faction is a player

Every faction on the map is an active player with goals, a personality and systems of its own, and it acts toward those goals every turn: your house, the rival houses, the native tribes, the Weave and, later, the expeditions on other worlds. Factions can be as different as a human house and the Weave, and new kinds with new mechanics are welcome. What the game avoids is the passive faction: a city-state or a village that stands still with special rules, waiting to be gifted, hired or destroyed.

- **Different kinds, different games:** a kind of faction brings its own systems. The human houses build industry and trade; the Weave grows, thinks in years and whispers; the tribes will have a way of life of their own. Each is designed so the faction wants something and goes after it.
- **The same kind plays for real:** factions of one kind share a system and play it fully, with no shortcuts. The rival houses claim land, build, run their economy, trade on the market, expand and raise units exactly as your house can; no abstract treasury that grows by itself.
- **One world:** every faction lives in the same world and season: the same map and land, fog of war, the same market for those who trade, war and peace. What one does reaches the others.
- **No cheating:** the AI knows only what its land and units can see, and gets no hidden bonuses.
- **Any faction could be played:** the player's faction is simply the one whose orders come from the screen; the AI uses the same actions as a player of that kind.
- **Diplomacy where it makes sense:** gifts, trade, hiring out workers, alliances, protection and marriages are general actions between factions that can deal with each other, not buttons that exist for one special faction. A kind of faction may add its own (the Weave speaks through communion and dreams).
- **Turn order:** you act during your turn; when you end it, each AI faction takes its turn, then the season runs for everyone at once.
- **Leaders make the faction:** every faction is drawn at random each campaign: its family, its beliefs and its behaviour. How aggressive, scheming or careful a faction is, and what it stands for, comes from the characters who lead it, not from the faction itself, so a new head can turn a peaceful house warlike, or a raiding clan toward trade. This holds for the houses and the Vael alike.
- **Political systems are content:** the founding houses form a federation: a democratic council where every member is allied and any house can win seats. Other factions need not have that system; dictatorships, unified republics and others can come later.
- **Balance guard:** because the AI plays the real game, AI-only games are the balance test: over a century, factions should grow, trade and fight without collapsing.

## Family and dynasty

The family is the player's real character: individuals come and go, the house endures.

**Family tree:**

- Every character has age, health, traits (greedy, brilliant, paranoid, kind), skills (industry, trade, diplomacy, war, science) and opinions of others.
- Traits are partly inherited, so marriages are also a genetic and political choice.
- Children are educated by a chosen guardian, which shapes their traits.
- Succession law (eldest, chosen heir, council vote) is a policy you can change, at a political cost.

**After death, three fates:**

| Fate | Cost | What they can do |
| --- | --- | --- |
| Gone | Free | Remembered in the chronicle only |
| Uploaded AI | Moderate | Advisor with their personality and grudges; gives bonuses, demands, advice |
| Robot body | Very high | Keeps acting: can hold titles, lead armies, sit on the council, marry and have heirs |

**The court:** around the family stands a court of nobles and the colony's elite: named characters with skills, traits, ambitions and loyalty, hired for jobs.

| Job | What they do | Skill |
| --- | --- | --- |
| Minister | Runs one area for the house: treasury, industry, diplomacy, war, intelligence, science | The area's skill |
| Director | Manages a factory or a site: more output, smaller crews or less pollution | Industry |
| Governor | Runs an outpost and the land around it | Diplomacy or industry |
| Commander | Leads a unit in the field (Phase 8) | War |
| Envoy | Lives at another faction's court: better relations, news of its plans | Diplomacy |
| Spy | Planted in another faction: sees through the fog of war around it, helps schemes, can be caught | Intrigue |

- **Who they are:** minor nobles, notable colonists who rise (engineers, captains, scientists) and newcomers who arrive by event. Family members can take jobs too: no wage, but their life and reputation are on the line.
- **Wages and loyalty:** courtiers draw a wage and have an opinion of the head of house. Unhappy or ambitious courtiers scheme, demand more or leave.
- **Every house has a court:** the rival houses hire from the same people, so courtiers can be lured away, and a spy in your court may be someone else's.
- **Marriage:** courtiers can marry into the family, and family members into theirs.
- **The head of house** keeps a personal effect from their skills and traits, but each area is run by its minister, so a weak heir with a strong court still holds the house together.
- **A sixth skill, intrigue,** joins industry, trade, diplomacy, war and science, for spies and schemes.

**The undying problem:** robot-bodied ancestors may refuse to hand over power. Heirs resent them, and rival houses push laws restricting the rights of "the undying." Uploaded minds can degrade, glitch or diverge from who they were. Robot-bodied ancestors can still marry and have heirs, which tangles inheritance further. Laws can regulate robotics: limit robot bodies, reduce the rights of AIs, or ban them outright. Succession crises emerge from these rules without scripting.

## Politics

The founding houses form a federation: your family plus 4 AI-run rival houses, each with its own dynasty, traits and agenda, all members allied and ruled by a democratic council. Other factions (the native tribes, later the expeditions on other worlds) are outside it and may have other political systems. Every house, its members and its agenda are random each campaign.

**The federation is a democratic alliance:** its members never fight each other. A house that wants war with a member must leave the federation first, giving up its seats, its votes and its share of the council's taxes, and the members it leaves behind are still allied with each other. Outside the federation a house can fight whomever it likes, and others can fight it.

- **Council seats** come from wealth, territory and influence. The council votes on laws: taxes, Weave policy, robotics and the rights of AIs, trade rules, war declarations.
- **Rival houses** have goals (exterminate the Weave, monopolize ore, protect the natives) and remember how you treated them.
- **Schemes:** bribe, blackmail, sabotage factories, spread rumors, arrange accidents. Discovered schemes damage relations and reputation.
- **Causes for war:** marriages, inheritance and exposed schemes give a just cause against another faction. (Called "claims" until Phase 6; the word now means claiming land.)
- **Influence** is the political currency, earned through favors, prestige and owning key industries.

## Production, automation and logistics

The economy runs on production chains laid out on a hex map, and the satisfaction comes from moving each chain from hand labor to full automation.

**Example chains:**

- Ore → smelter → alloy → fabricator → machine parts
- Ice → purifier → water → hydroponics → food
- Alien biomass → bio-lab → medicines and biotech (only if the Weave tolerates you)
- Rare spores → refinery → luxury goods for the market

**Automation tiers:**

| Tier | Workers | Trade-off |
| --- | --- | --- |
| Manual | Colonist crews | Cheap to build, needs food and housing, workers can unionize or riot |
| Mechanized | Fewer crews + machines | Needs power and parts, higher output |
| Automated | Drones and AI | Very high output, heavy power and maintenance, more pollution |
| Symbiotic | Partnership with the Weave | Clean and powerful, only with the planet's trust |

**Land:** you build only on land you have claimed (see The map and land, below).

**Logistics:** goods move along roads, rail, pipelines and drone routes between hexes. Throughput is limited, so bottlenecks matter. Buildings sit on hexes with terrain bonuses, and neighbor bonuses reward good layouts without needing precise touch controls.

**Seeing the season coming:** what a turn will do is never a surprise. The same code that runs the season also forecasts it, live, after every action, so the forecast can't disagree with what really happens (a test checks this every season of whole bot games).

- **Live problems:** a building that will stop this season gets a badge at once, before you end the turn: a lightning bolt for power, a figure for crew, a crate for a missing input. Its panel says why ("Will stop this season: needs 3 power, has 1").
- **Needs against what's free:** the build list shows each need beside what the building would find where it stands, short figures in red: "Crew 2 (3 free) · Uses 3 power (2 available!), 4 ore (6 available) per season · Makes 2 alloy per season". "Available" is what's left in the network it would join after the buildings already there have run (several networks it touches count together). It also warns when the new building wouldn't run, or would stop buildings that run now.
- **Per season:** every recurring figure says "per season"; build costs and crews don't.
- **Network power:** a building's panel shows its network's power: spare, made and used per season, and the goods made and used there.
- **Top bar:** free workers sit after the colonists, in green ("8/10 colonists (3)"), and food shows its change over the season ("30 food (−4)"). Playing the Weave, biomass and spores show next year's income.
- **Industry tab:** "This season" shows workers, free workers, pollution, and each good's stock, made, used and net, as forecast. Whatever changed since the season began shows as before → now ("working 1 → 3").
- **Stopped means idle:** buildings run in priority order (power and food first, trade depots last). A building takes its crew and inputs only if it can actually run; one that stops for lack of power or goods takes nothing, and its crew goes to the next building in line.
- **Pausing:** any building with a crew or inputs can be paused: it frees its crew and makes nothing. Use it to choose who gets the workers or the power when there isn't enough.
- **Not forecast:** market orders and contracts (they trade after production, so goods bought this season can't feed a factory until the next), events during the season, and mood moving at its end.

**Undo:** every move in a turn can be taken back until the turn ends; only ending the turn commits them.

- **↶** in the top bar takes back the last move (Ctrl+Z on a keyboard). **Reset this season** in the menu goes back to the start of the turn, and is itself undoable.
- **What chance decides can't be undone:** a move that reveals a random result (a scheme, a match, communing, an overgrowth, an event card's outcome, a new card) locks in everything before it, or you could look and choose again. These moves say so. The rule is automatic: any move that rolls the game's dice, or draws or answers a card, locks.
- **Reopening the app:** the start of the turn is saved too, so a reset still works after the app is closed.

**Colonists:** the colony's population staffs manual and mechanized buildings.

- Each colonist needs food and housing and has a mood. Unhappy colonists slow down, strike or defect to a rival house.
- Population grows through births and the occasional survivor pod from the lost expedition.
- Colonists carry the spore exposure stat, so where people work decides who becomes Touched.
- Notable colonists (engineers, captains, scientists) can become characters: hired as advisors or married into the family.

## The map and land

Where you settle matters: the land differs, the best of it is far away, and someone else wants it too.

- **Size:** 48 × 32 hexes per planet (to tune for phones), with a zoomed-out view.
- **Terrain types:** plains, highlands, dust flats, marsh, tundra, volcanic ground, craters, rock, ice and Weave forest. Each lists the buildings it allows and how well they do there.
- **Richness:** deposits and soil are poor, normal or rich, so the same mine makes 3, 4 or 6 ore depending on its hex.
- **Rare resources** sit on a few hexes: crystal, helium-3, rare earths, and wrecks of lost expedition ships (salvage and lore). They feed high-tier goods and rockets and are worth fighting over. Names are placeholders.
- **Surveying:** richness and deposits are hidden until surveyed, so exploring pays.
- **Fog of war:** you see what your land, outposts and (later) units and spies see; explored hexes keep what you last saw.

**Claiming land:**

- You can build only on your own land. Each faction starts with a small claimed area around its landing site.
- Claiming a hex costs credits: a base price plus a price per hex of distance to your nearest centre. Your capital is a centre; so is each **outpost**, a building that lets you reach a distant deposit without paying for the whole way there.
- A claimed hex must touch land you already own.
- Another faction's land can't be claimed: it changes hands only through peace terms (see Combat).
- Claiming Weave forest angers the Weave.

## Trade and market

Every faction trades on one shared market, Offworld Trading Company style: what anyone buys or sells moves the price for everyone, so you can win economically without firing a shot.

- **Orders, not clicks:** for each good you can set a buy order and a sell order at the same time. A buy order has a maximum price, a most-per-season, and a stock level to buy up to. A sell order has a minimum price, a most-per-season, and a stock level to always keep. Orders keep running until you change them.
- **Buy before, sell after:** purchases arrive before buildings run, so they can feed this season's factories; sales happen after production, so this season's output can be sold.
- **Every unit moves the price:** orders are filled one unit at a time, taking turns between factions, so nobody gets better prices just for going first. Each unit bought raises the price a little and each unit sold lowers it; an order stops at its price limit, its unit limit, its stock level or the depots' capacity. Selling 30 alloy at once gets you worse and worse prices.
- **Prices recover:** between seasons, prices drift back toward a balance point set by what the whole planet makes and uses, every faction's production and consumption, not random noise.
- **Preview:** each side of an order shows how many units it should trade this season, the average price, and where your own volume takes the price.
- **No instant trades:** trading at once during your turn would let you see every price and move before the AI could answer, and would turn every turn into chores on a phone. Orders filled for everyone at once are fair to every faction that trades.
- **Contracts:** fixed-price supply deals between any two factions, lasting several years, filled from real stock. Breaking one costs money and reputation.
- **Embargoes and monopolies:** the council can ban trade with a house; owning most of a good's production lets you set terms.
- **Off-world trade:** later, ships carry goods between planets (see Space).

The market connects every other system: a war spikes alloy prices, a spore storm ruins the harvest, a robot-body craze drives demand for machine parts.

## The living world

The planet's life is one organism, the Weave: a continent-spanning fungus that looks like aggressive nature at first and is revealed, over the campaign, as a mind. Its basic drive is to spread, and for that it needs forests and clean water, which puts it in direct conflict with your industry.

**What the Weave is:**

- **Underground:** fungal threads run through the soil of the whole continent like nerves. Earth forests have a small real version: fungal networks that pass nutrients and chemical signals between trees.
- **Above ground:** forests of glowing stalks and caps, the teal areas of the map. Burning them burns part of its brain.
- **In the air:** spores carry its thoughts. Anything that breathes them is linked to it telepathically: animals, natives and eventually your colonists.

**How it reacts:**

- Each region tracks the Weave's **health** and its **attitude** toward each house.
- Mining, clearing land, pollution and burning hurt it; leaving land alone, research and pacts help.
- Hostile responses: spore storms, toxic blooms, crop failures, grown creatures.
- Friendly responses: rare biomass, medicines, fertile land, symbiotic tech.
- It remembers: what your great-grandfather burned still shapes how it treats you.

**Spore exposure and the mystery:**

- Every colonist has a **spore exposure** level, rising fastest for miners and farmers near the fungus.
- Exposure brings strange dreams, then whispers, then the **Touched**: people who can speak for the Weave but can no longer be fully trusted.
- Talking to the Weave happens through your own Touched, perhaps your own heir. Masks and filters for everyone, or let the family breathe, becomes a dynasty-defining choice.
- The natives have lived with the spores for millennia, and all of them are Touched.
- Late in the campaign, what the Weave remembers of your family's history decides what it wants from you.

**Alien factions:**

| Faction | Role | Mechanic | When |
| --- | --- | --- | --- |
| The Weave | The planet itself | Reacts to land use; speaks only through the Touched; from 7.7 takes its own turn each year in the house campaign, with organs, storms, whispers and pacts toward every house | Phase 4 |
| Native tribes (the Vael) | Intelligent creatures living alongside the Weave, all of them Touched | An active faction with goals and a way of life of their own (to design in Phase 7), not villages waiting to be acted on; playable later. Stellaris-style, you can be benevolent or brutal | Phase 4; an active faction in Phase 7 |
| Sleeping machines | Precursor ruins deep underground | Wake as you dig; fascinated by uploaded minds | After phase 5 |
| The blight | Crystalline life from a meteor crater | Enemy of the Weave; forces you to choose sides | After phase 5 |
| Orbital visitors | Alien merchant species | Arrive mid-campaign, bring new goods and a market shock | After phase 5 |

**Factions have opinions of each other:** the natives revere the Weave, the Weave fears the blight, the machines want your ancestors' minds. Your choices ripple across all of them.

## Playing the Weave

The Weave is a second playable faction: the same world and the same systems, with inverted rules. It differs from a human house more radically than CK2's religions and cultures differ from each other.

| System | Human house | The Weave |
| --- | --- | --- |
| Characters | A family tree of heirs | Its Touched: linked colonists and natives who act as its hands, voices and spies |
| Succession | Heirs inherit, ancestors upload | Never dies, but regional lobes can develop their own will and break away, like rebellious vassals |
| Production | Factories and supply chains | Growth: spreads across hexes and grows specialized organs (spore towers, digesting stalks, root highways for logistics) |
| Economy | Money and the market | Biomass and spores; reaches the human market only through Touched intermediaries |
| Politics | Council, laws, schemes | Whispering: dreams sent to heirs, Touched council members, spores in a rival's air filters |
| Combat | Armies and sieges | Grown creatures, spore storms, colonies slowly overgrown |
| Time | One season per turn | One year per turn; it thinks slowly and plans across centuries; human houses still act every season, so it moves in fewer, larger steps |
| Goal | A house that endures | Survive the newcomers: absorb them, drive them off or reach a true partnership |

**Two sides of one world:** every event has two points of view. A fire your human family sets in one campaign is a wound you suffer when playing the Weave. The native tribes could later become a third playable side.

**The Weave in the new model:** the Weave keeps its own systems and its different feel (biomass, organs, lobes, communion, thinking in years); that difference is the point. Its campaign stays playable throughout: from Phase 6 its newcomers are the real rival houses, playing the house game against it. In Phase 7 it also becomes a full player in the house campaign, pursuing its goals every turn, and its side of the world meets the new map, land and war.

## Combat

Combat works like Civilization 6: units stand on the hex map, one military unit per hex, and you move them during your turn. (This replaces the earlier abstract, CK2-style armies.)

- **Units:** infantry, security drones, artillery, and later creatures and robots. Recruits come from your colonists and leave the workforce; units cost credits to raise and credits and food to keep.
- **On the map:** movement points, terrain defence, zones of control, fortifying and healing.
- **Battles:** an attack shows its expected result first and carries a little chance, so attacking can't be undone (like other moves that reveal chance).
- **Commanders:** a family member or robot-bodied ancestor can lead a unit: their war skill and traits help it, and they can fall.
- **During a war you can raze, not take:** units fight units and can raze buildings in enemy land, but land doesn't change hands by force.
- **Conquest only through peace:** land, buildings, money and other terms change hands only in a peace deal both sides accept. Battles won, buildings razed and the state of each side make a war score that shapes what each side will accept.
- **The Weave fights too:** fighting on its land angers it, and creatures can attack units that linger.

## Space

The expedition already has ultra-advanced technology, so rockets come early: a launch pad and rocket fuel made from rare resources, within roughly 10 to 20 years.

- **The region:** forty ships warped in. The other worlds nearby hold the other expeditions, as new houses playing for real, and perhaps life of their own, with goals and systems of its own.
- **One world, many planets:** each planet is its own hex map with land, markets and factions; every planet advances on the same turn, and travel between them takes seasons.
- **Built in from the start:** from Phase 6 the game holds a list of planets, even while there is only one, so space doesn't need a rewrite.

## Mobile design principles

The game must be fully playable offline on a phone in 5 to 30 minute sessions, with no loss of depth compared to desktop.

- **Turn-based by default:** nothing happens while you're not looking. Important events always stop and wait.
- **Constant autosave:** every action saves, so closing the app mid-turn loses nothing.
- **Chronicle and season report:** a readable history of the dynasty plus a "since you last played" summary, so a 30-hour save can be picked up after a week away.
- **Tap, don't drag:** big tap targets (44 px minimum), no precision dragging. Building = tap a hex, pick from a list.
- **Portrait-first layout** with a bottom navigation bar: World, Family, Industry, Market, War. Landscape and desktop get a wider layout with side panels.
- **Information on demand:** tap anything for a tooltip card explaining the numbers behind it.
- **No ads, no timers, no energy:** a complete game, not a mobile-style one.
- **Battery-friendly:** no constant animation loop when nothing is moving.

See `TURN_FLOW.md` for the screens and a turn-by-turn walkthrough.

## Art direction and UI

The game uses a stylized, dark, glowing look drawn entirely in code, so it needs no artist and stays crisp on small screens.

- **Color tells the story:** the living world is cool teal and violet, your industry is warm amber. The map shows at a glance where life and industry meet and who is winning.
- **Hex map, two zoom levels:** a planet view (regions, houses, armies, Weave spread) and a region view (buildings, supply lines).
- **Living animation:** Weave forests pulse and creep slowly; cargo moves along supply lines. Subtle, and paused when idle.
- **Layered portraits, CK2-style:** procedurally combined face shapes, hair, clothing and scars, inherited through the family tree. Uploaded ancestors appear as flickering wireframe holograms; robot-bodied ones as metal versions of their old faces.
- **Interface first:** most play happens in cards, family trees, ledgers and event panels, so readable typography and clear layouts matter more than art.
- **Later, optional:** illustrated event images, commissioned portraits and music can be added without changing the core.

**Sound:** sound effects are part of version 1; music comes later.

### Sound and feel

Every action should land with weight, so the player feels what they did without reading a line of text.

- **Synthesized sounds, no audio files:** every sound is built at play time with the Web Audio API (tones, filtered noise, simple FM), so the game stays small and works offline. Audio starts on the first tap, as browsers require.
- **One path for every action:** the UI compares the state before and after an action and works out what happened: built, upgraded, razed, a forest cut or burned, grown or overgrown, a birth or death, a law, a war or peace, troops raised, spores sent. Each change maps to a sound and a map effect, so new actions get feedback without extra wiring. The sim stays silent and pure.
- **Map effects:** a flash on the hex, expanding rings, and particles that fit the act: dust for building, debris and smoke for demolition, falling leaves for clearing, embers and smoke for burning, rising spores for growth, inward roots for overgrowth. What an action cost or earned floats up from the hex. Effects animate only while they last; then the map goes still again, with no idle animation loop.
- **Weight by size:** small acts get a light buzz; heavy ones (demolition, burning, a death, a war, a failed overgrowth, a clan driven out) shake the screen and buzz harder. At most two sounds play per action, so nothing stacks into noise.
- **The turn passing:** a sweep of light over the world (amber for a house, teal for the Weave), a turn chime or the Weave's heartbeat, a fanfare when the goal is reached, a toll for the end of the line, and a bell after a death in the family.
- **Interface:** cards rise in with a chime, buttons press in, topbar figures flash up or down when they change, errors give a low buzz, and the map glides the hex you tapped above the bottom sheet so you see what happens to it.
- **Settings and comfort:** sound and vibration have switches in the menu, saved on the device. With reduced motion turned on, no shake, no particles and no slide-ins: effects become a simple flash.

## Tech stack

Build it as a web game installable as an offline app (PWA): one codebase runs on phone, tablet and laptop with no app store.

| Part | Choice | Why |
| --- | --- | --- |
| Language | TypeScript | Catches bugs early; Claude Code handles it well |
| Build tool | Vite | Fast, simple setup |
| Map rendering | HTML canvas (PixiJS if performance needs it) | Smooth hex map with glowing effects |
| Interface | Preact or plain DOM | Menus, cards and panels are easier as HTML than on canvas |
| Offline install | PWA with a service worker | Works on planes; add to home screen |
| Saves | IndexedDB, plus export/import of save files | Survives app restarts; move saves between devices |
| Tests | Vitest | Keeps a complex simulation from silently breaking |
| Hosting | GitHub Pages or Netlify (free tier) | Play from any device via a link |

**Architecture rules:**

- **Simulation separate from display:** the game rules are pure TypeScript with no screen code. This makes the sim testable and lets it run in a background worker.
- **Deterministic with a seed:** the same seed and choices give the same result, which makes bugs reproducible.
- **Data-driven content:** buildings, goods, traits, events and factions live in data files, so new content doesn't need new code. Factions are rule sets in data too, never hardcoded as human families, so the Weave can become playable without a rewrite.
- **Versioned saves:** every save stores its version. Until release, old saves don't need to keep working: a new version simply discards older saves (see `CLAUDE.md`).
- **Factions as players:** every action names the faction taking it; a kind of faction (house, Weave, tribe) is a rule set in data and code, and no rule exists only for the player. The player differs only in that their orders come from the screen.

### The native port (C and SDL3)

The game is being rewritten in C with SDL3, to run on Android, desktop and the web from one codebase and to stay fast once the map gets real graphics and the simulation gets heavy. It lives in `native/`; the TypeScript game stays the playable version on `main` until the port catches up, and the port's web build is deployed beside it under `native/` on the same Pages site.

| Part | Choice | Why |
| --- | --- | --- |
| Language | C11 | Runs everywhere, fast, no runtime |
| Platform layer | SDL3 (window, input, renderer, files) | One API for Android, desktop and the browser |
| Text | SDL3_ttf with the Inter font | Crisp text at any screen density |
| Interface layout | Clay (single-header C layout library) | Flexbox-like panels and buttons without a toolkit |
| Web | Emscripten (WebAssembly + WebGL) | The same C code in the browser |
| Android | SDL's Gradle project, NDK, CMake | SDL's own Java activity, the game as `libmain.so` |
| Build | CMake; SDL3 and SDL3_ttf fetched at pinned versions | One build for every platform |
| Tests | Plain C test programs run by CTest | Fast, no framework |

**Architecture rules for the port:**

- **The simulation is plain C with no SDL** (`native/src/core/`): it builds and tests anywhere, and the screen code (`native/src/app/`) only reads it and sends it orders.
- **A world is one flat struct with fixed-size arrays**, no pointers, so copying a world (undo, forecasts, AI look-ahead) is a single copy and a save is close to a memory dump.
- **Same seeds, close results, not identical ones:** the random generator (mulberry32) and map generation match the TypeScript bit for bit today, which the tests check against maps taken from the TypeScript; later systems follow the TypeScript rules but needn't match its numbers exactly where JavaScript's quirks would make the C awkward.
- **Redraw only when something changes:** on desktop and Android the app sleeps until an event arrives, which saves battery; a scroll that glides on after a fling asks for frames until it stops.
- **One forecast for the screen:** after every move the app runs the season on a copy of the game (`forecast`, the same code as the real turn) and the top bar, the hex sheet, the Industry tab and the stop badges all read from it.
- **Saves are the game struct as it lies in memory**, behind a header with `SAVE_VERSION` (in `game.h`) and the struct's size; any mismatch drops the save. Bump `SAVE_VERSION` whenever `Game` changes shape.
- **Debug flags** for looking at a scene without playing to it: `--seed N`, `--demo` (a small colony three seasons in), `--select I` or `--select capital`, `--tab N`, `--market R`, `--report`, `--menu`, `--years N` (the family lives N years, each card answered with the first choice it can afford), `--kill I` (person I dies now), `--event D:S` (queues card D about person S), `--choose K` (answers the first card with choice K), `--person I` (opens a character sheet), `--house F` (opens house F's card), `--war F` (you leave the federation, raise troops, see house F's seat and declare war on it), `--deal F` (house F proposes an alliance on a card), `--court` (a notable as minister, a family member as envoy and another notable as a spy), `--post I` or `--post seeker` (opens the post picker for person I or the first notable looking for a place), `--clan I` (opens clan I's card, its village seen), `--size WxH`, `--screenshot out.png`. Any of them leaves the real save alone. The web build exposes `Module._inh_buttons()` and `Module._inh_state()` (JSON) so browser tests can tap real buttons.

**Port plan:**

1. **Spike (done):** toolchains for desktop, web and Android; the random generator, terrain, landing site, forests and planet names ported and checked against the TypeScript; the hex map drawn in one batch, with drag to pan, pinch and wheel to zoom, tapping a hex for a sheet with its terrain, and a new-planet button. CI runs the C tests, builds the web version for Pages, builds the APK and starts it on an Android emulator.
2. **The colony (done):** the player's house on its own planet, with the economy of the TypeScript game: all goods and buildings, terrain yields, richness, rare deposits and wrecks, automation tiers, roads and rail with freight limits, networks and sites, power, the colonists (food, housing, mood, strikes, births, departures, survivor pods), land claims, surveys, salvage, fog of war, and the colony market with standing buy and sell orders, per-unit price impact and prices that settle between seasons. Deposits come out the same as the TypeScript's for the same terrain, which the tests check. On screen: the top bar (date, credits, colonists, food and its forecast, spare power), the map with land, roads, building icons and stop badges, the hex sheet (what a building needs and makes, why it will stop, upgrade, pause, demolish, roads, claims, surveys, salvage, and what can be built with what it would find there), the Industry tab, the Market tab with order steppers and price charts, the season report, undo and reset of the season, and a menu with a new colony. The game is saved after every move (a file on desktop and Android, IndexedDB on the web) and a save from another version is dropped.
3. **The dynasty (done):** the founding family (a head, a spouse and two to four children with traits, skills and looks from genes), aging, deaths by age band and traits, births to couples (slowing after three children), skills growing each birthday, coming of age at 16 with a teacher card (skill +4 and a chance at the teacher's trait), succession down the eldest child's line, then siblings, then the eldest of the blood, and the end of the game when no heir is left. The head's skills and traits change the colony: buildings and roads cheaper with Industry, better market prices with Trade, cheaper automation with Science, colonist mood from traits; uploaded ancestors advise with half their skills. Event cards whose choices show every effect before you pick, with chances rolled when the card is made: the dead (let go or upload the mind), the teachers, illness, proposals and the matchmaker, strikes, festivals, prodigies, an inventor and a demanding uploaded ancestor. The chronicle keeps the family's history. On screen: the Family tab (head card with skill bars, effects on the colony, heir, the family, ancestors and the chronicle), character sheets with kin and "Find a match", event cards (End turn turns into "Decide" while cards wait; "Later" puts them off), succession portraits, the family's news in the season report, and a game-over card. Portraits are the TypeScript game's SVG shapes, flattened and filled into a texture per portrait and drawn as a circle; uploaded minds are teal holograms and the dead are grey. Answering a card that rolls dice can't be undone, as in the TypeScript game. Cards about other houses, the Weave, beliefs and robot bodies come with those systems.
4. **The other factions,** in parts:
   1. **Rival houses (done):** four rival houses land on the same planet, far enough from you and from each other (the open land around each seat is cleared and given deposits, as yours is), each with a hall, a generator, the same starting credits, food and colonists, and a random banner, name and founding belief; yours is none of theirs. Each has a full family by the same rules as yours (aging, deaths, births, growth, schooling at 16, matches), and when a head dies with no heir of the blood a grown cousin takes over, which the chronicle writes down. Everyone carries a belief (one of the six agendas), inherited mostly from the parent of the blood; the head's belief and traits give the house its temper (how warlike, how scheming), which later parts use for war and schemes. The computer plays each house with the real economy and the TypeScript AI's plan: market orders (keep food and alloy, sell surplus above a floor, buy below a ceiling), power and food first, then the goods its belief favours, buildings placed by a search out from its land with roads and claims, rail on networks whose roads would run full, depots for stranded goods, outposts towards rich land, surveys, salvage and upgrades, always keeping a reserve. Houses move before the season, then every family has its season. On screen: rival land, roads and buildings on the map in their banner colours, a Houses tab (each house's head, belief, temper, colonists, buildings and wealth), house cards (belief and temper, treasury, colonists, buildings, mood, what it builds around, the family with roles, and "Show on map" once its seat has been seen), "Held by" on a hex opens that house's card, and every person's line shows their belief.
   2. **The council (done):** every house sits on the federation's council, with seats from its credits, land and influence (1 to 8, less one during a scandal), and earns influence each season (1, plus 1 per 5 points of its head's diplomacy, up to 50). Five laws, each with its first option in force at the start: the trade tax (none, a tithe or a heavy levy on members' market sales, paid back to every house by seats), robotics (free, licensed at 50% dearer upgrades, or banned, when automated buildings run as mechanized and no one automates), the rights of AIs (uploaded minds advise with half, a quarter or none of their skills, and uploads stop when banned), and the rights of the undying and the right of war, which take effect with robot bodies and wars. Every spring from year 2 the council votes on one motion: yours (10 influence, chosen on the Houses tab, put to the next session), or else the wish of the house with the most influence to spend, at 10 or more. Each house votes by how much its head's belief prefers the change, how much it likes the proposer, and a little chance; votes close to undecided waver. The motion comes to you as a card that shows every house's vote and seats and what each choice would do: vote for, against or abstain, or pay 6 influence to lobby the waverers to your side (offered only when that moves seats); the proposer, and any house that cares strongly about the law, thinks better or worse of you for your vote. What houses think of each other (−100 to 100) fades a little each season, leans 15 with shared beliefs and −15 with opposed ones, and a new head keeps only half of the old head's memory. On screen: the council on the Houses tab (seats, influence and its income, the next session, each law's options with what the law in force does and which houses back or oppose it, and your waiting motion), each house's opinion of you and seats on its row and card, council cards with the votes, and the council's news and your influence in the season report.
   3. **War and the federation (done):** every house has an army (`native/src/core/war.c`). Your troops are colonists taken from work (30 credits each, 3 a season); drones cost 60 credits and 2 machine parts (2 a season) and only guard home. Any grown member of the family can lead it, adding 4% strength per point of war skill. Members of the federation never fight each other: a house that wants war with a member leaves first (−20 opinion with every member, no seats, no trade tax, and the law of war no longer binds it). You may ask to come back after 8 seasons at peace with every member; the council votes on it. Under the law of claims only, war needs a claim (claims come with the court later); under open war it costs 20 influence and −10 opinion with the others. The victim's opinion of the attacker drops to −50, and when an outsider attacks a member the council votes on joining the war as one (a card when you sit on it). Each season an army sent out on the map fights a siege battle at the enemy building it marched on, against the owner's home guard (×1.25 behind walls, ×1.5 at a hall or a house's seat), each side with up to ±25% luck; two won battles take a building (three for a hall or a seat), with 15% of the owner's treasury as loot (30%). An army at home may raid a nearby building and burn it instead, but never a hall or a seat, so a house falls only to a siege: a house that loses its seat moves it to another building; one with none left is gone, and if it is yours the game is over. Commanders can fall in battle. War costs 2 colonist mood a season and pushes up alloy and parts prices. The war score (−100 to 100) moves with battles, captures and raids; a house accepts white peace at 0 or better (−10 after 6 seasons), pays a quarter of its treasury at +40, offers tribute when losing badly and demands 300 credits when winning; you can always buy peace for 300 credits, and every peace brings an 8-season truce. The computer's houses keep troops by their head's aggression, declare war by their head's temper and their reasons (a rare find on the other's land, hatred, a claim, or no room left to grow) when strong enough, put their best warrior in command, march on the nearest building they can beat, and end their own wars with tribute or white peace. On screen: the Houses tab gains your army (recruit, drones, send home, who leads it), your wars with their scores and peace terms, the other wars on the planet, and the federation (leave or ask back); house cards show each house's army and guard and a Declare war button with the reason when you can't; the hex sheet of an enemy building shows its guard against your army and a Besiege button, and your own buildings under siege say so; sieges are ringed in red on the map; character sheets offer Lead the army; and the season report gains a war section. Saves are version 5.
   4. **Diplomacy (done):** houses deal with each other by the same rules, you included (`native/src/core/diplomacy.c`). From a house's card you can send a gift (100 or 300 credits; +1 opinion per 10 credits, up to 30), and propose a trade agreement (4 years, 12 credits a season to each house), a loan of 4 workers either way (8 seasons, 6 credits each a season, ending early if the borrower can't pay), an alliance (each defends the other when attacked), protection (the protector, which must field 1.5 times the other's strength, defends it for 25 credits of tribute a season) or a match between your unmarried grown family and theirs (the spouse joins your house). One offer to a house a season, answered at once by its opinion of you plus what the offer is worth to it: merchants like trade; a house short of crews wants workers and one with idle colonists lends them; alliances need real friendship or a shared foe and a peaceable head; protection appeals to a house that feels threatened; no house gives up its head or heir. The card says whether an offer is likely, unlikely or hard to say (an envoy or a spy at their court knows exactly). Agreements are listed on the card with an End button (ending a pact costs 15 opinion). When a house is attacked, its allies and protector join the defence, and you get a card (keep faith, or break the pact for −25); an attacker's allies may join it; attacking a house you have a pact with breaks it, angers the victim by 40 and every other house by 10, and the Declare war button warns of it. Houses joined by a living married couple are kin: they warm by 1 a season and go to war with each other half as readily, and the computer weighs allies' armies before attacking. The computer's houses look for a deal a quarter of the seasons (trade with friends, alliances at opinion 35, protection when the strongest hostile house fields twice their strength, workers when short of crews or idle, gifts from peaceable houses to stronger hostile ones), put offers to you on cards, and make 40% of their children's matches with friendly houses' families when someone suitable is free. The Houses tab marks allies, pacts and trade partners. Saves are version 6.
   5. **The court (done):** a house sets people to work for it (`native/src/core/court.c`). Six colony notables are looking for a place at any time, each strong in one skill; one who finds none in 8 seasons gives up, and the slots of notables no one remembers are used again, so the book of people stays bounded. Family members serve for nothing; a notable asks 4 credits a season plus 1.5 per point of their best skill. Posts: a minister for each skill (the area then runs on the minister's skill plus a third of the head's, if that is better), a director for a building (2% more output per point of industry, at least one unit, and one hand fewer), a governor for an outpost (claims priced from it cost half per hex, and it brings influence), and an envoy and a spy at each other house (an envoy warms the house to you and speaks for you when you put an offer, +15; a spy sees around its seat, will add its intrigue to your schemes, and may be caught, more often by a cunning house or one with a minister of intelligence, which costs 25 opinion and gives the house a claim on you). With an envoy or a spy at a house, its card says exactly how it would answer an offer and why, and "Word from your people" reports its causes for war and opinions (envoy), its treasury and its own spies (spy). A minister of war adds 1% army strength per point. Notables' loyalty drifts toward what their pay, their nature and the head's diplomacy and manner deserve; unpaid wages cost 15; under 25 they may walk out; the ambitious and greedy ask for raises on a card (pay, refuse for −15, or let them go). The court is paid each season; posts lapse when a building or house is lost or the holder comes to lead the house or the army. The computer's houses fill posts with family first and notables when they can spare the wages (one to four, none at war), let the least useful go when money is short, and may lure away another house's restless minister for 30% more. The Family tab lists your court, family free to serve and the notables looking for a place; "Choose a post" opens the open posts, best suited first, with what each would do. Saves are version 7.
   6. **Schemes and claims (done):** from a house's card you can plot against it, once a season per house (`native/src/core/schemes.c`): send gifts (100 credits, +10 opinion, always works), spread rumours (8 influence: a scandal costs them a council seat for a year), sabotage their works (100 credits and 12 influence: 400 of their credits and a quarter of their troops) or arrange an accident (300 credits and 25 influence: their head dies and the heir takes over). The odds start at 60, 55 and 30% and rise 2% per point of your house's intrigue (diplomacy for gifts) and with your spy's intrigue, and fall against a cunning head (up to 15%), a paranoid one (15%) and a minister of intelligence; being found out starts at 25, 35 and 50%, 1% less per point, 20% more if the plot fails, and costs 15, 25 or 50 opinion with the target (sabotage and accidents also 3 and 10 with every other house, and hand the target a claim on you). The dice are rolled when the plan is laid, and a card shows the cost, the odds and what being found out costs before you go ahead. Claims are a just cause for war: you gain one by marrying one of a house's blood into yours, by catching its spy, or by proving it set a fire in your stores; a house gains one on you by catching your spy or uncovering your sabotage or accident. The other houses send cards of their own: a friendly house a gift (keep it for 100 credits, or return it for more goodwill), a cold one an insult, and a hostile, cunning one smears (a feast, the mood hit, or a scandal of your own for 8 influence) and fires in your stores (a third of the good you hold most of; investigating, for 40 credits, finds proof half the time). The Houses tab marks claims; the house card says who holds a claim on whom and whether a scandal is running. Saves are version 8.
   7. **The Vael (done):** two to four native clans live in villages deep in the Weave's forests (`native/src/core/clans.c`), each on a forest hex with forest around it, at least 5 hexes from any seat and 4 from each other. A clan's leader, partner and children are people in the book like any family (their blood and household are the clan, `CLAN_HOUSE`), all of them Touched, named in their own tongue and drawn with lichen-patterned skin and spore-lit eyes; they die, are born and marry within the clan, and the heir takes over when the leader dies. A clan acts as its leader does: the leader's belief is one of four ways (reverent, traders, wary, raiders) that sets how readily it fights, raids and trades, how much the forest's fate moves it and how hard it is to drive out. Each clan thinks something of every house: your buildings within 2 hexes of the village cost a point of its opinion a season (other houses' cost more with a reverent clan), and trade, gifts and protection raise it. Clans trade with the computer's houses that think well of them and raid the stores of the weakest house within 6 hexes that they don't like (more often when they hate it); a home guard 1.2 times its warriors drives the raid off. A computer house raided into hatred, warlike and strong enough, drives the clan out; so can you, with troops at home (6, or the clan's warriors times its defence): the forest there is cut down, you take 20 biomass and 6 medicine, every other clan thinks 30 less of you, stewards are appalled and industrialists pleased. From a clan's card (from the Houses tab or the village on the map) you can send gifts (50 credits, +12, once a season), trade (4 biomass and 1 medicine a season at 60% of market price, opinion 0 or better), hire up to a quarter of the village at 5 credits a season each (opinion 20; hired Vael add to your workers and need no food or housing, and walk home if unpaid or unhappy), ally (opinion 50 and a Touched member of the family to speak for you; their warriors add to your army's strength, and it breaks below 25) and protect the village (nobody may build, pave or claim next to it; +15 and a little each season). Cards: raids from a hostile clan, a friendly clan asking for help against beasts, healers, and an elder who takes a young member of the family into the forest for a season, who comes back Touched; until the spores are ported, that is how a family finds a voice for an alliance. A card from a clan shows you where its village is. The Weave's mood and the clearing of forest leave the clans alone until the Weave is ported. Saves are version 9.
   8. **Still to come:** the Weave, spores and the undying; and the balance test ported.
5. **Switch over:** once the port plays the whole game, it replaces the TypeScript version at the root of the site, and Android builds go to testers.

## Build plan

Start with the smallest playable version and add one system per phase, playing the game on your phone at the end of every phase. Each phase adds one system to a game that is already playable.

| Phase | Contents |
| --- | --- |
| 0. Prototype | Hex map, 3 resources, one production chain; end turn, autosave, installs on your phone |
| 1. Economy | Full supply chains, logistics, automation tiers; shared market with dynamic prices |
| 2. Dynasty | Family tree, traits, aging, death, succession; uploaded ancestors, events, chronicle |
| 3. Rivals | AI rival houses, council and laws, schemes; abstract armies, sieges and wars |
| 4. Living world | The Weave, spore exposure, native clans; robot bodies, the undying laws, the mystery arc |
| 5. Play the Weave | The Weave as a second playable faction |
| 6. The houses play for real | The rival houses as full players of the house game; claims, outposts, terrain and richness, rare resources, surveying, fog of war, a bigger map; random houses and families; the new market; AI that builds and expands; open-ended play |
| 7. Diplomacy, the court and the living factions | Diplomacy between factions; the federation council; the court (ministers, directors, governors, envoys, spies); the Vael as an active faction with their own way of life; the Weave as a full player in the house campaign |
| 8. War on the map | Civilization-style units, one per hex, led by commanders from the court; razing; peace terms as the only conquest |
| 9. Space | Rockets, planets, the other expeditions |
| Later | Sleeping machines, the blight, orbital visitors, music |

**Gate after Phase 0:** is tweaking one chain already fun on a phone? If adjusting one production chain on a hex map isn't satisfying, fix that before adding anything else. Each later phase should take a few weeks of evenings, though balancing will take longer than coding.

**Phase 0 checklist:**

- [x] Set up the project: TypeScript, Vite, PWA, deployed to a free host, with factions defined as data-driven rule sets from day one
- [x] Generate a small hex map with 3 terrain types
- [x] Three resources and one chain (ore → smelter → alloy)
- [x] Tap a hex, pick a building from a list
- [x] End-turn button; the simulation runs one season
- [x] Season report screen
- [x] Autosave to IndexedDB; reload restores the game
- [x] Install on your phone and play offline

**Phase 0 spec:** the prototype answers one question: is placing and tuning a production chain on a hex map fun on a phone? All numbers are starting points to tune in playtests.

- **Map:** 20 × 14 hexes, generated from a seed. Plains (build anything), rock (ore deposits), ice (water, unused for now).
- **Start:** 500 credits and one generator at a landing site near the center.
- **Turn:** each building runs if its inputs are available; a missing input stops it and shows a warning icon. Leftovers are stored, up to 50 per resource.
- **Placement puzzle:** adjacent buildings pass goods for free; distant ones need a road, 10 credits per hex.
- **Goal:** earn 5,000 credits within 40 seasons (10 years). No fail state; it's a sandbox for feeling out the loop.
- **Success:** placement choices feel meaningful, bottlenecks are easy to spot, and a turn takes under a minute.

| Building | Cost (credits) | Needs per season | Makes per season |
| --- | --- | --- | --- |
| Generator | 80 | nothing | 6 power |
| Mine (on rock) | 50 | 2 power | 4 ore |
| Smelter | 120 | 3 power, 4 ore | 2 alloy |
| Trade depot | 60 | alloy | 40 credits per alloy sold |

**Phase 1 spec (built, first pass):** all numbers live in `src/data/` and are starting points.

- **Chains:** ore → smelter → alloy → fabricator → machine parts; ice → purifier → water → hydroponics → food. Habitats house 6 colonists each; the landed ships house 10.
- **Neighbour bonuses:** a mine gets +1 ore per neighbouring mine (up to +2); hydroponics gets +1 food next to a purifier.
- **Colonists:** start at 8. Each building needs a crew, assigned in a fixed order (power, water, food, then each chain), so a labour shortage stops the last links first. Each colonist eats 0.5 food per season. Mood drifts toward a target set by food, crowding and idleness; below 35 a quarter of colonists strike, below 20 one leaves each season. Hungry colonists leave or die. Births need food for all, mood 50+ and free homes. Survivor pods (3 colonists) land with a 4% chance per season.
- **Automation tiers:** mechanized = half crew, ×1.5 power and output, costs 50% of the building's price + 2 machine parts. Automated = no crew, ×2 power and output, 1 machine part upkeep per season, costs 100% + 4 parts. Each tier adds pollution (tracked now; the Weave reacts in Phase 4).
- **Market:** every good except power has a price driven by supply and demand. The rest of the colony trades a fixed volume per good, wandering randomly each season; your sales add supply and your purchases add demand (and, since Phase 6, the rival houses' too), so flooding a market crashes its price. Trade depots carry out standing orders per good (hold, sell above a reserve, buy up to a target), 10 goods per depot per season.
- **Screens:** bottom navigation with World, Industry (colonists, goods table, buildings list) and Market (price charts and orders).
- **Balance check** (as first built; since 6.7 the computer plays every house, see Phase 6 progress): a test runs a naive greedy bot for 40 seasons on 12 maps; it should land around the 5,000-credit goal without ever automating.

- **Logistics:** touching buildings form a *site* and share goods freely. Sites in the same network trade goods over roads, limited by the network's freight capacity: its weakest road (road 10 goods per season, rail 30; rail costs 40 credits per hex). Power travels free along roads. Leftovers are stored per site (50 of each). Colonists walk, so food reaches them from anywhere.
- **Contracts:** from season 3 the other founding houses (Okafor, Lindqvist, Sato, Demir) offer fixed-price deals: supply goods at 5 to 30% above market, or buy them at 5 to 25% below, for 8, 12 or 20 seasons. Depots fill contracts before market orders. Each unit short costs half the contract price and goodwill; cancelling costs two seasons of the contract's value. Each house's opinion of you is stored for Phase 3.

**Phase 1, still to do:** pipelines and drone routes as further transport kinds; AI rival traders (for now, the rest of the colony is an abstract market volume).

**Phase 2 spec (built, first pass):** numbers live in `src/data/dynasty.ts`, `traits.ts` and `events.ts`.

- **Family** (as first built; since 6.6 the family is drawn at random): the game starts with Mara Varga (44, shrewd, ambitious) as head, her husband Ilan and three children (15, 11, 6). Each character has five skills (industry, trade, diplomacy, war, science; 0 to 20), traits with skill and mood modifiers, genes for the portrait, parents and a spouse. A season is three months; age counts in years.
- **The head of the house** shapes the colony: −2% building and road cost per industry point (max 30%), ±1% market sale and purchase prices per trade point (max 20%), −3% automation upgrade cost per science point (max 40%), +2% contract offer chance per diplomacy point, and their traits' mood modifiers on colonists. War waits for Phase 3.
- **Aging and death:** a yearly death chance by age band (0.4% to 45, rising to 14% past 75 and 30% past 85), checked each season and scaled by traits (robust, sickly, cautious). Adults gain a random skill point with 50% chance at each birthday up to 50.
- **Births:** married couples have a 5% chance per season while the younger partner is 16 to 43, falling after three children. Children take the house name, inherit genes from both parents and a chance of each parent's inheritable traits.
- **Coming of age:** at 16 a child picks a teacher (engineer, merchant, diplomat, soldier, scholar): +4 in that skill and a 25% chance of a matching trait.
- **Marriage:** proposals from the four houses arrive as events (+15 opinion if accepted), or the player pays a matchmaker (20 credits) from a character's sheet; the best-disposed house answers.
- **Succession:** eldest child's line first (a dead child's claim passes to their children), then siblings' lines, then anyone of the blood. The houses react to the new head by their diplomacy and traits. No heir ends the game.
- **Fate of the dead:** let go (free), upload the mind (250 credits; the ancestor advises with half their skills, added to the head's), or a robot body (Phase 4, below).
- **Event cards:** about one random event every three seasons (illness, proposals, strikes, festivals, gifts, insults, prodigies, inventors, ancestors' advice), plus scheduled ones (coming of age, deaths). Every choice lists its effects before you pick, including the odds of any gamble; outcomes are rolled when the card is drawn, so a seed always plays out the same. Cards stop the game until answered.
- **Screens:** a Family tab with the head (skills, effects on the colony, heir), family, ancestors (uploaded minds as flickering holograms) and the chronicle; character sheets with traits, skills and relatives; the succession screen; family news in the season report.
- **Saves:** version 4. Older saves gain the founding family.

**Phase 2, still to do:** a family tree diagram; succession law as a policy (Phase 3, with the council); the "since you last played" summary.

**Phase 3 spec (built, first pass):** numbers live in `src/data/politics.ts`, `houses.ts` and `laws.ts`.

- **Rival houses** (named here as first built; since 6.6 each campaign draws its own): Okafor (industrialists), Lindqvist (stewards), Sato (technocrats) and Demir (militarists). Each has a head and an heir who age and die (since 7.1 a whole family, see Phase 7 progress), a treasury, troops, and a seat on the map, placed away from your landing site. Since Phase 6 each runs a real colony (see Phase 6 progress): it lands like you, builds, trades and grows. You can't claim or build on their land. They pay troop upkeep from their treasury and recruit up to a target set by their agenda and their head's temper, growing with their colony. A new head halves the house's memory of you.
- **Influence:** the political currency. Start with 5; earn 1 a season, plus 1 per 5 points of your head's diplomacy, plus 1 per hall you hold; at most 50.
- **Council:** every spring from year 2 the council votes on one motion. Seats: 1, plus 1 per 1,500 credits, plus 1 per 8 buildings, plus halls taken from others, up to 6; a scandal costs a rival a seat. A house proposes the change it most wants (in turn), unless you have put a motion forward (10 influence). The card shows how every house leans and what each of your choices will do: the result of the vote and the opinion changes. Houses close to undecided can be lobbied (6 influence) to your side. Ties fail.
- **Laws:** trade tax (none, tithe 10%, heavy levy 20% of market sales; the council pays each house 6 or 12 credits per seat each season), robotics (free; licensed: upgrades cost 50% more; banned: automated buildings run as mechanized), rights of AIs (uploaded minds advise with a half, a quarter or none of their skills; banned also forbids uploads), right of war (claims only, or open).
- **Schemes** (from a house's card, one per house per season; numbers in `src/data/schemes.ts`): send gifts (100 credits, +10 opinion, always works), spread rumours (8 influence; a scandal costs them a seat for a year), sabotage (100 credits + 12 influence; −400 credits and a quarter of their troops), arrange an accident (300 credits + 25 influence; their head dies). Success: base odds +2% per point of your head's diplomacy or war, less against a cunning house or a paranoid head. Being found out (likelier if the scheme fails) costs opinion with them and sometimes everyone, and sabotage or murder hands them a claim on you. The dice are rolled when you plan, and the card shows the odds without giving away the outcome.
- **Rival schemes:** hostile houses (opinion −20 or less) smear your family (colonist mood) or burn your stores; investigating can turn up proof, which gives you a claim on them.
- **Claims:** a just cause for war, held by you on a house or by a house on you. You gain one by marrying into a house or by proving its schemes; it gains one by exposing yours. Declaring war uses the claim up.
- **Armies** (numbers in `src/data/war.ts`): troops cost 30 credits and a colonist each, 3 credits a season; security drones cost 60 credits and 2 machine parts, 2 credits a season, count 1.5, and stay home to guard while the army marches. Unpaid troops go home. A family adult can command: +4% strength per point of war skill, with a 5% chance of falling in each battle (12% if lost); a fallen head of house triggers succession.
- **War:** declare war on a house you hold a claim on (or on anyone under open war law, for 20 influence and −10 opinion with the others). Their opinion drops to −50. Each season the army fights a siege battle at the holding you chose on the map: your strength against their troops ×1.25 (×1.5 at a hall), each scaled by up to ±25% luck; the loser loses 30 to 45% of its force, the winner 10 to 20%. Two victories take a holding (three for a hall): it becomes your building, at the manual tier, with 15% of their treasury as loot (30% for a hall). Meanwhile the enemy may raid one of your buildings near their hall each season; if your guards lose, it burns. War costs 2 colonist mood a season and pushes up alloy and parts prices.
- **War score** (−100 to 100): battles ±10, holdings +35 (hall +50), raids +10 repelled or −20 burned. Peace: a house accepts white peace at a score of 0 or more (or −10 after 6 seasons), pays a quarter of its treasury at +40, and you can always buy peace for 300 credits. A house losing badly (+50) offers tribute; one winning (−50) demands it. Peace brings an 8-season truce.
- **Rivals declare war** (as first built; since 7.2 see Phase 7 progress) on you when they hold a claim on you (or the law is open), their opinion is −40 or worse, and their troops outnumber your home guard by 20%.
- **Screens:** a Houses tab (fifth tab; the design's War tab, renamed because it holds the council too) with your wars and peace terms, the army, your seats, influence, the laws and each house; house cards with head, heir, wants, claims, war and schemes; rival holdings drawn on the map in house colours, with Besiege on their hex panel and crossed swords where your army stands.
- **Saves:** version 7. Older saves gain rivals placed on free ground.

**Phase 3, still to do:** wars between rival houses; rival traders acting on the market; embargo and monopoly laws; succession law as a choice (chosen heir, council vote); army stacks moving across the map instead of a single field army.

**Phase 4 spec (built, first pass):** numbers live in `src/data/weave.ts`, `clans.ts`, `undying.ts` and `mystery.ts`.

- **Forests:** the Weave's glowing forests cover open plains away from your landing site (about a sixth of the map). Only harvesters stand in them; roads need them cleared. A healthy Weave (40%+ of its forest left) creeps into empty plains, about one hex every few seasons, but not into land a house has claimed.
- **Attitude** toward your house runs from −100 to 100 and is shown only as a mood word (furious, hostile, restless, watchful, calm, welcoming, kindred). Each season it eases by 0.8, up to 40, and is hurt by 0.15 per point of pollution and 0.25 per building at the forest's edge (harvesters and bio-labs excepted). Below 30% health, the dying Weave grows harsher. Clearing a hex costs 40 credits and 8 attitude; burning costs 5 credits, 15 attitude and 3 pollution. **Memory** adds up every harm, forever, for the mystery arc. One region for now: the design's per-region Weave waits for bigger maps.
- **Biomass chain:** harvesters (60 credits, on forest, 1 crew) gather 3 biomass a season while the Weave's attitude stays above −20. Bio-labs (150 credits, 2 crew) turn 4 biomass and 2 power into 2 medicine. Both trade on the market.
- **Responses:** when hostile (−25 or worse): spore storms, toxic blooms that wreck a building at its edge unless you burn them back, blight in the hydroponics, and, below −50, grown beasts. When friendly (25+): gifts of biomass, healing spores, and the forest drawing back to give you land.
- **Screens:** the fifth tab is now Factions: the Weave panel (mood, health, what angers it), then the army, the council and the houses. Forest hexes offer clear and burn; building panels say how much a building troubles the Weave.
- **Spores:** the colony's exposure (0–100) rises 1.5 a season per harvester crew member and 0.5 per crew member working at the forest's edge, and filters clear 1 a season. Stages: clean air, strange dreams (25), whispers (50), the Touched walk among you (75). Above 75, each season has a 35% chance that another colonist becomes Touched, up to a third of the colony; each Touched colonist warms the Weave by 0.1 a season and costs 0.2 mood. Riding out a spore storm adds 12.
- **Masks:** colony masks cut exposure gains to a fifth for 0.5 credits per colonist a season; family masks cost 10 a season and stop the family breathing. If you can't pay, the masks come off.
- **The Touched in the family:** family members breathe 60% of the colony's gain, +1 a season once the colony hears whispers. At 100 they gain the Touched trait (+1 diplomacy, +1 science, passed on 15% of the time). Character cards show each member's exposure. With anyone Touched, the Weave panel shows its exact attitude and how many harms it remembers. Touched family members sometimes walk into the forest to listen.
- **Communion:** once a year, a Touched family member speaks with the Weave. It offers the pact of the green (+15 attitude; for 8 seasons you may not clear or burn forest, and breaking the pact costs 30 attitude and is remembered), tearing down a building at its edge (+12), returning 10 biomass (+8), asking for its gifts (15 biomass and 4 medicine for 5 attitude; needs 10+), or only listening.
- **Native clans:** the Vael live in up to three villages deep in the Weave's forests (on a forest hex with 3+ forest neighbours, 5+ hexes from the landing site, 4+ apart), 10–18 people each. Numbers live in `src/data/clans.ts`. Nothing can be built on a village or cleared from it.
  - **Opinion** (−100 to 100) drifts each season by 4% of the Weave's attitude, −1 per building of yours within 2 hexes. Clearing forest costs 10 with a clan whose village is within 2 hexes, and 2 with every other clan.
  - **Gifts:** 50 credits, +12, once a season.
  - **Trade** (opinion 0+): each season they bring 4 biomass and 1 medicine at 60% of market price, +1 opinion. It stops below −10 or when you can't pay.
  - **Hiring** (opinion 20+): up to a quarter of the clan works for you at 5 credits a season each, with no food or housing. They are counted as crew first, and each one cuts the colony's spore exposure by 1 a season. They leave when opinion falls below 0 or the wages go unpaid.
  - **Alliance** (opinion 50+, and a Touched family member to speak for you): their warriors add 30% of the clan's people to your army's strength, and the Weave warms by 0.2 a season. The alliance breaks below 25.
  - **Protection:** nothing of yours may be built, paved or cleared next to the village. It gives +15 opinion, then +0.5 a season, and the Weave warms by 0.1 a season. The Stewards (Lindqvist) +10, the Industrialists (Okafor) −5. Lifting it costs 20 opinion.
  - **Displacement** needs 6 troops at home. The village is cut down to plains, you take 20 biomass and 6 medicine, the Weave loses 20 (remembered), every other clan loses 30, Lindqvist −25, Okafor +10.
  - **Events:** hostile clans (−40 or worse) raid your food stores. Clans that aren't hostile ask for help against beasts. Friendly clans (30+) send healers or offer to teach a young family member.
  - **Screens:** a Native clans panel on the Factions tab, a village panel when you tap its hex, pink domed huts on the map (ringed when protected), and a report section.
- **Robot bodies:** the third fate of the dead. Numbers live in `src/data/undying.ts`.
  - **Cost:** 1,200 credits (1,800 under licensed robotics) and 12 machine parts. They are forbidden when robotics is banned, or when the undying have no rights.
  - **Life again:** the character is alive again (portrait: a metal version of the old face). They don't die of age or breathe spores, and they can command, marry and have children with a fertile spouse. Matchmakers find them young suitors.
  - **Upkeep:** each body takes 1 machine part a season and wears 1%. Without parts it wears 8% a season, and at 100% it fails: the character dies again, and the fate card returns.
  - **Keeping the house:** a dead head may take a robot body and keep the house while the undying have full rights; the heir must wait. Once the heir is 30, the heir asks for the house. The head can step down, buy their patience (150 credits) or refuse. Refusing makes the heir Resentful (−1 diplomacy, −2 mood); refusing a Resentful heir costs 5 influence and 4 opinion with every house.
  - **Mind glitches,** for uploads and robots (worn bodies more often): restore from a backup (80 credits; robots also lose 15 wear), let it run (50%: the mind becomes Diverged, −1 diplomacy +1 science), or shut it down.
- **The law of the undying** (rights of the undying): full rights; limited (they may not lead a house, so a robot head hands power to the heir at once); none (no new bodies, and they may not lead or command). The undying inherit only under full rights. The houses bring it to the council only once your family has a robot body: the Technocrats defend the undying, the Stewards and Militarists want them limited.
- **The mystery arc:** four chapters, each opening with a card, then an ending. Endings don't end the campaign; they change it, and they are written into the chronicle.
  1. **Dreams:** every colonist dreams the same dream, singing or burning depending on what the Weave remembers. It begins when the colony reaches strange dreams (25% spores), when a family member becomes Touched, or by year 6.
  2. **The voice:** the Weave speaks in words through the Touched. It needs a communion or 3 Touched colonists, at least a year after the dreams.
  3. **The heart:** from year 10, two years after the voice. The Touched find its heart under the forest farthest from your landing site. The heart is marked on the map and can't be cleared. What the Weave remembers decides what it asks: a partnership (memory under 60), atonement (under 150) or a reckoning, which costs 0.5 attitude a season until the end.
  4. **The choice:** two years later, it asks. Walking away means it asks again a year later.
- **Endings:**
  - **The covenant** needs attitude 40+ (60+ after a reckoning) and a Touched family member. The Weave's attitude rises to at least 60, and a lasting pact holds (clearing forest breaks it).
  - **The last fire** costs 12 troops and 400 credits. It burns the heart, and the Weave dies: no more attitude, spores, communion or harvests. Two forest hexes crumble each season. Clans lose 50 opinion and the Stewards 30.
  - **The green dream** needs the colony at 50%+ spores. The whole family becomes Touched (robots excepted), a third of the colony with them, masks come off, the Weave gains 40, and every house loses 20 opinion.
  - The Weave panel shows the chapter, what it asks and, from the heart on, what each ending needs.
- **Saves:** version 12. Version 8 adds forests on free ground and the two new goods; version 9 adds spores, the pact and the communion clock; version 10 places the clans; version 11 adds the law of the undying; version 12 the mystery.

**Phase 4, still to do:** a Weave per region on bigger maps; native marriages and Vael characters; robot bodies for rival houses; more chapters and endings once the Weave is playable (Phase 5).

**Phase 5 spec (built, first pass):** play the Weave. Numbers live in `src/data/weavePlay.ts`; the sim in `src/sim/weavePlay.ts`. A new campaign starts with a choice of side: House Varga or the Weave.

- **Map:** the same generator, with forest over more of the plains (the Weave held the land first). The four founding houses land as AI newcomers, each like a house in the house campaign: a hall, a generator, colonists and stores, and its full troops. The Vael clans live in the forest. The heart grows in the deepest hex of the largest forest.
- **Time:** one turn is a year (four seasons for the newcomers). The campaign runs 40 years.
- **Biomass** (kept in `credits`): each year, 1 for every forest hex joined to the heart through forest, 0.5 for every hex of a cut-off lobe, and 6 for each digesting stalk.
- **Spores** (kept in `influence`, at most 60): 1 a year, +2 per spore tower, +1 per Vael clan, +2 per absorbed house.
- **Growth:** growing into an open plains hex that touches the forest costs 20 biomass.
- **Organs**, grown on forest:
  - **Spore tower** (70): +2 spores. Each house with a holding within 3 hexes gains 3 Touched and 2 fear a year, from at most 3 towers. A tower also keeps a cut-off lobe loyal.
  - **Digesting stalks** (40): +6 biomass.
  - **Creature den** (80): +6 strength for overgrowing anything within 2 hexes, and +6 defence for the heart within 2. Houses that clear or burn forest within 2 hexes of a den lose 2 troops.
- **Lobes (succession):** forest cut off from the heart yields half. Each year, a cut-off lobe of 3+ hexes without a tower has a 25% chance to break away and follow its own will: it yields nothing and grows no organs. It rejoins when the forest reaches it again.
- **Against the newcomers:**
  - **Overgrow** a holding at the forest's edge (30 biomass): strength 3 plus dens, ×0.75–1.25 luck, against a quarter of the house's troops (all of them for a hall, at least 2). Taken, the holding becomes forest and the house gains 20 fear. A house with 60+ fear that loses its hall abandons the surface.
  - **Spore storm** (6 spores): the house loses 150 wealth and 15% of its troops; fear +15, Touched +10, trust −10.
  - **Send dreams** (4): trust +12, Touched +3. Trust fades by 3 a year.
  - **Pact** (10 spores, trust 60+): the house never cuts the forest again.
- **The newcomers' year:**
  - **Economy:** each house runs its colony for the year's four seasons with the house campaign's AI and rules; troops are paid from its treasury and recruited by aggression.
  - **Expansion:** the AI builds on open ground. A house that runs out of open land clears a forest hex at its edge (55% chance a year, 60 credits), unless bound by a pact, absorbed, trusting (40+), or the Stewards while trust is 0+. Runoff kills at most one forest hex per house a year.
  - **Burning and pollution:** the Militarists burn forest at their edge while trust is below 20, as does any house with 60+ fear and negative trust. Each mine and smelter has a 12% chance a year to kill a forest hex next to it.
  - **Touched:** colonists lose 2 Touched a year to filters and medicine; a house with a holding at the forest's edge gains 1. The Technocrats breathe half (filters). At 100 Touched the house is absorbed: it stops cutting, never marches, and brings spores.
  - **Marching on the heart:** from year 8, a house with 15+ troops and 50+ fear marches (the Militarists also march when their trust is below 10), with a year's warning. Its troops ×0.75–1.25 face the heart's defence: 8, +6 per den within 2, +2 per clan. A failed march loses half its troops and gains 20 fear.
- **Winning and losing:** every house fled, absorbed or bound by a pact answers the newcomers (the campaign goes on). Reaching year 40 without that means the Weave simply endured. If the heart burns, or the forest falls below 10% of where it began, the Weave dies.
- **Screens:** World (forest, organs, the heart, dimmed broken lobes), Newcomers (each house's Touched, fear, trust, and the actions against it), The Weave (body, income, lobes, heart defence, memory), and a yearly report. Topbar: biomass, spores, forest left, houses answered.
- **Balance check:** `tests/weaveBot.ts` plays 40 years on 12 maps. A Weave that does nothing must not win on more than 3; one that grows towers, digesters and dens, guards its heart, whispers and makes pacts must win on 6+ and lose on no more than 3. First pass: passive loses all 12; active wins 11, usually in years 18–31.
- **Saves:** version 13 adds broken lobes, the march warning and the yearly report.

**Phase 5, still to do:** the Weave's Touched as named characters (hands, voices, spies); whispering to Touched council members; grown creatures as visible units; root highways; native clans as a third side; events from the Weave's point of view, mirroring the house campaign's.

**What Phases 6 to 9 replace:** the credits goal (Phase 0) and its balance bot; the abstract rival houses with fixed holdings (Phase 3); the market's random "rest of the colony" (Phase 1); the single field army, sieges and holdings taken in war (Phase 3); the villages that wait to be acted on (Phase 4). The fixed starting family (Mara Varga and her children) and the fixed founding houses become random.

**Phase 6 plan: the houses play for real.** Numbers to be set while building; all start as guesses to tune.

- **Factions:** the game state holds a list of factions, each of a kind (house for now). A house has a treasury, colonists and mood, land, buildings, goods, units, a family and opinions; your house is one of them. Every action takes the faction acting. The four rival houses land at the same time as you, each at its own site, and start like you.
- **Random houses and families:** house names, colours, agendas, and every family member's name, age, traits, skills and marriages come from the map seed. The setup screen shows your house and its family, with a reroll.
- **The map:** about 48 × 32 hexes with the new terrain types, richness, a first few rare resources, surveying and fog of war; a list of planets with one in it.
- **Claims and outposts** as in The map and land.
- **The market** as in Trade and market: buy and sell orders with price limits, unit limits and stock levels; buying before production and selling after; price moved unit by unit, round-robin between factions; recovery toward a balance point from real production and consumption.
- **The AI:** each AI faction plans with the same actions and the same forecast the player sees, weighted by its agenda (the Industrialists favour mines and smelters, the Stewards spare the forest, and so on).
- **Open-ended:** the credits goal and its progress bar go; the campaign runs as long as the dynasty lives.
- **Meanwhile:** schemes, the council and wars keep working between the new factions in their current form until Phases 7 and 8. The Vael keep their current rules until Phase 7. The Weave campaign stays playable: its newcomers become the real rival houses, and their reactions to the Weave (fear, trust, the Touched, marching on the heart) become part of their AI.
- **Balance checks:** AI-only games over 100 seasons on 12 maps: no faction collapses below its starting colonists without a war, prices stay within sane bounds, land gets claimed. A bot playing your house with the AI's planner should keep pace with the rival houses.

**Phase 6 progress:**

- **Done: faction records (6.1).** Every faction has a record in `state.factions` (`src/sim/factions.ts`): treasury, colonists, mood, influence, pollution, capital, head and heir, army, market orders, its last report. `state.playerId` names the one played from the screen. Every building and road hex has an owner. The rival houses' halls and holdings are real buildings on hexes they own, and the house's hall is its capital. Networks, the season forecast, housing, stored goods and the economic actions (build, roads, upgrade, demolish, pause, market orders) take the acting faction, defaulting to the player. Behaviour is unchanged: the balance bot plays the same games as before. In the Weave campaign only the order of some random draws moved. Saves are version 14; older saves are discarded.
- **Done: rival houses run the real economy (6.2).** Each rival house lands like you: a hall for its ship, a generator, 8 colonists, 600 credits and 30 food, and half its agenda's troops (it recruits the rest as it grows past 12 buildings). Every season, before the colony works, the AI (`src/sim/ai.ts`, numbers in `src/data/ai.ts`) makes its moves with your actions: it fixes power, depots and food first, houses its colonists, then grows its agenda's lines of production (Industrialists and Technocrats alloy and machine parts, Stewards food then alloy, Militarists alloy). A line it can't place (no rock in reach) drops out, and food is always the fallback. It lays rail when its roads run full, builds a depot where goods are stranded, mechanizes buildings once it has 12 and credits to spare (buying parts if it doesn't make them), keeps back troop pay, and sells alloy, parts and surplus food. It reads only its own buildings, its stores, the map and prices. Then every house's season runs through the same code as yours (`src/sim/economy.ts`), and all their sales and purchases move prices. Neighbour bonuses count only your own buildings. (A temporary home-ground rule kept houses apart until claims replaced it in 6.3.) In the Weave campaign the newcomers run the same colonies, four seasons a Weave year, and keep their reactions to the Weave. First results: over 40 seasons the houses reach 16 to 65 colonists and 11 to 60 buildings; alloy settles around 22 to 34 credits instead of 40; a house boxed in by forest and the map edge stays small. The Weave balance holds: passive loses all 12 maps, active wins 10. Saves are version 15.
- **Done: land claims and outposts (6.3).** Every hex is someone's land or open (`src/sim/land.ts`, numbers in `src/data/land.ts`). Each house lands with the open hexes within 2 of its landing site, forest left out. A house builds only on its own land: building or laying a road on open land claims it in the same move, and the hex panel has a Claim button for land you want to hold before you build. A claim costs 5 credits plus 3 per hex of distance to your nearest centre, your capital or an **outpost** (120 credits, on plains, rock or ice: a claim office that prices nearby claims from itself). A claim must touch your land, can't take another house's land or a village (or land a protected village guards), and claiming the Weave's forest costs 3 Weave attitude. Land stays yours when you demolish what stood on it; the Weave's forest doesn't creep into claimed land. The rival houses claim the same way: their planner routes roads over its own land and open land it may claim, never through anyone else's, and counts the claims in its budget; once its land reaches 5 hexes from every centre, it builds an outpost at the far edge. On today's 20 × 14 map no house reaches that yet: outposts matter on the bigger map (6.4). The map draws each house's land tinted and outlined in its colour. In the Weave campaign the Weave can grow over a house's empty land and takes it back, a house that clears forest to build claims the cleared hex, and a house that flees gives up all its land. The Weave doesn't claim land: it holds a hex only while an organ stands on it. Claims made the balance bot's games a little harder: 5 of 12 maps reach the credits goal (was 6), average credits 4,750 (was 4,870); the check now asks for 5 until the goal goes in 6.6. A war still takes single holdings as before, until Phase 8. Saves are version 16.
- **Done, first part of 6.4: the big map and its terrain.** The planet is 48 × 32 hexes (`CONFIG.mapWidth`, `mapHeight`), and the map zooms out to show all of it, drawing only the hexes on screen and dropping terrain details when far out. Ten terrain types (`src/data/terrain.ts`, layout numbers in `src/data/map.ts`): ice and tundra at the cold poles, rock and highlands where the land rises, volcanic ground at hot spots, marsh in wet lowlands, dust flats where it is dry, plains elsewhere, craters scattered over it all, and the Weave's forest on plains. Where buildings go: generators and smelters on plains, highlands, dust flats, tundra or volcanic ground; fabricators, habitats and depots on plains, highlands, dust flats or tundra; hydroponics on plains, marsh or highlands; purifiers on ice, tundra or marsh; mines on rock, craters or volcanic ground; biolabs on plains or marsh; outposts anywhere but forest. How well they do there: generators make +1 power on highlands, +2 on dust flats and +4 on volcanic ground; hydroponics +1 food on marsh, −1 on highlands; purifiers −1 water on tundra and marsh; mines −1 ore on volcanic ground. Every house lands on the same kind of ground: its landing site's neighbours become plains, with rock and ice in reach, and houses are seated 10 or more hexes apart where the map allows. The AI learned three things on the bigger, rougher map: it buys food when its farms can't feed its colonists, adds a generator before anything that would go without power (dipping into troop pay if short), and builds a habitat once everyone is fed from farms or stores; short of hands, it mechanizes early. Over 40 seasons the houses now reach 30 to 75 colonists, and their alloy pushes the price down to 15 to 25 credits, so the naive balance bot rarely reaches the old credits goal: its check now guards against collapse (every colony keeps its colonists, ends richer than it began, and the average ends above 3,000 credits) until the AI-only checks of 6.7. The Weave campaign runs on the same map and its balance holds. A late turn takes 10 to 20 ms; a save is about 165 KB.
- **Done, second part of 6.4: richness, rare resources and surveying.** Ground is ordinary, rich or poor (smooth patches over the map; numbers in `src/data/deposits.ts`): mines, purifiers, hydroponics and extractors make 50% more on rich ground and 25% less on poor, after terrain. A few hexes hold a rare find: crystal on craters and rock, helium-3 on dust flats and ice, rare earths on volcanic ground and highlands (6 of each), and 5 wrecks of a lost expedition. Rare goods sell high (crystal 160, helium-3 130, rare earths 100) and will feed high-tier goods and rockets later. What lies under a hex is hidden until its holder surveys it: a survey costs 25 credits and reveals the hex and its neighbours, a house knows the ground it lands on, and building on a hex shows its ground too. On a surveyed rare deposit a house can build an **extractor** (200 credits, 2 crew, 3 power, upgradable) that makes 2 of the rare good a season; a wreck is salvaged once instead, for 40 credits, giving 250 credits, 3 machine parts and a line of its log in the chronicle. No landing site starts on poor ground or next to a rare find. The hex panel has a Ground section (richness and any find, or a Survey button, and Salvage for a wreck); the extractor shows only on a deposit you know of; the map marks surveyed rich ground with small amber ticks, poor ground with grey ones, and rare finds with a gem or a hull. The rival houses survey one hex a season near their land when they have credits to spare, prefer known rich ground for mines and farms (worth 2 hexes of road), build extractors on deposits they know and can reach, salvage wrecks, and sell what they extract. Saves are version 17.
- **Done: fog of war and the planets list (6.4 complete).** A house sees 3 hexes past its land and 5 from its capital and outposts (`LAND.sight`, `centreSight`; `src/sim/fog.ts`). Hexes it has seen stay explored: each house keeps one bit per hex, and the player also remembers what stood on other factions' hexes in sight, refreshed at both ends of each season. The map draws the world as the player knows it: hexes in sight as they are, explored hexes dimmed and as last seen, never-seen hexes dark with nothing known of them (no ground, no deposits, no villages); tapping one says how to see farther. Building, sounds and pulses out of sight go unnoticed. Surveying needs the hex in sight. The computer's houses play by the same rules: their planner routes roads and places buildings only on hexes they see, and they survey only what they see. The Weave, one network spread over the planet, sees everything, so the Weave campaign has no fog. At the start a house has explored about 6% of the planet; after ten years an AI house has explored about 10 to 15%. The game now holds a list of planets (`state.planets`) with one in it, named from the seed (`src/data/planets.ts`); the Factions tab lists it with how much of it you have explored. The map's tiles stay on the game state until Phase 9 moves them into their planet. Saves are version 18.
- **Done: the new market (6.5).** Every house trades on one market through its trade depots (`src/sim/market.ts`, numbers in `src/data/market.ts`). Each good can carry a buy order, a sell order or both: a buy order has a highest price, a most-per-season and a mark to fill the store to; a sell order has a lowest price, a most-per-season and a stock to keep. A sell side always asks more than the buy side pays, so the two never trade with each other. The season now runs: the player's purchase contracts arrive and buy orders are filled, before anyone works, so what you buy feeds this season's buildings (and the forecast and map warnings count it); every house works; supply contracts go out and sell orders are filled; leftovers are stored. Orders fill one unit at a time, the houses taking turns and a different house going first each season; each unit moves the price by 0.3 ÷ the good's depth (selling 10 alloy takes about 10% off), and an order stops at its price, its limit per season, its stock mark, its credits or its depots' room, which buying and selling share. Between seasons each price closes half the gap to its balance: the base price × ((depth + what the planet used) ÷ (depth + what it made))^0.8, kept between 0.2 and 5 times the base, where made and used are every house's production and consumption that season, plus machine parts spent on upgrades and the alloy and parts wars eat. The random wander is gone. The market tab edits both sides with steppers and says what each side should do this season (units and average price, or why nothing: no depot, price past the limit, store at its mark, no room); the report gives exact credits at the average price. The houses sell at no less than half a good's base price and buy at no more than 1.5 times it, so alloy, which they all make, settles near 20 credits, at their floor, instead of collapsing; they hold what they can't sell. Since rivals now sell on the same terms, the naive balance bot ends with less (average about 2,500 credits over 40 seasons): its guard asks for 2,000 until the AI-only checks of 6.7. Saves are version 19.
- **Done: random houses and families, the setup screen, open-ended play (6.6).** Every campaign draws its houses from the seed (`founders` in `src/sim/houses.ts`, from a stream of its own so the map doesn't change with them): your family name and four rival houses, each with a family name (from 40 in `src/data/houses.ts`), a banner colour and one of six agendas: Industrialists, Stewards, Technocrats and Militarists as before, plus Merchants (low taxes, open trade, peace; food and machine parts) and Traditionalists (no uploads or robot bodies; alloy and food). An agenda sets a house's law leanings, what it trades and builds around, and a range its aggression and cunning are drawn from. The houses live in the game state (`state.houseDefs`) rather than a fixed list, and everything that named them reads them from there. Your founding family is random too (`randomFamily` in `src/sim/dynasty.ts`, numbers in `DYNASTY.founding`): a head of 38 to 52 with two traits and one skill raised by 4, a spouse within six years, and two to four children of 3 to 17, no name repeated. Choosing to play a house opens a setup screen: your house, the head with portrait, traits and best skills, the rest of the family, and the other houses with their agendas; Reroll draws a new seed (house, family, rivals and planet), Begin goes to the intro. The credits goal and its bar are gone: the top bar shows your house and its share of council seats instead, and the intro says there is no last turn. The AI now also sells ore and water it makes beyond its own use (keeping two seasons' worth), which got houses with food-first agendas past a stall where they had no income; over ten years every drawn house now ends with 44 to 80 colonists. Tests that name the old houses and Mara's family build games with them (`classicGame` in `tests/helpers.ts`). Saves are version 20.
- **Done: AI-only balance checks (6.7; Phase 6 complete).** The balance test (`tests/balance.test.ts`) now hands every house to the AI, yours included, and plays 100 seasons (25 years) on 12 maps, each with its own drawn houses and families. It checks that every game runs the whole span; that no house that stayed out of war ever drops below its 8 starting colonists, and each ends with at least three times that; that every good's price stays between 0.15 and 5 times its base all game, and ore, alloy, food and water still fetch at least 0.3 times base at the end; that every house more than doubles its land and the houses hold over 15% of the planet; and that your house, played by the same planner, ends on average with at least three quarters of the rivals' colonists. Today: houses end with 41 to 404 colonists, none ever below 9; prices range from about 0.3 to 1.25 times base; the houses hold 26% to 49% of the planet; your house averages 188 colonists against the rivals' 155; no wars break out. The 12 games take about 20 seconds. The naive bot (`tests/bot.ts`) stays for the tests that use it. **Spread between houses (answered in 7.8):** the same planner ended some houses 5 to 6 times larger than others on the same map; with wars, courts and the Weave the median gap is now about 3 times.

**Phase 7 plan: diplomacy, the court and the living factions.** Numbers to be set while building; all start as guesses to tune. Wars stay abstract (sieges on real buildings, as in Phase 3) until Phase 8 puts units on the map.

- **Leaders make the faction (7.1):** every rival house gets a whole random family like yours (head, spouse, children, marriages), not just a head and an heir. Beliefs move from the house to its people: each character holds one of the agendas (Industrialists, Stewards and so on) as a belief, mostly taken from their parents, sometimes not. A house's agenda is its head's belief; its aggression comes from the head's traits and war skill, its scheming from the head's traits and the new **intrigue** skill. When a head dies, the house acts as the heir does, and the season report says so ("the new head of House Sato cares nothing for the council"). Other houses' opinion of you leans on how your head's belief matches theirs.
- **Leaving the federation, and wars between any factions (7.2):** wars become two-sided records between any two factions, so rival houses fight each other as well as you. A member must leave the federation before attacking a member (see Politics); leaving costs its seats, its council tax share and opinion with every member. Rare finds give the houses something to fight over: an aggressive head whose house is stronger, and who wants a rare deposit or the land next to it held by another house, leaves and declares war. Members may answer an attacked member's call to arms. A house that has left can ask to rejoin, decided by council vote. The AI-only games should then show some wars, some houses leaving, and bigger houses becoming targets.
- **The court (7.3):** named nobles and members of the colony's elite to hire as ministers, directors, governors, envoys and spies (see The court), with loyalty and ambitions of their own. Every house keeps one, and the AI hires and fires with the same actions.
- **Diplomacy (7.4):** gifts, trade deals, hiring out workers, alliances, protection and marriages as actions between any factions that can deal with each other, used by the AI as by you; envoys and spies make them work better.
- **The federation council (7.5):** the council rebuilt around the real houses: seats from their real wealth, land and influence; motions from what their heads believe; votes to readmit a house that left, to answer a call to arms, and on laws.
- **The Vael (7.6):** the native clans become one or more active factions drawn at random: leaders with families, traits and beliefs (reverent of the Weave, traders, wary, raiders), and a way of life of their own with goals they pursue each season. Like the houses, they act as their leaders do.
- **The Weave in the house campaign (7.7):** the Weave takes its turn as a full player with its own campaign's systems (organs, spores, whispers, communion), on the new map and fog of war.
- **Balance checks (7.8):** the AI-only games of 6.7, now with wars, leavers, the court and the Vael: no faction wiped out without a war it lost, wars happening on some maps but not all, the gap between the biggest and smallest house narrower than in 6.7, prices still sane.

**Phase 7 progress:**

- **Done: leaders make the faction (7.1).** Every rival house lands with a whole random family like yours: a head with two traits and a strong skill, a spouse, and two to four children. Its members are born, grow, are schooled at 16 (three points in one skill), marry into the colony's notable families (8% a season for each unmarried grown child of the blood) and die; when the head dies the heir by blood takes over (eldest child's line, then siblings' lines, then anyone of the blood), or a cousin if the line is empty. Every character holds a **belief**, one of the six agendas: a founding head holds the house's (yours one none of the rivals founded on), a spouse shares it 60% of the time, and children take the belief of the parent of the blood 70% of the time, the other parent's 20%, and one of their own otherwise. A house stands for its head's belief: its laws, the goods it trades and the lines of production its colony grows all follow it, so a new head can turn a house around, and the season report says so ("Mina Ferreira leads the house now: Mina is of the merchants, not the militarists, peaceable and scheming"). Its temper comes from its head too (`src/sim/temper.ts`, numbers in `TEMPER` in `src/data/houses.ts`): aggression is the belief's lean plus 0.015 per point of war skill plus the head's traits (ruthless +0.2, ambitious +0.15, paranoid +0.1, kind −0.15, content and cautious −0.1); cunning is the belief's lean plus 0.025 per point of the new **intrigue** skill plus traits (shrewd and paranoid +0.1, kind −0.1). Aggression sets the troops a house keeps and how readily it goes to war; cunning how readily it schemes and how hard it is to scheme against. Intrigue is the sixth skill: schemes other than gifts now use it, a child can be schooled by a spymaster, and shrewd and paranoid people have more of it. Beliefs sit together (shared), against each other (Industrialists and Stewards, Technocrats and Traditionalists, Militarists against Merchants and Stewards) or neither: when a house gets a new head, its opinion of you moves +8 for a shared belief and −10 for an opposed one, and the same when you get a new head. Rival houses are seated only where at least 30 of the 61 hexes within 4 are open and unforested, so none starts walled in by forest. The house card shows the head's belief and temper and the whole family; the setup screen shows each rival's head and temper; character cards show beliefs. Saves are version 21.
- **Done: leaving the federation, and wars between any factions (7.2).** Wars now have two sides, each led by the faction that declared or was attacked, with allies who joined (`src/sim/war.ts`); any house can fight any other, and the computer's houses fight each other as well as you. Members of the federation never fight each other: a house that wants war with a member leaves first (`src/sim/federation.ts`). Leaving costs its council seats, its share of the council's taxes and 20 opinion with every member; outside, it pays no trade tax, the federation's law of war doesn't bind it, and anyone may fight it. You can leave from the Factions tab, and ask to come back after 8 seasons at peace with every member, if most members think well of you (the computer's houses do the same when their heads aren't warlike; 7.5 turns this into a council vote). When an outsider attacks a member, the other members are called to arms: the computer's houses answer as their heads would (more likely when warlike, fond of the victim or angry with the attacker), and you get a card; answering adds 15 to the victim's opinion of you, staying out costs 10. Every army fights the same way: each season an army sent out fights a siege battle at the enemy building it marched on, against the owner's home guard behind walls (×1.25, ×1.5 at a hall); two victories take a building (three for a hall) with loot. An army at home may raid an enemy's nearby building and burn it. So houses at war with you now besiege your buildings as well as raiding them. A house that loses its seat moves it to another building; one that loses every building is gone; if you lose your last, the game is over. The computer chooses its wars by its head's temper and its reasons (`WAR.ai` in `src/data/war.ts`): a rare find on the other's land, hatred (opinion −40 or worse), a claim on you, or no room left to grow; it needs an army 1.3 times the target's home guard and at least 6 troops, and declares with a chance of 10% × its aggression × its number of reasons each season. At war it puts its best warrior in command, marches on the nearest enemy building it can beat (a rare find first) and raids when it stays home; it wants half again as many troops. Wars between the computer's houses end with tribute (a quarter of the loser's treasury) once one side's score reaches 50, or in white peace after 12 seasons if neither side is ahead; every peace brings an 8-season truce between the two sides. Opinions between houses are kept too (`src/sim/relations.ts`): they lean 15 with shared or opposed beliefs, drift back toward neutral by 1 a season, and fall with wars and leaving. Troops are now colonists for every house: the computer's houses recruit from their colonists (keeping 8 at work) and send them home when broke. In AI-only games over 100 seasons, about half the maps see one to three wars, usually short, started by warlike heads that have run out of room or found something to covet. The Factions tab gains a Federation panel; the Wars panel lists your wars with your allies and theirs, and the other wars on the planet. Saves are version 22.
- **Done: the court (7.3).** Every house keeps a court (`src/sim/court.ts`, numbers in `src/data/court.ts`). Six colony notables are always looking for a place: each has one strong skill, and they give up after 8 seasons and others come forward. Grown family members who don't lead the house or the army can serve too, unpaid. Posts: a **minister** for each of the six areas runs it on their own skill plus a third of the head's, if that is better than the head alone (capped at 20), so a weak heir with a strong court still holds the house together. Every skill-driven effect (build costs, market edge, upgrade costs, contract offers, influence, scheme odds) reads the house's skills with its ministers. A minister of war adds 1% army strength per point; a minister of intelligence catches more spies and foils more schemes against the house. A **director** runs one building: 2% more output per point of industry (at least one more unit) and one fewer crew. A **governor** runs an outpost: claims priced from it cost half per hex, and it brings influence (1 per 5 diplomacy). An **envoy** sits at another house's court: its opinion of you rises each season (1, plus 1 per 7 diplomacy, up to 60), and the envoy tells you on the house card whom they have cause to fight and what they think of everyone. A **spy** hides in another house: you see around its seat, your schemes against it gain a point per point of intrigue, and you learn its treasury and its own spies; each season the spy may be caught (8%, less with intrigue, more against a cunning house or a skilled minister of intelligence), costing 25 opinion and handing you a grievance. Notables ask 4 credits plus 1.5 per point of their best skill a season. Loyalty drifts toward 58 plus their traits (content and kind help, ambitious and greedy hurt), the head's manner (diplomacy, charisma, kindness; paranoia and ruthlessness hurt) and their pay against what they asked; an unpaid court loses heart fast. Below 25 they may walk out, and the ambitious and greedy ask for raises on a card. Courtiers lose their post when the building or outpost is lost or the house they were sent to is gone, and a family member who comes to lead gives up theirs. The computer's houses hire with the same rules: family first, notables when they can spare twelve seasons of wages and aren't at war, the ministries that matter to them (war for warlike heads, intelligence when spied on), envoys only from peaceable houses to those who dislike them, spies only under cunning heads; they let paid courtiers go when money runs short and lure away other houses' restless ministers with a third more pay. The Family tab gains a Court panel to appoint, move and dismiss; house cards list a house's court and your agents' reports. At war a house now keeps 60% of its people at work, however many troops it wants. Saves are version 23.
- **Done: diplomacy (7.4).** Houses deal with each other by the same rules, you included (`src/sim/diplomacy.ts`, numbers in `src/data/diplomacy.ts`). Offers: a **gift** (100 or 300 credits; opinion +1 per 10 credits, up to 30); a **trade agreement** (4 years, 12 credits a season to each house); **lent workers** (4 colonists for 8 seasons, the borrower paying 6 credits each a season, ending early if it can't pay); an **alliance** (each defends the other when attacked, and may call the other to its wars); **protection** (the protector, which must field 1.5 times the other's strength, defends it for 25 credits of tribute a season); and **marriage** between members of two houses, the spouse joining the house that asked. A house answers by its opinion of the one asking plus what the offer is worth to it: merchants like trade; a house short of crews wants workers and one with idle colonists lends them; alliances need real friendship (or a shared foe) and a peaceable head; protection appeals to a house that feels threatened; no house gives up its head or heir in marriage. Answers come at once, one offer to a house a season. An envoy at their court adds 15 and, like a spy, tells you exactly how they will answer; otherwise you only know whether an offer is likely, unlikely or hard to say. When a house is attacked, its allies and its protector join the defence (you get a card: keep faith, or break the pact), and an attacker's allies may join it; attacking a house you have a pact with breaks it, angers the victim by 40 and every other house by 10. Houses joined by a living married couple are **kin**: they warm by 1 a season, go to war with each other half as readily, and the computer weighs allies' armies before attacking. The computer's houses look for a deal a quarter of the seasons: trade with friends (up to two partners, three for merchants), alliances at opinion 35, protection when the strongest hostile house fields twice their strength, workers when short of crews or idle, gifts from peaceable houses to stronger hostile ones; and 40% of their children's matches are now made with friendly houses' families. They put offers to you on cards. The match proposals you receive now offer a real member of the proposing house when it has one to spare. Agreements are shown and can be ended on the house card. In AI-only games over 100 seasons, most maps see a few trade agreements, loans of workers and the odd protection pact or alliance, and wars still come on about half the maps. Saves are version 24.
- **Done: the federation council rebuilt (7.5).** Seats are counted the same for every member (`seats` in `src/sim/rivals.ts`): 1, plus one per 1,500 credits, one per 40 hexes of land, one per 15 influence and one per hall taken from another house, less one during a scandal; at most 8. Every house now earns influence each season as you do (a base, its diplomacy with its minister, halls taken and governors), and spends it: the computer's house with the most influence (at least 10) and a law its head's belief wants changed puts that motion to the spring session for 10 influence. Houses vote by their beliefs, leaning toward a proposer they like and against one they dislike. The council now also votes, seat by seat, on two questions (`src/sim/council.ts`): **letting a house that left back in** (each member votes by its opinion of the house; turned away, it must wait another 8 seasons of peace), which replaces the old head count, for you as for the computer's houses; and **going to war as one** when an outsider attacks a member (each member weighs its fondness for the victim against its dislike of the attacker, and its head's aggression; a truce with the attacker counts against): if it passes, every member joins the war, you included. When you sit on the council these come to you as cards with the houses' votes laid out; otherwise the members decide among themselves. Leaving the federation to attack a member now usually brings the whole federation down on the leaver. Saves are version 25.
- **Done: the Vael as active factions (7.6).** Two to four clans are drawn each campaign (`src/sim/clans.ts`, numbers in `CLANS` and `VAEL_WAYS` in `src/data/clans.ts`), each with a leader, a partner and children: Vael characters with names of their own, all Touched, of the clan's household. Every Vael holds a **way** as a belief, mostly taken from the parent of the blood: **reverent** (keepers of the Weave, moved twice as much by what is done to its forest), **traders** (deal with every friendly house), **wary** (slow to trust, twice as hard to drive out) and **raiders** (take what they want from weak neighbours). A clan lives as its leader believes, and fights as readily as its way, its leader's war skill and traits make it; when a leader dies the heir leads and the season report says so. Each season, besides what it thinks of you, a clan cools toward every house that builds near its village (doubly if reverent) and grows by one every 6 seasons up to 30. Trading clans sell biomass and medicine to up to two friendly computer-run houses. Raiders, and any clan that hates a house, raid a house with buildings within 6 hexes: if its home guard is at least 1.2 times the clan's warriors (30% of its people) the raid is driven off with a loss, otherwise the warriors carry off up to 15 food and goods from the nearest stores; either way the house thinks less of the clan (−20, or −10 if driven off). A computer-run house raided into hatred (−40), whose head is aggressive enough and whose army at home is 1.5 times the clan's warriors (times its way's defence), drives the clan out: the village and its forest are gone and every other clan turns against that house. Driving a clan out yourself now takes troops in proportion to its warriors and way. The clan cards show the leader's way, its temper, its family and which houses it likes or hates. Houses that care for the natives (stewards) and those that want their land (industrialists) are now found by their heads' beliefs, not by name. Played by the computer, your own house now schools and marries its children as the other houses do, so its line no longer dies out for want of matches. Saves are version 26.
- **Done: the Weave as a player in the house campaign (7.7).** The Weave now takes a turn of its own each spring (`src/sim/weaveAI.ts`, numbers in `WEAVE_AI` in `src/data/weave.ts`), with its campaign's tools. It earns **biomass** (a quarter per forest hex a year, plus 6 per digesting stalk) and **spores** (1, plus 2 per spore tower and 1 per Vael clan, up to 40). It keeps a **regard for every house**: yours is its attitude toward you, as before; the others' sink each season with their pollution and their buildings at the forest's edge and calm when left alone. A season's harm from each source is now capped (2 from pollution, 1.5 from edge buildings), for every house alike, yours included. With what it earns it grows **organs** on its forest: spore towers where they reach the most holdings, digesting stalks deep in the forest, up to 2 at first and one more every 2 years to 10. It grows forest into open land away from every house, one hex a year. Toward the houses: it sends a **spore storm** each year on the house it hates most (−25 or worse; a quarter of its credits up to 150, 15% of its troops, and for you +12 spore exposure), and a second when it has spores to spare. Below −50 its creatures **overgrow** a work of that house at the forest's edge: an outlying one (touching at most one other building or road of the house, so no network is cut in two), the most automated first, never a seat nor what keeps the house's people alive (habitats, hydroponics, purifiers, generators): it grows a den beside it first if it has none near, then sends its creatures (3, plus 6 per den within 2 hexes) against a quarter of the house's troops; a work taken becomes forest. It **whispers** to the two houses it likes best (+25): a gift of 40 credits and Touched colonists for a computer-run house, and for you a dream that says how it feels about the other houses. Spore towers within 3 hexes make a house's colonists Touched, and yours breathe them (+0.5 exposure a season per tower, up to three); a house's Touched bring it closer each season, as yours do. A house it loves (+50) whose head is a steward, or whose colonists are Touched, swears a **pact** for 4 years: it never cuts the forest and the Weave feeds it 60 credits a year. It **calls you to communion** when it is warm and you have no pact, or angry and you have buildings at its edge, if a Touched member of your family can hear it. The computer's houses answer as their heads would: out of land, a house that is not a steward and not under a pact cuts the forest at its edge to build (more readily the more aggressive its head), and a warlike house the Weave hates burns it; peaceable heads and stewards make offerings instead (100 credits for +10). Cutting next to a den costs troops, and the Vael near the cut turn against the house. Organs show on the map in teal where you can see them; tapping one shows what it does and lets you cut or burn it, which the Weave feels twice over. The Weave panel tells what it does each year, the organs you have seen, its pacts and, through the Touched, how it regards the other houses. Saves are version 27.
- **Done: Phase 7 balance checks (7.8; Phase 7 complete).** The AI-only balance test (`tests/balance.test.ts`, 12 maps, 100 seasons, every house played by the computer) now runs with wars, leavers, courts, diplomacy, the Vael and the Weave, and adds two guard rails: wars break out on at least 2 maps and spare at least 2, and no house is gone without a war; the median gap between the biggest and smallest house on a map stays under 4.5 times, and under 6.5 times on any map without war. To make the computer readier to fight, a house now declares with a 15% chance a season per reason at full aggression (was 10%) and needs an army 1.2 times the defence (was 1.3). Today: 16 wars on 6 of the 12 maps, most of them a house leaving the federation and fighting the rest, some between two houses alone; the median gap is 3.1 times (5 to 6 times in 6.7), at most 4.9 on maps without war and up to 9 where a house lost its wars; no house ever drops below 9 colonists and none is wiped out; prices range from about 0.24 to 1.3 times base. The Weave ends each game warm to some houses (pacts with stewards and the Touched) and at war with the polluters. Played by the computer, your own house neither resolves its cards nor tends the Weave, so the Weave turns hard against it; a real player has communion, offerings and pacts. The 12 games take about 40 seconds.

**Open question, orbital port:** the Trade section has an orbital port shipping goods "to the homeworld", but the backstory says the expedition lost contact with its home galaxy. Options: drop the port, make it trade with the orbiting expedition ships instead, or keep it for the orbital visitors who arrive mid-campaign. Not built until decided.

**Working with Claude Code:**

- Give Claude Code this document at the start; save it in the project as `DESIGN.md` and keep it up to date.
- Ask for one feature at a time, small enough to test in one sitting.
- Ask for tests on simulation rules (prices, production, inheritance), so later changes don't silently break them.
- Keep balance numbers in data files so you can tweak them on a laptop without new code.
- Use git and commit after every working step, so any experiment can be undone.
- Write down playtest notes while traveling, then turn them into tasks for the next session.

## Open questions

- [x] Names: the fungus is called the Weave.
- [ ] Title: keep "Inheritors"?
- [ ] Map size for the full game: how many regions and hexes keep turns fast on a phone? Starting point: about 48 × 32 per planet.
- [ ] Roads: may they cross unclaimed land, or another faction's land with its permission? For now (6.3) a road needs your land, like a building, and claims the hex it is laid on.
- [ ] Space trade: one market per planet with ships between them, or one market for the whole region?
- [x] The Weave as a full player in the house campaign: answered in 7.7 (a yearly turn with organs, forest, storms, overgrowth, whispers, pacts and communion, and a regard for every house).
- [x] The Vael: their goals, way of life and systems as an active faction: answered in 7.6 (four ways of life, raids, trade, families). Decided: like the houses, they are drawn at random each campaign, and their leaders' traits and beliefs set how they behave.
- [ ] Milestones: whether to add long-term goals to the open-ended game, and which.
- [ ] What does the Weave ultimately want, and how many endings does the mystery have? Current idea: it simply wants to spread, so it needs forests and clean water. Built for now: three endings (covenant, last fire, green dream), with what it asks depending on its memory of your house.
- [ ] Natives: what do they look like, how do they live, and what is their relationship with the Weave? Working answer in the game: the Vael, tall and slow, with lichen-patterned skin and spore-lit eyes, living in villages grown from living stalks, all of them Touched and reverent of the Weave. Replace freely.

Decided:

- Backstory: the player's faction warped to this region to conquer new territory but lost contact with its home galaxy.
- Map: procedurally generated each campaign, like Civilization.
- Rival houses at start: 4.
- Natives: Stellaris-style, you can be benevolent or brutal.
- Robot-bodied ancestors can marry and have heirs; laws can regulate robotics, reduce the rights of AIs or ban them.
- Sound effects in version 1, music later.
- Every faction is an active player with its own goals, personality and systems; factions can differ completely (like the Weave), but none is a passive prop. Factions of the same kind play the same system for real. The AI doesn't cheat.
- Combat: Civilization 6 style, one military unit per hex. Land changes hands only through peace terms both sides accept; during a war you can raze.
- Land must be claimed before building; the price grows with distance from your capital or an outpost; claims must touch your land; forest can be claimed and angers the Weave.
- The founding houses form a democratic federation: all allied, and any house can win council seats. Other factions may have other political systems.
- Federation and war: the federation is a democratic alliance, so its members can't fight each other; a house must leave it before going to war with a member.
- Factions are drawn at random (family, beliefs, behaviour), and a faction behaves as the characters leading it do: aggression, scheming and agenda belong to its leaders, not to the faction.
- Market: orders only (buy with a maximum price, sell with a minimum price, each with a most-per-season and a stock level to keep or reach), filled for every faction at once, unit by unit; buying before production.
- Houses and families are random each campaign.
- Open-ended play like Crusader Kings; no win condition for now.
- Rockets come early; other planets work like this one, with their own factions.
- Old saves needn't keep working until release.
- The Weave campaign stays playable through the redesign.
- A court of nobles and elite, hired for jobs (minister, director, governor, commander, envoy, spy); every house has one.
