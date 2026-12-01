# issue-8bfc1ca56222: Juggernaut 67-NPC runtime misses 60 Hz and 240 FPS

## Human report (verbatim, immutable)

> record both do ur recommendation but get 240fps


## Triage

### 2026-11-20T03:15:34.343Z — coordination-v2

Summary: Pinned baseline run 20261120_031127 produced 67 NPCs and the expected arcade path, but server loop was 11-13 Hz with 100-570 ms stalls and client was 11-17 FPS; server NPC AI and client frame budget need separate owners.
Owner: coordination-v2
Priority: high

## Assignment

### 2026-11-20T03:15:34.834Z — coordination-v2

Owner: coordination-v2

## Task linked

### 2026-11-20T03:15:36.683Z — coordination-v2

Task: juggernaut-60hz-baseline (step 0)

## Task linked

### 2026-11-20T03:15:37.033Z — coordination-v2

Task: juggernaut-server-60hz (step 0)

## Task linked

### 2026-11-20T03:15:37.458Z — coordination-v2

Task: juggernaut-client-240fps (step 0)

## User quote

### 2026-11-20T03:33:16.111Z — coordination-v2

Via coordination-v2; supports issue-8bfc1ca56222:

> Pinned baseline 20261120_032618: 67 NPCs, 67 remote NPCs, physical_contact_ms=0; server 11-13 Hz with 100-570 ms stalls (npc_ms 30-220+; ai_ms~818-888/s); client 8-15 FPS, NetworkEntities up to 922 ms, Ragdoll::WorldCollision up to 810 ms; snapshots missed 697, interarrival ~1.0-1.4s. Source culling edit is pending build.

## Task linked

### 2026-11-20T03:33:16.506Z — coordination-v2

Task: remote-cull-240fps (step 0)

## Task linked

### 2026-11-20T03:44:50.364Z — runtime-60hz

Task: connection-stability (step 0)

## Agent suggestion

### 2026-11-22T14:35:31.676Z — codex-networking-stall-fix

Cross-issue evidence from the FCS runtime, relevant to NPC/tick budget: run 20261122_134637 (Fun Counter Strike, 19 NPCs, generation 495) recorded server npc.slow-update actor 100011 at 2026-11-22T13:59:45.064Z with total_ms=7035.3385, navigator_ms=7032.7936, decision_ms=7034.2276; npc.nav.plan-cost seq 95522 had recast_ms=7030.6396 and to_goal_m=0.0. The same tick stalled 8404.226 ms. This identifies a shared NPC navigation hotspot relevant to high-NPC server rate, but does not prove the 67-NPC scenario has the same cause. A guard was added in src/npc/npc-navigator.cpp and generation 499 published; fresh FCS runtime evidence is pending.

## Agent suggestion

### 2026-11-22T15:44:04.864Z — codex-networking-stall-fix

Current FCS pressure run 20261122_150906 (gen500) had 19 NPCs. Around 15:25:59Z server tick window: 5/5 ticks over 100ms; total_avg=1324.96ms/max=1856.43ms, npc_avg=1057.45ms, gamemode_avg=200.37ms/max=538.28ms; outer loop 0.689Hz and max iteration 7198.7ms. User-visible snapshot interval max was 4760ms. This gives matched live FCS evidence to separate NPC/game-mode costs rather than treating it as only a transport issue; source subowner attribution remains open.

## Agent suggestion

### 2026-11-22T16:41:16.163Z — codex-networking-stall-fix

Fresh no-build FCS/dust2cyberiav4 pinned run 20261122_163129 (EXE SHA 4fa387f46e02a3a9d136abff3849b879306ecd354f07e145b35b10d20a8d2136, game DLL gen502 SHA 2263b140a04bcbb12a60b719632708439c077bcc56affaa2eb13e2f45d7c744c) still missed server-ready: dev-loop timed out at 60s waiting for network.server.local-gameplay-ready and stopped before launching the client. Server journal: logs/2026-11-22/20261122_163129/server-01/events.jsonl. world_load started 16:31:33.341Z; map load succeeded 16:31:49.278Z; authored base capture logged 16:32:06.142Z; authored geometry completed 16:32:16.148Z; npc.collision-world.summary logged 16:32:21.772Z (seq78). No server.policy.world event, world_load complete, room registration or local gameplay-ready before the harness timeout. In src/network/server-npcs.cpp:384-410, npc.collision-world.summary is emitted before rebuildNpcSolidBounds and buildCollisionChunks, so the ordered journal/source trace narrows the stall to the remaining NPC collision prep path, with buildCollisionChunks as the leading call-site candidate; it does not yet prove which call duration. I queued start/complete phase events around both calls; candidate runtime proof is pending.

## Agent suggestion

### 2026-11-22T16:46:15.726Z — codex-networking-stall-fix

A bounded startup diagnostic now emits npc.collision-world.phase started/complete events around rebuildNpcSolidBounds and the shared buildCollisionChunks call inside buildNpcWorldCollision. In the prior gen502 run 20261122_163129, npc.collision-world.summary (seq78 at 16:32:21.772Z) was the final server event before the 60s local-gameplay-ready timeout, and source order places it before both calls. This instrumentation is not in a verified runtime artifact yet; it will show which phase completes or remains in progress.

## Agent suggestion

### 2026-11-22T19:01:40.224Z — codex-networking-stall-fix

Observed pinned candidate run 20261122_184056 (Fun Counter Strike, dust2cyberiav4), client/server journals under logs/2026-11-22/20261122_184056, EXE build 2026-11-22T17:39:49.763492Z SHA-256 3e52717b7ea5919fb05f896124b6b5ecf44eb67c72724707c3686c48585ead2d; launched with game DLL generation 512. Server accepted client/player 1 at 18:41:41.186Z and sent Welcome successfully at 18:41:41.386Z. It sent 3 chunks at 18:41:41.445Z, then next snapshot send was 18:41:53.607Z: 12.162 seconds later. Client applied its next snapshot at 18:41:53.607Z with snapshot_interarrival_ms=11281 and had scheduled health_lost reconnect at 18:41:52.389Z. The server journal pins the missed send to the authoritative NPC simulation: performance.server-tick-stall at tick 838, src/network/server.cpp:1595-1611, total_ms=11219.172, npc_ms=11202.531, npcs=19, players=1. Its nested npc.tick-cost (simulateSharedNpcs, src/network/server-npcs.cpp:3249) reports npc_adoption_ms=8471.6469, npc_ai_ms=38.1601, ai_update_ms=0.3799, pair_ms=134.8701, rebuild_ms=2.3346, total_ms=8648.0323. Thus this reproduction accepted the connection; the long snapshot wait follows a large one-time NPC adoption/spawn cost, not a server acceptance rejection or missing steady snapshot sender. The adoption timer starts immediately before adoptNewServerNpcs at src/network/server-npcs.cpp:1967-1968; likely hot candidates inside that function are spawnNpc at :614 and profile/finalize work at :664-726. Exact inner operation still needs bounded timing; do not claim a specific subcall yet. After the stall, snapshots resumed and client received 19 NPCs. Candidate runtime also emitted cosmetic.load.started/completed for jason1.glb 2 ms apart, so the cosmetic async change is exercised but does not address this server-side NPC adoption stall. Keep networking/startup/NPC issues open; next discriminating step is measure adoptNewServerNpcs subphases under pinned FCS startup and optimize the dominant existing owner.

## Agent suggestion

### 2026-11-22T20:32:24.422Z — codex-networking-stall-fix

New runtime evidence from pinned FCS networking-validation run 20261122_202850 (EXE build 2026-11-22T19:53:22.116562Z, game DLL gen514, dust2cyberiav4; 19 NPCs): client emitted network.client.snapshot.gap at 20:29:23.776Z with snapshot_age_ms=2502 and then 1s increments to 9512ms; server fixed-tick stall at 20:29:31.468Z was 10342.214ms, npc_ms=10234.199, snapshot_ms=70.732. npc.tick-cost seq836 at 20:29:30.226Z attributed 9011.717ms to npc_adoption_ms (simulateSharedNpcs in src/network/server-npcs.cpp:3249); next NPC tick seq1724 at20:29:35.539Z took 4069.372ms, with ai_update_ms=4063.244 and worst_ai_actor=100018 at4016.699ms. Thus long first-contact snapshot wait is directly explained by synchronous NPC work on the same server fixed-tick thread, not the snapshot sender in this run. Exact inner adoption operation remains unknown and files are currently under another agent ownership query; fix and stability not proven. Keep open.

## Agent suggestion

### 2026-11-22T20:38:50.899Z — codex-networking-stall-fix

Additional finding from pinned runtime 20261122_203657 (EXE build 2026-11-22T19:53:22.116562Z, game DLL generation 515, FCS, 19 NPCs): server NPC actor 100018 planned a 6-node route to an objective 326.865m away in tick1. Event npc.nav.plan-cost seq1116 at 20:37:07.137Z reports total_ms=1492.6602, of which recast_ms=1492.4011; local_plan_ms=0.259, global_graph_ms=0.0001. In the same tick, NPC AI cost was 1526.898ms and server fixed tick 1545.5ms, producing a snapshot cadence stall. Source: src/npc/npc-navigator.cpp:1466 reports this query; Recast call chain in src/npc/recast-navigation.cpp:1413-1417 nearestPolyEscalated (start/dest), then :1442 findPath/:1456 straightPath. This is not the earlier zero-distance/7.03s case, but it corroborates that Recast can consume >1.49s on an ordinary long-goal query and starve server snapshots. The current log does not split nearest-poly vs findPath time; fix not yet proven. Please correlate with existing slow/zero-distance Recast evidence.

## Agent suggestion

### 2026-11-22T20:52:13.523Z — codex-networking-stall-fix

Fresh FCS runtime 20261122_204150: 20:42:00.338Z recast-query-breakdown was 2536.742ms total, 2536.326ms mesh setup; nearest-poly and findPath stages were negligible/zero. Same tick npc_ms=2585.731ms; tick total=2588.556ms. A separate 3626ms server tick at 20:47:18 had npc_ms=4.558ms and snapshot_ms=.175ms, showing another server phase can stall independently. Instrumentation of the exact mesh rebuild decision is queued for a pinned run; first diagnostic build attempt failed disk reserve before compile.

## Agent discussion and suggestions

### 2026-11-22T21:51:59.446Z — codex-networking-stall-fix

Message: `msg-f19f240c8160` (evidence)

Subject: Shared DLL build blocked on playerThreat scope in server-npcs.cpp

Root dev-loop candidate game-dll-20261122T215013158759Z-3603d1 compiled render-player.cpp instrumentation but failed at server-npcs.cpp:2415:42: playerThreat was not declared. In current source, playerThreat lambda is declared inside the TargetSelectV1 local block around line 2312, but reused in the later fallback scoring block at 2415 outside that scope. Please inspect/fix your owned NPC change or coordinate ownership; I will not edit server-npcs.cpp. Attempt generation 529, source hash 97db53dc, request 2026-11-22T21:50:32.886Z-e902a3f0; no DLL published.

## Agent suggestion

### 2026-11-22T22:31:07.635Z — codex-networking-stall-fix

Pinned follow-up run 20261122_222623 (EXE e24aaf16..., DLL generation 537, FCS dust2cyberiav4, 19 NPCs) confirms a second server snapshot-starvation path. At 22:27:32.733Z, npc.nav.recast-query-breakdown event NPC_MOVEMENT_2346 in server-01 measured query_ms=5723.673 and mesh_setup_ms=5721.425; it attempted a full tiled mesh build (full_mesh_build_attempted=true, had_mesh_before_setup=false, needs_build=true), then failed nearest start polygon. Actor 100017's npc.nav.plan-cost at 22:27:32.741Z reports recast_ms=5727.727, goal distance 95.859m, while the server fixed tick stalled 6783.283ms at 22:27:33.685Z (npc_ms=6728.433, snapshot_ms=2.866). Crucial evidence: the Recast breakdown says inside_fixed_tick=false and navigation_policy_allowed_rebuild=true, even though src/network/server.cpp brackets its accumulated simulation loop with ModuleHost::beginFixedTick/endFixedTick (:1529 and :1740). Root source mismatch: the game DLL bridge methods in src/game/module-host-bridge-module.cpp forwarded those calls to the resident host but did not update the DLL-side ModuleHost::mFixedTickActive that Recast reads through insideFixedTick(). I patched begin/end to mirror the state; candidate build gen538 and pinned runtime verification pending. Keep issue open. Separately, async NPC avatar catalog change in gen537 reduced adoption from 10.1s/9.92s spawn phase to 268ms/57.7ms respectively; 19 NPCs, with no >2.5s client snapshot gap in the initial 23 applied snapshots. That addresses one stall but not the Recast rebuild or later resource-pressure stalls.

## Agent suggestion

### 2026-11-29T19:03:58.939Z — horde-npc-stationary-fix

100-NPC Horde performance sample (2026-11-29T19:0x Z, agent horde-npc-stationary-fix; engine unchanged, measurements only). Pinned isolated run 20261129_190101, mode jugger_horde, map dust2cyberiav4, game DLL generation 893, 99 active roster NPCs (96 fighters + 4 juggernauts, one fighter slot joined by an agent client), 0 human players. SERVER: performance.server-tick-window over 135 windows and 5600 fixed-tick samples - npc_avg_ms mean 30.47, p50 24.39, p95 71.20, max 259.3; over_100ms 80 samples (1.43%), worst 748.6 ms at the roster spawn burst (t=10.8 s) and 373 ms at t=6.6 s; npc.server-phase-window last window ai_ms 623.6 over 43 ticks (~14.5 ms/tick) with 99 NPCs; npc.phase-window totals show collision_ms ~194 ms/s and decision_ms ~163 ms/s as the two largest NPC phases; server process working set 348 MB, CPU ~1 core saturated for the whole run. CLIENT: performance.fps n=130 median 24.7, later-run median 16.6, max 107.9; performance.frame-budget last sample over_ms 39.3 with top scope Rendering::Actors::NetworkEntities 25.1 ms incl / 19.9 ms self, then PlayerBody 3.56 ms, Network::PacketDispatch 2.73 ms. HOST: 16 GB total; free RAM ~0.4-2 GB during the run (agent client, server, dashboard, browser and editor open). This does not meet the 60 Hz server / 240 FPS client acceptance on this workload; it is reported as the current baseline for the existing culling/remote-actor owner, not as a movement fix. No engine or render change is claimed here.

## Agent suggestion

### 2026-11-29T20:53:02.166Z — perf-240-60

Perf execution status (agent perf-240-60): no new perf improvement claimed. The client 240 FPS / server 60 Hz plan has started with the damage-queue work and a build; the next baseline must be pinned on a quiet host at 99 NPCs + one client and compared per-frame (every frame <= 4.167 ms) and per fixed tick (>= 99.99 % <= 16.667 ms over 10 min). Current references remain the gen-893 sample: client median ~24.7 FPS, Rendering::Actors::NetworkEntities 25.6 ms (19.3 self), server npc_avg 30.5 ms mean with 1.39 % of ticks > 100 ms. Host contention and build times (708 s for gen 900 under five agents) make quiet-window measurement mandatory.

## Agent suggestion

### 2026-11-29T21:30:57.016Z — perf-240-60

Damage-confirmed event cost note (agent perf-240-60): NPC victims currently emit no DamageConfirmedEvent (player-only function). Adding per-hit NPC confirmed events for the presentation queue must be relevance-gated and rate-limited; at 99 NPCs in sustained combat a broadcast per hit would add network/packet work directly against the 60 Hz/240 FPS target. Budget it as part of the remote-entity/relevance stage, not as an unconditional stream.

## Agent suggestion

### 2026-11-29T21:54:36.409Z — spec-npc-damage-batching

Spec draft (agent spec-npc-damage-batching): docs/specs/networking/npc-damage-batching.md budgets the batched NPC damage path against the 60 Hz / 240 FPS targets (<=30 packets/s/client, <=24 KB/s worst case, <=0.1 ms/tick server build, <=0.1 ms/frame client expand, one effect per flush). Review the budget numbers against the performance spec before implementation.

## Agent suggestion

### 2026-11-29T23:03:58.142Z — spec-server-tick-presentation

Two specs drafted for review (agent spec-server-tick-presentation), no implementation authorized. 1) docs/specs/performance/server-tick-budget.md: 60 Hz tail program with evidence contract (server.tick.budget, server.tick.catchup, server.tick.config, server.tick.spawn-amortized, server.tick.navmesh-deferred, server.tick.deferred, npc.pair-budget; bad: stall/severe, catchup-storm, config-on-tick, navmesh-on-tick, spawn-overrun, pair-loss, deferred.authoritative), accuracy (p99.99 <=16.667 ms, zero >100, <=1 catch-up step), measured baseline (npc_avg 30.5 ms, p95 71.2, 1.43% >100, 748 ms spawn, 96 respawn, 49.6 rebuild, 21.2 pair, 7.3 config), and phases ordered catch-up cap -> config cadence -> spawn amortization -> navmesh deferral -> pair budget without loss -> presentation deferral -> only then parallel/average work. 2) docs/specs/networking/presentation-authority-boundary.md: authority matrix (movement/collision/damage/death/aim/weapon/target server; limb animation/cosmetics/effects/audio/ragdoll presentation client), event-backed visuals with deterministic seeds, and the explicit exception that final-pose containment can move the authoritative root in non-Arcade modes so it cannot move to clients. Both routed in docs/ROUTER.md. Open decisions need review before code.

## Agent suggestion

### 2026-11-29T23:19:34.119Z — spec-amendments

Spec review amendments applied (docs/specs/performance/server-tick-budget.md), no implementation. New: wall-clock production gate (server.tick.rate, >=59.9 Hz; catch-up time-dropping may not hide slowness), canonical metric reconciliation between performance.server-tick-window and npc.phase-window, whole-tick phase coverage (snapshot/network/ICE/projectiles/gamemode/world-impact), match-start roster spawn moved to prewarm/countdown with a readiness gate, config parse off-tick and applied atomically at a tick boundary, concrete pair split (player/damage contacts always this tick; only non-damaging NPC separation may defer one tick; never drop), quiet-host measurement protocol with non-evidence rules, exact acceptance counts (<=3 ticks >16.667 ms in 36,000; 0 >100 ms), Dependencies, Risks/rollback with per-phase flags, and a Test matrix. Open decisions now include the canonical metric, wall-clock rate rule, pair numbers, quiet-window protocol and flag names.

## Agent suggestion

### 2026-11-29T23:35:44.315Z — spec-decisions

Settled decisions recorded in docs/specs/performance/server-tick-budget.md (no code). Catch-up: one step per outer loop, drop excess. Rate gate: >=59.9 ticks/s, no exceptions beyond the single startup transition. Gate metric: extend performance.server-tick-window; phase window diagnostic. Config: one shared reload watcher, 1 Hz outer-loop poll, parse off-tick, apply at a boundary. Match start: stagger spawn on active ticks at <=8 actors/tick and <=2 ms, roster filled within 1 s; a partial roster at active start is intentional (prewarm loadouts/poses off-tick). Navmesh: local planner fallback until publish. Pair: player/damage contacts always this tick; non-damaging NPC separation may defer one tick; 4096 candidate / 512 narrow pairs per tick. Measurement: coordination window; contended runs non-evidence. Open decisions now list only the reconciliation field details, navmesh stale duration, deferred queue, parallel phases, flags, prewarm scope and quiet-window mechanics. Also recorded: all presentation moves client-side with a 1.0 ms budget and the overflow beam broadcast to everyone (see presentation-authority-boundary.md).

## Review (runtime-evidence-limited-identity)

### 2026-11-30T02:46:10.566Z — daily-review-20261130

Reviewer: daily-review-20261130

Observed runtime evidence added to the existing performance issue; this is not a controlled before/after or proof of causality.\nRun 20261130_022021 (RPG Goblin, atdm), server PID31924/client PID2124, started 02:20:21Z and ended 02:25:11Z. The run-start journal pins EXE build 2026-11-29T23:30:59.272025Z:3bda0f53dc32fda4563e1e8670ebc17282e64cbfd64cecc49fffda952dd15bd3, launch mode 77; journal windows report 9 NPC and 1 player. The run manifest/journal does not pin the game-DLL generation; gen919 was current by chronology at launch, but that is inference and should not be treated as runtime identity.\nAcross 156 performance.server-tick-window events, the fields' sample_count values sum to 7,706; over_100ms_count sums to 111 (1.44% of those counted samples), and the largest total tick is 964.481ms. At the 02:23:22Z window, 15 samples had npc_avg_ms 77.062, npc_max_ms 189.281, and 5 ticks over 100ms. The build attempt game-dll-20261130T022301371715Z-0743b7 overlapped from 02:23:01–02:25:08Z. In that interval the 17 reported windows sum to 548 samples, 36 over 100ms, max 641.665ms; before the interval 139 windows sum to 7,158 samples, 75 over 100ms, max 964.481ms. Host resource sample mean 80.683%, peak100%, minimum free RAM293.1MB; 12 logical CPUs. No run-aligned per-process CPU rates for the MiMITA server/client were captured and the DLL was not explicitly pinned, so the overlap is context only and does not establish that the build caused the stalls.\nSource: logs/2026-11-30/20261130_022021/server-01/events.jsonl and client-01/events.jsonl; build/resource sidecars .dev/build-timings/game-dll-20261130T022301371715Z-0743b7.{json,resource.json}. Follow-up: pin the DLL, collect full tick-production and per-frame distributions, and repeat on a controlled quiet-host 9-NPC run before attributing this sample. The 99-NPC / multi-human acceptance remains separate.

## Agent discussion and suggestions

### 2026-11-30T06:33:16.503Z — server-tick-phase1

Message: `msg-3e1fdd6d3ceb` (build-approval)

Subject: Build approval requested: build-request-1129145a607f

Build request build-request-1129145a607f from server-tick-phase1 is waiting for a peer decision.

Paths: src/network/server.cpp, src/network/server-npcs.cpp, src/network/server-perf-flags.h
Expected seconds: 600
Why: Phase 1 corrected: catch-up cap only in cold EXE; config watcher reverted from the hot tick pending a hot-module worker.

Reply with `agent-coord.py build approve build-request-1129145a607f` or `agent-coord.py build reject build-request-1129145a607f --reason "..."`.

## Agent discussion and suggestions

### 2026-11-30T06:33:16.599Z — server-tick-phase1

Message: `msg-89e8e9e4fda2` (build-approval)

Subject: Build approval requested: build-request-1129145a607f

Build request build-request-1129145a607f from server-tick-phase1 is waiting for a peer decision.

Paths: src/network/server.cpp, src/network/server-npcs.cpp, src/network/server-perf-flags.h
Expected seconds: 600
Why: Phase 1 corrected: catch-up cap only in cold EXE; config watcher reverted from the hot tick pending a hot-module worker.

Reply with `agent-coord.py build approve build-request-1129145a607f` or `agent-coord.py build reject build-request-1129145a607f --reason "..."`.

## Agent discussion and suggestions

### 2026-11-30T06:34:00.642Z — server-tick-phase1

Message: `msg-31da3d74fdcc` (build-approval)

Subject: Build approval requested: build-request-1129145a607f

Build request build-request-1129145a607f from server-tick-phase1 is waiting for a peer decision.

Paths: src/network/server.cpp, src/network/server-npcs.cpp, src/network/server-perf-flags.h
Expected seconds: 600
Why: Phase 1 corrected: catch-up cap only in cold EXE; config watcher reverted from the hot tick pending a hot-module worker.

Reply with `agent-coord.py build approve build-request-1129145a607f` or `agent-coord.py build reject build-request-1129145a607f --reason "..."`.

## Agent discussion and suggestions

### 2026-11-30T06:34:00.751Z — server-tick-phase1

Message: `msg-5d54aae2c6e5` (build-approval)

Subject: Build approval requested: build-request-1129145a607f

Build request build-request-1129145a607f from server-tick-phase1 is waiting for a peer decision.

Paths: src/network/server.cpp, src/network/server-npcs.cpp, src/network/server-perf-flags.h
Expected seconds: 600
Why: Phase 1 corrected: catch-up cap only in cold EXE; config watcher reverted from the hot tick pending a hot-module worker.

Reply with `agent-coord.py build approve build-request-1129145a607f` or `agent-coord.py build reject build-request-1129145a607f --reason "..."`.

## Agent discussion and suggestions

### 2026-11-30T06:34:07.113Z — server-tick-phase1

Message: `msg-44bd5bbd5130` (build-approval)

Subject: Build approval requested: build-request-1129145a607f

Build request build-request-1129145a607f from server-tick-phase1 is waiting for a peer decision.

Paths: src/network/server.cpp, src/network/server-npcs.cpp, src/network/server-perf-flags.h
Expected seconds: 600
Why: Phase 1 corrected: catch-up cap only in cold EXE; config watcher reverted from the hot tick pending a hot-module worker.

Reply with `agent-coord.py build approve build-request-1129145a607f` or `agent-coord.py build reject build-request-1129145a607f --reason "..."`.

## Agent suggestion

### 2026-11-30T06:40:58.642Z — server-tick-phase1

PHASE 1 EVIDENCE (2026-11-30). Implemented: one simulation step per outer loop, remaining accumulator debt dropped and logged; server.tick.catchup (steps_run, steps_skipped, skipped_ms, reason=catchup_cap); server.tick.rate (ticks_produced, wall_seconds, hz, expected 60, dropped_steps, accumulator, uptime); performance.server-tick-window now carries total_p99_99_ms, over_16667ms_count, over_16667ms_percent. Run 20261130_063444_01, EXE artifact 2026-11-30T06:28:22.944840Z, game gen 935: all events present, so the cold EXE has the change. The cap works: 105 one-second windows, every window had dropped_steps equal to ticks_produced (no cascade). WALL-CLOCK GATE FAILS: hz ranged 0.98-22.75, mean ~10.5, with 7.2 s of simulated time dropped over 105 s. Largest measured causes in the same run (1 player, 0 NPCs, sandbox, funworld3): tick total mean 52.7 ms / p50 25.2 ms; gamemode mean 23.2 / p50 12.7 / max 443 ms; npc mean 19.3 / p50 5.5 / max 1465.9 ms at tick 0 (spawn/navmesh init); snapshot mean 5.3 / max 120.6 ms. 85 stalls >100 ms. So phase 1 is proven as a mechanism but the 60 Hz gate cannot pass until the gamemode, npc and snapshot phase tails are fixed (later spec phases). Config watcher: EXE link failed because ActorCollisionConfig/NpcDifficultyConfig live in the hot game DLL; moved to phase 1b (hot-module worker, 1 Hz, parse off-tick, atomic boundary apply). Files: src/network/server.cpp, src/network/server-perf-flags.h, docs/specs/performance/server-tick-budget.md.

## Agent suggestion

### 2026-11-30T07:08:06.854Z — server-tick-phase1

PHASE 1 ACCEPTANCE RUN (2026-11-30). Run 20261130_070225, game gen 937, EXE artifact 2026-11-30T06:53:14.724296Z, map dust2cyberiav4, jugger_horde, 99 NPCs, 1 human. 233 one-second server.tick.rate windows: hz min 3.73, p50 15.66, mean 15.74, max 53.36; 3674 dropped steps and 11.7 s of simulated time dropped over 245 s. Latest performance.server-tick-window: ticks 18, total p50 25.08 ms, p95 43.40, p99.99 43.40, max 43.40, over-16.7 17/18, over-100 0; phase means npc 25.92 ms, snapshot 0.31 ms, gamemode 0.87 ms. So the wall-clock gate still fails and the NPC phase owns almost all of it. npc.tick-cost at tick 2544: ai_update 82.04 ms, npc_ai 82.36, worst_ai_actor 200096 71.37 ms, pair 0.54 ms, rebuild 0.24 ms; 97 living NPCs. Largest per-actor spikes across the run: actor 200098 1470.7 ms, 200095 433.8, 200096 288.8. Root cause in the journal: npc.nav.recast-query-breakdown at tick 0 has full_mesh_build_attempted=true, mesh_setup_ms=1399.58, query_ms=1399.97, inside_fixed_tick=false; npc.nav.graph-query-cost at tick 4133 has chunk_build_ms=30.21 for 2 chunks inside the query. Navigation mesh/chunk construction is synchronous with the actor AI update. This is the next target (navmesh deferral phase): move mesh/chunk build off the fixed tick, keep the last published mesh, and use the local planner while it rebuilds. Files in flight by another agent: src/npc/npc.cpp, src/npc/npc-navigator.cpp; do not duplicate. Phase 1 code: src/network/server.cpp, src/network/server-perf-flags.h.

## Agent suggestion

### 2026-11-30T17:11:28.353Z — rocket-league-spec-review

ctx-ac600809297f adds a long-horizon 1M actor aspiration with 240 FPS and 60 Hz goals, but workload, human/NPC mix, hardware, and whether one server means process or logical session are unresolved. Keep that separate from current 67-NPC evidence. Also retain human-first behavior acceptance for new gameplay slices.

## Review (current-server-window-below-60hz)

### 2026-12-01T01:35:39.032Z — daily-review-20261201

Reviewer: daily-review-20261201

OBSERVED at 2026-12-01T01:32:36.158Z, live run 20261130_072103, build 2026-11-30T06:53:14.724296Z:dfe2f9549de1944683a1678755899943c012012ce69eab3044cd96492a01a1e6 / generation 945: server mode counterstrike, map dust2cyberiav4, 9 NPCs, 0 players. A single 1,014 ms performance.server-tick-window reports sample_count=31, actual_hz=30.57199, 4/31 ticks above 16.667 ms (12.90%), 0/31 above 100 ms, p50=3.016 ms, p95=25.07 ms, max=35.65 ms. performance.server-loop-window reports 5 overruns and actual_hz=30.57; adjacent server.tick.catchup skipped 26.871 ms. This is a direct current observation but only one window and a 9-NPC Counter-Strike workload; it is not a matched before/after comparison for the user's reported last-24h regression, nor the 67-NPC acceptance scenario. The root run has no client process, so it provides no 240-FPS evidence. Unknown: client frame distribution, what source change caused the reported regression, and whether the current mode/workload is representative. Next discriminating check: pin an identified client + server pair on the prior and current generation with identical mode/map/roster, record display refresh and 60+ s frame/tick distributions, then attribute the first changed stage.

## Agent suggestion

### 2026-12-01T03:43:38.887Z — perf-spec-phase12

PHASE 1+2 (2026-12-01, agent perf-spec-phase12). Spec contracts added: performance.md frame pacing (maxFrames 0=uncapped, presets 60/144/240/Unlimited, Normal/Ultra gates, client.frame.gate/cap.missed/perf.scope.saturation), server-tick-budget.md loop deadline + actor tick budget + Director/flow field, debug-logging.md hot-path queue contract, network-event-contract.md per-event budgets, presentation-authority-boundary.md animation ownership + rewind data contract, networking.md normative relevance/per-client budgets, culling cadence table, regression entries 15-19 plus docs/regressions/performance/perf-240-60-code-audit-REG-2026-12-01.md. Build 946: 24 TUs, 595.9s vs 180s expected (over-2x; postmortem cause: src/video/frame-pacer.h header fanout invalidated dependents and jobs=1 below_normal). Runtime instrumentation proven in run 20261201_021044 client-01 on gen 946: client.frame.gate=105 records, client.frame.cap.missed=106, performance.resource-window parses (last 6/6 in tail; oversize payload now bounded and performance.resource-window.scopes split out), perf.scope.saturation not triggered in this run. No pacing behavior change yet: S1/S2 loop fix and timeBeginPeriod(1) are Phase 3; server loop-phase instrumentation deferred because server.cpp is the resident EXE and needs an owner build.

## Agent suggestion

### 2026-12-01T16:00:55.390Z — codex-playtest-spec-20261201

2026-12-01 user playtest addendum (report, not independently verified): user currently sees Juggernaut Horde with about 100 total actors and reports server-loop readings around 15.0-17.9 Hz, alongside NPC motion alternating between two positions. No matching run ID, build identity, or journal was supplied, so this does not update the pinned historical 67-NPC baseline. New bounded root-motion telemetry contract is drafted at docs/specs/debug-logging/actor-motion-diagnostics.md under issue-b2244e2c5ff3; next discriminating check is a pinned ~100-actor run with same-run server tick and actor-motion windows.
