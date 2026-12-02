# STORMGLASS: the signature hook — v0.3 (decided)

> Status: **decided 2026-12-02: Andrew chose option A, crew work** (DESIGN.md §7, decision 9; rules in DESIGN.md §4.2 pillar 5). The rest of this document is kept as the record of the options and the reasoning. Question asked: what makes this game different from the popular shooters? This document assesses what is already distinctive, proposes four hooks and recommends one. Nothing here is built. Costs are rough person-month estimates for a small team and are starting values. Where this conflicts with DESIGN.md, CAMPAIGN.md or a map doc, they win. v0.2 applies an independent Fable review of v0.1 (§6).

---

## 1. Where the popular shooters stand

Each successful shooter owns one idea that a player can say in a sentence.

| Game | The sentence | What it leaves open |
|---|---|---|
| Call of Duty | Fast kills, streaks, a new game every year | Maps are mostly fixed stages (some doors and one-off map events) |
| Battlefield 6 | Huge battles, vehicles, buildings that break | Destruction is free-form; it dropped Battlefield 4's "Levolution" map events |
| Counter-Strike 2 | Pure aim plus a money economy between rounds | The map never changes |
| Valorant | Counter-Strike plus hero abilities | Unrealistic by design |
| FragPunk | Teams pick rule-bending cards before each round | Arcade tone; the cards are abstract rule changes |
| Rainbow Six Siege | Operators, gadgets, walls you breach and reinforce | A large operator roster; the map is changed with gadgets and explosives |
| Apex Legends | Hero battle royale with fast movement | Unrealistic by design |
| Escape from Tarkov, Arc Raiders, Marathon | Extraction: bring loot out or lose it | Long sessions, gear loss; crowded since 2025 |
| The Finals | Game-show destruction with random events | Events are random, tone is arcade |
| Hunt: Showdown | Sound is everything | Slow, niche |
| Squad, Hell Let Loose, Arma Reforger | Milsim scale and ballistics | Very large teams, long matches, steep to learn |

Three market notes from 2025–2026 coverage:

- Critics describe modern shooters as blurring together around battle royale, hero abilities and live service (ComicBook.com, January 2026).
- Paid, complete shooters did well in 2025 (Battlefield 6, Arc Raiders, and the third-person Helldivers 2 from 2024), and players pushed back on loud cosmetics; Battlefield 6 promised grounded skins (PC Gamer, December 2025). Our premium model and grounded tone are with that trend.
- Battlefield 6 removed Levolution. Those events (some triggered by players, such as bringing down a tower) were described as largely undirected and as killing players by accident, and its developers wanted map change to serve a gameplay purpose (PC Gamer, 2025). Our Shifts are designed for that gap.

Sources: [PC Gamer, "Welcome to the FPS vibe shift"](https://www.pcgamer.com/games/fps/welcome-to-the-fps-vibe-shift); [PC Gamer via Yahoo, on Battlefield 6 and Levolution](https://tech.yahoo.com/gaming/articles/battlefield-6-done-away-levolution-162706922.html); [ComicBook.com, "5 New Shooters In 2026 That Could Reshape The Genre"](https://comicbook.com/gaming/list/5-new-shooters-in-2026-that-could-reshape-the-genre). The table is our own summary from general knowledge of these games, not taken from those articles.

**An honest caveat.** After thirty years of shooters, no single mechanic is without an ancestor, and every option below names its nearest one. A game becomes distinct by committing to one idea everywhere: in every map, every mode, the campaign and the trailer.

## 2. What STORMGLASS already has

| Feature | Distinctive? | Why |
|---|---|---|
| **Shifts** (DESIGN.md §4.2) | **Partly.** The closest thing to a hook we have. | Map-changing events exist elsewhere (Battlefield 4, The Finals), as spectacle or chance. Ours are scheduled, announced and identical every match, so they are strategy. No popular competitive shooter builds every map around that. |
| The Hollow Peak bridge cut (HOLLOWPEAK.md §6.3) | A seed | One map already lets a player change the map by hand: a 3-second job at a winch, once per round, with rules that stop it being an opening reflex. It is the only such action in the game. |
| Same game on PC, Mac, Linux, Steam Deck, iPhone, iPad, Apple TV | A reach advantage, not a hook | Players don't choose a shooter because it also runs on Apple TV. |
| Premium, no pay-to-win, grounded cosmetics | With the 2025 trend | Good positioning that others share. |
| Story campaign at launch | Uncommon among competitive shooters | A reason to buy, not a reason the multiplayer feels different. |
| Setting: weather towers, tower crews | Original | A setting is not a mechanic. |
| Gunplay, modes, kits, movement | Deliberately familiar | Groundstrike is a plant-the-objective mode; the kits resemble other games' gadgets. |

**The gap:** with one exception, the Shift is something that *happens to* players. A player describing the game today would say "a tactical shooter where the map changes partway through", which sounds like a feature. The players are supposed to be maintenance engineers who know these sites better than anyone, and nothing in play lets them act like it. The hook should give the player a verb.

## 3. The options

### A. Crew work: run the site's machinery by hand (chosen)

**The sentence:** "Every map is a machine. The tower runs it on a schedule; your crew runs it by hand."

**How it plays.** The tower's Shift stays exactly as designed: scheduled, fixed, out of anyone's control. On top of it, every map gets one or two **crew stations**: real pieces of the site's machinery that any player can operate with their hands, in first person, with their weapon lowered.

No station is designed yet except one. The kinds of machinery these sites would have:

| Kind of station | What a player does | Status |
|---|---|---|
| The Hollow Peak bridge winch | Drops the rope bridge (3 s at the winch; once per round in Groundstrike, re-rigged on a timer in Relay) | Already designed (HOLLOWPEAK.md §6.3) |
| A hand-cranked door or gate | Opens or shuts one secondary route until someone cranks it back | Idea |
| A manual lift, hoist or gangway | Raises or lowers one way up | Idea |
| A hand car-mover or winch | Shifts one piece of heavy cover a few metres | Idea |

Which station suits which map is a design job per map (§5). Two constraints are already clear from the map docs: a station must not touch anything the tower's Shift moves, and it must not change light or mist, because those are server-enforced visibility rules (the 25 m darkness rule on Lanternfall, the mist slab on Glasshouse).

In a Skirmish match it might go like this: your team is being flanked through a side gate. One of you runs to its crank and winds it shut. That takes four seconds, is loud enough to hear across the hall, and leaves that player with no weapon up. The enemy hears it and has to choose: rush the crank before the gate closes, or take the long way round.

**Rules that keep it fair and realistic.**
- Stations are fixed parts of the map, the same every match, mirrored or equally reachable for both teams, and shown on the map screen.
- Operating one takes seconds, makes a distinct sound, and lowers the weapon. Starting values: 3–5 s, as with the bridge cut's 3 s.
- Each station is either reversible by anyone or limited (once per round in round modes, a reset timer in respawn modes), never random, and server-authoritative (as the bridge cut already is).
- No station is a weapon: the only harm one can do is a hazard the victim can see and hear coming, such as being on the Hollow Peak bridge when it drops. None reproduces or re-routes the tower's Shift. The tower stays beyond anyone's control, which is the premise of the campaign (CAMPAIGN.md §3).
- No abilities, no operators, no gadget needed: any player can do any job.

**Nearest ancestors.** Rainbow Six Siege (players reshape the map, but with gadgets and explosives on destructible walls); Battlefield 4 (player-operated gates, shutters and bollards on many maps, plus its large triggered events); Escape from Tarkov (power switches thrown by hand); switch-operated doors in Valorant, Counter-Strike and some Call of Duty maps. So operable map parts are not new. What none of them does is make it the game's identity: a designed, balanced station on every map, paired with a scheduled map change, in a setting and campaign about the people who run this machinery. Uniqueness: medium as a mechanic, higher as an identity.

**Why it fits.** It is diegetic and physical, which suits the super-realistic goal: hands on a crank, not a menu. It works in every mode, including Skirmish and Free-for-all. It needs no change to the story; the campaign can use the same stations, and its rule that campaign maps match multiplayer maps (CAMPAIGN.md principle 4) holds because the stations are part of the maps. The bridge cut shows the map docs can already specify one safely.

**Cost.** About 8–14 person-months: the station system (interaction, prediction, replication, sound), first-person animations, bot and campaign-enemy behaviour, a prop and audio for each station, and one or two stations designed per map. Each station changes routes, so each map doc needs its route times and sightline checks re-run for the new states. Hollow Peak is already done.

**Risks.**
- Every station is a balance question on a map whose layout was verified without it. Mitigation: start with one station per map, add them in map-build order (Tidewall first), and gate each on telemetry: the 45–55% attack win-rate target on the Groundstrike maps, and an equivalent per-station measure to be set for the respawn-only maps.
- It can be read as "Siege-lite". Mitigation: no operators and no destruction; the pitch is machinery and the Shift together.
- More states multiply the lighting and visibility-parity work (DESIGN.md §3.4). Mitigation: stations move doors, lifts and cover, never light or mist.
- Griefing in casual play (a teammate shutting your door). Mitigation: reversible stations and short lockouts.

**Can be proven early.** Skirmish on Tidewall is the M1 vertical slice, so one Tidewall station can be playtested there in a respawn mode before any other map commits to one. Proof in Groundstrike comes later, when that mode arrives (M3) and ranked follows (M4).

### B. Tower Orders: teams choose the map state

**The sentence:** "In Counter-Strike you manage money between rounds. In Stormglass you manage the map."

**How it plays.** In ranked Groundstrike each team gets a small number of orders per half. Before a round, a team can spend one to choose the map state for that round instead of the published schedule.

**Nearest ancestor.** FragPunk, where teams pick round-altering cards before each round.

**Cost.** About 5–8 person-months, mostly rules, UI and balance. No new geometry.

**Risks.**
- **It contradicts the story.** The campaign rests on towers being frozen to their last orders, and ends with every Shift still on schedule (CAMPAIGN.md §3). Crews ordering towers about in multiplayer undoes that.
- It reaches only ranked Groundstrike, which runs on four of the eight maps (Tidewall, Glasshouse, Hollow Peak, Undertow). Skirmish, Relay, Core Rush and Free-for-all players would never see the hook.
- It breaks the fairness the schedules were built for: today each team attacks the same number of rounds in each state, and orders would let each team pick its best state. Two orders that cancel each other is a guessing game.
- A menu choice between rounds is abstract in a game aiming for realism.

### C. Weather you can read: real weather as a tactical system

**The sentence:** "A competitive shooter where the weather is part of your aim."

**How it plays.** Each map state has fixed, published weather set by its tower: wind, rain, fog, temperature. Bullets drop and drift, sound carries downwind, rain masks footsteps. Nothing is random; windsocks and flags show the conditions and the Shift changes them.

**Nearest ancestors.** Arma, Sniper Elite and Escape from Tarkov model ballistics; Hunt: Showdown is built on sound.

**Cost.** About 6–10 person-months. Shots are currently instant rays with server rewind (NETCODE.md); this needs a projectile model with lag compensation, a sound propagation model, and extra work for the parity gates on every device tier.

**Risks.**
- Our maps are too small for it. The longest sightlines in the map docs are a few tens of metres (Saltreach's are tuned to 53 m), where realistic wind moves a bullet by millimetres. Honest physics would not matter, and exaggerated physics breaks the realism it was meant to serve.
- Sound-based play is unfair between headphones and phone or TV speakers, which works against "one game everywhere".

### D. Rope work: place, climb and cut lines

**The sentence:** "A shooter where you rig your own routes."

**How it plays.** Tower crews are climbers. Every player carries one line: fix an anchor, rappel or ascend, and leave the rope for anyone, friend or enemy, to use or cut.

**Nearest ancestors.** Apex Legends' Pathfinder and The Finals both let players place ziplines; Siege has rappelling. Uniqueness: medium.

**Cost.** About 8–14 person-months: animation, movement prediction on ropes, touch controls, and re-checking every sightline and route in all eight map docs, because players could reach places the layouts assume they can't.

**Risks.** It undoes the layout verification on all eight maps, is hard to make feel good on touch, and is the option most likely to delay launch.

### Considered and set aside

- **Live core:** the storm core as a battery that powers doors and lifts when plugged in. A good idea, but it only exists in the core modes. It fits best as a later extension of option A (a station that needs a core).
- **A persistent faction war over the Array**, where weekly results change which tower state is live. It depends on a large, steady population.
- **Extraction, battle royale, hero abilities.** Crowded, and each would replace the game already designed.

## 4. Comparison and recommendation

| | A. Crew work | B. Tower Orders | C. Weather | D. Rope work |
|---|---|---|---|---|
| Unique among popular shooters | Medium as a mechanic, higher as an identity | Medium | Medium | Medium |
| Fits the realistic tone | Strong | Weak (a menu) | Strong on paper | Yes |
| Visible in every mode and map | Yes | Ranked Groundstrike, 4 maps | Yes, but barely felt | Yes |
| Fits the story | Yes | Contradicts it | Yes | Yes |
| Effect on verified maps | Re-check per station | None | None | Re-check everything |
| Cost (person-months) | 8–14 | 5–8 | 6–10 | 8–14 |
| Risk to launch | Medium (can be scaled back map by map) | Low-medium | Medium | High |

**Recommendation: A, crew work.** It is the only option that every player meets in every mode, that the realistic tone makes better rather than worse, and that agrees with the story. It pairs with the Shift into one identity: the tower runs the map on a schedule, and the crews run it by hand. It already exists in one place (the bridge cut), can be proven with a single Tidewall station in the M1 slice, and can be cut back to a few maps if it does not earn its place. It is not the cheapest option: B costs less, but B is the one that contradicts the story and most players would never see.

## 5. Next steps (A was chosen)

1. Done in v0.3: the decision is recorded in DESIGN.md §7 and crew work is pillar 5 in §4.2, with the starting rules.
2. Still to write: lockouts, what bots and campaign enemies do with stations, touch and controller handling.
3. Design the first station on Tidewall in its map doc, re-run its route and sightline checks, and coordinate with the Tidewall realism pass (PR #21) so the two do not collide.
4. Playtest it in the M1 Skirmish slice, then add one station to each remaining map in art-priority order.

## 6. Review record

Fable reviewed v0.1, which recommended Tower Orders. The review found that Tower Orders contradicts the campaign's premise, reaches only four maps, breaks the side-swap fairness of the round schedules and has close prior art in FragPunk; that v0.1 wrongly claimed it could be tested in M1 (M1 has Skirmish only) and overstated the uniqueness of rope work and weather; and it proposed generalising the Hollow Peak bridge cut instead. v0.2 adopts that as option A and keeps Tower Orders as option B with those problems stated. A second Fable review of v0.2 found that the example stations contradicted the map docs (Cinder Yard's single haul line, Glasshouse's mist model, Tidewall having no flank door) and broke the option's own rules; that the bridge cut can kill; that more games have operable map parts than v0.2 admitted; and that the cost was light. v0.2 as merged replaces the examples with kinds of station, adds the two constraints, corrects the rules and raises the estimate to 8–14.
