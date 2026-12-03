# Weapon handling

How firing feels, and which part of the code owns what. Numbers live in `Content/Data/Tuning/Weapons/<Weapon>.json` and are read by client and server, so a tuning change needs no recompile.

## Who owns what

| Part | Code | Runs on |
|---|---|---|
| Fire rate, ammo, reload, hit validation, lag compensation | `USGHitscanWeaponComponent` (see [NETCODE.md](NETCODE.md)) | server, predicted by the owning client |
| Recoil, spread, aim down sights, sprint-out delay | `USGHitscanWeaponComponent` (`UpdateHandling`) | owning client |
| Slower movement while aiming | `USGCharacterMovementComponent` (`bWantsToAim`, a predicted move like sprint) | client and server |
| Weapon motion in first person, field of view, muzzle flash, tracers, bullet marks | `USGWeaponViewComponent` | clients only, cosmetic |

## Recoil

Design pillar: clear patterns, low randomness (DESIGN.md §4.2).

- Each shot of a burst kicks the view by the next entry of `RecoilPitchPattern` (up) and `RecoilYawPattern` (right, negative for left), in degrees. Past the end, the pattern loops from `RecoilLoopStart`. It starts over after `RecoilResetSeconds` without a shot. The pattern is fixed, so it can be learned.
- The kick moves the **real view**: the next shot goes where the weapon now points, and the player controls a burst by pulling against it.
- After `RecoilRecoveryDelay` the view settles back, but only by the kick the player did **not** pull down. Whatever they countered stays countered, so the view never dips below where they were aiming. It never settles while the trigger is held with rounds left, so a long frame between two shots cannot drop the view mid-burst. `RecoilRecoveryDegPerSec` sets the pace: about 0.7 s back from a whole magazine, 0.5 s from a short burst.
- Aiming down sights scales the kick by `AdsRecoilScale`.

## Spread

Each shot lands in a cone whose half-angle is: `HipSpreadDeg`, plus `MoveSpreadDeg` at walking speed, plus `AirSpreadDeg` in the air, plus bloom (`BloomPerShotDeg` per shot up to `BloomMaxDeg`, decaying at `BloomDecayDegPerSec`). Aimed, the base is `AdsSpreadDeg` (zero for the carbine: aimed and still, the first shot goes exactly where the sights point) plus `AdsMoveSpreadDeg` when moving. The point inside the cone is picked from the shot's id, and the crosshair's gap shows the cone.

## Aim down sights

Hold right mouse button or left trigger. Raising the weapon takes `AdsSeconds`; the field of view narrows to `AdsFov`, look speed drops in proportion, and movement is capped at `AimSpeed` (movement tuning). Aiming or firing ends a sprint, and the first shot after a sprint waits `SprintOutSeconds`.

## What you see

`USGWeaponViewComponent` draws all of it, on clients only, and none of it changes where shots go.

- **The rifle in first person** sits at `HipOffset` and moves to `AimOffset`, where the top of its front post and the tops of its rear sight are on the eye line, so the post marks the centre of the screen. It trails the view when turning, bobs with the stride, kicks back and up on each shot, lowers and turns aside in a sprint and tips up during a reload.
- **Muzzle flash:** a small bright shape at the muzzle and a point light for `FlashSeconds`. The light is `FlashLumens` and does not light the fog; it is kept low because interiors are dim and a strong flash whites out a nearby wall. Aimed, the flash is drawn smaller so it does not hide the target.
- **Tracers:** a streak from the muzzle to where the shot stopped. From behind your own rifle it is nearly end-on, a short line near the crosshair; other players' tracers are seen from the side.
- **Bullet marks:** a decal where a shot stops on the world, lasting `MarkSeconds` and fading over the last 3 s: a chipped crater on masonry (`M_SG_BulletMark`) or a bright dent on steel (`M_SG_BulletMarkSteel`), picked from the piece the shot's own trace stopped on (see [ART.md](ART.md)). A remote player's shot is traced again locally for this, as it already was for the mark's normal; the server's hit logic is not involved. At most 256 are alive in a world; the oldest goes first. A mark reaches 6 cm into and out of the surface. **Drawn-only trim** (door frames, plinths, copings, beams, pipes, handrails, stair treads) has no collision, so no trace stops on it and shots pass through it; for the mark, the weapon view asks `USGBlockoutSubsystem::FindDetailOnPath` which drawn piece the shot's straight path met first (a plain test against each piece's box or cylinder, nothing to do with collision), and marks that piece on the face it was hit on, with the mark its own surface takes: a bright dent on a steel door frame, beam, pipe or tread, a chip on a concrete plinth or coping. That mark is shallow (2.5 cm), so it stays on the trim. If the trim stands on the surface the shot stopped on (within 12 cm, or a tread over its stair's hidden ramp), that is the shot's one mark. If it is further out (a beam under a roof, a pipe off a wall, a handrail in the open), the shot went through it: the trim keeps its mark and the surface behind gets its own. The owner's path starts at the first-person muzzle, a few centimetres from the eye the shot is really traced from, so a shot fired past the very edge of a frame can mark it. Without the treads (`sg.Blockout.StairDetails 0`) a stair's mark still reaches 14 cm from the hidden ramp. Seen once in the game (2026-12-03, `Tools/demo/run.sh marks`, frame `marks-trim` in [maps/tidewall/shots/rain-2](maps/tidewall/shots/rain-2)): a burst at a drawn-only steel door jamb that caps a concrete wall's end left steel marks on the jamb's face, where the trace itself stopped on the concrete a centimetre behind. The other cases here (trim further out than 12 cm, a tread over its ramp, concrete trim, a remote player's shot) have not been looked at. Where a sliding door is stowed inside its wall the two share the same faces, and the mark is whichever the trace meets first.

## Checking it

`Tools/demo/run.sh weapon` plays a scripted test in a standalone game and logs the view before every shot (see [Tools/demo/README.md](../Tools/demo/README.md)). Measured on 2026-12-02 with the tuning in `Carbine.json`:

- A 30-round magazine from the hip climbs 15.5° (10.8° aimed), each shot adding exactly its pattern entry, and wanders no more than 1° sideways. Left alone, the view then returns to where it started.
- A magazine fired straight up stays at the pitch limit (89.9°) and does not dive afterwards.
- Aiming reaches the 62° field of view in 0.2 s and walking speed falls from 450 to 270 cm/s.
- Spread from the hip is 0.8° standing and 2.2° strafing at walking speed; aimed and still it is 0, plus 0.036° of bloom per shot.

Frames are in [maps/tidewall/shots/weapon-1](maps/tidewall/shots/weapon-1). `Tools/demo/run.sh marks` fires a burst into a steel drum and into a concrete pipe bank; its frames are in [maps/tidewall/shots/rain-1](maps/tidewall/shots/rain-1).

## What the server checks

The server still validates fire rate, ammo, shot origin and view time for every shot, and decides every hit. It does **not** check recoil or spread: the shot's direction comes from the client, as before. The sprint-out delay and the rule that aiming or firing ends a sprint are also applied only by the owning client (the server sees the result as ordinary sprint and aim moves). A cheat that removes recoil would not be caught by this code; that is anti-cheat's job (DESIGN.md §3.3) and a known gap until then.

## Not done yet

Real weapon and arm models with animation, sound, shell casings, particle effects for impacts, marks for surfaces other than masonry and steel, damage falloff, and weapons other than the carbine. Until the weapon has real sights, a dot marks the aim point when aimed.
