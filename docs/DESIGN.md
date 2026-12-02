# STORMGLASS — Design Document v0.5

> Working title (trademark search pending). Status: **direction approved 2026-11-30** (decisions in §7). Nothing here is built yet. §2 is kept as the record of why Unreal Engine 5 was chosen; where any section conflicts with §7, §7 wins. v0.3 applied an independent technical review. v0.4 adds the story campaign (§4.5, decision 8, 2026-12-02). v0.5 adds crew work as the game's signature hook (§4.2 pillar 5, decision 9, 2026-12-02).

---

## 1. Goals and hard requirements

| Requirement | What it means for us |
|---|---|
| Native on macOS, Windows, Linux/SteamOS | Real native binaries per OS: **Metal** on Apple, **Vulkan** on Linux/SteamOS, **D3D12** on Windows. No Proton/Wine/translation layers required. |
| iOS, iPadOS, tvOS | Same game, same servers, scaled content tier, touch + controller input. |
| arm64 and x64 | macOS universal; Windows x64 (arm64 later); Linux x64 client, Linux x64 + arm64 server (arm64 client later); Apple mobile arm64. |
| AAA-style | Modern rendering, high-quality animation and audio, polished netcode, real progression and live-ops backend. |
| Cross-platform multiplayer | One account system, one set of dedicated servers, fair matchmaking across input types. |
| Maximum shared code | One gameplay codebase; platform code isolated in thin, replaceable layers. |
| Original IP | Setting, characters, weapons, maps and art are all new. No recreations of existing games. |

---

## 2. Engine choice (record)

| | **Unreal Engine 5** | **Godot 4** | **Bevy (Rust)** | **Custom C++/Rust engine** | Unity 6 (for reference) |
|---|---|---|---|---|---|
| macOS (Metal, Apple Silicon native) | ✅ Mature, universal binaries | ✅ Native Metal since 4.4 (Apple Silicon) | ✅ via wgpu | ✅ if we write it | ✅ |
| Linux / SteamOS (Vulkan) | ✅ Native Vulkan runtime | ✅ Best-in-class Linux support | ✅ | ✅ | ✅ |
| Windows | ✅ D3D12 / Vulkan | ✅ | ✅ | ✅ | ✅ |
| iOS / iPadOS | ✅ | ✅ | ⚠️ Works, little tooling | ⚠️ Our job | ✅ |
| **tvOS** | ✅ Supported target (source build, mobile renderer) | ❌ Not official | ⚠️ Rust target exists, no engine support | ⚠️ Our job | ✅ |
| AAA rendering | ✅ Lumen, Nanite, TSR, MetalFX/FSR (DLSS on Windows) | ⚠️ Good, not AAA-tier | ⚠️ Early | ❌ Years of work | ⚠️ Good |
| Built-in FPS netcode | ✅ Replication, dedicated servers, movement prediction | ⚠️ Basic sync, no prediction or lag comp | ❌ Community crates | ❌ Write it all | ⚠️ NGO / Netcode for Entities |
| Editor & content pipeline | ✅ Industry standard, Fab marketplace | ✅ Lightweight, text scenes | ❌ No editor | ❌ Build one | ✅ |
| Source access | ✅ Full C++ source | ✅ MIT | ✅ MIT/Apache | ✅ | ⚠️ Paid |
| Cost | 5% royalty (see below) | Free | Free | Free (but engineering-years) | Per-seat licensing |

### Decision: Unreal Engine 5 (C++-first), with our own backend services

**Why:** it is the only option that covers every target, including tvOS, natively today; "AAA-style" is mostly a content and tooling problem that UE5 solves; its authoritative-server networking is the right base for a competitive shooter; full source lets us fix platform bugs ourselves.

**Costs and risks we accept:**
- **Royalty:** 5% of lifetime gross revenue above US$1M per title, calculated before store fees. The reduced 3.5% rate requires a simultaneous Epic Games Store launch, which §7 rules out at launch.
- **Source engine required** (see §3.0). Large engine, large binary assets: Git LFS, a C++-first rule (Blueprints only for content wiring) and data-driven gameplay.
- **Mobile content tier:** we do not use Nanite or Lumen on mobile tiers (UE's support there is experimental), so every map needs a second lighting path (§3.4).
- A capable workstation (the Mac Studio) runs the editor; self-hosted CI builds and tests.

Runner-up was Godot 4 (free, open, text assets) at the cost of tvOS and AAA fidelity. A custom engine or Bevy were rejected as multi-year detours.

---

## 3. Architecture

### 3.0 Engine baseline

- **Engine version:** pinned to one UE 5.x release, chosen at M0 (latest stable at that date) and recorded in `docs/ENGINE.md` with the exact tag/commit. Upgrades are deliberate, at most one per milestone.
- **Source build, not Launcher build.** The Server and Client targets, Linux arm64 and tvOS need a source-built engine. We keep a private fork of Epic's engine repo and produce an Installed Build (with server and client support, for Win64/Mac/Linux hosts) that CI and workstations download from private storage. The Launcher build is fine for early editor work.
- **Licensing:** engine source and binaries never go into a public repo, public container image or public CI cache.
- **Targets:** `StormglassEditor`, `Stormglass` (Game: client plus local server code, needed for on-device bots), `StormglassClient`, `StormglassServer` (`TargetType.Server`).

### 3.1 Layered code structure

```
┌─────────────────────────────────────────────────────────────┐
│  Content (maps, art, audio, data tables)    — shared 100%   │
├─────────────────────────────────────────────────────────────┤
│  Game modules (C++)                          — shared 100%  │
│   SGCore      types, math, data schemas, fixed-tick helpers  │
│   SGGameplay  weapons, movement, kits, modes                 │
│   SGNet       prediction, lag comp, replication policies     │
│   SGUI        HUD/menus (UMG/CommonUI), client only          │
│   SGAudio     game audio (docs/AUDIO.md), client only        │
│   SGOnline    platform-agnostic online interface             │
├─────────────────────────────────────────────────────────────┤
│  Platform layer (thin, per-store modules)    — ~5% of code  │
│   Steam (desktop) / Apple App Store (iOS, iPadOS, tvOS)      │
│   Achievements, overlays, entitlements, sign-in              │
│   Input glyphs, touch controls (iOS), focus nav (tvOS)       │
├─────────────────────────────────────────────────────────────┤
│  Unreal Engine 5 (RHI: Metal │ Vulkan │ D3D12)               │
└─────────────────────────────────────────────────────────────┘
```

Rules:
- Gameplay code never includes a platform header. Platform features go through `ISGPlatformServices` in `SGOnline`; each store implementation is its own module, limited to its platforms, and registers itself at startup.
- Dependencies point downward only: `SGUI, SGAudio → SGGameplay → SGNet/SGOnline → SGCore`. Gameplay never depends on UI, so the server never pulls in client code.
- The dedicated server is a separate `TargetType.Server` target (`StormglassServer`) built from the same gameplay code without rendering. Clients predict with the same code the server runs; divergence (including x64/arm64 floating-point differences) is corrected by reconciliation, not assumed away.
- All tunable gameplay values live in data assets with JSON mirrors so they can be reviewed in diffs. Pushing tuning to live servers requires a reviewed change, never an ad-hoc edit.

### 3.2 Build targets

| Platform | Arch | Graphics | Notes |
|---|---|---|---|
| Windows 10/11 | x64 (arm64 later) | D3D12 SM6 | Steam |
| macOS 14+ | **Universal** (arm64 + x64) | Metal (SM6 on Apple Silicon, SM5 on Intel) | Steam; signed, notarised, hardened runtime; MetalFX upscaling. Intel Macs run the Handheld renderer and are reviewed at beta (Apple is ending Intel macOS support). |
| Linux / SteamOS | x64 client; x64 + arm64 server | Vulkan | Native Steam build, Steam Deck Verified target. arm64 client after launch. |
| iOS / iPadOS 17+ | arm64 | Metal | Minimum A15 (iPhone 13 / iPad mini 6) and M1 iPads; 120 fps on A17 Pro+/M-series. Touch + Game Controller framework controllers (Xbox, DualSense, MFi). Opted out of "iPhone and iPad apps on Mac" and visionOS. |
| tvOS 17+ | arm64 | Metal | Apple TV 4K 2nd gen (A12, 3 GB) minimum, 3rd gen (A15) recommended. Older Apple TVs excluded by device capability, or blocked at launch with a message (to verify). Controller required. A12 memory headroom is an M1 on-device gate. |
| Dedicated server | Linux **x64 (baseline)**; arm64 once EOS/EAC/Steam server libraries are confirmed | none | arm64 instances are expected to be cheaper per match; measured in M1 |

**Build hosts:** Apple targets build on macOS (the Mac Studio, or macOS CI runners). Linux targets (client and server, x64 and arm64) build on a Linux x64 host (the Ubuntu iMac or CI) or cross-compile from Windows; UE cannot build Linux targets from macOS or on arm64 hosts. Arm64 Linux VMs on the Mac Studio run and test server builds; they do not build them.

**CI:** engine and game builds run on self-hosted runners (hosted runners lack the disk and time for UE), incrementally, with a shared Derived Data Cache. Every PR runs compile, unit tests and a headless bot match on Linux; full all-platform packaging runs nightly.

### 3.3 Networking

**Model: server-authoritative dedicated servers, client-side prediction, server-side lag compensation.**

- **Tick rate:** the server simulates at a fixed **60 Hz** for every match and platform. Snapshot send rate is **per connection**: 60 Hz by default, dropping adaptively to 30 Hz on constrained links (cellular, sustained loss, or a data-saver setting). Clients interpolate 2 snapshots behind (≈33 ms at 60 Hz, ≈67 ms at 30 Hz); the server knows each client's interpolation delay and includes it in lag compensation.
- **Bandwidth budget (12 players):** downstream ≤ 250 kbps average / 500 kbps peak at 60 Hz, ≤ 150 kbps average at 30 Hz; upstream ≤ 100 kbps. Input send is capped at 60 Hz regardless of frame rate. These are M1 measurement targets. 250 kbps is about 110 MB per hour of mobile data; the client says so.
- **Transport:** encrypted and authenticated packets; DDoS-protected server IPs (provider scrubbing or relays); iOS clients survive Wi-Fi↔cellular handover and brief backgrounding with a 60 s reconnect window.
- **Movement:** decided in M0 by a one-week spike: Character Movement Component (shipping-proven) unless Mover is production-ready in the pinned engine. Slide, mantle, lean and vault-kick are predicted moves either way. Replication uses Iris if production-ready in the pinned version, otherwise legacy replication with Replication Graph. This choice does not change after M1.
- **Shooting:** the client predicts tracers and hit effects; the server rewinds hitboxes to the shooter's view time and confirms. **Total rewind (latency + interpolation delay) is capped at 200 ms in casual and 150 ms in ranked;** beyond the cap shooters must lead targets and the HUD shows a high-latency warning. The server derives view time from its own RTT measurements and acknowledged snapshot IDs, never from a client timestamp alone, and rejects shots claiming a time off by more than one tick. Ranked never places a player on a server where their RTT exceeds 100 ms. Targets on moving geometry are rewound in the platform's local space. Projectiles are server-simulated with client-side visual prediction.
- **Anti-cheat:** the server owns all state that matters and validates fire rate, ammo, movement speed and view-time claims, logging anomalies. Desktop uses **Easy Anti-Cheat** (Windows, macOS, Linux incl. Steam Deck), integrated at M2. iOS/iPadOS/tvOS use **App Attest** on every session, plus EAC's mobile client if it exists for the platform (verify in M0). **Ranked requires a protected or attested client.** Visibility-reducing Shifts (fog, blackout) are enforced server-side: enemies beyond the visibility range are not replicated to that client, and minimum brightness/gamma is clamped.

**Online services:**

| Need | Choice | Why |
|---|---|---|
| Accounts, cross-platform identity | **Our account service is the source of truth** (Go). Sign-in by Steam session ticket (desktop) or Sign in with Apple / Game Center (Apple), verified server-side. | tvOS has no web view, and EOS SDK coverage for tvOS is unconfirmed. Cross-platform linking uses a device code shown on screen. |
| Friends, lobbies, voice, anti-cheat | **Epic Online Services** (free to use) where its SDK exists, behind `SGOnline` | Not required to log in or play. |
| Matchmaking | Small custom service (Go) | Skill rating (Glicko-2/OpenSkill), region by ping, parties, **input pools** |
| Game server orchestration | **Agones** on one Kubernetes cluster until M4, then multi-region | Open source, autoscaling fleets. Managed alternative: AWS GameLift. |
| Progression, loadouts, stats | Go services + managed PostgreSQL + Redis | Game servers write results; clients only read (the campaign save is the one exception, §4.5) |
| Telemetry | OpenTelemetry → ClickHouse | Balance, heatmaps, performance by device. Opt-in where required; App Store privacy labels kept current. |

**Purchases** are per store (Steam on desktop, StoreKit on Apple). The premium purchase is per store with no cross-buy. Cosmetic entitlements and progression are account-wide.

**Cost model.** Target ≤ 1 vCPU and 2 GB per 12-player match at 60 Hz, measured in M1; fleets run on spot/preemptible instances packed by Agones. Revenue is one-time plus cosmetics, so server cost per player-hour is tracked from M2 and reviewed before launch pricing. Firing Range and offline bots run on the device, not on our servers.

**Crossplay fairness.** Players are pooled by **input**: *Mouse & Keyboard*, *Controller* (incl. Steam Deck, Apple TV, iPad/iPhone with controller), *Touch*. The pool is set by the input device in use when queueing and locked for the match; switching to a more precise device mid-match removes aim assist and flags the session. Gyro and trackpad-as-mouse count as Mouse & Keyboard, as does keyboard and mouse on iPad. Mixed parties join the pool of their most precise input. **Ranked is always input-pooled.** Casual is input-pooled by default; players can opt into the mixed pool, and are offered it when a queue exceeds 60 s. Aim assist applies only to controller and touch and is tuned per pool.

**Population plan.** At launch there are at most three queues: *Quick Play* (rotating Skirmish/Relay/Core Rush), *Ranked Groundstrike*, and one rotating *Arcade* queue (FFA/Duel). Regions open only when they sustain target queue times (launch with 3). Casual matches start with bots filling empty slots and replace them as players join. Ranked never uses bots; if the Touch ranked pool can't fill, Touch ranked runs in scheduled windows. Target: 90% of casual matches found in under 45 s.

### 3.4 Scalability tiers

| Tier | Devices | Target | Rendering |
|---|---|---|---|
| Epic | High-end PC, M-series Max/Ultra | 60–90 fps at 1440p–4K upscaled (Lumen) / 120+ (Competitive) | Lumen, Nanite, virtual shadows |
| High | Mid PC, M-series base/Pro Macs | 60 fps (Lumen) / 120 fps (Competitive) | Lumen (reduced), Nanite |
| Handheld | Steam Deck, PC handhelds, Intel Macs | 60 fps at 800p (40/45 fps mode) | Baked + screen-space GI, TSR/FSR, no Nanite |
| Mobile | A15+ iPhones (60 fps), A17 Pro+/M-series (up to 120 fps) | as listed | Mobile deferred, baked lighting, LOD'd meshes |
| TV | Apple TV 4K (A12+) | 60 fps, 1080p internal upscaled to 4K (MetalFX where supported, else TSR/spatial) | Mobile tier, reduced effects |

- **Competitive preset** (all desktop tiers): Lumen off, baked plus screen-space GI, Nanite optional. It must hit 120+ fps and is the default in ranked.
- Gameplay geometry (collision, sightlines, cover) is **identical** across tiers. Each map ships non-Nanite fallback meshes and a baked lighting scenario **per Shift state** (before and after). Budget: 2 lighting paths × 2 states per map.
- **Visibility parity** is a release gate: enemy contrast is measured at fixed reference spots on every tier, including during Shifts, and tiers must agree within a set tolerance.

**Apple content delivery.** The iOS and tvOS install contains the menus, Firing Range and one map (target ≤ 2 GB). Other maps download as packs on first launch and in the background, via Apple-hosted asset packs or UE chunked paks from our CDN (decided by an M0 spike). tvOS may purge downloaded packs at any time: the client verifies packs before queueing, re-downloads silently, and only queues for maps it has. No tvOS state is stored only on the device; settings and loadouts live in the account service.

### 3.5 Test hardware and minimum specs

The project's test machines cover all three desktop OSes and all three GPU driver stacks (Apple, NVIDIA, AMD):

| Machine | OS | Role | Tier it validates |
|---|---|---|---|
| **Mac Studio (M2 Ultra, 64 GB)** | macOS, arm64 | **Primary dev workstation**: UE editor, Apple builds, arm64 Linux VMs for running server builds | Epic (Mac) |
| **Mac mini (base M6, 16 GB)** | macOS, arm64 | Mainstream Mac player; macOS performance baseline. Kept free of dev tools. | High (Mac) |
| **HP ProBook (Core Ultra 7 155H + GeForce 20-series laptop GPU)** | Windows 11, x64 | Windows low-spec reference and D3D12/NVIDIA path. It exceeds true minimum spec, so minimum is validated by capping cores and GPU budget, and on a real min-spec machine before beta. | Competitive / Low |
| **iMac 2020 (i9-10910 + Radeon Pro)** | Ubuntu, x64 | Linux/Vulkan reference on AMD (Mesa RADV, same driver as Steam Deck, older GPU generation); Linux build host. Note: T2 Mac, needs a T2-patched kernel. | High (Linux) |

**Proposed minimum spec (desktop):** 4-core / 8-thread CPU from 2019+, 8 GB RAM on Apple Silicon (unified) or 12 GB on Windows/Linux (16 GB recommended), a 4 GB GPU with D3D12 SM6 / Vulkan 1.3 / Metal 3 (GTX 1650 / RX 5500 / Apple M1 class), SSD.

**Coverage gaps** (needed before the milestone shown):
- **iPhone and Apple TV 4K** (M0: on-device empty-map builds), iPad (M2).
- **Steam Deck** (M2): Verified status and 800p/40 fps tuning.
- **Intel macOS** (beta): cloud Mac runners for smoke tests, or dual-boot the iMac.
- **Windows arm64 and Linux arm64 clients:** after launch.

### 3.6 Source control

- The game repo uses Git's **SHA-256 object format**, hosted on GitHub. Pushes and LFS endpoints have been confirmed working; an LFS upload and a lock are tested in M0 week 1. Some GUI Git clients (libgit2-based) may not open SHA-256 repos; CI runners need a recent git and git-lfs.
- The engine fork is **not a submodule** (SHA-1 and SHA-256 can't mix). `docs/ENGINE.md` pins its commit; a setup script fetches the matching Installed Build.
- **Git LFS** tracks `.uasset`, `.umap`, source art, audio, video and fonts. LFS file locking (`lockable`) is switched on when a second content author joins; until then it only makes assets read-only. One File Per Actor is on for maps. LFS storage and bandwidth are budgeted (hundreds of GB by beta); code-only CI jobs skip LFS.

### 3.7 Not yet specified

One line each now, designed before the milestone that needs them: voice and text chat with report, block and mute (required by App Review); privacy, consent and age ratings; accessibility and localisation; audio middleware; replays and killcam; spectator and tournament support.

---

## 4. Game concept

### 4.1 Setting

**Year 2091.** Forty years ago, a global network of atmospheric towers — the **Stormglass Array** — was built to stabilise a warming climate. Then the Array's control network fractured. The towers didn't die; each one kept running its last orders on its own, flooding valleys, drying seas and locking whole regions into permanent weather. The old nations broke into **free cities**, **corporate enclaves** and roaming **salvage crews**.

Every faction now wants **storm cores**, the dense energy cells inside the towers that can power a city or quiet a tower for good. Players are **tower crews**: former Array maintenance engineers and climbers, the only people who know how to enter a tower and pull a core safely, now hiring out to whoever pays.

Tone: grounded, near-future, weathered industrial tech. Bright, readable silhouettes against moody environments shaped by the towers.

### 4.2 Pillars

1. **Readable, skill-first gunplay.** Fast time-to-kill with clear recoil patterns, low randomness, no pay-to-win. Premium purchase; post-launch revenue from cosmetics only.
2. **Maps that shift.** Every map has a **Shift**: a nearby tower acting on the map (opening floodgates, venting, re-aligning mirrors), never generic weather. A Shift is scheduled, announced, identical every match, and changes routes rather than destroying the map, so it is learnable strategy, not spectacle.
   - **Respawn modes:** the Shift triggers once, at 50% of the score limit or time limit (whichever comes first), after a 20-second warning.
   - **Round modes:** the map changes state between rounds on a fixed, published schedule per map (for example, Tidewall changes in blocks of three rounds; see `docs/maps/TIDEWALL.md`); a Shift never happens mid-round.
   - Shifts with variants follow a fixed rotation, never a random pick.
3. **One game everywhere.** Same maps, same rules, same servers on every device; fairness through input-based matchmaking.
4. **Fluid but grounded movement.** Sprint, slide, mantle, lean, and a short **vault-kick**; no wall-running or jetpacks.
5. **Crew work.** The game's signature (§7, decision 9; reasoning in [`docs/HOOK.md`](HOOK.md)): the tower runs each map on a schedule, and the crews run it by hand. Every map has one or two **crew stations**, pieces of the site's own machinery (a winch, a hand-cranked gate, a manual lift) that any player can operate in first person. The Hollow Peak bridge winch (`docs/maps/HOLLOWPEAK.md` §6.3) was the first, and Tidewall's South Door chain (`docs/maps/TIDEWALL.md` §11) is the one the M1 slice tests; the other maps' stations are not designed yet. Starting rules:
   - A station is a fixed part of the map, the same every match, equally reachable by both teams (by every spawn in Free-for-all) and shown on the map screen.
   - Operating one takes a few seconds (starting value 3–5 s), makes a distinct sound and lowers the weapon. Any player can do it: no abilities, operators or gadgets.
   - Each station is either reversible by anyone or limited (once per round in round modes, a reset timer in respawn modes). It is never random and is server-authoritative.
   - A station is not a weapon: the only harm it can do is a hazard the victim can see and hear coming. It never moves anything the Shift moves (a Shift may reset a station, as Ice Line restores the Hollow Peak bridge), and never changes light, mist or any other server-enforced visibility rule (§3.3). No player can trigger, delay or re-route a Shift.
   - A station is added to a map only through that map's doc, with its route times and sightline checks re-run for the new states, starting with one station per map.

### 4.3 Core loop

- **Loadout:** primary, sidearm, one **kit** (deployable cover, recon drone, smoke launcher, breaching charge, heal beacon…), one throwable, one perk.
- **Weapons at launch:** ~16 across ARs, SMGs, LMG, marksman, sniper, shotguns, pistols. Attachments change handling with clear trade-offs.
- **Progression:** account level unlocks kits and perks early (all within ~10 hours), then weapon-mastery cosmetics. Optional paid cosmetic seasons; every gameplay item is earned in play.
- **Bots:** the same bot AI runs on dedicated servers (casual backfill, practice queues, onboarding) and in a local server on the device (Firing Range and offline practice; no progression earned offline, except the campaign's own progress, §4.5).

### 4.4 Modes

| Mode | Players | Description |
|---|---|---|
| **Skirmish** (TDM) | 6v6 | First to 75 kills. Respawn. Entry-level mode. |
| **Relay** | 6v6 | Hold three relay points. When the map's Shift triggers, the relays **relocate** to new positions. |
| **Groundstrike** | 5v5 | Ranked round mode. Attackers carry a storm core to one of two sites and ground it; defenders stop them. One life per round, first to 7. |
| **Core Rush** | 6v6 | Both teams race to grab a neutral core from the map center and deliver it to the enemy base. Carrier is marked. |
| **Free-for-all** | 8–10 | Respawn, first to 30. |
| **Duel** | 1v1 / 2v2 | Small arena variants of main maps, best of 9 rounds. |
| **Firing Range** | solo | Training, bots, recoil and sensitivity tuning. |
| **Campaign** | solo | Eight story missions, one per map. See §4.5. |

Post-launch candidate: **Landfall**, a 16v16 large-map objective mode with light vehicles.

### 4.5 Campaign

A single-player story mode, working title **"Last Orders"**: eight missions, one per launch map, in which a tower crew chases a stolen storm core and ends up deciding who controls the Array. It reuses the maps, Shifts, weapons, kits and bot AI, and runs on the device with no dedicated server. It is built one step behind the multiplayer milestones and **ships at launch** (§7, decision 8), so launch waits for it. The full design, its cost and its open questions are in [`docs/CAMPAIGN.md`](CAMPAIGN.md).

The campaign amends two rules in this document: campaign progress is earned offline (§4.3 otherwise allows no offline progression), and the campaign save is written by the client (§3.3 otherwise has clients only read progression). Anything the campaign unlocks outside itself is cosmetic.

---

## 5. Maps

Eight launch maps, all original locations in the Stormglass world. Each lists size, modes, layout, and its **Shift**.

### 1. Tidewall
- **Size / modes:** Medium · Skirmish, Relay, Groundstrike
- **Place:** A massive sea wall and pumping station protecting what's left of a coastal city. Rusted gantries, pump halls, a container dock on the ocean side.
- **Layout:** Three lanes. Upper catwalks (long sightlines), mid pump hall (close quarters), lower spillway tunnels (flanks).
- **Shift — Turbine Surge:** the offshore tower forces a surge. The pump hall turbines spin up, closing two hall doors and opening the turbine gallery as a new mid route; at the same time the spillway floods, turning the tunnels into slow wading routes while a gantry bridge lowers overhead.
- **Crew station:** the South Door chain. Any player can shut or reopen the hall's South Door by hand with a 4 s hold, cutting or restoring the centre link between the hall and the Basin Rim (`docs/maps/TIDEWALL.md` §11). It is the M1 test of crew work.
- **Notes:** Flagship map, built first for the vertical slice.

### 2. Glasshouse
- **Size / modes:** Medium · Relay, Core Rush, Groundstrike
- **Place:** A vertical botanical arcology: a glass dome of stacked terraces, labs and hydroponic farms, fed by a tower's moisture lines.
- **Layout:** Strong verticality: a stepped bowl of ring corridors and terraces around a central atrium, climbed by stairs and vine walls. Detailed layout: `docs/maps/GLASSHOUSE.md`.
- **Shift — Condensation Vent:** the feeding tower dumps moisture and thick mist fills the bottom of the bowl (the atrium and the Lab Ring). Upper levels stay clear, so control moves upward; thermal sights gain value. Mist visibility is enforced server-side.

### 3. Cinder Yard
- **Size / modes:** Medium-large · Skirmish, Core Rush, FFA
- **Place:** A freight switching yard beside a geothermal plant, with steam vents and ash-covered rolling stock.
- **Layout:** Wide yard of parallel tracks with boxcars as cover, flanked by a roundhouse and a control tower.
- **Layout detail:** `docs/maps/CINDERYARD.md`.
- **Shift — Core Haul:** an automated core-hauler crawls out of the roundhouse onto the central track and pushes the parked cars together into one train, carrying their cover with it and splitting the yard in two for the rest of the match.
- **Notes:** Riding the hauler depends on the M0 moving-platform spike. Fallback: it is a moving obstacle that can't be ridden.

### 4. Lanternfall
- **Size / modes:** Small · Skirmish, FFA, Duel
- **Place:** A stacked night-market district in a monsoon city: neon signs, food stalls, laundry lines, flooded alleys, stairwells.
- **Layout:** Tight, point-symmetric district on four levels (canals, streets, balconies, rooftops) around a lantern-hung square; many short routes, few long sightlines. Detailed layout: `docs/maps/LANTERNFALL.md`.
- **Shift — Blackout:** a tower draws the district's power. Neon dies and fixed emergency light pools come on; the Great Lantern is lowered into the square, splitting it, and its gantry closes; maglocked fire doors open a covered route. Weapon lights matter and lit areas become dangerous to hold. Darkness is a server rule, not just a look: exposure is fixed, and unlit enemies beyond 25 m are not replicated (§3.3).
- **Notes:** Cheap to render; a good early mobile/tvOS map.

### 5. Saltreach
- **Size / modes:** Large · Relay, Core Rush (future Landfall)
- **Place:** A blinding white salt flat with a half-dismantled solar farm and a fallen Stormglass tower lying across the middle.
- **Layout:** Long-range map. The fallen tower forms a hollow central structure for close fighting; solar panel rows give low cover.
- **Layout detail:** `docs/maps/SALTREACH.md`.
- **Shift — Mirror Flash:** the fallen tower's surviving mirrors re-align and sweep a band of blinding glare across the flat in a fixed pattern. Sightlines through the band are washed out and the panels inside it retract, removing low cover.

### 6. Hollow Peak
- **Size / modes:** Medium · Groundstrike, Relay
- **Place:** A mountaintop observatory joined to a research station by a cable car over a chasm.
- **Layout:** Two halves connected by a rope bridge, an inner tunnel, and the cable car.
- **Layout detail:** `docs/maps/HOLLOWPEAK.md`.
- **Shift — Ice Line:** the tower above freezes the chasm waterfall, opening an icy route across the bottom.
- **Crew station:** the bridge winch drops the rope bridge (server-authoritative); once per round in Groundstrike, re-rigs after 45 s in Relay.
- **Notes:** The cable car is a moving Relay point; riding it depends on the moving-platform spike.

### 7. Undertow
- **Size / modes:** Small-medium · Groundstrike, Skirmish
- **Place:** A seabed research habitat: glass corridors, moon pools, a submarine dock, kelp outside the windows.
- **Layout:** Ring of modules around a central reactor hub; bulkhead doors divide zones.
- **Shift — Hull Breach:** one of three modules breaches and seals, closing a route. Which module follows a fixed published rotation, never a random pick.
- **Layout detail:** `docs/maps/UNDERTOW.md`.

### 8. Meridian Spire
- **Size / modes:** Medium · Core Rush, Relay, Skirmish
- **Place:** The base of an intact Stormglass tower: turbines, lightning rods, control rooms, wrapped by an elevated maintenance ring.
- **Layout:** Circular map around a central core chamber; the ring above gives height but is exposed.
- **Layout detail:** `docs/maps/MERIDIANSPIRE.md`.
- **Shift — Discharge:** the tower vents. Metal walkways become hazardous for a few seconds in a visible pattern, and the core chamber doors open, revealing a shortcut.

**Duel arenas** reuse kit pieces from Lanternfall, Undertow and Meridian Spire.

**Originality checks before public use:** trademark search for "Stormglass" and the mode names, and a name search for each map.

---

## 6. Roadmap

| Milestone | Contents | Exit criteria |
|---|---|---|
| **M0 — Foundations** | Pinned source engine and Installed Build; repo, LFS; CI for Win/macOS/Linux client and Linux server; on-device empty-map builds for iOS and tvOS; spikes: movement system, EOS/EAC/App Attest coverage, Apple content delivery, moving-platform netcode | Two desktop clients and one iPhone connect to a Linux dedicated server and move; the tvOS build launches on device |
| **M1 — Vertical slice** | Tidewall (graybox → art), Skirmish, 4 weapons, prediction and lag comp, the Turbine Surge Shift, one Tidewall crew station, bots, basic telemetry, measured bandwidth and server CPU | 6v6 playtest at 60 Hz on Win/macOS/Linux; Tidewall runs on iPhone and Apple TV at Mobile tier |
| **M2 — Online alpha** | Account service, Steam and Apple sign-in, Steamworks/TestFlight setup, input-pool matchmaking, Agones in 1–2 regions, EAC on desktop, Relay mode, Lanternfall and Glasshouse graybox; iOS online; Steam Deck acquired. **Campaign C0:** mission 1 on Tidewall | External playtest of 50+ players across Steam and TestFlight |
| **M3 — Content alpha** | Remaining maps graybox, all modes, kits, progression backend, tvOS online, content packs. **Campaign C1:** enemy and companion AI, missions 1 to 3 in graybox, hero characters commissioned | Every map and mode playable on every platform in graybox |
| **M4 — Beta** | Art and audio per map in priority order (Tidewall, Lanternfall, Glasshouse, Cinder Yard, then the rest), ranked, per-tier performance and visibility-parity gates, load test, closed then open beta. **Campaign C2:** missions 4 to 8 in graybox, casting, name search, art for the mission 1 to 3 spaces, the campaign in the beta | Server soak at 2× expected peak; Steam Deck Verified submission; App Review pre-check |
| **M5 — Launch** | Season pipeline, store pages, age ratings, day-one operations. **Campaign C3:** script lock, voice recording, remaining art and polish | The campaign's finish gate passes (`docs/CAMPAIGN.md` §9.1); the age rating, the App Review pre-check and the Steam Deck Verified submission are repeated on the build that includes the finished campaign |

Durations are set once team size is fixed; each milestone gets a date and an owner at M0. All 8 maps stay in launch scope (§7); the art order defines what finishes first if the schedule slips. Crew work adds about 8–14 person-months (`docs/HOOK.md` §3A). The campaign is in launch scope too: each campaign phase builds on the milestone before the one it runs in, and M5 does not end until the campaign is finished, which makes M5 longer than a multiplayer-only launch would need. If the same people build both, M2 to M4 get longer as well (`docs/CAMPAIGN.md` §9).

**Verify in M0 week 1** (these change the most downstream): an LFS upload and lock on the SHA-256 repo; EOS SDK on tvOS and EAC coverage for iOS, tvOS and Linux arm64 servers; whether Mover and Iris are production-ready in the pinned engine.

---

## 7. Decisions (1–7 made 2026-11-30; 8 and 9 made 2026-12-02)

| # | Question | Decision |
|---|---|---|
| 1 | Engine | **Unreal Engine 5**, C++-first |
| 2 | Business model | **Premium** one-time purchase, plus optional **cosmetic seasons**. No pay-to-win. |
| 3 | Stores at launch | **Steam** (Windows, macOS, Linux, Steam Deck) + **Apple App Store** (iOS, iPadOS, tvOS). No Mac App Store or Epic at launch. |
| 4 | Crossplay | **Pooled by input** (mouse & keyboard / controller / touch) for ranked; casual players can **opt into one mixed pool**. |
| 5 | Setting and title | Keep the **Stormglass** world and working title. |
| 6 | Maps | Keep **all 8**; **Tidewall** is built first for the vertical slice. |
| 7 | Art | **Marketplace kits (Fab/Quixel) for environments + commissioned hero art** (characters, weapons). Kits are non-exclusive, so every kit is re-textured and re-lit to the Stormglass palette, no map's landmark is a stock asset, and kit licence costs are budgeted per map. |
| 8 | Campaign | A single-player **story campaign ships at launch** (§4.5, `docs/CAMPAIGN.md`): a grounded heist thriller, a named and voiced crew lead, solo at launch and built co-op ready. |
| 9 | Signature hook | **Crew work** (§4.2 pillar 5, `docs/HOOK.md`): hand-operated crew stations on every map, in every mode played on the eight maps, alongside the scheduled Shifts; each station is gated on playtest telemetry and the set can be cut back map by map. Chosen over team-chosen map states, a weather and ballistics model, and rope work. Proven first with one station on Tidewall in the M1 slice. |
