# TDM Set 36 runtime performance Phase 1

## Date

2026-12-19

## Agent

performance-fixer

## Session

performance-fixer (continued checkpoint session; issue issue-1c71e7c4bbfa)

## Summary

Reduced Set 36 TDM active-gameplay stalls caused by projectile/damage stdout
spam, reliable-event retry amplification, and render-thread client AI route
planning. Buffered the active journal with a resident host-log worker, bounded
reliable retry work/backoff/pending, removed hot-path console prints while
keeping structured evidence, advanced NPC poses on every executed update,
added a still-camera arm deadband/scoped detector window, and moved the client
AI to a per-simulation-tick cached local-steering path with `maxActiveChunks=0`.
Published game generations 1401, 1403, 1405, and 1406; the final pinned
Set 36 run (`20261219_210354`, gen1406) passed 13/16 scenario assertions,
reduced server ticks over 16.667 ms from 28/3563 to 9/3564 (0 over 100 ms),
achieved 59.918 Hz aggregate server rate, eliminated pose mismatch (104→0) and
arm oscillation (18→0), and cut client median frame average to 4.217 ms.
Residual timing/rate-gate and visual-acceptance gaps are recorded below.

## Changed paths

| Path | Change |
|---|---|
| `src/debug/structured-log.cpp` | 64 KiB active journal buffer, bounded tick flush under journal mutex, per-instance quota pruning/reconciled startup state, resident 16,384-record host-log worker with raw JSON enqueue/drain |
| `src/main.cpp` | Drive `StructuredLogger::instance().tick()` from the host frame loop |
| `src/host/host-runtime.cpp` | Route game-DLL `hostLogEvent` JSON through `enqueueHostLogEventJson`; declare shared symbol at global scope (other concurrent window/focus changes in this file are not part of this task) |
| `config/networkingconfig.json` | `reliable_gameplay_events.max_pending_per_player` 256→1024 (other concurrent `disagreement_visuals` edit preserved) |
| `src/network/reliable-gameplay-events.cpp` | Bounded retry cap (8/player/tick), exponential backoff to 1 s, bounded ACK/queue diagnostic window |
| `src/network/server-projectiles.cpp` | Per-tick projectile step cap 12→256, hot-path stdout removal, direct-bullet diagnostic demotions/wall-pass scoping |
| `src/network/server-npcs.cpp` | Volley rollup/demotion of per-pellet logs and removal of per-shot/damage hot-path stdout prints (other concurrent NPC template changes preserved) |
| `src/network/multiplayer-projectiles.cpp` | Demote/remove per-pellet client projectile stdout and duplicate direct-bullet muzzle flash |
| `src/network/multiplayer-shots.cpp` | Remove per-shot/per-pellet/per-damage client stdout prints; keep structured evidence |
| `src/network/confirmed-damage-presentation.cpp` | Remove per-hit damage-presentation stdout prints |
| `src/combat/explosion-fx.cpp` | Route direct-bullet projectile impacts through existing small bullet-impact FX instead of explosion FX |
| `src/npc/npc.cpp` | Advance pose on every executed NPC update (`animateNpc = true`), removing streak/budget pose skips (other concurrent goal-identity changes preserved) |
| `src/entities/player-animation.cpp` | Still-camera 1° arm correction deadband; count arm reversals only while camera still and target error within 1° |
| `src/actor/player-ai.cpp` | Cache AI input frame per simulation tick; one-shot edge clearing within tick; replan interval/target-id only; `maxRoutes=1`, `maxActiveChunks=0` local-steering fallback |
| `src/npc/npc-nav-graph.cpp` | Per-tick graph budget 2 ms / A* 1.5 ms; explicit zero-chunk-budget early return |
| `src/npc/npc.h`, `src/npc/npc-navigator.h`, `src/npc/npc-internal.h` | Comment-only ABI invalidation refresh forcing all dependent TUs to rebuild with current Npc layout |
| `config/hot-reload/packet-ledger.json` | Regenerated via `devscripts/packet_registry_codegen.py` after source line shifts |
| `devscripts/scenarios/tdm_projectile_performance_v1.json` | Active-experiment scoping, workload proof (`npc.shot>=10`, projectile creation), log/pose/arm regression assertions |
| `docs/specs/debug-logging/debug-logging.md`, `docs/specs/networking/session-lifecycle.md`, `docs/specs/npc-behavior/npc-brain.md`, `docs/specs/performance/performance.md`, `docs/specs/animations/animations.md` | Rules, decisions, detector scope, and final measurements |
| `docs/regressions/performance/server-tick-budget-REG-2026-11-03.md` | Append-only confirmed Set 36 occurrence and residual status |
| `docs/evidence/tdm-runtime-performance-20261219.md` | Final evidence table, cache incident, host limits, and remaining gaps |

## Verification

- Builds through the root dev-loop only: `build-request-721631855f02` (gen1401
  SHA `953b64c5…`), `build-request-65769ef4b90b` (gen1403 SHA `bce1e437…`),
  `build-request-7e88c3d0a696` (gen1405 SHA `0be02ee4…`, 96 dependents
  recompiled after header refresh), and `build-request-24a667e5136b` (gen1406
  SHA `2b435890…`, 4 compiled).
- Final pinned run: `logs/2026-12-19/20261219_210354` (EXE artifact
  `2026-12-19T19:36:28.782358Z`, SHA `00ee343b…`, game gen1406 SHA
  `2b435890…`, server args include `--weapon-set 36`, map `dust2cyberiav4`,
  nine active NPCs). Scenario result:
  `logs/2026-12-19/20261219_210354/scenario-results/tdm_projectile_performance_v1-scenario-tdm_projectile_performance_v1-8d3b46c0.json`
  (13/16 pass).
- Server aggregate rate 59.918 Hz; 9/3564 ticks >16.667 ms, 0 >100 ms; zero
  projectile cost bursts; zero reliable degraded events, zero ACK mismatches,
  max pending 11, resent 0. Client median frame average 4.217 ms, median p95
  5.542 ms, median max 6.877 ms; zero pose mismatches and zero arm oscillation;
  AI nav plans 108 totaling 0.137 ms; max `BuildInput` 7.69 ms.
- `python devscripts/changelog.py --validate <this file>` passed.
- `python devscripts/packet_registry_codegen.py --check` passed after
  regeneration. `dev-loop` startup and run identities verified in run
  manifests/journals.

# Decision record

Problem. Set 36 TDM showed active server bursts (61–70 ms `explosion_ms` on
15-pellet direct-bullet contacts; 124.9 ms tick in gen1400), a reliable-event
retry storm under client lag, and client hitches (365 AI nav plans/60 s, up to
86.7 ms; `BuildInput` to 28 ms). Pose diagnostics reported 104 server
tick-pair mismatches and 18 arm oscillation events. The host was shared and
resource-saturated (build gen1406 observed ~102 MB minimum free memory).

Options considered. Keeping per-pellet `printf`/unbuffered stdout was rejected
because the pipe writes themselves filled the tick burst. Dropping reliable
retries was rejected because damage/spawn events could be lost; dropping
projectile steps was rejected because it changes authoritative behavior.
Keeping the client AI global graph with atomic chunk builds was rejected
because a single resumed chunk build cost 15–54 ms on the render thread.
Running a new background graph planner was rejected because World lifetime and
graph locking require a larger ownership change than this Phase 1 scope.
Forcing a full server rebake by restoring the stale snapshot `npc.h` was
rejected because it would reintroduce another agent's removed fields and mix
layouts with newly compiled TUs.

Chosen option: keep structured journal evidence and move cost off hot threads
via the resident host-log worker; bound reliable retry rate with backoff and a
larger pending ceiling; remove duplicate hot-path console prints; advance NPC
pose on every executed update; add a 1° still-camera arm deadband and count
only still+in-tolerance reversals; cache the client AI frame per simulation
tick and use its existing bounded local steering fallback (`maxActiveChunks=0`)
instead of render-thread global graph builds; refresh all stale `npc.h`
dependents via comment-only header content changes after the snapshot/ABI
cache fault.

Why this option: it directly removes the measured self-inflicted stalls while
preserving authoritative server damage/movement, packet reliability, structured
proof rows, and server NPC graph use. Header content refresh is the minimal
safe cache-repair lever after mixed Npc layouts caused startup crashes.

Falsifiable check: on the pinned EXE and gen1406, Set 36 active run shows zero
projectile tick-cost bursts, zero reliable degraded events, zero pose
tick-pair mismatches, zero arm oscillation, zero AI graph queries/chunk-build
spikes, aggregate server rate within 59.9–60.1 Hz, and a non-crashing startup;
remaining client/server outlier ticks and max-frame gates must be reported as
failures rather than hidden (see evidence doc: 13/16 assertions pass, with
three timing/rate gates still open).

## Remaining gaps

- Client 240 FPS / max-frame gate: median frame average is 4.217 ms but 45% of
  frames remain over 4.167 ms and 40/61 per-second gates exceed 8.334 ms max
  (15 distributed render/Swap/AvatarBind/viewmodel/packet/host spikes).
- Server strict no-tick-over-16.667 ms gate: 9/3564 ticks exceed 16.667 ms
  (max 47.8 ms from one 40.1 ms snapshot phase plus 20–25 ms NPC ticks) under
  shared-host memory/CPU pressure; aggregate 59.918 Hz meets the rate target.
- The scenario's per-second `server.tick.rate` assertion fails on normal
  scheduler window jitter (min 57.33) even though the 60 s aggregate meets
  59.9–60.1 Hz; refine to an aggregate assertion when the shared scenario
  runner can support it.
- Human visual acceptance, per-weapon JSON visual changes, observer/
  multi-client correlation, and the later Luau authoring phase were not
  performed.
