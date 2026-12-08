# Rocket League ball-motion FPS: whole-world recovery gather removed

## Task

- Session ID: ses_dadf9de74ffelpxa4P2K6N55WN
- Owner: rl-physics-p0-p6
- Focus: user report "the ball moving tanks FPS"; issue-76c1a6c2ff82, issue-e69d9b2c3837
- Status: complete for the ball-owned frame cost; 240 FPS / 60 Hz gate and stationary dribble remain open
- Date: 2026-12-07
- Branch: codex/creative-studio

## Work performed

Compared the last accepted live run `20261207_231402` (gen 1091/1092, 1 `PERFORMANCE_SPIKE`) against the user's ball-moving run `20261207_220431` (gen 1099, 75 spikes, `Combat::PhysicsEntities` p50 80.2 ms). Split the physics scope, pruned the analytic sphere's world and pair contact candidates through the existing AABB trees, then removed a per-step whole-world triangle gather that fired whenever the awake ball had no contact. Added bounded journal evidence for candidate counts and fixed-step cost, and scenario assertions that fail if any of those regress.

## Exact change

- `src/physics/physical-entity.cpp`
  - Sphere world contacts now query `worldTree` for the sphere AABB instead of scanning the raw chunk candidate list; emits `physics.ball.world` with `chunk_candidates`, `sphere_candidates`, `tested_count`, `contact_count`, `used_world_tree`.
  - Sphere pair contacts query the other body's cached `AABB` tree; emits `physics.ball.pair` with `other_triangles`, `pair_candidates`, `tested_count`, `contact_count`, `used_pair_tree`.
  - Deep-penetration recovery is skipped when the body has no `localTriangles` (the analytic sphere). `recoverDeepPenetration` already returned 0 for that case, so behavior is unchanged; the gather that fed it is gone.
  - Emits bounded `physics.advance_kinematics` (every 60 simulated ticks while the arena ball is awake) with `steps`, `elapsed_us`, `us_per_step`, `entity_us_per_step`, `recovery_skipped_no_mesh`, `awake_dynamic_entities`.
- `src/physics/movement/physics-collision.cpp`
  - `appendChunkTrianglesForAABB` returns no candidates for an inverted/empty query box. Previously `min=FLT_MAX, max=-FLT_MAX` was clamped to the world extent and swapped into the entire world.
- `src/engine/engine-tick-combat.cpp`
  - `Combat::PhysicsEntities` split into `PhysicsEntities::Persistent` and `PhysicsEntities::AdvanceKinematics`.
- Regression contracts:
  - `devscripts/scenarios/rocket_ball_handoff_v1.json`: `physics.ball.world.tested_count <= 128`, `entity_us_per_step <= 2000`, `recovery_skipped_no_mesh >= 1`, handoff `error_m <= 0.2`.
  - `devscripts/scenarios/rocket_dribble_v1.json`: `physics.ball.pair.tested_count <= 128`.
  - New `devscripts/scenarios/rocket_ball_moving_perf_v1.json` (visible mode 73) and suite entry for awake-ball frame attribution.
  - `devscripts/rl-events.py` knows the three new events.

## Evidence and validation

Source and build:

- Gen 1100 `build-request-7651ea337a4a` (sphere world pruning), gen 1101 `build-request-8789a8f0e542` (sphere pair pruning), gen 1102 `build-request-7d882b7820ca` (recovery skip + empty-AABB guard + step-cost sample), gen 1103 `build-request-a8e240f7ccbe` (entity-loop-only sample). All published, all `snapshot_lags_live_tree=false`, no compile or link errors.
- Gen 1102 attempt `game-dll-20261207T223146860551Z-73a659` 47.2 s / 180 s budget; gen 1103 attempt `game-dll-20261207T223516124087Z-c1a458` 59.6 s / 120 s budget. Postmortems in `.dev/build-timings/`.

Runtime evidence, before and after, same genre of route:

| Generation | Run | `AdvanceKinematics` | Assertion result |
|---|---|---|---|
| 1099 | `20261207_220431` live | p50 80.2 ms, max 141.7 ms; 75 spikes | n/a |
| 1101 | `20261207_222646` visible mode 73 | self 15.7 / 28.5 / 62.2 ms | world `tested=2`, pair `tested=10` |
| 1102 | `20261207_223353` visible mode 73 | **max 1.22 ms** | `AdvanceKinematics` 0.6-1.2 ms in 3 spikes |
| 1103 | `20261207_223713` handoff | **max 0.85 ms** | PASS, 8/8 assertions |
| 1103 | `20261207_223735` dribble | max 0.85 ms | PASS |
| 1103 | `20261207_223752` visible mode 73 | **max 1.10 ms** | PASS |

- Fixed-step entity cost on gen 1103: handoff client p50 28.6 us, max 74.9 us; moving client p50 96.7 us, max 185.8 us; server max 456.2 us. The defect was ~8000 us/step plus 255 KB/step of recovery allocations.
- `physics.ball.world` `tested_count` max 2; `physics.ball.pair` `tested_count` max 10; `recovery_skipped_no_mesh` reaches 10 of 10 steps on the client.
- Frame slices on gen 1103 moving run: `frame_avg_ms` p50 3.20, over-budget windows are the three scenario command stalls (3.4 s `EngineTick::AgentCommands`, 202 ms and 249 ms windows), not physics; client `Skybox::Reload` max 0.14 ms, `BoostPads` max 0.96 ms, `VehicleWheels` max 0.28 ms.
- Separate from behavior: gen 1101 `rocket_dribble_v1` still shows the roof ball sliding relative x 0.23 -> 1.32 m with `bounce_count=0`; the current assertion records no vertical bounce and does not capture tangential slip. Recorded as an open assertion gap, not a pass for stationary dribble.

# Decision record

Problem and evidence: a moving ball reduced the client to 8-10 FPS with `Combat::PhysicsEntities` p50 80 ms while an equivalent pre-change run had one spike. The ball-owned cost was traced to three separate paths: the sphere's world contacts scanned raw chunk candidates, the sphere's pair contacts scanned every triangle of the other body, and an awake contact-free sphere gathered every collision triangle in the map each fixed step because its recovery box was built from an empty triangle soup.

Options considered:

1. Cap the fixed-step count or the ball speed so the work cannot run. Rejected because capping hides the cost, changes ball feel and the no-cap requirement, and leaves the same work per step.
2. Keep the chunk-list scan and rely on sleeping. Rejected because keeping it leaves the reported awake-ball scan exactly in place; a moving ball is the awake case by definition.
3. Prune with the existing AABB trees, skip recovery only where it was a no-op, and make empty AABB queries return nothing. Chosen because each change removes repeated work without changing contact results: the world tree and pair tree already hold the same triangles the linear scans tested, and `recoverDeepPenetration` never handled bodies without local triangles.

Why this option: it preserves the exact contact set and ball behavior while removing the repeated work, it reuses the existing generic owners (`worldTree`, per-body cached tree, `appendChunkTrianglesForAABB`) instead of adding a parallel path, and every removal is independently provable in the journal.

Falsifiable check: with the ball awake and moving, `PhysicsEntities::AdvanceKinematics` must stay under 8 ms, `entity_us_per_step` under 2000 us, `physics.ball.world` and `physics.ball.pair` `tested_count` under 128, and `recovery_skipped_no_mesh` at least 1. Gen 1103 meets all four; the pre-fix generation 1101 violated the step bound by 8-60x. If a future change removes the tree query or the empty-mesh skip, the scenario fails even when frames happen to look acceptable.

## Open items

- 240 FPS / 60 Hz acceptance is not claimed. Steady-state p50 is 3.0-3.2 ms, but no clean idle window (no scenario commands) has been recorded yet; the over-budget slices above are command stalls.
- Stationary roof dribble still slides; the scenario assertion needs a tangential-drift bound before it can serve as acceptance.
- Secondary render spikes seen in the gen 1099 live run (`Skybox::Reload`, `BoostPads`, `VehicleWheels`) did not reproduce above 1 ms on gen 1103; keep them under observation.

## Repository impact

| Path | Change |
|---|---|
| `src/physics/physical-entity.cpp` | Sphere world/pair tree pruning, recovery skip without triangle soup, `physics.advance_kinematics` sample |
| `src/physics/movement/physics-collision.cpp` | Empty/inverted AABB query returns no candidates |
| `src/engine/engine-tick-combat.cpp` | Split `Combat::PhysicsEntities` into `Persistent` and `AdvanceKinematics` |
| `devscripts/scenarios/rocket_ball_handoff_v1.json` | Candidate, step-cost, and recovery-skip assertions |
| `devscripts/scenarios/rocket_dribble_v1.json` | Pair candidate assertion |
| `devscripts/scenarios/rocket_ball_moving_perf_v1.json` | New visible awake-ball measurement |
| `devscripts/scenarios/suites/rl_gold_baseline_v1.json` | Suite entry for the moving-ball measurement |
| `devscripts/rl-events.py` | Recognize the three new physics events |

- No headers, no configuration, no schema, no production deployment.
- Unrelated dirty files in the shared checkout were left untouched.
