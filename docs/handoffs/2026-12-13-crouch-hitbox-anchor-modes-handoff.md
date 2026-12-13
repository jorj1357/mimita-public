# Crouch hitbox anchors and jump strength — continuation handoff

## Task identity

- Issue: `issue-ca8250fd4846` — “Add three crouch hitbox anchor modes and jump-crouch ledge clearance”.
- Rule: `R-MOVE-CROUCH-ANCHOR-01` in `docs/specs/movement/movement.md`.
- Previous agent: `crouch-hitbox-modes`.
- Previous coordination session: `session-cd3f313ba00f`; work session: `work-a1f95f99538c`.
- Date: 2026-12-13.
- Checkout: `C:\mimita-v9`; branch `codex/creative-studio`; base commit `93b972e721c248efcc3f9b45388acd380947eb82`.
- User context: original request is linked as `ctx-79f12f8e31ae` (one matching user message confirmed in the issue recurrence check). The exact follow-up “raise hitbox boundary and keep jump strngth the same” is recorded in the issue discussion.

## User goal and agreed meaning

| Mode | Vertical capsule anchor | Result while crouching |
|---|---|---|
| 1 | Bottom | Existing behavior; lower boundary stays fixed |
| 2 | Center | Capsule shrinks equally above and below its midpoint |
| 3 | Top | Top stays fixed; lower boundary rises |

Mode 3 is now the default in `config/animations/settings.json`. The crouch change must not modify the configured jump impulse or measured launch velocity. Do not promise equal jump apex: the changed collision shape can alter contacts and collision-limited trajectories. The full current contract and decision log are in `docs/specs/movement/movement.md`.

## Current implementation state

Source edits are saved but not yet confirmed compiled. A shared helper computes all three anchors. The configured mode is hot-reloaded and clamped to 1–3. The same shape is routed through player capsule/OBB queries, actor-pair collision, server projectile hit capsules, server NPC/player actor pairs, simulation actors, and debug capsule drawing. Existing `crouch.capsule` observations record anchor geometry and anchor error; crouched jump launch and landing samples were added. Rule comments identify `R-MOVE-CROUCH-ANCHOR-01` in behavior files.

Files edited for this task:

- `config/animations/settings.json`
- `src/physics/movement/crouch-capsule.h` (new)
- `src/entities/player-avatar-animations.h`
- `src/entities/player-avatar-animations.cpp`
- `src/entities/player.cpp`
- `src/physics/movement/actor-pair-collision.h`
- `src/physics/movement/actor-pair-collision.cpp`
- `src/sim/simulate-tick.cpp`
- `src/network/server-npcs.cpp`
- `src/network/server-projectiles.cpp`
- `src/debug/debug-visuals-scene.cpp`
- `src/physics/physics-mini.cpp`
- `docs/specs/movement/movement.md`
- `docs/specs/animations/animations.md`
- `docs/specs/networking/visible-hit-volumes.md`
- `docs/issues/improvement/20261213-add-three-crouch-hitbox-anchor-modes-and-jump-cr-issue-ca8250fd4846.md`
- `docs/changelog/2026-12-13-crouch-hitbox-implementation.md`

Do not revert unrelated dirty files in the shared checkout. The prior lease-release attempt reported that `crouch-hitbox-modes` held no active edit leases; reacquire coordination leases before further edits.

## Build queue and build evidence

There is already build work in flight. Do not start a dev-loop, compiler, or duplicate build request.

1. Previous attempt `game-dll-20261213T175030999030Z-13652b` / request `build-request-352766a7e3f7` failed in the RocketSim dependency at `C:\mimita-reference\rocketsim\src\Math\Math.cpp:80:54` (`M_PI` undeclared under `-std=c++20`). It compiled zero MiMITA translation units and published no generation. Postmortem: `.dev/build-timings/game-dll-20261213T175030999030Z-13652b.json`. It records 1292.686 seconds total against 300 seconds expected, 99.65% mean host CPU, 100% peak CPU, and 557 MB minimum available memory. Failure/resource discussion is in `issue-17965b2d87bb`; dependency work is tracked by `issue-e5a086b0a441`.
2. The RocketSim owner changed `devscripts/rocketsim_dependency.py` to use `-std=gnu++20` at 18:14:56Z. A corrected attempt is running as request `build-request-be4de10a394a`, attempt `game-dll-20261213T181532195498Z-ce3c05`, revision `09ed8a6a195f...`. At the last direct status check (`2026-12-13T18:30:54Z`), `dev-loop.py --status --no-coord` still reported `game-build status=building`, 1 job, 100% host CPU, no live game run. A read-only observer last saw `toolchain_setup` / `dependency.rocketsim_static`, compiled=0, at about 605 seconds elapsed. Files present then were `.dev/build-timings/game-dll-20261213T181532195498Z-ce3c05.jsonl` and `.resource.jsonl`; no terminal summary/postmortem existed at that observation.
3. The immutable source manifest `.dev/build-snapshots/game-dll-20261213T181532195498Z-ce3c05/source-manifest.json` includes `src/entities/player.cpp`, `src/physics/physics-mini.cpp`, and `src/physics/movement/crouch-capsule.h`. The build may compile those changes, but verify its terminal `changed_paths`/`changed_sources`; manifest presence alone is not compile proof.
4. A Mode 3 batch was also sealed at `2026-12-13T18:20:55Z` by `observe-17cb5f`: cold+game targets, 28 changed compiler inputs, queued behind the active build. It includes the crouch files. Inspect `dev-loop.py --status` and the build journal before doing anything else. Let the existing train finish and inspect its exact result before requesting another build.

Published state at last status: game generation 1206; runtime EXE artifact `2026-12-10T19:09:50.806543Z` is stale. No server or client was running. No build or runtime proof for this change is currently claimable.

## Validation already done

- `python devscripts/spec-lint.py --changed --json`: zero errors. Existing warnings were stale review `R-ARM-AIM-01` and missing `luau.api.call`; the crouch rule had no lint errors.
- `python devscripts/check-reference-coverage.py`: 29 declared items consumed, 0 known gaps, 0 missing, 0 missing proof. This does not declare the crouch setting as a reference-domain item.
- Focused `git diff --check`: no whitespace errors; line-ending normalization warnings only.
- No MiMITA source compilation and no runtime test have succeeded yet.
- Changelog: `docs/changelog/2026-12-13-crouch-hitbox-implementation.md`.

## Ordered continuation steps

1. Read `AGENTS.md`, `docs/ROUTER.md`, and this handoff. Run `python devscripts/agent-coord.py --agent <name> sync`; inspect the relevant issue/proof state and current shared build queue. Preserve the existing root dev-loop and checkout.
2. The previous observer `observe_crouch_build` was stopped at handoff after its 10-minute observation window. If this attempt is still active, assign one read-only observer to this exact attempt and continue it to terminal. Read the full timing report/postmortem. Verify whether the crouch translation units were actually compiled and whether a new DLL generation published. Do not infer this from the source manifest alone. Append the measured result to `issue-ca8250fd4846` and the correct build/dependency issue.
3. If the current attempt fails in RocketSim, coordinate with its owner under `issue-e5a086b0a441`; do not edit their dependency file. If it fails in MiMITA source, identify the first failing TU and make the smallest safe fix after acquiring file ownership. The already sealed cold+game batch is pending; do not duplicate it.
4. After a generation containing all crouch compiler inputs is published, use the root dev-loop only. Pin the test to that exact EXE artifact and game generation. Use a real running game/client and its `events.jsonl`; no synthetic unit-only result satisfies behavior proof.
5. Test modes 1, 2, and 3. Capture standing/crouched capsule top, bottom, height, mode, tick and actor ID. Require anchor error `<= 0.001 m`. For mode 3 at `crouchHeightScale=0.5`, confirm the top stays fixed and the bottom rises. Confirm visible capsule and authoritative hit-volume geometry agree for the same actor/tick within `0.001 m` where comparable.
6. Compare mode-1 and mode-3 crouched jump launch velocity under identical movement profile, map, position, and input. Require equal configured impulse/launch velocity; record apex as an observation, not a pass/fail equality requirement. Prove mode 3 clears and lands on a measured ledge whose standing lower-body obstruction blocks the mode-1 control. Verify input → crouch geometry → jump launch → ledge contact → landing causal event order. Check for floor penetration and standing-height hits after crouch takes effect.
7. Verify all three proof tasks and update the issue with run ID, generation/SHA, mode/map, event paths, measured values, pass/fail, and unknowns:
   - Geometry/parity: `task-proof-ba9e82b1f98b`
   - Jump launch velocity: `task-proof-72862f5da84d`
   - Higher ledge clearance: `task-proof-7894725a6634`
8. Update and validate the changelog and rule proof state. Do not close the issue or claim complete until runtime proof is verified (or an explicit justified exemption is recorded) and human review accepts the gameplay feel.

## Known ownership gap

`src/gamemode/disaster-primitives.cpp:678` calls `actorPairCapsuleFor` without forwarding crouch mode, so that physical-contact query may still use default mode 1. This file already contains another agent's unrelated dirty hunk. The previous agent sent ownership questions `msg-9670da166b46` and `msg-3a7a106ffd5c` through the coordinator; no answer was seen before handoff. Check the current owner/lease and preserve their hunk. Under the repository liveness rule, after the unanswered one-build-cycle window, the next owner may take the file lease and apply the smallest disjoint mode-forwarding edit, recording the decision in `issue-ca8250fd4846`.

## Model and work routing requested by the user

The user prefers GPT models for repo reading, exploration, and small self-contained issues. When work requires a long build wait, several build/approval cycles, or extended runtime proof, route the main continuation to an agent/model that can persist through the workflow asynchronously; use DeepSeek if it is available and suitable. Keep long waits out of the main coding agent: use the required read-only observer for one specific build attempt, then resume from its terminal message. Do not select a model that is unavailable or let model routing block the task; record which model/agent owns the continuation and its next event-driven wake.

## Coordination and completion

- Issue was reassigned to `crouch-hitbox-continuation` at 2026-12-13T18:35Z; issue remains open and source unproven.
- Active source-file overlap to recheck: the disaster-primitives physical-contact capsule path above; titlebar/host and RocketSim dependency work also have other owners.
- No active game process was observed at last check. The existing dev-loop run metadata is `20261213_171649`; do not treat it as a live client/server.
- The continuation must append a terminal build result and runtime proof to the issue, maintain one final changelog for its own activation, run `python devscripts/changelog.py --validate <path>`, and end/transfer coordination cleanly.
