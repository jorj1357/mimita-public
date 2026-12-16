# Vehicle Match closeout: partial Gate 2, preserved baseline, and server-tick performance optimizations

## Task

- Task ID: vehicle-ai-closeout
- Session ID: opencode / vehicle-ai-closeout
- Focus: issue-e861af9f7a13 — close out Vehicle Match with partial Gate 2 acceptance recorded, preserved generation 1334 baseline, clean-checkout reproducibility, attributable commits, and measured server-tick optimizations with no reduction in physics/AI/match correctness.
- Status: Partially human-accepted; optimized and regression-verified.
- Date, time, timezone: 2026-12-16T17:45Z
- Branch: current shared checkout branch (`codex/creative-studio`)
- Base commit: f5acee863 (clean-checkout verification evidence)
- Final commit: this documentation/evidence commit plus attributable code commits `6e48331c2`, `2877e2a76`, `c2bbf84a1`, `f5acee863`, `fad492a7d`, `304176a9b`, `a35f9d278`.

## Pre-existing changes

The shared checkout carried concurrent creative-platform/C07/C08/C09, replay-world, vehicle-match-ui and audio work. Those changes were preserved. In particular, `scripts/modes/vehicle_match/init.luau`, `src/gui/hud/*`, `config/luau/*`, `src/luau/luau-script-host.cpp`, `src/vehicles/vehicle-script-capabilities.*`, `src/creator/*`, and other shared files contain uncommitted concurrent edits. This closeout staged only its own hunks in shared files (notably six observation/HUD timing scopes plus one include in `src/luau/luau-script-host.cpp`) and left all other working-tree changes untouched.

## Requested behavior

- Record Gate 2 as partial human acceptance only: the owner successfully played against a neural-network bot in normal gameplay; do not mark untested human requirements passed. Preserve a checkbox checklist for normal menu selection, 2v2, 3v3, team switching, bot removal, regulation, overtime and continuous rounds.
- Preserve working generation 1334 as a reproducible baseline while optimizing server-tick cost.
- Measure 0-bot, 1v1, 2v2 and 3v3 under equivalent conditions; break down the authoritative tick into vehicle physics, ball/collision physics, observation construction, inference scheduling, Lua execution, network replication, HUD updates, structured logging, memory allocation and other.
- Rank optimization opportunities by measured impact and implement independently verifiable changes that preserve physics behavior, AI decisions and match correctness.
- Keep existing automated regression scenarios; verify a clean checkout reproduces Vehicle Match including model and ONNX Runtime assets.
- Commit attributable Vehicle AI changes without capturing unrelated concurrent agent work, and update issue-e861af9f7a13 with root cause, fixes, builds and before/after runtime evidence.

## Decision record

- Problem and observed evidence:
  - The original 3v3 run recorded server-tick P95 25.745 ms (avg 12.513 ms; 577/2333 samples over 16.67 ms) against a 60 Hz 16.667 ms budget.
  - Root cause of the regression: `config/gamemodes/vehicle_match.json` set `"results_seconds": 3.0`, which gamemode validation rejected (`results_seconds: expected integer`). The whole Vehicle Match gamemode failed to load, leaving `vehicle_profile` empty and forcing the legacy MiMITA physics fallback instead of RocketGPU, with an event storm (26,629 server events in the 3v3 run, 35.2 MB journal). Fixing the field to integer `3` restored gamemode validation, RocketGPU backend selection and normal logging volume (11,236 events, 9.6 MB in the matched config-fixed 3v3 run; 10,212 events, 8.2 MB on gen1342).
  - Instrumented 3v3 on gen1335 measured disabled trace JSON construction at 2.112 ms avg per tick (`trace_json_build`) because the trace payload was assembled before the disabled logger discarded it.
  - The adapter observed vehicles individually per bot and reconciled membership with per-vehicle observations; observation telemetry was 1.52 ms and `observation_native` 2.084 ms avg in 3v3 on gen1335.
  - After the config fix enabled RocketGPU, preserved state/soak/score/save scenarios failed: lab ball placements and goal shots were not applied in the active solver. `RocketSimBackend::resetBallState`/`resetCarState` only set `recreatePending`, and `stepAndSyncRocketGpu` recreated the simulation from the *current* solver state, overwriting the requested reset snapshot. This was a real RocketGPU correctness defect exposed by the config correction, not a scenario defect.
  - After fixing live resets on gen1344, state and soak passed but score/save still failed: the RocketGPU solver does not run the legacy MiMITA physical-entity collision pass, so `PhysicalEntity::lastTouchedVehicleNetworkId`/`lastTouchedTick`/`lastTouchedHeightM` stayed zero even though the solver reported contacts; Lua saw no `vehicle.ball.touch`, and accepted goals attributed `Unknown`/empty model/touch id. Root cause of the missing contact flag was an off-by-one tick comparison in `RocketGpuSimulation::getState`: RocketGPU records hits against the pre-increment environment tick (`env.tick`), while `Arena::tick_count_` advances after `StepEnv`, so comparing `tickCountWhenHit`/`latestTouch.tick` to `snapshot.tick` never matched. Fixed by comparing to `currentTick - 1` (commit `a35f9d278`) and propagating each solver `ballContact` snapshot into the ball entity touch fields before `tickArenaGoals` runs (commit `304176a9b`).
  - `src/debug/structured-log.cpp` is resident EXE-owned source and is not compiled into DLL generations; its logging timing counters are therefore always zero in DLL breakdown events. Structured logging is not claimed as directly timed in this pass; actual journal volume/bytes are recorded instead.
- Options considered:
  - Leave `"results_seconds": 3.0` and tune the legacy physics fallback — rejected because the gamemode failed validation and the configured RocketGPU backend was the intended owner of physics; tuning a fallback would hide a configuration defect.
  - Reduce the simulation tick rate, skip collision work, lower AI decision frequency or disable logging/HUD features to meet budget — rejected because the request forbids reducing physics accuracy or disabling required functionality and would alter gameplay/evidence.
  - Globally raise log thresholds or delete trace events to remove the event storm — rejected because the storm came from the unloaded gamemode/legacy fallback; masking it would lose diagnostics rather than fix configuration loading.
  - Recreate the RocketGPU simulation on every ball/car reset — rejected because recreation overwrites reset poses with current solver state; direct live `setBallState`/`setCarState` mirrors the existing training-state path, preserves physics, and keeps the solver/render state synchronized.
  - Rewrite `scripts/modes/vehicle_match/init.luau` to remove residual Lua polling in this closeout — rejected because that script is owned by concurrent `vehicle-match-ui` work; the residual cost is recorded and ranked for that owner instead of creating conflicting edits.
  - Commit whole shared files or run `git add -A` to record the closeout — rejected because it would capture unrelated creative/replay/UI agent work; only attributable files/hunks were staged.
- Chosen option: integer `results_seconds` config correction; guard trace JSON construction behind `vehicleTraceEnabled`; cache per-tick observation snapshots in the generated adapter and use `vehicle.list()` membership instead of per-bot `vehicle.observe()` in reconcile; update active RocketGPU ball/car state directly on reset; add lightweight thread-local tick counters and a 60-tick `performance.server-tick-breakdown` event; stage only attributable code hunks and keep concurrent edits in the working tree.
- Why this option: it fixes the measured root cause and the real reset defect, removes measured waste without changing physics/AI decisions, gives reproducible component evidence for future work, preserves unrelated agent ownership and keeps generation 1334 intact as a rollback/reference baseline.
- Falsifiable check: `config/gamemodes/vehicle_match.json` validates and selects RocketGPU; `trace_json_build` is 0 when tracing is disabled; active 3v3 average/P95 falls from the recorded baseline; state/soak/score/save and freeplay regressions pass on the final generation; generation 1334 baseline DLL hash remains unchanged; `python devscripts/check-vehicle-match-clean-checkout.py` passes at the final commit; `python devscripts/changelog.py --validate <this file>` passes.
- Rollback: restore `.dev/baselines/vehicle-match-generation-1334/` and revert the listed commits/hunks; no concurrent agent changes are reverted.

## Exact implementation changes

- `config/gamemodes/vehicle_match.json`: `results_seconds` changed from `3.0` to integer `3` so gamemode validation succeeds and `vehicle_profile` (`rl_soccar`) loads.
- `devscripts/experiments/vehicle_ai/generate_luau_adapter.py` and generated `scripts/modes/whiskers_adapter.luau`: per-tick observation snapshot cache reused by bot observation/control building; reconcile uses cached `vehicle.list()` membership rather than per-bot `vehicle.observe()` calls.
- `src/perf/vehicle-ai-tick-profiler.h` (new): thread-local counters and RAII timing scopes for vehicle, RocketGPU, physics, Lua, observation, inference, HUD and logging costs.
- `src/vehicles/vehicle-system.cpp`: timers around vehicle update/prepare/step/post-sync/raycast/presentation/config query; trace JSON construction and trace event assembly guarded by `if (vehicleTraceEnabled)` for both vehicles and ball, preserving the enabled trace path.
- `src/game/server-runtime-module.cpp`: 60-tick `performance.server-tick-breakdown` emitter with active-tick world/player/publish/gamemode phases, nested component averages/P95/max, memory RSS/private/working-set/page-fault readings and explicit world/publish residual categories.
- `src/ai/model-service.cpp`, `src/physics/physical-entity.cpp`, `src/rl_physics/rl_rocketgpu_simulation.cpp`, `src/debug/structured-log.cpp`: timing scopes only, no behavior change. `src/debug/structured-log.cpp` timing counters remain zero in DLL runs because it is resident EXE source.
- `src/luau/luau-script-host.cpp`: only the profiler include and observation/HUD timing scopes were staged in `fad492a7d`; concurrent UI/editor changes in the same file were excluded.
- `src/vehicles/rocketsim-backend.cpp`: `resetBallState`/`resetCarState` now update the active RocketGPU simulation via `setBallState`/`setCarState` (and update stored initial snapshots) instead of forcing recreation that overwrote resets. Also after each RocketGPU step, car snapshots with `ballContact` propagate the hit to the ball entity's `lastTouchedVehicleNetworkId`/`lastTouchedHeightM`/`lastTouchedTick` fields so Lua touch events, scorer/own-goal attribution, save detection and goal proposals see solver contacts (the legacy MiMITA collision pass does not run for RocketGPU-owned bodies).
- `src/rl_physics/rl_rocketgpu_simulation.cpp`: `getState()` now compares RocketGPU contact ticks (`ballHitInfo.tickCountWhenHit` / `latestTouch.tick`, recorded against the pre-increment environment tick) with `currentTick - 1` after `Arena::Step` advances `tick_count_`, so contacts produced by the just-completed 120 Hz step set `CarSnapshot.ballContact` and contact position/normal. This also restores `VehicleState::ballContact` presentation cues for RocketGPU.
- `devscripts/check-vehicle-match-clean-checkout.py`, `devscripts/vehicle_match_perf.py`, `devscripts/scenarios/vehicle_match_perf_0bot_v1.json`, `docs/evidence/vehicle-ai/vehicle-match-baseline-generation-1334.json`: baseline manifest, 0-bot perf scenario, active-window/breakdown summaries and clean-archive verification (committed in `6e48331c2`, `c2bbf84a1`, `f5acee863`).
- `third_party/onnxruntime/windows-x64/`: vendored ONNX Runtime 1.24.3 Windows DLLs with pinned hashes (commit `2877e2a76`).
- Generated evidence files: `.dev/vehicle_match_perf_optimized_1342.json` (matched 0bot/1v1/2v2/3v3 on gen1342), `.dev/vehicle_match_perf_baseline_1334.json`, `.dev/vehicle_match_perf_config_fixed_1334.json`, `.dev/vehicle_match_perf_instrumented_1335.json`, `.dev/vehicle_match_perf_lua_cache_1335.json`; `.dev/baselines/vehicle-match-generation-1334/` preserved baseline copy.

## Verification evidence

### Gate 2 human acceptance (partial only)

- Recorded: the owner successfully played against a neural-network bot in normal gameplay (Vehicle Match 1v1 human vs Whiskers V5 orange bot). This is partial human acceptance only; untested human items remain unchecked and are not claimed passed.
- Remaining Gate 2 checklist (unchecked until confirmed by owner/human): normal menu selection; 2v2 human gameplay; 3v3 human gameplay; team switching blue/orange/spectator; bot removal/release; full 300 s regulation; overtime/sudden death; continuous subsequent round without disconnect. Full instructions/checklist live in `docs/handoffs/2026-12-16-vehicle-ai-milestones-handoff.md`.

### Preserved baseline and clean-checkout reproducibility

- Generation 1334 baseline preserved under `.dev/baselines/vehicle-match-generation-1334/`: `game-g1334.dll` SHA-256 `7ba6b3da0ca0b501f3a9634503383a50347e1a367c803c1a70bdf23f9c3826e2`, original gamemode JSON copy, `generation.json`, `current.json`, matching EXE artifact and ONNX Runtime 1.24.3 DLLs; manifest `docs/evidence/vehicle-ai/vehicle-match-baseline-generation-1334.json`.
- `python devscripts/check-vehicle-match-clean-checkout.py` exports `git archive` and verifies required files, Whiskers ONNX hash, licence/action table, ONNX Runtime DLL hashes, Vehicle Match online-mode registration/script, 24 preserved scenarios and the ordinary-path scenario without manual project injection. Evidence `docs/evidence/vehicle-ai/clean-checkout-verification.json` passes (commit recorded in the JSON).
- Models/runtime: `models/whiskers_v5/c301ec471a6b94c0f61d4256e334f5baef6ecd0d/model.onnx` SHA-256 `02eed719e26a122e4fff6e6149690b350869812ac3eed92d9a8087d9601ddf0d`; ONNX Runtime 1.24.3 DLL `third_party/onnxruntime/windows-x64/onnxruntime.dll` SHA-256 `e6abe8b3fe7eb38e0424fa366eb7edac2090ac2d211592c26d674f928b44f785`; providers DLL SHA-256 `1647771b4593c729df99a4a86e66aad6a77c9e6e3c8efd97322ef42ef9b1cc0b`.

### Performance before/after (matched isolated dev-loop runs, same host/12 logical CPUs)

Stored records: original baseline `.dev/vehicle_match_perf.json`; matched runs `.dev/vehicle_match_perf_baseline_1334.json`, `.dev/vehicle_match_perf_config_fixed_1334.json`, `.dev/vehicle_match_perf_instrumented_1335.json`, `.dev/vehicle_match_perf_lua_cache_1335.json`, `.dev/vehicle_match_perf_optimized_1342.json`. Host was concurrently loaded by other agents, so transient spikes affect P95/max; medians and matched scenarios are reported for honest comparison.

| Stage | Scenario | Run | Server tick avg / P95 ms | Over 16.67 ms | Notes |
|---|---|---:|---:|---:|---|
| Original recorded baseline gen1334 | 1v1 | 20261216_082110 | 7.196 / 16.047 | 76/2295 | config validation failure forced legacy fallback |
| Original recorded baseline gen1334 | 2v2 | 20261216_082155 | 9.221 / 19.234 | 200/2334 | legacy fallback |
| Original recorded baseline gen1334 | 3v3 | 20261216_082239 | 12.513 / 25.745 | 577/2333 | recorded 25.745 ms regression |
| Fresh baseline gen1334 (old config) | 3v3 | 20261216_152933 | 9.438 / 19.423 | 240/2225 | 0-bot scenario then failed setup; journal 26,629 events |
| Config fixed gen1334 | 1v1 | 20261216_153703 | 5.135 / 10.808 | 3/2161 | gamemode validates, RocketGPU selected |
| Config fixed gen1334 | 2v2 | 20261216_153744 | 7.056 / 13.138 | 25/2160 | RocketGPU |
| Config fixed gen1334 | 3v3 | 20261216_153825 | 9.003 / 16.776 | 135/2216 | journal 11,236 events |
| Instrumented gen1335 | 1v1 active | 20261216_160341 | 7.567 / 19.537 | 89/1203 | trace JSON 1.044 ms |
| Instrumented gen1335 | 2v2 active | 20261216_160430 | 11.270 / 26.710 | 176/1176 | trace JSON 1.822 ms |
| Instrumented gen1335 | 3v3 active | 20261216_160518 | 11.686 / 24.553 | 236/1221 | Lua 5.850, trace 2.112, observation native 2.084 ms |
| Adapter observation cache gen1335 | 3v3 active | 20261216_160829 | 9.859 / 20.213 | 127/1280 | Lua 3.923, observation native 0.771 ms |
| Final optimized gen1342 | 0-bot active | 20261216_171935 | 9.209 / 26.982 | 137/1083 | P50 4.785; host spikes; trace 0 ms |
| Final optimized gen1342 | 1v1 active | 20261216_172027 | 8.467 / 24.809 | 122/1108 | P50 4.621; host spikes; trace 0 ms |
| Final optimized gen1342 | 2v2 active | 20261216_172119 | 7.477 / 18.490 | 81/1200 | P50 5.042; trace 0 ms |
| Final optimized gen1342 | 3v3 active | 20261216_172204 | 7.524 / 16.806 | 68/1260 | P50 5.637, P99 27.293; 2026-12-16 17:22Z |

Final gen1342 3v3 active breakdown (avg ms per tick; total measured 7.530 matches active 7.524):
- Lua execution 4.017 (includes observation native 0.741, inference scheduling 0.0635, HUD commit 0.073)
- Gamemode/Lua state progression (native gamemode phase wrapper) 1.177
- Vehicle physics 0.749 (RocketGPU arena step 0.216, wheel raycast 0.084, trace JSON 0.000)
- Physics advance kinematics 0.915; vehicle step/sync 0.253; presentation 0.002
- World residual/other 0.290; players 0.047
- Publish total 1.956 (snapshot build/send 0.348, network replication 0.052, other 0.013, vehicle tick/remaining 1.544)
- Structured logging 0.000 (unmeasured in DLL; EXE-resident timer); memory RSS max 189.8 MB, private max 149.6 MB, private alloc delta 0.78 MB, page faults max 68,175; process CPU/memory samples in `.dev/vehicle_match_perf_optimized_1342.json`.
- Requested buckets not separately split by native owner are covered as follows: ball physics and car/ball collision run inside the RocketGPU arena step (0.216 ms, combined); observation construction is 0.741 ms native plus its Lua share inside 4.017 ms Lua; inference scheduling is 0.064 ms; network replication 0.052 ms; HUD updates 0.073 ms; "other" residual world/publish/players ~0.36 ms plus snapshot 0.348 ms.

Ranked optimizations by measured impact (highest first):
1. Correct `results_seconds` schema value, restoring RocketGPU and validation: 3v3 recorded P95 25.745 -> matched fresh baseline/config-fixed 16.776 ms and event journal 26,629 -> 11,236 events (35.2 -> 9.6 MB).
2. Guard disabled trace JSON construction: `trace_json_build` 2.112 -> 0.000 ms avg in 3v3 (observed 2.11 ms saved; enabled trace path unchanged).
3. Adapter per-tick observation cache + `vehicle.list()` membership reconcile: 3v3 Lua 5.850 -> 3.923 ms, `observation_native` 2.084 -> 0.771 ms, active P95 24.553 -> 20.213 ms on the same instrumented generation.
4. Profiler + combined trace guard: final matched gen1342 3v3 active avg 7.524/P95 16.806 ms vs recorded 12.513/25.745 ms baseline; active total measured 7.53 ms.
5. Residual (not changed here, ranked by measured cost): Lua mode-script polling 4.017 ms (owner vehicle-match-ui; `readAllVehicles`/`mode.read`/`observe`/`set_controls` loop), gamemode wrapper 1.177 ms, vehicle/kinematics 0.749/0.915 ms, snapshot build/send 0.348 ms. 3v3 P95 16.806 ms is 0.14 ms above the 16.67 ms budget on a host loaded by concurrent agents; 68/1260 active ticks exceeded 16.67 ms. Further mode-script caching/telemetry reduction is required before claiming budget compliance at P95 under load; no physics/AI accuracy or functionality was reduced.

### Build identity

- Closeout code build: generation **1348**, DLL `build/game/generation-1348/game-g1348.dll`, SHA-256/code_hash `0afd8346c25438dfbcef216e0d6f5f8ffff853a1fbcf1e5d3ee25c0706c3e1ca`, generated 2026-12-16T18:33:47Z from request `build-request-8730466c538b` / attempt `game-dll-20261216T182633402721Z-c150aa` (changed sources: `src/replay/replay-frame-provider.cpp` concurrent and `src/rl_physics/rl_rocketgpu_simulation.cpp` off-by-one contact fix).
- Final validation/perf generation: **1350**, DLL `build/game/generation-1350/game-g1350.dll`, SHA-256/code_hash `1cb348d9f731983c0c77f93716d583010e6ab98111fbb671946fb1b75b83adc3`, generated 2026-12-16T18:49:23Z (concurrent `src/input/input-router.cpp` build; unrelated to Vehicle AI and includes all closeout changes). A concurrent build later advanced current to generation 1351 after this validation; no Vehicle AI source changed after 1348.
- Preserved baseline generation 1334 copy hash rechecked after all work: `.dev/baselines/vehicle-match-generation-1334/game-g1334.dll` SHA-256 `7ba6b3da0ca0b501f3a9634503383a50347e1a367c803c1a70bdf23f9c3826e2`, matching the original baseline.

### Final matched performance validation (generation 1350)

Stored report: `docs/evidence/vehicle-ai/vehicle-match-perf-optimized-1350.json` (copy of `.dev/vehicle_match_perf_optimized_1350.json`). All four matched scenarios PASS on generation 1350; active-window metrics:

| Scenario | Run | Active avg / P50 / P95 / P99 / max ms | Over 16.67 ms | Inference avg / p95 ms | Observation avg ms |
|---|---:|---:|---:|---:|---:|
| 0-bot | `20261216_185528` | 5.664 / 3.650 / 14.767 / 23.255 / 37.684 | 41/1234 | 1.360 / 1.780 | 0.578 |
| 1v1 | `20261216_185611` | 5.282 / 3.525 / 13.129 / 21.232 / 78.448 | 31/1259 | 1.558 / 2.099 | 1.048 |
| 2v2 | `20261216_185654` | 6.289 / 4.601 / 15.145 / 22.307 / 64.526 | 48/1268 | 1.440 / 1.949 | 0.630 |
| 3v3 | `20261216_185737` | 7.048 / 5.497 / 15.912 / 25.977 / 70.116 | 45/1235 | 1.404 / 1.903 | 0.528 |

- Final gen1350 3v3 active breakdown avg ms: total measured 7.002; Lua execution 3.712 (includes observation native 0.722, inference scheduling 0.040, HUD 0.070); gamemode phase wrapper 1.000; vehicle physics 0.736 (RocketGPU arena step 0.150, wheel raycast 0.088, trace JSON 0.000); physics advance kinematics 0.871; publish total 1.907 (snapshot build/send 0.324, network replication 0.053); world residual 0.278; players 0.063. Memory RSS max 190.0 MB, private max 148.8 MB, private alloc delta 0.129 MB, page faults max 67,435. Structured logging counters remain 0 in DLL breakdowns (resident EXE source).
- Gen1350 active P95 was below the 16.67 ms 60 Hz budget for all four scenarios in this matched run (3v3 15.912 ms), versus the recorded original baseline 3v3 25.745 ms P95 and gen1342 loaded-host 16.806 ms. Residual dominant cost remains Lua mode-script polling (3.712 ms avg in 3v3; owner `vehicle-match-ui`); no physics accuracy, AI decisions, or match functionality was reduced.

### Regression and correctness verification

- Gen1342 pre-fix regression run: `vehicle_match_playable_v1` PASS 48/48; `vehicle_ai_normal_play_v1` PASS 29/29; `vehicle_ai_teams_v1` PASS 26/26; `vehicle_ai_whiskers_v1` PASS 9/9. `vehicle_match_state_v1`, `vehicle_match_soak_v1`, `vehicle_match_score_1v1_v1`, `vehicle_match_save_1v1_v1` were INCONCLUSIVE due the RocketGPU reset defect above; fixed in `fad492a7d`.
- Gen1344 after live resets: `vehicle_match_playable_v1` PASS 48/48, `vehicle_match_state_v1` PASS 21/21, `vehicle_match_soak_v1` PASS 12/12; score/save still failed (no touches, Unknown scorer), leading to the off-by-one contact tick fix `a35f9d278`.
- Gen1348 batch: `vehicle_match_score_1v1_v1` run `20261216_183448` PASS 7/7; full pass list in `docs/evidence/vehicle-ai/vehicle-match-final-regression-1350.json` (23 preserved scenarios rerun PASS on gen1348/1350; full_match preserved and prior gen1334 PASS not rerun).
- Batch anomalies investigated: `vehicle_match_score_2v2_v1` `20261216_183811` INCONCLUSIVE during concurrent `init.luau` edit (835 `world.labels.rejected` hot-reload storm); rerun `20261216_185357` gen1350 PASS 7/7. `vehicle_ai_teams_v1` `20261216_184626` hit one `process.crash` (uncaught C++ exception during entity-add after seventh bot spawn) on gen1348; rerun `20261216_185421` gen1350 PASS 26/26. Crash report preserved at `logs/2026-12-16/20261216_184626/crashes/crash-2026-12-16_13-46-56-10420.txt`; no deterministic reproduction on gen1350, recorded as residual risk.
- `vehicle_ai_whiskers_v1` rerun `20261216_185830` PASS 9/9 on gen1350; final regression summary persisted at `docs/evidence/vehicle-ai/vehicle-match-final-regression-1350.json` (`passed=true`).
- Clean-checkout verification JSON updated at the final documentation commit.

## Residual work and limitations

- Gate 2 human acceptance remains partial; the remaining checklist items above are unchecked and require owner/human play confirmation.
- Final gen1350 matched active P95 was below 16.67 ms for 0-bot/1v1/2v2/3v3 (3v3 15.912 ms); earlier loaded-host gen1342 3v3 was 16.806 ms P95. Residual dominant cost remains Lua mode-script polling (3.712 ms avg in gen1350 3v3, owner vehicle-match-ui); no 8/20-vehicle profile was measured in this pass.
- One transient `vehicle_ai_teams_v1` crash occurred on gen1348 (`20261216_184626`) during transition/runtime churn; rerun on gen1350 passed 26/26. Crash report is preserved for follow-up; no deterministic reproduction.
- Structured logging timing in DLL breakdowns remains zero because the logger lives in resident EXE source; event volume/journal bytes are reported instead.
- Shared working tree still contains unrelated concurrent agent edits; this closeout's shared-file changes were staged selectively, and no unrelated changes were claimed. Concurrent script `scripts/modes/vehicle_match/init.luau` is owned by vehicle-match-ui and was edited during the batch (causing one score_2v2 rerun on gen1350).
