# Local-player reconcile: actor-collision hard-snap evidence and smoothing fix

Date: 2026-11-28
Issue: issue-f9d02184d3dd
Task: rocket-league-input2 wake for ctx-328af57079b4

## What the report is

Verbatim user report: "the client plaeyr, my own view of m own player, has 0
snappign at all, whatsoevr ... rocket league changelogs we fiugred out it waz lke
not predicting the movment client wasnt predicitng and it was geting raw frmo
the servr? nede to predict and have it be 100% smooth no choppiness".

## Code trace (this activation)

- Local on-foot movement is already client-predicted every fixed 60 Hz tick via
  `physicsMainUpdate` in `src/sim/simulate-tick.cpp:466`, gated by
  `mpLocalGameplaySimulationReady` (`src/network/multiplayer-tick.cpp:1237`).
- The server normally accepts the owning human's reported transform
  (`src/network/movement-validation.cpp:645-697`). It only marks a correction on
  wall-crossing, post-blackout drift, sanity/bounds, or lifecycle mismatch.
- The remaining visible-snap path was `mpReconcileLocalPlayer`
  (`src/network/multiplayer-reconcile.cpp:202-222`): on `NET_STATE_ACTOR_COLLISION`
  and state-flag `NET_STATE_POSITION_CORRECTED` it called
  `mpApplyAuthoritativeTransform`, overwriting `player.pos` + velocity + yaw in a
  single frame. `player.pos` is both the collision root and the render root.
- `config/networkingconfig.json` `local_player_reconciliation.correction_mode`
  and `correction_duration_ms` were loaded by `src/config/networking-config.cpp`
  but never read by the reconciler (dead config).

## Before evidence (measured, no new build)

Run `20261128_203120` (mode payload, 1 local player + 9 NPCs), client journal
`logs/2026-11-28/20261128_203120/client-01/events.jsonl`:

- `actor.collision.reconcile` fired 32 times.
- Per-event one-frame displacement (`error_m`) ranged 0.04 m to 4.89 m; common
  values 0.5-2.0 m (e.g. 21:00:16 err 1.60; 21:00:40 err 1.20/2.04; 21:00:50 err
  4.89; 21:01:12 err 1.88).
- Events arrived in bursts of 3-7 within one second, repeating the same
  authoritative position against different predicted positions, i.e. the local
  prediction was overwritten back to the server transform every frame during
  contact.

This is a confirmed own-body snap source, but it is payload mode, not the
user's exact rocket-league run.

## Fix (authored by body-rig-ads-cont, not this session)

The reconciler now honors `correction_mode`/`correction_duration_ms`
(`src/network/multiplayer-reconcile.cpp`, working-tree change under lease
`lease-25cb576c6a0d`): lifecycle/disagreement stays hard
(`isLifecycleHardApply`), and ordinary drift / actor-collision corrections are
eased with `alpha = 1 - exp(-dt/tau)` where `tau` is the configured duration.
`config/networkingconfig.json` now sets `correction_mode: "smooth"` and
`correction_duration_ms: 120`. `actor.collision.reconcile` and
`movement.position-correction.applied` now carry `reconcile_mode`.

Build: root dev-loop published game DLL generation 831, attempt
`game-dll-20261128T210401975599Z-42b21e`, status ok, 45.258 s total, 30.472 s
compile, 4.349 s link, 0.498 s publish, 4 TUs compiled including
`src/network/multiplayer-reconcile.cpp`. This also restored the shared build
after generation 828 link-failed on the now-defined
`shutdownAnimationFileWatch`/`WeaponData::shutdownWeaponFileWatch` symbols.
Build success proves compilation only, not behavior.

## Review finding (sent to body-rig-ads-cont)

The smoothed set includes `serverPositionCorrection` even when
`ctx.hasPendingServerPositionCorrection` is a `DISAGREEMENT_POSITION_CORRECTION`
(wall-crossing / last-valid-position) event. With `hard_snap_distance` 999 the
`hardApply` gate stays false for those, so a geometry correction will ease over
120 ms and can leave the client briefly inside/behind geometry.
`docs/specs/networking/networking.md:1303-1305` and `:192-195` require actual
server corrections to apply immediately at any distance. Suggested: force
`hardApply` when `applyEventCorrection` is true; smooth only the
`NET_STATE_ACTOR_COLLISION` / `NET_STATE_POSITION_CORRECTED` drift paths.
Also `config/networking/presets/default.json` still says `"hard"` and should be
kept in sync.

## Proof status

Build proof: generation 831 compiled and published. Runtime proof: NOT yet
captured. Required after-run predicate: a client run on generation 831 with
actor contact whose `actor.collision.reconcile` events show
`reconcile_mode: "smooth"` and bounded per-frame `error_m`/step, with no
multi-meter single-frame jumps; compare against the 32-event / up-to-4.89 m
before sample in `20261128_203120`. Owner for the after-run proof remains the
issue owner; this session did not start a competing run or claim behavior
completion.
