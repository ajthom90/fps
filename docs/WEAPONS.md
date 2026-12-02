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
- After `RecoilRecoveryDelay` the view settles back, but only by the kick the player did **not** pull down. Whatever they countered stays countered, so the view never dips below where they were aiming.
- Aiming down sights scales the kick by `AdsRecoilScale`.

## Spread

Each shot lands in a cone whose half-angle is: `HipSpreadDeg`, plus `MoveSpreadDeg` at walking speed, plus `AirSpreadDeg` in the air, plus bloom (`BloomPerShotDeg` per shot up to `BloomMaxDeg`, decaying at `BloomDecayDegPerSec`). Aimed, the base is `AdsSpreadDeg` (zero for the carbine: aimed and still, the first shot goes exactly where the sights point) plus `AdsMoveSpreadDeg` when moving. The point inside the cone is picked from the shot's id, and the crosshair's gap shows the cone.

## Aim down sights

Hold right mouse button or left trigger. Raising the weapon takes `AdsSeconds`; the field of view narrows to `AdsFov`, look speed drops in proportion, and movement is capped at `AimSpeed` (movement tuning). Aiming or firing ends a sprint, and the first shot after a sprint waits `SprintOutSeconds`.

## What the server checks

The server still validates fire rate, ammo, shot origin and view time for every shot, and decides every hit. It does **not** check recoil or spread: the shot's direction comes from the client, as before. The sprint-out delay and the rule that aiming or firing ends a sprint are also applied only by the owning client (the server sees the result as ordinary sprint and aim moves). A cheat that removes recoil would not be caught by this code; that is anti-cheat's job (DESIGN.md §3.3) and a known gap until then.

## Not done yet

Real weapon and arm models with animation, sound, shell casings, particle effects for impacts, per-surface marks, damage falloff, and weapons other than the carbine. Until the weapon has real sights, a dot marks the aim point when aimed.
