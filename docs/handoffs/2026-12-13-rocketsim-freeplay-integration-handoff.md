# RocketSim freeplay integration handoff

**Prepared:** 2026-12-13 (UTC)
**Task agent:** `rocketsim-freeplay-handoff` / session `session-5ce60befeb21`
**Checkout:** `C:\mimita-v9`, branch `codex/creative-studio`
**Related work:** `issue-e5a086b0a441` (RocketSim backend integration); build-dispatch failure `issue-80dfb9ab9c5c`; build-wait evidence `issue-17965b2d87bb`.

## Objective and completion bar

Continue the RocketSim-backed Rocket League freeplay integration. The objective is a playable freeplay session where RocketSim/Bullet is the authoritative car and ball physics owner, selected with `MIMITA_RL_PHYSICS_BACKEND=rocketsim`, while MiMITA rendering, networking, audio, replay, Lua and the existing backend remain available.

Do not redo the broad physics survey or redesign the adapter before attempting compilation. Do not claim completion until the dependency and game compile/link, the game launches with the RocketSim selector, runtime events prove RocketSim owns and advances the car and ball, and the existing backend does not apply duplicate forces, impulses, damping, or position corrections. Then run the listed live scenarios and make the session available for human play.

## Current state

### Source work present in the shared checkout

The integration implementation is already present as unverified source. Preserve it; do not reset or revert the dirty tree. Key paths:

- `devscripts/rocketsim_dependency.py` — separately cached RocketSim/Bullet static library build, currently trying GNU C++20.
- `devscripts/game_build_worker.py` — dependency build/link wiring and worker initialization.
- `src/vehicles/rocketsim-backend.h` and `src/vehicles/rocketsim-backend.cpp` — adapter, coordinate/units bridge, arena conversion, 120 Hz RocketSim arena.
- `src/vehicles/vehicle-system.cpp` — backend selector and RocketSim ownership/update path.
- `src/physics/physical-entity.h` and `src/physics/physical-entity.cpp` — skip MiMITA integration/contact work for externally owned entities.
- `src/gamemode/arena-ball.cpp` — ball reset bridge.
- `docs/specs/vehicles/rocketsim-backend-integration.md` — integration specification and current evidence.
- `docs/specs/vehicles/rocketsim-parity.md`, `docs/architecture/naming/canonical-names.md`, `external/rocketsim/README.mimita.md`, `external/rocketsim/PARITY-PLAN.md` — reference and dependency notes.

Build/test infrastructure changes also exist: `devscripts/quality/test_dev_loop_request_delivery.py`, `devscripts/quality/test_dev_loop_watch.py`, `devscripts/quality/test_rl_regression_suite.py`, and `docs/specs/dev-loop/dev-loop.md`. Recheck their current contents and coordination leases before editing. A regression-suite expected-group assertion was corrected; do not treat that as a full gameplay run.

### Build evidence (compile evidence only)

Pinned dependency checkout: RocketSim revision `c2baacb8f4b441dd8505e63c2aeb5a1679b60b02`; compiler `C:\important\msys64\mingw64\bin\g++.exe`.

1. Approved request `build-request-ce3aad4a99f8` was eventually consumed by root daemon PID 20300, attempt `game-dll-20261213T173354571740Z-a7d865`, source generation 26. The dependency compiled 80/105 translation units, then failed under `-std=c++17`: RocketSim requires `std::endian` and the current standard exposed invalid constexpr `Vec` initialization. No archive, MiMITA adapter compile/link, or publication resulted.
2. Strict C++20 attempt `game-dll-20261213T175030999030Z-13652b`, generation 53, compiled 80/105 then failed at `src/Math/Math.cpp:80` because strict C++20 did not define `M_PI`. `build/game/last-attempt.json` currently records this failure, so it is stale relative to the active attempt below. No archive or game publication resulted.
3. GNU C++20 attempt `game-dll-20261213T181532195498Z-ce3c05`, source generation 89, source revision `09ed8a6a195ffc7aa035a0df927562b4264c850018c1c3b00b13448500f85f39`, began RocketSim dependency compilation with `-std=gnu++20 -O2 -pipe`, 105 sources, cache key `fe1802bcf2fb42e9`. At the last direct status check, the root dev-loop still reported the whole-game build as active; the attempt journal had not yet recorded a terminal result. Do not start another build until this shared attempt reaches terminal state.

Evidence files:

- `.dev/build-timings/game-dll-20261213T173354571740Z-a7d865.jsonl`
- `.dev/build-timings/game-dll-20261213T175030999030Z-13652b.jsonl`
- `.dev/build-timings/game-dll-20261213T181532195498Z-ce3c05.jsonl`
- `build/game/last-attempt.json` (previous strict-C++20 failure, not the active attempt)
- `logs/2026-12-13/20261213_171649/dev-loop/events.jsonl` (includes accepted build control event `DEV_CONTROL_2026-12-13T17:33:50.046Z-b9c169bb`, line 72)

The dev-loop status at handoff reported `game-build status=building`, generation 89/revision prefix `09ed8a6a195f`, and one shared build job. Admission noted 100% host CPU in warn mode. A separate resource report for the strict C++20 attempt measured 12 logical CPUs and mean CPU 99.647%, peak 100%. Do not terminate or take ownership of the shared compiler process; confirm the exact process/build identity through dev-loop/evidence tools.

The approved-request incident was traced to daemon discovery/authentication/control reachability before eventual consumption. Relevant code locations identified: `devscripts/dev-loop.py:8656-8669` (`ensure_running` duplicate/unresponsive daemon refusal), `devscripts/dev-loop.py:9950-9957` (control failure), `devscripts/dev-loop.py:3653-3704` (agent-build request handling), `devscripts/dev-loop.py:3350+` (worker startup), and `devscripts/dev-loop-watch.py:773-875` (identity-safe restart/reconciliation). The daemon must fail loudly rather than silently strand approved requests. Existing issue `issue-80dfb9ab9c5c` and the added request-delivery/watcher tests record this investigation.

### Runtime and regression evidence

- No successful RocketSim static archive, game link, or published generation has been verified yet.
- No RocketSim-selected runtime has been launched. There is no evidence yet that RocketSim owns or advances a car/ball, nor that duplicate MiMITA physics operations are suppressed.
- No initial freeplay scenario has been run against RocketSim. No multiplayer sync, deterministic replay, client FPS, or server tick-rate measurement exists for this backend.
- `python -m unittest devscripts.quality.test_dev_loop_request_delivery devscripts.quality.test_dev_loop_watch -v` passed 12 tests in the prior work session.
- `python -m unittest devscripts.quality.test_rl_regression_suite -v` passed 15 tests after the suite expected-group assertion was corrected. This validates suite metadata, not gameplay behavior.
- Existing suite: `devscripts/scenarios/suites/rl_gold_baseline_v1.json`, executable through `devscripts/rl-regression.py`. It has not been run against either backend during this integration attempt.

No runtime events or canonical `events.jsonl` evidence exist for RocketSim ownership yet. Do not invent measurements or assert that it is playable.

## Ordered continuation steps

1. Start the continuation session with `python devscripts/agent-coord.py begin --agent <new-agent-name> --issue issue-e5a086b0a441`, then `sync`, inspect `brain_check`, board, active leases and the latest build state. Read `AGENTS.md`, `docs/ROUTER.md`, the required dev-loop specs, this handoff, and `docs/specs/vehicles/rocketsim-backend-integration.md`.
2. Observe attempt `game-dll-20261213T181532195498Z-ce3c05` to terminal via root dev-loop status and its JSONL. It belongs to the shared build train/request `build-request-be4de10a394a` (agent `rl-contact-plan`); preserve its ownership. Capture the terminal compiler error or success and the matching postmortem. There was no postmortem for the two earlier dependency failures.
3. If GNU C++20 dependency compilation fails, use the exact compiler diagnostic to make the smallest fix. The previous strict-mode `M_PI` error suggests GNU C++20 may address that specific issue, but this remains an unconfirmed hypothesis until the active result. Before changing any whole-game compiler input, follow the build-note, coordination lease, and approved-build protocol. Never invoke the compiler or worker directly.
4. If the dependency succeeds, verify the static archive exists and the adapter TUs compile and link. Fix each real error individually. Confirm the published generation includes the adapter and inspect `game-generation.ready.postmortem`. Do not treat a dependency-only success as game success.
5. Demonstrate dependency cache reuse with a subsequent authorized root-dev-loop build/train and the same cache identity. Do not initiate a second build while one is approved/queued/building.
6. Launch a visible freeplay session through the root dev-loop with `MIMITA_RL_PHYSICS_BACKEND=rocketsim`. First verify from the run journal/build identity that the selected backend is RocketSim and no silent fallback happened. Record run ID, PID, generation/SHA, map/mode and canonical journal path.
7. Inspect ownership and per-tick events. Prove one backend owns each car/ball and MiMITA does not apply additional forces, collision impulses, damping, contacts, or position corrections to RocketSim-owned entities. Add bounded diagnostics at the existing owner if required; do not claim runtime proof without those events.
8. Run existing regression scenarios through the scenario runner against MiMITA and RocketSim, with separate pinned runs/artifacts. Then execute and record these live checks: stationary floor; throttle; boost; floor-to-wall; boost-to-wall; front-wheel landing; rear-wheel landing; powerslide; car-ball hit; rolling and airborne ball; jump/dodge/flip availability. Record expected/actual/assertions and causal `events.jsonl` evidence.
9. Measure deterministic replay, multiplayer synchronization, client FPS and server tick rate. Preserve the MiMITA backend as the default/comparison path. Keep the RocketSim freeplay session available for human play after verifying it is agent-owned and recording its run identity.
10. Update the integration spec, relevant issues and exactly one final changelog with build/run evidence and remaining limits. Validate changelog using `python devscripts/changelog.py --validate <path>`. Finish the coordination session cleanly.

## Build/run safety and ownership

- Root dev-loop is the only builder and live-run authority. Do not run `build.py`, `build_agent.py`, `buildv2.py`, `module-build-worker.py`, a compiler, ccache, or a second dev-loop.
- At handoff, the active build train belongs to `rl-contact-plan` / `build-request-be4de10a394a`; attempt ID is `game-dll-20261213T181532195498Z-ce3c05`. Do not stop it or edit the sealed source revision.
- The integration source files listed above were modified in the prior work and are present in a broadly dirty shared checkout. The new agent should inspect git status and coordination before edits; do not reset, clean, or revert unrelated work. The only safe new edit after the shared build resolves is the specific minimal compiler fix covered by coordination and an approved build request.
- Continue through the build approval protocol, one shared build at a time. Consult `.dev/build-timings/` and `game-generation.ready.postmortem` after each terminal attempt.
- Existing regression tests are source-level checks only; they do not replace live backend runtime proof.

## Unresolved / must not claim

- Root cause of the first C++17 compile failure is confirmed at the compiler diagnostic level; compatibility is not resolved until the archive builds.
- GNU C++20 compatibility, Bullet compilation, archive creation, adapter compilation, linking and independent cache reuse remain unverified.
- The exact first failing stage in the *current* GNU C++20 attempt is unknown until it terminates.
- The daemon failure chain reached eventual request consumption, but each stage through publication must not be claimed as successful: publication did not happen in the earlier attempts and remains pending for the current one.
- RocketSim freeplay launch, ownership, collision, wall driving, landing, powerslide, ball drag, flip availability, replay/network determinism, performance and human acceptance are all unverified.

