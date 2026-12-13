# Crouching raises the lower hitbox boundary

## Task

- Issue: `issue-ca8250fd4846`
- Session: `session-cd3f313ba00f`
- Owner: `crouch-hitbox-modes`
- Rule: `R-MOVE-CROUCH-ANCHOR-01`
- Summary: Added three selectable crouch capsule anchors, defaulted crouch to the top anchored mode, and added bounded geometry/jump evidence without changing jump force.
- Status: Source and spec edits saved; build blocked before MiMITA compilation by a RocketSim dependency error. Runtime proof pending.
- Date: `2026-12-13T18:16:52Z`
- Branch: `codex/creative-studio`
- Base commit: `93b972e721c248efcc3f9b45388acd380947eb82`
- Final commit: not committed

## Decision record

- Problem and evidence: The existing crouch capsule shrank while keeping its lower boundary fixed. The user specified three anchors and clarified: “raise hitbox boundary and keep jump strngth the same”. The previous shared build failed before compiling MiMITA sources, so gameplay evidence is not yet available.
- Options considered:
  1. Keep mode 1 as the default and require a manual config edit to raise the boundary. Rejected because it would leave the requested behavior inactive by default.
  2. Default to mode 3 (top anchored), leave modes 1 and 2 selectable, and keep jump velocity unchanged. Chosen because this directly implements the requested raised boundary while preserving the existing jump force.
  3. Increase jump impulse. Rejected because the user explicitly asked to keep jump strength the same.
- Chosen behavior: mode 1 bottom anchored, mode 2 center anchored, mode 3 top anchored. Mode 3 raises the capsule's lower boundary while holding its top fixed. It is the default. The crouch change does not modify the jump impulse or launch velocity; collision-limited apex may vary with the changed shape.
- Durable decision: `docs/specs/movement/movement.md`, rule `R-MOVE-CROUCH-ANCHOR-01`, Decision log dated 2026-12-13.
- Falsifiable check: A pinned runtime journal must show the selected mode and `anchor_error_m <= 0.001`; mode 3 must have a higher sampled bottom and unchanged top; matched mode 1/mode 3 jump trials must show equal launch velocity; the mode-3 trial must land on a measured ledge that mode 1 cannot clear; client/server geometry must agree within `0.001 m`.

## Implementation

- `src/physics/movement/crouch-capsule.h`: shared capsule geometry for the three vertical anchors.
- `config/animations/settings.json`, `src/entities/player-avatar-animations.h`, `src/entities/player-avatar-animations.cpp`: hot-reloaded mode setting, default 3, validation, and `anim.settings.loaded` field.
- `src/entities/player.cpp`: applies the selected anchor to player capsule and OBB.
- `src/physics/movement/actor-pair-collision.h/.cpp`, `src/sim/simulate-tick.cpp`, `src/network/server-npcs.cpp`, `src/network/server-projectiles.cpp`: forward the selected crouch geometry into actor collision and authoritative projectile hit capsules.
- `src/debug/debug-visuals-scene.cpp`: draws the same actor-pair capsule geometry.
- `src/physics/physics-mini.cpp`: records crouched jump launch velocity and landing observations using `crouch.capsule`.
- Specs updated: `docs/specs/movement/movement.md`, `docs/specs/animations/animations.md`, `docs/specs/networking/visible-hit-volumes.md`.

## Build and validation evidence

- Build request `build-request-352766a7e3f7` ended failed as attempt `game-dll-20261213T175030999030Z-13652b`, generation 1206.
- The first error was `C:\mimita-reference\rocketsim\src\Math\Math.cpp:80:54`: `M_PI` was not declared. The dependency phase failed with `compiled: 0`; no MiMITA translation unit was compiled, no DLL was published, and no runtime started.
- The attempt took `1292.686 s` against a `300 s` budget. Postmortem reports mean host CPU `99.65%`, peak `100%`, and minimum available memory `557 MB`. Full report: `.dev/build-timings/game-dll-20261213T175030999030Z-13652b.json`. Failure/resource issue: `issue-17965b2d87bb`; dependency owner issue: `issue-e5a086b0a441`.
- `python devscripts/spec-lint.py --changed --json`: zero errors. Existing warnings: stale review for `R-ARM-AIM-01` and missing `luau.api.call`; no crouch-rule errors.
- `python devscripts/check-reference-coverage.py`: 29/29 declared items consumed; zero known gaps, missing items, or missing proof.
- Focused `git diff --check`: no whitespace errors; only line-ending normalization warnings.
- No successful build, runtime trial, or human acceptance is claimed. Three proof tasks remain open: `task-proof-ba9e82b1f98b`, `task-proof-72862f5da84d`, `task-proof-7894725a6634`.

## Remaining work

Wait for the current approved shared build to finish; its immutable manifest contains the crouch sources. If it publishes, run pinned mode 1 and mode 3 gameplay trials and verify capsule geometry, launch velocity parity, ledge clearance, and client/server agreement from the exact runtime journals. Measure apex but do not require equal apex where collision contacts differ. Do not mark the behavior done until those runtime proof tasks verify.

## Continuation handoff

- Created `docs/handoffs/2026-12-13-crouch-hitbox-anchor-modes-handoff.md` with the in-flight build/train state, exact implementation paths, open proof tasks, the disaster-primitives ownership gap, and the user's model-routing preference.
- Durable top-level continuation wake: `wake-bd44f5894ee0` (`crouch-hitbox-continuation`), launched through the OpenCode wake adapter. The active build remained `game-dll-20261213T181532195498Z-ce3c05` at the last status check; the new agent must inspect its terminal state before any build request.
- `issue-ca8250fd4846` was assigned to `crouch-hitbox-continuation` for the remaining build and runtime proof.
- No build, runtime, or human-acceptance proof is added by the handoff.
