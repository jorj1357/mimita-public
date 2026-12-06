# Horde Effect Scopes and Visible Containment Test

# Task

- Task ID: session-dee3335221b9
- Session ID: session-dee3335221b9
- Owner: juggernaut-horde-performance
- Focus: isolate client effects cost and make the NPC block containment regression visible
- Summary: Added two nested performance scopes in the existing effect render owner. Repaired the NPC containment scenario's false pass by replacing online-discarded local spawn commands with the server-authoritative `npc_spawn` path and requiring positive server NPC simulation plus client receipt before its containment assertions. The corrected scenario passed visibly on run `20261205_192908`; full journal replay passed, and four independent oracle mutations (NPC count 100000 plus injected reset, penetration, and stuck events) were rejected. This is scoped NPC-map-soak evidence: the NPC was not spawned beside the probed wall, and the player/NPC bounce-to-wall and reconciliation route remains uncovered. DLL generation 1048 is published; Horde 240-FPS and server 60-Hz gates remain failed/unproven.
- Status (updated 2026-12-05): prior published build PASS; latest diagnostic scope source build PENDING; visible launch PASS; Horde gameplay PASS; performance FAIL; scoped NPC map-soak regression PASS; exact player/NPC bounce and networking regression NOT TESTED; release-ready BLOCKED
- Date, time, timezone: 2026-12-05T19:05:40+00:00
- Branch: codex/creative-studio
- Base commit: a8c06f537021f34d0bb5af0a99d67b5b8013906c
- Final commit: a8c06f537021f34d0bb5af0a99d67b5b8013906c

# Pre-existing changes

- The shared checkout already contained unrelated dirty changes, including RL physics work, server instrumentation, specifications, and prior changelogs. Those edits were preserved.
- This session's source/config changes are limited to `src/effects/effect-part-render.cpp` and `devscripts/scenarios/npc_wall_containment_v1.json`; issue reviews were appended through `agent-coord` to `issue-8bfc1ca56222` and `issue-d9a6456bcf78`. The issue review records the false pass in run `20261205_191006` and the corrected visible scenario evidence.

# Specification alignment

- References: `docs/specs/performance/performance.md`, `docs/specs/performance/culling-and-work-avoidance.md`, `docs/specs/dev-loop/scenario-input-recording.md`, `docs/workflows/runtime-scenario-validation.md`, and the existing collision regression `docs/regressions/collisions/npc-wall-containment-REG-2026-11-03.md`.
- The new scopes measure the existing effect-pool render and nested decal/blood pass without changing rendering or gameplay behavior.
- The NPC containment scenario retains its prior setup/assertions and now requests a visible window. This does not add the missing player-to-NPC bounce-to-wall route.

# Exact implementation changes

- `src/effects/effect-part-render.cpp:21`: added `#include "perf/perf-spike.h"` before `#include "world/texture-store.h"`. The earlier `perf/perf.h`/`Perf::ScopedTimer` instrumentation did not reach the journaled scope stream and was replaced.
- `src/effects/effect-part-render.cpp:460`: added `MIMITA_PERF_SCOPE("EffectPartSystem::Render");` at entry to `EffectPartSystem::render`.
- `src/effects/effect-part-render.cpp:785`: added `MIMITA_PERF_SCOPE("EffectPartSystem::Decals");` before decal and blood processing. These diagnostics-only nested scopes are intended to appear in `performance.resource-window.scopes`; the current source revision has not yet been built.
- `devscripts/scenarios/npc_wall_containment_v1.json:4,24-31`: reworded coverage to an online server-authoritative map NPC soak; removed four `npc_spawn_legacy` commands that are dropped while multiplayer is active; added `npc_spawn 1`; added positive `npc.server-phase-window.npc_count >= 1` and `client.npc.viewport-window.remote_npcs >= 1` assertions; retained the closed-solid probe and added absence of `npc.collision.stuck` alongside reset/penetration checks. Visibility remains `visible`.
- `docs/issues/bug/20261120-juggernaut-67-npc-runtime-misses-60-hz-and-240-f-issue-8bfc1ca56222.md:1439,1461`: appended the client scope breakdown and generation 1048 build/postmortem evidence.
- `docs/issues/bug/20261205-player-gets-trapped-in-geometry-after-npc-contac-issue-d9a6456bcf78.md:14,22`: appended the existing scenario coverage gap and visible-runtime configuration update. The user's original quote remains unchanged.

# Build evidence

- Approved request: `build-request-068d2c317ff3`; build note `32fb3865f838` attached.
- DLL attempt: `game-dll-20261205T185905599117Z-35dbcb`; published generation 1048; source revision `56a2ba724928b64b2a442f8bd2f88255046131864a2642b62657b8a962708963`.
- Source snapshot SHA matched live `src/effects/effect-part-render.cpp`; `build/game/current.json` reported generation 1048/status `ok` and the expected changed source.
- Build passed in 48.968 s: compile 23.203 s, link 7.969 s, validation 1.750 s, publish 1.016 s; 2 compiled and 728 skipped; no compiler/link/publish errors.
- Timing and embedded postmortem: `.dev/build-timings/game-dll-20261205T185905599117Z-35dbcb.json`. No standalone `game-generation.ready.postmortem` file was present.
- Postmortem resource evidence: 43 samples over 48.937 s, mean host CPU 83.51%, peak 99.9%, minimum free memory 1085.7 MB. It recommends moving concurrent builds/tests off the critical path or scheduling off-peak. The next visible Horde workload was deferred to avoid adding load to the live user-owned run.

# Runtime and regression evidence

- Existing diagnostic candidate run `20261205_181356` remains a performance failure, not proof for generation 1048. Its visible window was unfocused. Across 68.8083 s it recorded 3,007 client frames, all over 4.167 ms (minimum 6.8383 ms, maximum 202.7215 ms), and 2,415 server ticks, 2,183 over 16.667 ms, with rate 22.1807–59.9704 Hz and simulation drift -28,951.813 ms. The persisted report is `logs/2026-12-05/20261205_181356/perf-goal-gate.json`.
- The earlier visible scenario run `20261205_191006` was a false pass: server and client journals had zero NPCs; `npc_spawn_legacy` terminal completion did not mean an NPC spawned because `ProcessNpcSpawnCommands` drops local spawn requests online. It did not exercise containment.
- Corrected visible scenario run: `20261205_192908`. EXE build ID `2026-12-05T18:06:42.732797Z:c35c94ba93ff3647865232197772c317b858f479a9e48e710c9dce0778dd6fbd`; server NPC state reported DLL generation 1048; map `dust2cyberiav4`; client PID 2680 had a nonzero main window handle. Server journal `logs/2026-12-05/20261205_192908/server-01/events.jsonl` contained 69 `npc.server-phase-window` records with `npc_count=1` after spawn. Client journal `logs/2026-12-05/20261205_192908/client-01/events.jsonl` contained 67 viewport windows and ended with `remote_npcs=1`, `model_loaded=true`; the block probe returned `inside_closed_solid=true`. Scenario assertions all passed: probe, positive server count, positive client receipt, and no reset, penetration, or stuck events. Both journals together contributed 20,192 records to assertion replay. The scenario passed all six assertions.
- Mutation checks against those exact journals changed the required server NPC count to 100,000 and independently injected `npc.pose.reset`, `npc.pose.penetration`, and `npc.collision.stuck`; each mutation caused the oracle to fail. These are assertion/evidence mutations, not gameplay-code mutations.
- Coverage limit: this run tested a moving authoritative NPC elsewhere on the map while probing the reported block. It did not spawn an NPC at that block, drive the player into an NPC near a wall, compare player authoritative/replicated containment, or measure position-correction convergence. Those collision/network checks remain NOT TESTED.

# Gates and next step

- Build: PASS for DLL generation 1048.
- Launch: NOT TESTED on generation 1048.
- Gameplay: NOT TESTED on generation 1048.
- Performance: FAIL on prior pinned diagnostic candidate; no generation 1048 measurement.
- Regression suite: PASS for the corrected visible NPC map-soak scenario only, including an assertion mutation kill. Exact player/NPC/wall contact, player containment, client/server reconciliation bounds, stale/repeated correction checks, and corresponding negative controls remain NOT TESTED.
- Release-ready: BLOCKED.
- Next: continue with a pinned visible Juggernaut Horde candidate and measure rendered uncapped frames plus authoritative tick durations/count/late/missed/drift on the same 60-second window. Separately capture and replay the reported player/NPC/wall contact route, spawn NPCs at controlled block-adjacent points through a server-authoritative path, add per-tick actor and reconciliation assertions, and kill controlled collision/network mutations before treating the regression gate as passed.


# Pinned visible Horde measurement and current build state (2026-12-05)

- Visible, unfocused isolated dev-loop Horde run `20261205_193453` pinned EXE build `2026-12-05T18:06:42.732797Z:c35c94ba93ff3647865232197772c317b858f479a9e48e710c9dce0778dd6fbd` and DLL generation 1048 (SHA-256 `92267d470f9cd847a9f8fabc1e622cc38b85cd834ad032631194965c402e3218`), map `dust2cyberiav4`, 99 NPCs plus one player. Workload showed 48 spawn, 2,767 movement, 745 pursuit, and 1,409 combat/shot events across 63 common windows; match remained active. Host: HP Victus 15-fa1xxx, i5-13420H (8 cores/12 logical), 16.8 GB RAM, RTX 4050 Laptop GPU, 1920x1080 display reporting 144 Hz. Software throughput was measured separately from display presentation.
- Measurement window 64.178 s, `19:35:41.886Z`–`19:36:45.903Z`, with 129 visible-window observations. Gate failed: only 3,370 frame records (goal needs at least 14,400); all 3,370 exceeded 4.167 ms; min 4.8579 ms, max 269.2132 ms. Window was visible but unfocused. Do not infer display-presentation rate from these software frame samples.
- Same-window server sample: 1,961 tick records, 1,697 over 16.667 ms, measured rate 11.6413–60.4027 Hz across 63 windows, 1,847 dropped steps, simulation drift -32,010.4087 ms. It failed the 59.9–60.1 Hz and complete per-tick gates.
- Full raw samples and identity: `logs/2026-12-05/20261205_193453/perf-goal-gate.json`; run manifest `logs/2026-12-05/20261205_193453/run.json`; journals in `client-01/events.jsonl` and `server-01/events.jsonl`.
- Frame resource-window leads include `Rendering::Effects::EffectParts` 7,093.0 ms cumulative, `Rendering::Actors::NetworkEntities` 5,153.6 ms, and `Network::RemoteEntities` 4,919.8 ms over 56 windows. These are measured cumulative scopes, not a complete causal decomposition. The effect subscopes in the prior candidate were missing; current source instrumentation is queued but unbuilt.
- Current diagnostic build request `build-request-006825b643ed` remains proposed. Another agent's request `build-request-d5f2df9f5147` remains approved, and earlier auto-policy measured 909.8 MB free (below 1,024 MB floor); no competing build was started.
- The final scenario config uses one authoritative NPC (`npc_spawn 1`) and confirms one server NPC plus one replicated client NPC. It still does not exercise the exact player bounce into a wall, verify per-tick actor-vs-solid exclusion, or bound reconciliation/correction errors. That gate remains NOT TESTED.


# User priority clarification and collision-route authorization (2026-12-05)

- Priority is now explicit in the attached goal objective: rendered-client 240 FPS and authoritative 60 Hz are primary; the geometry/network regression is secondary but remains required before release.
- The user authorized us to construct and run the player/NPC/wall route ourselves in visible Juggernaut Horde on `dust2cyberiav4`. This issue-scoped authorization is recorded in `docs/specs/dev-loop/scenario-input-recording.md`; it applies to `issue-d9a6456bcf78` and does not change the default requirement for human-recorded collision cases elsewhere.
- `docs/specs/performance/performance.md:509` now records performance priority 1 and containment/network priority 2 as a required release gate.
- `docs/specs/dev-loop/scenario-input-recording.md:730-732` records the user-authorized scoped exception and preserves the requirements for actual authoritative collision execution and complete per-tick/client-server evidence.
- No implementation or runtime test was performed after this clarification. Build request `build-request-006825b643ed` remains proposed behind peer request `build-request-d5f2df9f5147`; free RAM was 902 MB, below the 1,024 MB policy floor.

- The user priority and controlled-repro authorization were also appended to the existing issue discussions: `issue-8bfc1ca56222` (performance) and `issue-d9a6456bcf78` (player/NPC geometry and networking).

- Latest coordination/resource check at 2026-12-05T20:03Z: peer request `build-request-d5f2df9f5147` remains queued for dev-loop startup, own request `build-request-006825b643ed` remains proposed, and available physical RAM is 601 MB. No build or added test run was started under these conditions.


# Common-window Horde networking evidence (2026-12-05)

- Read all rotated client/server journal segments for the same 64.178-second window (`2026-12-05T19:35:41.886Z`–`19:36:45.903Z`) on run `20261205_193453`. The visible client recorded 15 `client.snapshot.chunk-timeout` events; each sampled timeout expected 17 chunks but had received 7 before the 1000 ms deadline. It recorded 55 `actor.collision.reconcile` events with `error_m` min 0.0777 m, median 1.2409 m, and max 6.5549 m; 40 events were at least 0.5 m and 17 were at least 2 m.
- In that same interval the client had zero `network.client.snapshot.gap` and zero `movement.position-correction.applied` events while `network.metrics.window` reported `Connected`. These absences do not clear the observed chunk timeouts and actor corrections. This run is a network regression FAIL signal, not proof of the reported NPC-to-wall contact route or a diagnosis of cause.
- Existing client reconciliation uses a 0.5 m correction-log threshold; default `hard_snap_distance` is 999.0. No threshold was changed. Event evidence was appended to both `issue-8bfc1ca56222` and `issue-d9a6456bcf78`; journals are `logs/2026-12-05/20261205_193453/client-01/events.jsonl` and rotated server segments under `server-01/`.

- Updated the attached goal objective's network gate and `docs/specs/dev-loop/scenario-input-recording.md:734` with issue-scoped fatal oracles: any `client.snapshot.chunk-timeout` or `network.client.snapshot.gap`, and any `actor.collision.reconcile.error_m >= 0.5 m` (existing code logging threshold), fails. Other transport/reconnect errors, persistent disagreement, and unknown/inside geometry remain failures. This derives from the user's request and run `20261205_193453`; the persistent scenario implementation still needs these assertions and mutation checks. The update was appended to `issue-d9a6456bcf78`.


# Normalized client self-time profile (2026-12-05)

- Within the 64.178-second common window, 56 `performance.resource-window.scopes` windows covered 3,360 sampled frames. Exclusive self time per sampled frame: `Rendering::Effects::EffectParts` 2.111 ms; `Rendering::Actors::NetworkEntities` 1.534 ms; `Network::RemoteEntities` 1.464 ms; `Rendering::Actors::PlayerBody` 1.193 ms; `PlayerAnimation` 1.110 ms; `EffectPartSystem::Update` 1.107 ms; `Swap` 1.039 ms; `Audio::StartSound` 0.768 ms. The scopes are measured costs and not a causal explanation; parent/child scopes should be evaluated as exclusive self time. The 56-window mean `frame_average_ms` was 18.588 ms. The first three independent phase scopes alone total about 5.11 ms/frame, above the 4.167 ms goal. Detailed effect-render/decal attribution awaits the queued diagnostic build note `099bdf6a3006`.

- The same window's 63 `client.actors.budget` records kept `remote_npcs=99` in every sample; `npcs_drawn` was median 29 (range 0–95), with median distance bands near/mid/far of 1/5/5. Existing render culling therefore draws a subset while `Network::RemoteEntities` still measures 1.464 ms/frame. This is a lead for later rendering/presentation profiling, not an optimization claim; the source and measured result were appended to `issue-8bfc1ca56222`.
