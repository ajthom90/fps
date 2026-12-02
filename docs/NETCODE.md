# Netcode (M0 slice)

How player movement, shooting and lag compensation work today. DESIGN.md 3.3 is the requirement;
this file is what is built. Code lives in `Source/SGNet` (generic) and `Source/SGGameplay` (game rules).

## Working decisions

| Question | Decision for now | Revisit |
|---|---|---|
| Movement system | **Character Movement** (CMC). Mover not evaluated yet. | M0 movement spike |
| Replication | **Legacy replication** (the engine default in 5.8.4), no Replication Graph yet. | M0 spike (Iris) |
| Snapshot rate | Characters are forced to replicate every server tick (60 Hz; `ForceNetUpdate` each tick, because the engine otherwise adds a random delay of up to a tick). Adaptive 30 Hz is not built. | M1 bandwidth work |

## Frames

The server numbers every world tick (`USGNetTimeline`). Each character replicates `ServerFrame`, the
frame its state was captured on, together with its movement in the same update.

Before each network flush the server records, per client connection, the first outgoing packet id of
that frame. When a client acks packet *p*, the newest frame whose first packet id is ≤ *p* is the
newest frame that client has received. This is the server's own measurement (packet acks), not a
client claim.

## Movement

- **Own player:** CMC client prediction and server reconciliation. Speed-changing inputs are part of the
  saved move (sprint uses `FLAG_Custom_0`, aiming down sights `FLAG_Custom_1`), so client and server simulate the same thing.
  Corrections are counted (`USGCharacterMovementComponent::GetCorrectionCount`) and shown on the HUD.
- **Remote players:** snapshot interpolation (`USGSnapshotInterpolationComponent`). Clients draw them at
  `render frame = newest received frame + up to 1 frame of elapsed time − 2 snapshots`. No
  extrapolation: when data is late the player holds still (counted as "starved frames"). CMC
  smoothing and ticking are switched off for simulated proxies. `sg.Net.SnapshotInterpolation 0`
  restores engine smoothing for comparison.
- Tuning comes from `Content/Data/Tuning/Movement/Default.json`, loaded by client and server.

## Shooting

`USGHitscanWeaponComponent`, tuned by `Content/Data/Tuning/Weapons/Carbine.json`.

1. The client fires on its own clock, traces the world and the hitboxes of remote players **where it
   draws them**, draws the tracer and impact at once, and sends `ServerFire` with its newest received
   frame and its render frame.
2. The server checks fire rate (token bucket of 1.5 shots refilled at the weapon's rate), ammo,
   reload state (a shot within two ticks of the server's reload end counts as after it), that the
   origin is within 50 cm of the server's view of the shooter's eyes, and that no geometry lies between
   those eyes and the claimed origin. `ServerFire` is unreliable: a resent shot would carry newer acks
   and fail the view-time check anyway.
3. **View time** (`USGLagCompensationSubsystem::ResolveViewTime`):
   - the claimed newest frame must be within one tick of the newest frame the server saw acked;
   - the claimed render frame must be within one tick of `acked frame − interpolation frames`;
   - otherwise the shot is rejected and logged. Until the first ack arrives the server estimates the
     acked frame from measured round trip time (`UNetConnection::AvgLag`) with two extra ticks of slack.
4. **Rewind cap:** total rewind (`latest frame − render frame`, i.e. latency + interpolation) is capped
   at `ASGGameMode::MaxRewindSeconds` (0.2 s; ranked modes will use 0.15 s). Beyond it the shot is
   evaluated at the cap and the shooter has to lead. The HUD warns when ping + interpolation exceeds 0.2 s.
5. The server tests the ray against **recorded hitbox shapes** at the rewind frame (interpolated
   between recorded frames). Nothing in the world is moved. World geometry is traced normally and
   blocks hitboxes behind it.
6. Hits apply damage (head ×2), the shooter gets `ClientConfirmHit` and the HUD hit marker only
   shows confirmed hits.

Hitboxes (`USGHitboxComponent`) are analytic spheres and capsules. Players have a body capsule
and a head sphere; the stand-in figure is posed to keep its head and torso inside them ([ART.md](ART.md)).

## Known limitations

- A remote player whose snapshots are late is held at its newest snapshot, while the shot claims the
  global render frame; the server rewinds to where that player really was. Per-target drawn frames
  would close this gap.
- The render clock is "newest stamp plus at most one frame", so it stalls and jumps with arrival
  jitter rather than playing out a smoothed buffer.
- The packet-ack to frame mapping can be a frame ahead of the newest stamp the client saw when the
  newest acked packet carried no character state; the one-tick tolerance absorbs it, but loss can
  push it to two ticks and an honest shot is rejected.
- A client can delay its acks to buy more rewind, up to the cap. The cap holds; ranked should watch
  RTT consistency.
- Whether a target can be hit is decided by its state now, not at the rewind frame, so a player who
  died after the shooter's view time cannot be hit (no trades).
- `sg.Net.SnapshotRate` is read separately on client and server and must match.
- A character's frame stamp and its movement are separate replicated properties. After a lost
  packet a newer stamp can briefly pair with an older position until the resend arrives.
- Fire rate is a wall-clock token bucket on the server (1.5 shots, refilled at the weapon's rate, a
  shot needs 0.75). A modified client can fire its first two shots about 21 ms apart (a quarter
  shot) instead of 83 ms; after that it is held to the weapon's rate. Checking spacing in validated view frames was tried and rejected honest shots whenever
  snapshots stalled (the render clock freezes while the client keeps firing).

## Not built yet

- Moving-platform-relative rewind (DESIGN.md: "rewound in the platform's local space").
- Slide, mantle, lean, vault-kick (they follow the sprint pattern).
- Adaptive 30 Hz snapshots, bandwidth measurement, Replication Graph/Iris.
- Projectiles and particle VFX. Tracers, muzzle flash and bullet marks are simple meshes and decals drawn by `USGWeaponViewComponent` ([WEAPONS.md](WEAPONS.md)).
- Anomaly logging for anti-cheat beyond the per-shot warnings.

## Testing

Unit tests: `Automation RunTests Stormglass` (hitbox ray math and the view-time rules).

Local end-to-end check on a Mac, with a dedicated server and two scripted clients:

```
Tools/netcheck-mac.sh <seconds> <lag ms each way> <lag comp 1|0> <editor|cooked>
```

Client A strafes (`sg.Bot.Strafe 1`). Client B aims at the nearest enemy as it draws it and holds fire
(`sg.Bot.Fire 1`; the bot re-aims every tick, so it has no recoil, and its weapon spread is switched
off so the hit counts measure hit registration rather than the cone) and saves a screenshot every 10 s. `Net PktLag` on both sides sets the round trip.
`CLIENT_A_CMDS="sg.Bot.Aim 2"` makes the strafing client raise and lower its sights every 1.3 s, which
exercises the aim move flag (`sg.Bot.Aim 1` holds the sights up).
The server logs one `SHOT` line per shot: view-time verdict, rewind, whether it hit, whether the same
shot would have hit **without** rewind, and the distance between the rewound hitbox and where the
client drew it (`seenErrCm`, diagnostics only). Rejected shots get a `SHOT` line with their reason.
`PKT_JITTER=<ms>` and `PKT_LOSS=<percent>` add lag variance and loss. `Tools/netcheck-summary.sh`
totals a run, including server corrections the client had to ignore.

Caveats when reading the numbers: the shooter never moves and the target never fires; the target
spends much of a run dead or respawning at rest; and the 10 s screenshots cause short stalls on the
shooting client (the clamped shots).

### Server tick rate on macOS

The Mac dedicated server used to tick at about 54 Hz idle and 15 to 23 Hz once two clients ran on the
same Mac, with under 1 ms of work per frame. `SERVERFRAMES` showed why: the engine frame limiter asked
for a ~16 ms sleep and got it back after 50 to 140 ms. The engine's own `NSActivityUserInitiated`
activity (which stops App Nap) did not help, and neither did `taskpolicy -l 0`; we have not pinned down
which macOS policy throttles the sleeping process, only what fixes it. Two changes in `SGNet`:

- **Latency-critical timers.** At startup a Mac dedicated server begins an
  `NSActivityUserInitiated | NSActivityLatencyCritical` activity. On its own this gives 55 Hz: each
  sleep still returns 1 to 2 ms late, and the engine limiter re-bases on the wake time, so the lateness
  is never made up. `-NoLatencyCriticalTimers` turns it off for A/B tests.
- **Deadline pacer** (`FSGServerTickPacer`, an engine `MaxTickRateHandler`). Frames start on absolute
  deadlines one period apart: it sleeps until a margin before the deadline (the margin adapts to the
  oversleep it measures) and yields for the rest. A frame up to a period late is made up by
  starting the next at once; more than a period behind, it starts a new schedule instead of bursting.
  On its own it gives 40 to 45 Hz (the long sleeps remain). `sg.Server.TickPacer`: -1 default
  (on for Mac servers only), 0 engine limiter, 1 on. Linux servers keep the engine limiter until measured.

Measured with `Tools/netcheck-mac.sh <s> 50 1 cooked`, two clients, same binary, server switches set
with `SERVER_ARGS` / `SERVER_CMDS_EXTRA`:

| Server | Tick Hz per 5 s window, loaded | Fire-rate rejections | Server CPU |
| --- | --- | --- | --- |
| Neither fix (120 s) | 15 to 23 | 38 of 253 shots | 4% of a core |
| Latency-critical timers only (120 s) | 55 | 0 | 6% |
| Pacer only (120 s) | 40 to 45 | 9 of 207 | 8% |
| Both (300 s) | 60.0 in all 63 windows, worst frame 17.4 ms | 0 of 499 | 13% |

The pacer's yield loop costs about 7% of a core at 60 Hz, well inside the 1 vCPU per match budget.
Every dedicated server logs a `SERVERFRAMES` line each `sg.Server.FrameStatsInterval` seconds (default 5) with
the achieved rate, frame and wait times and slow frames; `Tools/netcheck-summary.sh` totals them.
