# Local player reconciliation eases server corrections instead of snapping

- Task/agent: `body-rig-ads-cont`
- Date, time, timezone: 2026-11-28T21:15Z, ISO 8601
- Status: implemented and built (game generation 832); runtime smoothness not yet
  proven because the isolated TDM harness froze the local player
- Related issue: `issue-f9d02184d3dd` (canonical), duplicate
  `issue-1022ba201db9`
- User context: `ctx-328af57079b4`

## Requested behavior

The client's own view of its own player must be predicted and 100% smooth, not
raw server positions. Server error is a correction, not a render source.

## Evidence that motivated the change

Read-only analysis of live run `20261128_203120` client-01 (PID 24564):

- 34 `actor.collision.reconcile` events in the journal.
- error_m min 0.035, avg 0.886, max 4.894.
- Only 19 distinct authoritative positions across 34 applies; several repeats
  of an identical authoritative position while the predicted position varied
  (for example `COLLISION_10682`-`10684` repeat `(180.412, 98.902, 844.249)`).

First divergence: `src/network/multiplayer-reconcile.cpp` handled
`serverActorCollision` / `serverPositionCorrection` by calling
`mpApplyAuthoritativeTransform`, which hard-set `player.pos`, `vel`, and `yaw`
on the render transform. The `0.02 m` gate fired on sub-decimetre error, so the
locally seen body teleported in one frame.

## Code changes

### `src/network/multiplayer-reconcile.cpp`

- Ordinary drift and actor/position corrections now ease `player.pos` toward the
  authoritative target using `1 - exp(-dt / correction_duration)` instead of a
  one-frame teleport. Velocity and yaw stay locally predicted.
- Lifecycle snaps (spawn, respawn, teleport, reconnect, post-gap resync,
  catastrophic divergence) keep the immediate path. An error beyond
  `hard_snap_distance` also stays immediate.
- Correction events now include `reconcile_mode` (`hard` / `smooth`) and the
  `applied` position.
- Added a once-per-second `local.reconcile` structured event with
  `max_frame_delta_m`, `snap_frames` (frame delta > 0.5 m), `corrections`,
  `hard_corrections`, `smooth_corrections`, and `max_correction_error_m`.

### `config/networkingconfig.json`

- `local_player_reconciliation.correction_mode`: `hard` to `smooth`.
- `correction_duration_ms`: 100 to 120.

## Build and runtime evidence

- Build `build-request-768e19d83c94` auto-approved (`auto:resource_pressure_idle`)
  and published game generation 832, DLL sha256 `dcaf6067...`.
- Generation 831 isolated run `20261128_210605` emitted
  `actor.collision.reconcile` with `"reconcile_mode":"smooth"`, proving the
  smooth path was loaded.
- Generation 832 isolated run `20261128_211210` emitted 119 `local.reconcile`
  windows, proving the telemetry works.

## Not proven / limitation

The generation-832 isolated TDM client local player was dead and frozen for the
whole run (`network.local-player.health-state` `dead=true`,
`spawn_generation=6`, `movementSimulationTick` stuck at 1762, `player.pos`
constant, `max_frame_delta_m=0`), so no live correction was exercised. The older
live run is on an un-restarted EXE/DLL and cannot prove the new path.

## Next exact step

Run one scenario where the local player survives and contacts an NPC (single
spawned NPC on a flat map, or a health/survival flag), then require
`local.reconcile` with `smooth_corrections>0` and `snap_frames=0`, plus
`actor.collision.reconcile` events whose `applied` position is strictly between
`predicted` and `authoritative` and whose error decays across successive
windows. Do not close `issue-f9d02184d3dd` until that proof exists.

## Shared-build note

Generation 829 failed to link because `shutdownAnimationFileWatch()` and
`WeaponData::shutdownWeaponFileWatch()` had internal linkage. That fix was
applied by `npc-cost-and-measurement` in `src/entities/player-avatar-animations.cpp`
and `src/combat/weapon-json-config.cpp`; this agent only observed and recorded
it, and did not edit those leased files.
