# STORMGLASS — Design Proposal v0.1

> Working title. Status: **approved direction, v0.2** (decisions in §7). Nothing here is built yet; this document exists so the direction can be approved or changed before implementation starts.

---

## 1. Goals and hard requirements

| Requirement | What it means for us |
|---|---|
| Native on macOS, Windows, Linux/SteamOS | Real native binaries per OS: **Metal** on Apple, **Vulkan** on Linux/SteamOS, **D3D12** on Windows (Vulkan as fallback). No Proton/Wine/translation layers required. |
| iOS, iPadOS, tvOS | Same game, same servers, scaled content tier, touch + controller input. |
| arm64 and x64 | macOS universal binaries; Windows x64 (arm64 later); Linux x64 + arm64; Apple mobile arm64. |
| AAA-style | Modern rendering, high-quality animation and audio, polished netcode, real progression and live-ops backend. |
| Cross-platform multiplayer | One player population, one set of dedicated servers, one account system, fair matchmaking across input types. |
| Maximum shared code | One gameplay codebase; platform code isolated in thin, replaceable layers. |
| Original IP | Setting, characters, weapons, maps and art are all new. No recreations of existing games. |

---

## 2. Engine options compared

| | **Unreal Engine 5** | **Godot 4** | **Bevy (Rust)** | **Custom C++/Rust engine** | Unity 6 (for reference) |
|---|---|---|---|---|---|
| macOS (Metal, Apple Silicon native) | ✅ Mature, universal binaries | ✅ Native Metal renderer since 4.4 | ✅ via wgpu | ✅ if we write it | ✅ |
| Linux / SteamOS (Vulkan) | ✅ Native Vulkan runtime | ✅ Best-in-class Linux support | ✅ | ✅ | ✅ |
| Windows | ✅ D3D12 / Vulkan | ✅ | ✅ | ✅ | ✅ |
| iOS / iPadOS | ✅ | ✅ | ⚠️ Works, little tooling | ⚠️ Our job | ✅ |
| **tvOS** | ✅ Supported target | ❌ Not official | ⚠️ Rust tier-3 target | ⚠️ Our job | ✅ |
| AAA rendering (GI, virtualized geometry, upscalers) | ✅ Lumen, Nanite, TSR, MetalFX/FSR/DLSS plugins | ⚠️ Good, not AAA-tier | ⚠️ Early | ❌ Years of work | ⚠️ Good |
| Built-in FPS netcode | ✅ Replication, dedicated servers, Iris, movement prediction | ⚠️ Basic sync, no prediction or lag comp | ❌ Community crates | ❌ Write it all | ⚠️ NGO / Netcode for Entities |
| Editor & content pipeline | ✅ Industry standard, Fab/Megascans | ✅ Lightweight, text scenes | ❌ No editor | ❌ Build one | ✅ |
| Source access | ✅ Full C++ source | ✅ MIT | ✅ MIT/Apache | ✅ | ❌ |
| Cost | 5% royalty on gross revenue over $1M lifetime per title | Free | Free | Free (but engineering-years) | Per-seat licensing |
| Time to playable vertical slice | Weeks | Weeks | Months | 1–2 years | Weeks |

### Recommendation: **Unreal Engine 5 (C++-first), with our own backend services**

**Why:**
1. It is the only option that covers **every** target on the list (including tvOS) natively today, with Metal/Vulkan/D3D12 back-ends already written and shipped in commercial games.
2. "AAA-style" is mostly a content and tooling problem. UE5 gives us the renderer, animation system, audio, and asset marketplace that a small team cannot build.
3. Its networking model (authoritative server, replication, client prediction, dedicated Linux servers) is the right foundation for a competitive shooter. We add lag compensation and our own tuning on top.
4. Full source means we can fix platform bugs ourselves instead of waiting on a vendor.

**Costs and risks we accept:**
- 5% royalty after the first $1M in gross revenue.
- Large engine and binary assets (`.uasset`) are not diff-friendly. We mitigate with Git LFS, a C++-first rule (Blueprints only for content wiring), and data-driven gameplay (data tables/JSON).
- iOS and tvOS cannot run the desktop renderer settings (no Nanite/Lumen on mobile), so we maintain a **mobile content tier** (see §3.4). This is real extra work.
- Development requires a capable workstation (Mac with Apple Silicon, or a Windows/Linux PC) to run the editor. Cloud CI can build and test headless.

**Runner-up: Godot 4 + custom netcode.** Pick this if zero royalty, a fully open toolchain and text-based assets matter more than AAA visual fidelity and tvOS. We would write prediction/lag compensation ourselves and drop or defer tvOS.

**Not recommended:** a custom engine (multi-year detour before any gameplay) or Bevy (pre-1.0, no editor, thin console/Apple tooling).

---

## 3. Architecture

### 3.1 Layered code structure

```
┌─────────────────────────────────────────────────────────────┐
│  Content (maps, art, audio, data tables)    — shared 100%   │
├─────────────────────────────────────────────────────────────┤
│  Game modules (C++)                          — shared 100%  │
│   SGCore      types, math, data schemas, deterministic sim   │
│   SGGameplay  weapons, movement, abilities, modes, rules     │
│   SGNet       prediction, lag comp, replication policies     │
│   SGUI        HUD/menus (UMG/CommonUI), input-agnostic       │
│   SGOnline    platform-agnostic online interface             │
├─────────────────────────────────────────────────────────────┤
│  Platform layer (thin, per-OS)               — ~5% of code  │
│   Steam (desktop) / Apple App Store (iOS, iPadOS, tvOS)      │
│   Achievements, overlays, entitlements, cloud saves          │
│   Input glyphs, touch controls (iOS), focus nav (tvOS)       │
├─────────────────────────────────────────────────────────────┤
│  Unreal Engine 5 (RHI: Metal │ Vulkan │ D3D12)               │
└─────────────────────────────────────────────────────────────┘
```

Rules:
- Gameplay code never includes a platform header. Platform features go through `SGOnline` / `ISGPlatformServices` interfaces with one implementation per store.
- The **dedicated server is the same gameplay code** compiled without rendering (`-server` target). What the server runs is exactly what clients predict.
- All tunable gameplay values (weapon damage, recoil, movement speeds) live in data assets with JSON mirrors so they can be reviewed in diffs and hot-tuned on servers.

### 3.2 Build targets

| Platform | Arch | Graphics | Notes |
|---|---|---|---|
| Windows 10/11 | x64 (arm64 later) | D3D12 (Vulkan optional) | Steam |
| macOS 14+ | **Universal** (arm64 + x64) | Metal 3 | Steam; MetalFX upscaling |
| Linux / SteamOS | x64, arm64 | Vulkan | Native Steam build, Steam Deck Verified target |
| iOS / iPadOS 17+ | arm64 | Metal | A15+/M1+ devices; touch + MFi controllers |
| tvOS 17+ | arm64 | Metal | Apple TV 4K (A12+/A15); controller required |
| Dedicated server | Linux x64 **and arm64** | none | arm64 cloud instances are cheaper per match |

CI (GitHub Actions + self-hosted runners): one pipeline builds all targets; Apple targets on macOS runners, Windows on Windows runners, Linux client + server in containers. Every PR runs headless server tests and a bot match smoke test.

### 3.3 Networking

**Model: server-authoritative dedicated servers, client-side prediction, server-side lag compensation.**

- **Tick rate:** 60 Hz simulation, 60 Hz snapshot send on desktop/console; clients interpolate ~2 snapshots behind. Same server for all platforms.
- **Movement:** predicted locally, reconciled against server state (UE Mover / Character Movement with our own correction smoothing).
- **Shooting:** client predicts tracers/hit effects immediately; server **rewinds hitboxes** to the shooter's view time (capped at ~200 ms) and confirms. Projectiles use server simulation with client-side visual prediction.
- **Anti-cheat:** server owns all state that matters (health, ammo, hits, scores). Easy Anti-Cheat (Windows, macOS, Linux incl. Steam Deck) on desktop; Apple platforms rely on platform sandboxing + server validation.
- **Bandwidth budget:** ≤ 64 kbps down per player at 12-player TDM, with relevancy and priority culling (Iris replication).

**Online services:**

| Need | Choice | Why |
|---|---|---|
| Accounts, friends, cross-platform identity | **Epic Online Services (EOS)** — free | Links Steam, Epic, Apple, etc. to one account; lobbies, voice, crossplay out of the box. *tvOS SDK coverage must be verified; fallback is Game Center sign-in to our own account service.* |
| Matchmaking | Small custom service (Go) | Skill rating (Glicko-2/OpenSkill), region by ping, party handling, **input-based pools** |
| Game server orchestration | **Agones** on Kubernetes (multi-region) | Open source, autoscaling fleets; cloud-agnostic. Managed alternative: AWS GameLift. |
| Progression, loadouts, stats | Go services + PostgreSQL + Redis | Owned by us; game servers write results, clients only read |
| Telemetry | OpenTelemetry → ClickHouse | Weapon balance, map heatmaps, performance by device |

**Crossplay fairness:** players are pooled by **input**, not by platform: *Mouse & Keyboard*, *Controller* (incl. Steam Deck, Apple TV, iPad with controller), and *Touch*. Mixed parties join the pool of their most precise input. Players may opt into a single combined pool for casual modes. Aim assist applies only to controller/touch and is tuned per pool.

### 3.4 Scalability tiers

| Tier | Devices | Target | Rendering |
|---|---|---|---|
| Epic | High-end PC, M-series Max/Ultra | 120+ fps at 1440p–4K (upscaled) | Lumen, Nanite, virtual shadows |
| High | Mid PC, M-series base/Pro Macs | 60–120 fps | Lumen (reduced), Nanite |
| Handheld | Steam Deck, PC handhelds | 60 fps at 800p (40 fps mode) | Baked + screen-space GI, TSR/FSR |
| Mobile | iPhone 15 Pro+, M-series iPads | 60 fps (120 on ProMotion) | Mobile deferred, baked lighting, LOD'd meshes |
| TV | Apple TV 4K | 60 fps at 1080p→4K upscale | Mobile tier, reduced effects; on-demand resources for map downloads |

Every map ships with a desktop lighting setup and a baked mobile lighting setup. Gameplay geometry (collision, sightlines, cover) is **identical** across tiers so competitive play is fair.

### 3.5 Test hardware and minimum specs

Andrew's machines cover all three desktop OSes, both CPU vendors, and all three GPU vendors' driver stacks (Apple, NVIDIA, AMD):

| Machine | OS | Role in the test matrix | Tier it validates |
|---|---|---|---|
| **Mac Studio (M2 Ultra, 64 GB)** | macOS, arm64 | **Primary dev workstation**: runs the UE editor, builds Apple targets, hosts Linux arm64 VMs for dedicated-server testing | Epic (Mac) |
| **Mac mini (base M6)** | macOS, arm64 | Mainstream Mac player; macOS performance baseline | High (Mac) |
| **HP ProBook (Core Ultra 7 155H + GeForce 20-series laptop GPU)** | Windows 11, x64 | **Windows minimum spec** and D3D12 path; NVIDIA driver; also stands in for handheld-class GPU budgets | Handheld / Low |
| **iMac 2020 (i9-10910 + Radeon Pro)** | Ubuntu, x64 | **Linux/Vulkan reference** on AMD (Mesa RADV), the same driver stack Steam Deck uses; x64 Linux client and server | High (Linux) |

**Proposed minimum spec (desktop):** 4-core / 8-thread CPU from 2019+, 8 GB RAM, a 4 GB GPU with D3D12 / Vulkan 1.3 / Metal 3 (GTX 1650 / RX 5500 / Apple M1 class), SSD. The ProBook is our "must hold 60 fps at 1080p Low" machine; Lumen is off on this tier.

**Coverage gaps** (not blockers for M0–M1, needed before beta):
- **macOS on Intel (x64 half of the universal binary):** none of the machines run it. Options: dual-boot the iMac with macOS, or rely on cloud Mac CI runners for smoke tests.
- **Steam Deck:** the iMac covers the Linux/AMD driver path, but a real Deck is needed for Verified status and the 800p/40 fps tuning.
- **iPhone / iPad / Apple TV:** devices needed by M2 (iOS) and M3 (tvOS).
- **Windows on arm64 and Linux arm64 clients:** Linux arm64 can be covered by VMs on the Mac Studio for servers; arm64 clients are deferred until after launch.

---

## 4. Game concept

### 4.1 Setting

**Year 2091.** Forty years ago, a global network of atmospheric engines — the **Stormglass Array** — was built to steer the weather and save a warming planet. It worked, until it didn't. A cascading failure turned the Array's towers into uncontrolled storm-makers. Coastlines drowned, deserts spread, and the old nations broke into **free cities**, **corporate enclaves**, and roaming **salvage crews**.

Now every faction wants the same thing: **storm cores** — the dense energy cells inside the dead towers that can power a city or steer a storm. Players are **Riggers**: contract operatives hired to seize cores, hold infrastructure and survive whatever the sky does next.

Tone: grounded, near-future, weathered industrial tech. Bright readable silhouettes against moody, weather-driven environments.

### 4.2 Pillars

1. **Readable, skill-first gunplay.** Fast time-to-kill with clear recoil patterns, low randomness, no pay-to-win. Premium purchase; post-launch revenue from cosmetics only.
2. **Maps that shift.** Every map has a mid-match **Shift** event (flooding, storm fronts, power failures, moving trains) that changes routes and sightlines in a predictable, learnable way. This is the signature mechanic.
3. **One game everywhere.** Same maps, same rules, same servers on every device; fairness through input-based matchmaking.
4. **Fluid but grounded movement.** Sprint, slide, mantle, lean, and a short **vault-kick**; no wall-running or jetpacks.

### 4.3 Core loop

- **Loadout:** primary, sidearm, one *rig gadget* (e.g., deployable cover, recon drone, smoke launcher, breaching charge, heal beacon), one throwable, one perk.
- **Weapons at launch:** ~16 across ARs, SMGs, LMG, marksman, sniper, shotguns, pistols. Attachments change handling with clear trade-offs.
- **Progression:** account level unlocks gadgets/perks early (all within ~10 hours), then weapon mastery cosmetics. Optional paid cosmetic seasons; every gameplay item is earned in play.
- **Bots:** server-side bots for practice, backfill, offline play, and the tvOS/mobile onboarding flow.

### 4.4 Modes

| Mode | Players | Description |
|---|---|---|
| **Skirmish** (TDM) | 6v6 | First to 75 kills. Respawn. Entry-level mode. |
| **Uplink** | 6v6 | Hold three relay points. When the map's Shift triggers, the relays **relocate** to new positions. |
| **Stormfront** | 5v5 | Ranked round mode. Attackers carry a storm core to one of two sites and arm it; defenders stop them. One life per round, first to 7. |
| **Core Rush** | 6v6 | Both teams race to grab a neutral core from the map center and deliver it to the enemy base. Carrier is marked. |
| **Free-for-all** | 8–10 | Respawn, first to 30. |
| **Duel** | 1v1 / 2v2 | Small arena variants of main maps, best of 9 rounds. |
| **Firing Range** | solo | Training, bots, recoil and sensitivity tuning. |

Later (post-launch candidate): **Breakwater**, 16v16 large-map objective mode with light vehicles.

---

## 5. Maps

Eight launch maps. Each lists its size, main modes, layout, its **Shift** event, and platform notes. All are original locations in the Stormglass world.

### 1. Tidewall
- **Size / modes:** Medium · Skirmish, Uplink, Stormfront
- **Place:** A massive sea wall and pumping station protecting what is left of a coastal city. Rusted gantries, pump halls, a container dock on the ocean side.
- **Layout:** Three lanes. Upper catwalks (long sightlines), mid pump hall (close quarters), lower spillway tunnels (flanks).
- **Shift — Floodgates:** At the halfway point, sirens sound and the spillway floods. Tunnels become slow wading routes; a new upper bridge lowers to compensate.
- **Notes:** Flagship map and the first one we build for the vertical slice.

### 2. Glasshouse
- **Size / modes:** Medium · Uplink, Core Rush, Stormfront
- **Place:** A vertical botanical arcology: a giant glass dome of stacked terraces, labs and hydroponic farms.
- **Layout:** Strong verticality; ring corridors around a central atrium with lifts and vines to climb.
- **Shift — Climate Failure:** Misting systems malfunction and thick fog fills the lower terraces. Upper levels stay clear, so control shifts upward. Thermal sights become valuable.

### 3. Cinder Yard
- **Size / modes:** Medium-large · Skirmish, Core Rush, FFA
- **Place:** A freight switching yard beside a geothermal plant, with steam vents and ash-covered rolling stock.
- **Layout:** Wide yard of parallel tracks with boxcars as cover, flanked by a roundhouse and a control tower.
- **Shift — Freight Run:** A long automated freight train crosses the yard on a fixed schedule, physically moving the cover and splitting the map in two while it passes. Players can ride it.

### 4. Lanternfall
- **Size / modes:** Small · Skirmish, FFA, Duel
- **Place:** A stacked night-market district in a monsoon city: neon signs, food stalls, laundry lines, flooded alleys, stairwells.
- **Layout:** Tight close-quarters grid on three levels, many short routes, few long sightlines.
- **Shift — Blackout:** The district grid fails. Neon dies, emergency lights flicker, weapon flashlights matter. Lit areas become dangerous to hold.
- **Notes:** Cheap to render; a great early mobile/tvOS map.

### 5. Saltreach
- **Size / modes:** Large · Uplink, Core Rush, (future Breakwater)
- **Place:** A blinding white salt flat with a half-dismantled solar farm and a toppled Stormglass tower lying across the middle.
- **Layout:** Long-range map. The fallen tower forms a hollow central structure for close fighting; solar panel rows provide low cover.
- **Shift — Whiteout:** A dust-and-salt storm rolls in from one edge and slowly crosses the map, cutting visibility to ~30 m inside it. Snipers lose their advantage until it passes.

### 6. Hollow Peak
- **Size / modes:** Medium · Stormfront, Uplink
- **Place:** A mountaintop weather observatory joined to a research station by a cable car over a chasm.
- **Layout:** Two halves connected by a rope bridge, an inner tunnel, and the cable car.
- **Shift — Ice Line:** A cold front freezes the chasm waterfall, opening a new icy route across the bottom; the rope bridge snaps if damaged.
- **Notes:** The cable car is a moving objective platform in Uplink.

### 7. Undertow
- **Size / modes:** Small-medium · Stormfront, Skirmish
- **Place:** A seabed research habitat: glass corridors, moon pools, a submarine dock, kelp outside the windows.
- **Layout:** Ring of modules around a central reactor hub; bulkhead doors divide zones.
- **Shift — Hull Breach:** One module (chosen from three, telegraphed 20 seconds early) breaches and seals, closing a route and forcing rotations through others.

### 8. Meridian Spire
- **Size / modes:** Medium · Core Rush, Uplink, Skirmish
- **Place:** The base of an intact Stormglass tower: turbines, lightning rods, control rooms, wrapped by an elevated maintenance ring.
- **Layout:** Circular map around a central core chamber; the ring above gives height advantage but is exposed.
- **Shift — Discharge:** The tower vents lightning. Metal walkways become hazardous for a few seconds in a visible pattern; the central chamber doors open, revealing a shortcut.

**Duel arenas** reuse kit pieces from Lanternfall, Undertow and Meridian Spire.

---

## 6. Roadmap (proposal)

| Milestone | Contents | Platforms |
|---|---|---|
| **M0 — Foundations** | UE5 project, module layout, CI for all targets, headless server, first character movement | Win, macOS, Linux (build only for Apple mobile) |
| **M1 — Vertical slice** | Tidewall (graybox → art pass), Skirmish mode, 4 weapons, prediction + lag comp, dedicated servers, bots | Win, macOS, Linux/Steam Deck |
| **M2 — Online alpha** | Accounts (EOS), matchmaking with input pools, Agones fleet in 2 regions, Uplink mode, Lanternfall + Cinder Yard | + iOS/iPadOS |
| **M3 — Content alpha** | All 8 maps graybox, all modes, gadgets, progression backend | + tvOS |
| **M4 — Beta** | Art and audio polish, ranked Stormfront, anti-cheat, telemetry, performance passes per tier | All |
| **M5 — Launch** | Store integrations, seasons pipeline | All |

---

## 7. Decisions (all made 2026-11-30)

| # | Question | Decision |
|---|---|---|
| 1 | Engine | **Unreal Engine 5**, C++-first |
| 2 | Business model | **Premium** one-time purchase, plus optional **cosmetic seasons**. No pay-to-win. |
| 3 | Stores at launch | **Steam** (Windows, macOS, Linux, Steam Deck) + **Apple App Store** (iOS, iPadOS, tvOS). No Mac App Store or Epic at launch. |
| 4 | Crossplay | **Pooled by input** (mouse & keyboard / controller / touch) for ranked; casual players can **opt into one mixed pool**. |
| 5 | Setting and title | Keep the **Stormglass** world and working title. |
| 6 | Maps | Keep **all 8**; **Tidewall** is built first for the vertical slice. |
| 7 | Art | **Marketplace kits (Fab/Quixel) for environments + commissioned hero art** (characters, weapons) for a distinct look. |
