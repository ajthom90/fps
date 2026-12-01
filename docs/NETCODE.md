# Netcode (M0 slice)

How player movement, shooting and lag compensation work today. DESIGN.md 3.3 is the requirement;
this file is what is built. Code lives in `Source/SGNet` (generic) and `Source/SGGameplay` (game rules).

## Working decisions

| Question | Decision for now | Revisit |
|---|---|---|
| Movement system | **Character Movement** (CMC). Mover not evaluated yet. | M0 movement spike |
| Replication | **Legacy replication** (the engine default in 5.8.4), no Replication Graph yet. | M0 spike (Iris) |
| Snapshot rate | Characters update every server tick (60 Hz). Adaptive 30 Hz is not built. | M1 bandwidth work |

## Frames

The server numbers every world tick (`USGNetTimeline`). Each character replicates `ServerFrame`, the
frame its state was captured on, together with its movement in the same update.

Before each network flush the server records, per client connection, the first outgoing packet id of
that frame. When a client acks packet *p*, the newest frame whose first packet id is ≤ *p* is the
newest frame that client has received. This is the server's own measurement (packet acks), not a
client claim.

## Movement

- **Own player:** CMC client prediction and server reconciliation. Speed-changing inputs are part of the
  saved move (sprint uses `FLAG_Custom_0`), so client and server simulate the same thing.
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
2. The server checks fire rate (token bucket refilled at the weapon's rate, burst of 3), ammo, reload
   state, and that the origin is within 120 cm of the server's view of the shooter's eyes.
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

Hitboxes (`USGHitboxComponent`) are analytic spheres and capsules. Graybox players have a body capsule
and a head sphere that match their visible meshes exactly.

## Not built yet

- Moving-platform-relative rewind (DESIGN.md: "rewound in the platform's local space").
- Slide, mantle, lean, vault-kick (they follow the sprint pattern).
- Adaptive 30 Hz snapshots, bandwidth measurement, Replication Graph/Iris.
- Projectiles, real tracer/impact VFX (debug lines for now, so Shipping builds draw none).
- Anomaly logging for anti-cheat beyond the per-shot warnings.

## Testing

Unit tests: `Automation RunTests Stormglass` (hitbox ray math and the view-time rules).

Local end-to-end check on a Mac, with a dedicated server and two scripted clients:

```
Tools/netcheck-mac.sh <seconds> <lag ms each way> <lag comp 1|0> <editor|cooked>
```

Client A strafes (`sg.Bot.Strafe 1`). Client B aims at the nearest enemy as it draws it and holds fire
(`sg.Bot.Fire 1`) and saves a screenshot every 10 s. `Net PktLag` on both sides sets the round trip.
The server logs one `SHOT` line per shot: view-time verdict, rewind, whether it hit, whether the same
shot would have hit **without** rewind, and the distance between the rewound hitbox and where the
client drew it (`seenErrCm`, diagnostics only). `Tools/netcheck-summary.sh` totals a run.
