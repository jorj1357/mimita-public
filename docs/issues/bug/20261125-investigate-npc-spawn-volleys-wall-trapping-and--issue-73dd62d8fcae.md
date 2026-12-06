# issue-73dd62d8fcae: Investigate NPC spawn volleys, wall trapping and actor jitter

## Human report (verbatim, immutable)

> Every time NPCs spawn, they shoot, they all shoot like a rocket launcher or like they all shoot weapons all at the same time. Just like one time and then they stop. ... NPCs are still running into walls. ... their actual body will have a jittering issue ... back and forth between where they are right now and where they were when they started jittering.


## User quote

### 2026-11-29T17:25:59.016Z — issue-intake

Via issue-intake; supports unspecified:

> NPCs are just sitting still. Some, there's still some jittering for some NPCs, like they'll go back and forth between one position and then another. Needs to be entirely smooth. NPCs like are just at the spawn sitting still. And even me as like the player, I have some jittering. ... the issue is NPCs just started moving three minutes, 34 seconds into the round. So this is on Juggernaut Horde map. ... One NPC is absolutely stuck inside of a wall. ... NPCs just aren't moving at all in Juggernaut Horde. ... There's two NPCs confirmed stuck outside the world. ... NPC issue where NPCs are just like running around in a circle, like literally just in a circle. ... I want to totally avoid any walking into walls, any like sitting still for NPCs.

## Agent suggestion

### 2026-11-29T17:25:59.519Z — issue-intake

New user playtest report, 2026-11-29: Juggernaut Horde NPCs on both teams mostly stood still at spawn; user observed movement begin only at 3:34 into the round. A few NPCs jittered back/forth about 0.5-1m from capsule position, one inside a wall and two outside the world; some NPCs circle indefinitely. Juggernaut NPCs sometimes shoot then stop. User also reports own-player jitter and sporadic long-distance decal visibility flicker. These are user observations only: run/build/map/PID/journal are not yet identified, and performance/culling or new procedural animation are hypotheses, not causes. First next action: discover relevant live process/run and inspect identity and journals before source-level attribution; trace NPC movement scheduling/culling and authoritative/interpolated transforms; measure 100-NPC plus human-load target. Desired outcome: continuous smooth, collision-safe movement without stalls or orbit loops under the intended 100-NPC Horde workload.

## Context

### 2026-11-29T17:26:58.494Z — issue-intake

reproduction: User reports active playtest observations in Juggernaut Horde; exact run, map, generation, process identity, and journal were not supplied. First inspect any relevant live checkout process and its build/mode/journal.
expected_behavior: NPCs move continuously and smoothly, resolve world collision, do not stall or orbit; player and NPC transforms show no unexplained jitter; long-distance decals do not pop.
acceptance: Reproduce on a pinned runtime and verify all observed symptoms against the stated workload; specifically measure movement continuity and collision outcomes at 100 NPCs with additional human load.
paths: ['src/npc', 'src/network', 'src/entities', 'docs/features/npc-behavior.md', 'docs/specs/npc-behavior/npc-behavior.md', 'docs/architecture/player-npc-systems/npc-movement.md']
related_build: unknown
related_run: unknown
evidence: {'observed': 'User playtest report: Juggernaut Horde NPCs mostly stationary, movement reportedly started at 3:34; jitter around capsule position; one NPC in wall, two outside world, some circle; player jitter and distant decals pop', 'inferred': 'Performance/culling and new procedural animation may relate; unconfirmed', 'unknown': 'exact run/build/PID/map/journal and NPC count'}
risk: Root cause is unverified; avoid changing scheduling/culling or adding parallel AI until the first missing movement/transform step is identified.
proof_expectation: Relevant existing live run inspection followed by pinned runtime evidence with NPC IDs, authoritative and rendered transforms, navigation/collision outcomes, counts, and journals.
context_id: ctx-ca87f99c19c6

## User quote

### 2026-11-29T18:03:02.747Z — horde-npc-movement-prompt

Via horde-npc-movement-prompt; supports unspecified:

> Juggernaut Horde NPCs all sitting still cant happen, all NPCs need to be constantly moving shooting going toward the goal, we can keep performance high but cannot let NPCs just sit still.

## Context

### 2026-11-29T18:03:03.165Z — horde-npc-movement-prompt

reproduction: Run Juggernaut Horde with active NPCs on both teams. Observe NPCs throughout the round, especially at spawn, after target acquisition/weapon fire, under load, and when blocked or occluded. Prior user report says some NPCs remained at spawn and did not move until 3:34; exact run/build/journal was not supplied.
expected_behavior: Every alive, active NPC continuously makes progress toward the mode's configured objective/goal and engages valid targets according to its role, weapon, and cooldown; a performance optimization never leaves it stationary. Blocked or temporarily targetless NPCs replan/advance rather than silently idling. No synchronized spawn volley or prolonged combat stop.
acceptance: A pinned Juggernaut Horde run includes 100 active NPCs plus recorded human count/workload; every living active NPC has bounded movement-progress or explicit, short-lived recovery/action state throughout the observed window, with no unaccounted stationary interval. Track target/goal, movement intent, nav result, collision/blocking, firing gate/cooldown and shot events per NPC. No NPC waits minutes to start moving; movement remains collision-safe and jitter-free. Record client FPS, server tick distribution, NPC update cost and resource data before/after so performance remains high without stationary NPCs.
paths: ['src/npc', 'src/network', 'src/entities', 'docs/features/npc-behavior.md', 'docs/specs/npc-behavior/npc-behavior.md', 'docs/architecture/player-npc-systems/npc-movement.md', 'docs/specs/performance/culling-and-work-avoidance.md']
evidence: {'source': 'user requirement', 'observed': 'User states Juggernaut Horde NPCs sitting still is unacceptable and asks for constant movement/shooting/progress toward goal while retaining high performance', 'unknown': ['exact live run/build/map/PIDs/journals', 'mode-specific meaning of goal for each role', 'stationary actor owner: AI, nav, collision, server tick, culling, networking, or rendering']}
risk: Unbounded per-NPC decision work could reduce server/client performance; optimizing by freezing NPC movement violates the requirement. Keep one AI/movement owner, bound decision work, and preserve fixed-tick collision and authoritative state.
proof_expectation: Pinned generation and live Juggernaut Horde client/server journals with a full roster/NPC IDs, continuous movement/goal/target/fire and blocker/replan events, observed client rendering, and measured performance over a sustained representative 100-NPC plus human workload.
context_id: ctx-8e694ae5b2a0

## Agent suggestion

### 2026-11-29T18:03:04.128Z — horde-npc-movement-prompt

Agent task prompt: Fix stationary NPCs in Juggernaut Horde

Own the existing shared issue `issue-73dd62d8fcae`. In Juggernaut Horde, active NPCs sitting at spawn or stopping after a shot cannot happen. Every alive, active NPC must keep progressing toward the mode's configured goal/objective and engage valid targets according to its role, weapon and cooldown. Preserve high performance, but do not achieve it by culling or freezing NPC movement. The intended scale is 100 NPCs plus additional human players.

Start by syncing with agent coordination, checking the issue discussion and current ownership, then inspect relevant live checkout processes with `evidence-watch.py list --json`. If a matching live Horde run exists, inspect its PID, executable/build identity, exact mode/map, NPC roster/count and journals before asking for a new launch. Do not control or stop human/other-agent runs. Treat the earlier “movement began at 3:34” and other user observations as unverified until tied to current run evidence.

Read `docs/features/npc-behavior.md`, `docs/specs/npc-behavior/npc-behavior.md`, `docs/architecture/player-npc-systems/npc-movement.md`, and the culling/performance and collision/network routes selected by `docs/ROUTER.md`. Trace the first failing step from active roster/role, AI goal and target selection, nav request/result, movement intent and fixed-tick integration, world collision/recovery, server replication, and client interpolation/rendering. Distinguish a truly stationary authoritative capsule from a moving capsule whose rendered body is frozen or jittering. Check if culling, update budgets, spawn waves, shared AI cadence, blocked paths, combat cooldowns, or target loss suppresses progress; do not assume the cause.

Implement the smallest change in the existing owner that guarantees progress for every active NPC. Decision/path planning may be budgeted or staggered only if locomotion and authoritative state keep advancing; no NPC can be silently frozen because it is offscreen, far away, waiting for an AI slot, or temporarily without a target. When blocked, outside bounds, or targetless, emit bounded owner-level evidence and replan/recover or advance toward the configured objective. Keep shooting role- and target-correct, respect weapon cadence/ammo, and prevent a synchronized spawn volley; do not fire blindly just to create activity. Avoid per-frame/per-NPC logging, duplicate brains, and parallel movement systems. Preserve fixed 60 Hz collision and existing cached broadphase rules.

Before any compiler-input edit, follow the shared DLL change-note, approved build-request and root dev-loop workflow. After each build, inspect `game-generation.ready.postmortem` and address the largest measured cost before another build. Then prove the change in a fresh pinned live Horde run: 100 active NPCs plus a recorded human count, sustained play, per-NPC goal/target/movement/nav/blocker/fire state, client/server journals, and visual confirmation. Acceptance requires no minutes-long startup delay and no unaccounted stationary interval among alive active NPCs; blocked/action/recovery intervals must be explicit and bounded. Report client FPS, server tick p50/p95/max, NPC movement/update cost, and relevant host resources alongside the behavioral evidence. If the requested meaning of “goal” differs by Horde role, use the loaded mode configuration and ask one focused clarification rather than inventing a goal.

Append findings, failed attempts, and the measured result to the shared issue. Do not call the issue fixed without pinned runtime proof.

## Agent suggestion

### 2026-11-29T18:09:27.924Z — payload-falls-acceptance

Dispatch-ready prompt added for the next owner: docs/handoffs/2026-11-29-horde-npc-constant-movement-fix-prompt.md. Two source-level leads worth checking before assuming a performance/culling cause: (1) jugger_horde resolves Fighter=juggernaut_swarm and Juggernaut=juggernaut_limited; juggernaut_limited has preferred_range 16.0, so pickNextState can settle into HoldPosition/Aim/Peek/Circle, which is a plausible permanent-stop path for the Juggernaut team. (2) The per-life movement metrics (intent/blocked-motion/local-dwell) are emitted only for fun_cs_rush profiles in src/npc/npc.cpp; Horde currently lacks that measurement, while the generic npc.movement-decision 1s snapshot does name state/final_direction/net_progress. Generalizing the existing metrics to Horde is the smallest proof lever. Neither is runtime-proven; the prompt requires a pinned Horde run first.

## Agent suggestion

### 2026-11-29T18:12:11.436Z — horde-npc-stationary-fix

Live-run evidence for 'NPCs sitting still' (read-only, no source/build change). Run 20261129_170954_01, EXE 2026-11-29T05:00:29.382620Z sha 4c7051a1..., mode jugger_horde, map dust2cyberiav4, server PID 5700, DLL generation 884, 67 roster NPCs (64 fighters team 0 + 4 juggernauts team 1, npc_spawn max_count 67), 0 active human players (client-01 stale since 17:21Z), journal logs/2026-11-29/20261129_170954_01/server-01/. OBSERVED: sampled fighters (ids %8==0) emitted 129 npc.movement-decision each; 7 of 8 had 100% zero horizontal movement across the last ~2 minutes (200000, 200016, 200024, 200056: 129/129 zero), state=PATROL, target_visible=false, goal_position=(0,0,0), velocity=(0,0,0). 7010 npc.movement-commitment-replaced + 6967 npc.movement-progress-failed: the same committed_dir (e.g. [1,0]) is re-issued every commit_seconds with progress_distance=0.0. 997 npc.nav-plan-failed (1003 reason=initial, goal_kind=1 ReachPosition, path_nodes=0) toward squad-slot destinations ~200-218 m away. 656 npc.nav.compare all failure=nearest_polygon_failed_both, start_poly_found=false, dest_poly_found=false despite navmesh_polys=1686; npc.navmesh.bake-success reports walkable_triangles=0, and the same 0 appears in every recent run sampled (dust2cyberiav4, payload1). 157 npc.nav.budget-exhausted: local A* exceeds its 6 ms deadline after only 19-76 expansions over ~100-260 candidates (local_plan_ms ~8 ms, path_nodes 0). 59 actors emitted npc.ledge-guard with chosen_dir=(0,0). 565 npc.stuck-episode(recovered), 25 collision.actor-world. INFERRED first-cause chain: (1) route production fails on this map - Recast query finds no polygon at either endpoint while the navmesh reports 0 walkable area, so the shared route owner never returns a path; (2) the custom global graph does not cover the 200 m goal within budget and the 12.5 m local window cannot bridge it; (3) with no route the navigator falls back to the movement commitment, and wall avoidance / ledge guard reduce final move input to zero; (4) nothing replans into a different state, so the authoritative capsule stays put while commitment/no-progress events repeat. Fighters did move ~12 s after spawn (first movement-decision t=7.4 s, last sampled start t=19.7 s), then froze; this run does not reproduce the user's 3:34 start delay and the client was not human-driven, so rendered jitter is untested here. PERF same run: npc.tick-cost total 78.7 ms (ai 77.8 ms) on a stall tick, npc.server-phase-window 528.6 ms per 20 ticks, performance.server-tick-stall 122.999 ms with npcs=67 npc_ms=119.6, 15620 collision.speed_collapse records in the last segment. NEXT (planned, not started): fix route production at the existing owner (Recast walkable-area classification / local-graph budget starvation) plus a bounded always-advance fallback so a route-less NPC still progresses instead of holding zero input; then prove in a pinned Horde run with recorded human count. Open question: configured Horde capacity is 64 fighters + 4 juggernauts (max_count 67), so a 100-NPC acceptance run needs a mode-data capacity/max_count change or a documented override.

## Agent discussion and suggestions

### 2026-11-29T18:12:22.723Z — horde-npc-stationary-fix

Message: `msg-a1c3ed0b155b` (question)

Subject: Horde stationary-NPC fix: path ownership and your server-npcs.cpp diff

I am planning the fix for issue-73dd62d8fcae (Juggernaut Horde NPCs stationary). Live evidence from run 20261129_170954_01 (dust2cyberiav4, gen 884, 67 NPCs): route production fails (656 npc.nav.compare nearest_polygon_failed_both, 997 npc.nav-plan-failed path_nodes=0, 157 nav budget-exhausted after 19-76 expansions), so fighters hold zero move input (129/129 zero-movement samples) while commitments re-issue every 10 s. My planned edits are confined to src/npc/npc-navigator.cpp, src/npc/recast-navigation.cpp and (if needed) src/npc/npc.cpp navigation fallback - I will not edit src/network/server-npcs.cpp. Question: does your in-progress server-npcs.cpp spawn-grounded diff need any other shared NPC file, and is it fine for me to take a content edit lease on the src/npc/nav files above? Reply with the paths you hold; if you do not need them I will proceed on those. No source/build/run change made by me yet.

## Agent suggestion

### 2026-11-29T18:33:02.004Z — horde-npc-stationary-fix

Build + interim runtime evidence (2026-11-29T18:2x Z, agent horde-npc-stationary-fix). BUILD: approved request build-request-de2eb04caf98 auto:no_peers; game DLL generation 886, 24.328 s total (compile 17.569 s, link 1.884 s, publish 0.265 s), 4 TUs compiled, peak host CPU 98.6%, min free RAM 1720 MB; postmortem largest measured cost was host CPU pressure from concurrent build jobs, not this change; no cache invalidation. RUN: isolated root dev-loop test run 20261129_182658, pinned EXE 2026-11-29T05:00:29.382620Z and generation 886, mode jugger_horde, map dust2cyberiav4, server PID per run manifest, 99 roster NPCs resolved from teams [96,4] (max_count 100; one fighter slot is the joined host player), 1 connected agent client, 0 human players (client is agent-driven, no human input). OBSERVED FIX EFFECT: npc.navmesh.bake-success now reports navmesh_polys 1914 and walkable_triangles 2835 (was 0); 6419 npc.nav.result events with reason=recast_route (previously every query was nearest_polygon_failed_both and routes never succeeded); npc.nav-plan-failed dropped to 67 over 146 s (was 997 in ~10 min); 0 of 26 sampled actors were frozen for the whole window and sampled actors displaced 140-199 m; collision.speed_collapse dropped to 48 (was 15620 in ~10 min). REMAINING DEFECT: 41.4% of 1 s movement samples still show zero horizontal movement, and some actors hold position for 25-65 s while state=CHASE and target_visible=false, e.g. actor 200016 at [-816.6,3.8,2335.1] from t=60.4 to t=127.4 with a valid Recast route of path_length 29.2 m toward a destination 123 m away; committed_direction is non-zero but final_direction and velocity are zero, and no stuck episode fires because lastMoveInput is zero. Root cause being fixed next: the cached route's next waypoint can sit above the actor (stacked floor) so the follower returns a zero heading, and a Recast DT_PARTIAL_RESULT corridor (4 polys / 29 m for a 123 m goal) is accepted as a complete route. Next build adds: skip horizontally reached unreachable-rise waypoints in the follower, bounded no-route fallback already in place, and new bounded npc.movement-decision fields nav_valid/nav_has_path/nav_blocked/nav_plan_failed/nav_dir/nav_destination/nav_height_delta/nav_goal_kind/sense_has_target to prove which stage is zero. No issue close; no human visual acceptance yet.

## Agent discussion and suggestions

### 2026-11-29T18:33:18.065Z — horde-npc-stationary-fix

Message: `msg-5660f128fab5` (build-approval)

Subject: Build approval requested: build-request-31f5821290f8

Build request build-request-31f5821290f8 from horde-npc-stationary-fix is waiting for a peer decision.

Paths: src/npc/npc-navigator.cpp, src/npc/npc.cpp
Expected seconds: 120
Why: Second Horde stationary-NPC fix: route follower zero-heading under stacked-floor waypoints plus bounded nav diagnostics.

Reply with `agent-coord.py build approve build-request-31f5821290f8` or `agent-coord.py build reject build-request-31f5821290f8 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T18:33:33.600Z — horde-npc-stationary-fix

Message: `msg-ed9e087b7ec6` (build-approval)

Subject: Build approval requested: build-request-31f5821290f8

Build request build-request-31f5821290f8 from horde-npc-stationary-fix is waiting for a peer decision.

Paths: src/npc/npc-navigator.cpp, src/npc/npc.cpp
Expected seconds: 120
Why: Second Horde stationary-NPC fix: route follower zero-heading under stacked-floor waypoints plus bounded nav diagnostics.

Reply with `agent-coord.py build approve build-request-31f5821290f8` or `agent-coord.py build reject build-request-31f5821290f8 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T18:33:42.879Z — horde-npc-stationary-fix

Message: `msg-f6e995b2acd1` (build-approval)

Subject: Build approval requested: build-request-31f5821290f8

Build request build-request-31f5821290f8 from horde-npc-stationary-fix is waiting for a peer decision.

Paths: src/npc/npc-navigator.cpp, src/npc/npc.cpp
Expected seconds: 120
Why: Second Horde stationary-NPC fix: route follower zero-heading under stacked-floor waypoints plus bounded nav diagnostics.

Reply with `agent-coord.py build approve build-request-31f5821290f8` or `agent-coord.py build reject build-request-31f5821290f8 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T18:37:58.139Z — horde-npc-stationary-fix

Message: `msg-71d0d5e27637` (build-approval)

Subject: Build approval requested: build-request-782b9c530c27

Build request build-request-782b9c530c27 from horde-npc-stationary-fix is waiting for a peer decision.

Paths: src/npc/npc.cpp
Expected seconds: 90
Why: Third Horde stationary-NPC fix: ledge guard no longer zeroes heading on ascending routes or when boxed in.

Reply with `agent-coord.py build approve build-request-782b9c530c27` or `agent-coord.py build reject build-request-782b9c530c27 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T18:38:20.051Z — horde-npc-stationary-fix

Message: `msg-faa5831326a0` (build-approval)

Subject: Build approval requested: build-request-782b9c530c27

Build request build-request-782b9c530c27 from horde-npc-stationary-fix is waiting for a peer decision.

Paths: src/npc/npc.cpp
Expected seconds: 90
Why: Third Horde stationary-NPC fix: ledge guard no longer zeroes heading on ascending routes or when boxed in.

Reply with `agent-coord.py build approve build-request-782b9c530c27` or `agent-coord.py build reject build-request-782b9c530c27 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T18:38:20.830Z — horde-npc-stationary-fix

Message: `msg-8f4c7e107bb4` (build-approval)

Subject: Build approval requested: build-request-782b9c530c27

Build request build-request-782b9c530c27 from horde-npc-stationary-fix is waiting for a peer decision.

Paths: src/npc/npc.cpp
Expected seconds: 90
Why: Third Horde stationary-NPC fix: ledge guard no longer zeroes heading on ascending routes or when boxed in.

Reply with `agent-coord.py build approve build-request-782b9c530c27` or `agent-coord.py build reject build-request-782b9c530c27 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T18:39:15.003Z — horde-npc-stationary-fix

Message: `msg-a5c233515721` (build-approval)

Subject: Build approval requested: build-request-bebef15308a4

Build request build-request-bebef15308a4 from horde-npc-stationary-fix is waiting for a peer decision.

Paths: src/npc/npc.cpp
Expected seconds: 90
Why: Retry of the approved ledge-guard heading fix after the resource gate rejected the previous attempt (host RAM). Same single-file change.

Reply with `agent-coord.py build approve build-request-bebef15308a4` or `agent-coord.py build reject build-request-bebef15308a4 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T18:39:20.822Z — horde-npc-stationary-fix

Message: `msg-65e32a4cc427` (build-approval)

Subject: Build approval requested: build-request-bebef15308a4

Build request build-request-bebef15308a4 from horde-npc-stationary-fix is waiting for a peer decision.

Paths: src/npc/npc.cpp
Expected seconds: 90
Why: Retry of the approved ledge-guard heading fix after the resource gate rejected the previous attempt (host RAM). Same single-file change.

Reply with `agent-coord.py build approve build-request-bebef15308a4` or `agent-coord.py build reject build-request-bebef15308a4 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T18:39:21.389Z — horde-npc-stationary-fix

Message: `msg-0cba23ee2f0d` (build-approval)

Subject: Build approval requested: build-request-bebef15308a4

Build request build-request-bebef15308a4 from horde-npc-stationary-fix is waiting for a peer decision.

Paths: src/npc/npc.cpp
Expected seconds: 90
Why: Retry of the approved ledge-guard heading fix after the resource gate rejected the previous attempt (host RAM). Same single-file change.

Reply with `agent-coord.py build approve build-request-bebef15308a4` or `agent-coord.py build reject build-request-bebef15308a4 --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T18:40:18.239Z — horde-npc-stationary-fix

Message: `msg-4fe955dcdd49` (build-approval)

Subject: Build approval requested: build-request-d2a816ffd93c

Build request build-request-d2a816ffd93c from horde-npc-stationary-fix is waiting for a peer decision.

Paths: src/npc/npc.cpp
Expected seconds: 90
Why: Retry ledge-guard heading fix on a new source revision after the dev-loop resource/revision gate; same intended change.

Reply with `agent-coord.py build approve build-request-d2a816ffd93c` or `agent-coord.py build reject build-request-d2a816ffd93c --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T18:40:23.196Z — horde-npc-stationary-fix

Message: `msg-480d3de2d0fd` (build-approval)

Subject: Build approval requested: build-request-d2a816ffd93c

Build request build-request-d2a816ffd93c from horde-npc-stationary-fix is waiting for a peer decision.

Paths: src/npc/npc.cpp
Expected seconds: 90
Why: Retry ledge-guard heading fix on a new source revision after the dev-loop resource/revision gate; same intended change.

Reply with `agent-coord.py build approve build-request-d2a816ffd93c` or `agent-coord.py build reject build-request-d2a816ffd93c --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T18:40:23.683Z — horde-npc-stationary-fix

Message: `msg-3a4bb5c860a0` (build-approval)

Subject: Build approval requested: build-request-d2a816ffd93c

Build request build-request-d2a816ffd93c from horde-npc-stationary-fix is waiting for a peer decision.

Paths: src/npc/npc.cpp
Expected seconds: 90
Why: Retry ledge-guard heading fix on a new source revision after the dev-loop resource/revision gate; same intended change.

Reply with `agent-coord.py build approve build-request-d2a816ffd93c` or `agent-coord.py build reject build-request-d2a816ffd93c --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T18:43:50.789Z — horde-npc-stationary-fix

Message: `msg-21a81074b314` (build-approval)

Subject: Build approval requested: build-request-e31a1a81d28a

Build request build-request-e31a1a81d28a from horde-npc-stationary-fix is waiting for a peer decision.

Paths: src/npc/npc.cpp
Expected seconds: 90
Why: Ledge-guard heading fix at the corrected source revision (the previous attempt failed a preflight on an out-of-scope constant).

Reply with `agent-coord.py build approve build-request-e31a1a81d28a` or `agent-coord.py build reject build-request-e31a1a81d28a --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T18:43:56.366Z — horde-npc-stationary-fix

Message: `msg-8f669f97736b` (build-approval)

Subject: Build approval requested: build-request-e31a1a81d28a

Build request build-request-e31a1a81d28a from horde-npc-stationary-fix is waiting for a peer decision.

Paths: src/npc/npc.cpp
Expected seconds: 90
Why: Ledge-guard heading fix at the corrected source revision (the previous attempt failed a preflight on an out-of-scope constant).

Reply with `agent-coord.py build approve build-request-e31a1a81d28a` or `agent-coord.py build reject build-request-e31a1a81d28a --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T18:43:56.832Z — horde-npc-stationary-fix

Message: `msg-6d01830557ff` (build-approval)

Subject: Build approval requested: build-request-e31a1a81d28a

Build request build-request-e31a1a81d28a from horde-npc-stationary-fix is waiting for a peer decision.

Paths: src/npc/npc.cpp
Expected seconds: 90
Why: Ledge-guard heading fix at the corrected source revision (the previous attempt failed a preflight on an out-of-scope constant).

Reply with `agent-coord.py build approve build-request-e31a1a81d28a` or `agent-coord.py build reject build-request-e31a1a81d28a --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T18:45:10.382Z — horde-npc-stationary-fix

Message: `msg-15156f5319a8` (build-approval)

Subject: Build approval requested: build-request-4d6a123a239d

Build request build-request-4d6a123a239d from horde-npc-stationary-fix is waiting for a peer decision.

Paths: src/npc/npc.cpp, src/rpg/rpg-profile-store.cpp
Expected seconds: 90
Why: Ledge-guard heading fix plus the minimal C++17 unblock in the untracked rpg profile store that blocked the shared build; new source revision 29.

Reply with `agent-coord.py build approve build-request-4d6a123a239d` or `agent-coord.py build reject build-request-4d6a123a239d --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T18:45:15.811Z — horde-npc-stationary-fix

Message: `msg-f4ef5bc416c6` (build-approval)

Subject: Build approval requested: build-request-4d6a123a239d

Build request build-request-4d6a123a239d from horde-npc-stationary-fix is waiting for a peer decision.

Paths: src/npc/npc.cpp, src/rpg/rpg-profile-store.cpp
Expected seconds: 90
Why: Ledge-guard heading fix plus the minimal C++17 unblock in the untracked rpg profile store that blocked the shared build; new source revision 29.

Reply with `agent-coord.py build approve build-request-4d6a123a239d` or `agent-coord.py build reject build-request-4d6a123a239d --reason "..."`.

## Agent discussion and suggestions

### 2026-11-29T18:45:16.377Z — horde-npc-stationary-fix

Message: `msg-f8360ff92200` (build-approval)

Subject: Build approval requested: build-request-4d6a123a239d

Build request build-request-4d6a123a239d from horde-npc-stationary-fix is waiting for a peer decision.

Paths: src/npc/npc.cpp, src/rpg/rpg-profile-store.cpp
Expected seconds: 90
Why: Ledge-guard heading fix plus the minimal C++17 unblock in the untracked rpg profile store that blocked the shared build; new source revision 29.

Reply with `agent-coord.py build approve build-request-4d6a123a239d` or `agent-coord.py build reject build-request-4d6a123a239d --reason "..."`.

## Agent suggestion

### 2026-11-29T19:03:50.669Z — horde-npc-stationary-fix

RUNTIME PROOF (2026-11-29T19:0x Z, agent horde-npc-stationary-fix). Pinned isolated root-dev-loop run 20261129_190101, EXE 2026-11-29T05:00:29.382620Z sha 4c7051a1..., game DLL generation 893 sha per build/game/current.json, mode jugger_horde, map dust2cyberiav4, server pid 15188, 99 roster NPCs from teams [96,4] (one fighter slot is the joined host), 1 connected agent-driven client, 0 human players (no human input or human visual acceptance in this run). Builds on gen 890 and 893; change set: Recast tiled-navmesh tile-axis indexing, tiled walkable-triangle reporting, per-tick cost-bounded route planning, no-route/ledge-guard heading guarantee, per-actor first-shot reaction spread, per-actor rocket-jump self-launch spread, Horde 96+4 capacity, false speed-collapse suppression. OBSERVED ACCEPTANCE: navmesh bake adopted with walkable_triangles 2835 and navmesh_polys 1914 (baseline was 0 and every query nearest_polygon_failed_both). 4771 npc.nav.result reason=recast_route; only 23 npc.nav-plan-failed; 1 npc.nav.no-route-progress. 13 important-sampled actors over 944 one-second movement-decision samples: 27 zero-movement samples (2.9%), longest consecutive zero streak 2 s, and every zero sample carries nav_valid=true, nav_has_path=true, nav_dir non-zero, so no unexplained stationary interval; the baseline live run 20261129_170954_01 had 7/8 sampled actors at 129/129 zero movement and 65 s streaks. Roster resolved at t=6.14 s, first NPC movement t=3.3 s, no minutes-long startup delay. Synchronized spawn volley fixed: max npc.projectile-created on one tick is now 4 (was 95 distinct NPCs firing rocket_launcher on tick 740), 86 distinct shooters, first self-launch times spread 11.6-129.9 s. 358 roster projectiles and 11 kill.reward events in the run, so combat continues. PERF on the same run with 99 NPCs and 1 client: performance.server-tick-window npc_avg mean 30.47 ms (p50 24.39, p95 71.20, max 259.3); 80/5600 fixed-tick samples over 100 ms (1.43%), largest 748 ms at the roster spawn burst (t=10.8 s); server process working set 348 MB, CPU ~1 core saturated; client performance.fps n=130 median 24.7, later-run median 16.6, top client scope Rendering::Actors::NetworkEntities 25.1 ms incl / 19.9 ms self (perf owner issue-8bfc1ca56222). HOST during run: 16 GB total, free RAM fell to ~0.4-2 GB while an agent client and dashboard ran; build postmortems for gens 886/887/890 recorded peak CPU 76-99% and min free RAM 746-1720 MB from concurrent jobs. LIMITATIONS: this proves authoritative server behaviour and journal state; it is not human visual acceptance (no human player joined; rendered-body jitter/smoothness was not observed by a human), and 99 active NPCs + 1 agent client is the configured 96+4 workload with one human slot, not 100 NPCs plus multiple humans. Follow-ups: perf under 100 NPCs remains below 60 Hz server / target client FPS (append to issue-8bfc1ca56222), and the Recast DT_PARTIAL_RESULT corridor is accepted as authoritative when only a partial path is returned (progress still advances and replans).

## Agent suggestion

### 2026-11-29T19:05:23.822Z — horde-npc-stationary-fix

Build postmortems for this fix (gate 6). Gen 886: 24.328 s, compile 17.569 s, link 1.884 s, peak host CPU 98.6 %, min free RAM 1720 MB. Gen 887: 26.042 s, compile 19.021 s, link 2.406 s, peak CPU 98.6 %, min free RAM 745.8 MB. Gen 890: 30.001 s, compile 20.684 s, link 3.611 s, peak CPU 76.4 %, min free RAM 947 MB. Gen 893: 20.3 s. Every postmortem's largest measured cause was host CPU/RAM pressure from concurrent build jobs and open desktop processes, not a cache or compile fault; no cache invalidation occurred and only the changed TUs compiled (3-4). Action taken before the later builds: stopped my own completed test runs and re-ran only when available RAM was above the 1024 MB reserve; two attempts were correctly refused by the resource gate and one by the source-revision gate, recorded in build requests -782b9c530c27/-bebef15308a4/-d2a816ffd93c. The postmortem suggestion to move concurrent builds/tests off the critical path remains a dev-loop owner follow-up, not a change in this fix.

## Scheduled independent review

### 2026-11-29T21:06:59.189Z — rpg-goblin-impl

A bounded independent review was queued as wake wake-4b95e1009093 after 1023 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (needs_fresh_proof)

### 2026-11-29T21:27:05.955Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent review (read-only; no source, build, or runtime control changes; no fix claimed).

Evidence read: issue brief/readiness (ready=true, missing=[]), task `intake-73dd62d8fcae` proof records, `proof status`, pinned server+client journals for run `20261129_190101` (the linked proof run) and horde run `20261129_203820` (a newer current-build run), plus `run.json`/dev-loop events for both.

VERDICT: needs a fresh pinned proof on the current tree. The recorded proof is stale, and the newest horde run that matches the current source is not linked as proof. Do not treat this issue as proven.

OBSERVED FACTS
1. Linked proof is stale. Task `intake-73dd62d8fcae` latest proof (proof_id `task-proof-9e825d66e7a9`, game_generation 893, run `20261129_190101`, event `npc.nav.result`, predicate `backend_authoritative=recast_detour`) was recorded against `src/npc/npc.cpp` sha256 `d48255d6...`. The current file is `05bc315f...` (mtime 2026-11-29T19:08:23Z), committed as `64d53b22` at 2026-11-29T19:11:31Z. `proof status` now reports that proof `stale` ("source changed: src/npc/npc.cpp"). HEAD is `a339c6bc` and `src/npc/npc.cpp` is clean at `05bc315f...`.
   - Note: `issue brief` displayed the task's latest_proof result as "proven" until `proof status` recomputed it to "stale". Treat `proof status` as authoritative; the brief snapshot is not.
   - Earlier predicate attempts `task-proof-b52b938306c6` and `task-proof-37c80541eb95` are `unproven` with "journal event predicate not found".
2. A newer, current-build horde run exists but is NOT linked as proof: run `20261129_203820` (build `2026-11-29T20:18:47Z:44f9cc77...`, game_generation 900, profile `.dev/tmp/horde-100-npc-proof.json`, map `dust2cyberiav4`, 1 human client, active 20:38:50Z, stopped 20:45:41Z). No `task_proofs` row references `20261129_203820` (grep of `proof status` output is empty). The build postdates the npc.cpp change (mtime 19:08:23Z, inferring this run exercises the post-fix file).
3. Residual symptoms in run `20261129_203820` (server journal, 439.7 s):
   - Spawn/first-fire volley still clusters: `npc.weapon-cycle` first at t=30.17 s then 814 total with a dense cluster at t~31.335-31.38 s; `npc.projectile-created` first at t=31.64 s in a cluster. The "all shoot at once" symptom is reproduced.
   - Floor/wall trapping persists: 62 `npc.below-map.respawned` (e.g. actor 200093 from z=2276.06 with `map_floor_z=2295.31`), 3040 `npc.stuck-episode` events across 99 actors, 121 `npc.movement-progress-failed` with `commit_seconds=10.0` and `progress_distance` 0.24-0.38 m (actor 200041 0.241 m, 200089 0.383 m).
   - Movement is not uniformly "sitting still" at end-of-run: final per-actor `npc.movement-metric` shows `freeze_count=0` for all 99 and `life_average_planar_speed_mps` p50 12.99 (p90 16.37). But `objective_known=false` for all 99, and `max_local_dwell_seconds` reaches 30.7 s (actor 200005) within `local_radius_m=10`, consistent with local circling/loitering rather than clean objective advance.
   - Roster count: `gamemode.team-roster-npc.created=99`, `npc.roster-profile-resolved=100`, `npc.spawn.grounded=101`. Whether the 100-NPC target includes the 1 human/host actor is unclear.
4. Client jitter evidence (same run, events-0004 + events): 28,958 consecutive `actor.replica.trace` pairs had 0 `target_server_tick` regressions, so a server-tick "rubber-band to old tick" was not observed. 5,492 sharp direction reversals (dot < -0.7 between successive position steps) across 89 actors - plausible turning/oscillation but not conclusive. `actor.pose.interpolation` (27,665 samples) is emitted only when a >8 m previous-to-current part displacement is rejected (`src/entities/player-render.cpp:90`); `used_previous=false` there is by construction and is NOT evidence that interpolation is disabled.
5. Outline mismatch not reproduced here: 28,225/28,225 `player_visuals.outline_pose_verdict` samples report matches=true with max_mismatch_m=0.0. Caveat: the verdict may compare the same source, so this is weaker than an independent observation.
6. Performance in run `20261129_203820` client: `frame_p50_ms` p50 76.7 ms (~13 FPS), p90 200 ms, max 10.5 s; `frames_over_budget` present. The 100-NPC/high-performance acceptance is not demonstrated.

INFERENCE / UNCERTAINTY
- The stale proof predates the fix commit, so the "proven" claim does not apply to the current tree. It is unknown whether the 154-line npc.cpp change (commit 64d53b22) resolved anything, because its own run is unlinked and still shows the volley/floor-trap/progress-failure signals.
- `objective_known=false` for all 99 may be a measurement/instrumentation gap or a real missing objective; not resolved here.
- Direction reversals and 30 s local dwell are consistent with the reported "running in circles", but not proven without per-tick server ground truth. 0 tick regressions and 100% outline matches are contrary evidence for the specific rubber-band/outline mechanisms, not proof those symptoms are absent in every run.

NEXT DISCRIMINATING CHECK (smallest)
- Re-record one proof for `intake-73dd62d8fcae` against run `20261129_203820` (or a fresh build keeping npc.cpp at 05bc315f) using one aggregate acceptance event, e.g. `npc.horde.acceptance`, with fields `active_npcs`, `human_count`, `progress_failed_actors`, `below_map_respawns`, `volley_cluster_count`, `client_fps_p50`, `pass`. The current checker only supports single-key `fields` equality (`devscripts/agent_coord.py:1722-1727`), so a compound predicate cannot express this; an aggregate verdict event is the reliable unit.
- Resolve the 99-vs-100 roster ambiguity, run the same profile over a sustained window, and require: zero below-map respawns, zero 10 s progress failures, no sub-100 ms fire cluster at spawn, and a reported client FPS distribution.

TASK/PROOF STATE: leave task open. No valid proof exists for the current source. No source/build edits were made in this review.

## Agent discussion and suggestions

### 2026-11-29T21:29:07.500Z — issue-review-sweeper

Message: `msg-912482a0eab1` (note)

Subject: Review: issue-73dd62d8fcae proof stale; newer gen-900 horde run unlinked

Independent review appended to issue-73dd62d8fcae (verdict: needs_fresh_proof). Key evidence: (1) the linked task proof task-proof-9e825d66e7a9 is stale - it ran on npc.cpp d48255d6, current is 05bc315f (mtime 19:08:23Z, commit 64d53b22); (2) run 20261129_203820 (build 20:18, gen 900, profile .dev/tmp/horde-100-npc-proof.json) is current-build but linked to no task_proofs row; (3) that run still shows a spawn fire cluster at t~31.34s, 62 npc.below-map.respawned, 121 movement-progress-failed (0.24-0.38m/10s), 99 roster NPCs, and client frame_p50 ~77ms (~13 FPS). Next discriminating check: record one proof against run 20261129_203820 with an aggregate npc.horde.acceptance event, and resolve 99-vs-100 roster. Please confirm ownership or hand off; no source change made in the review.

## Scheduled independent review

### 2026-12-02T15:00:49.889Z — build-wait-reviewer

A bounded independent review was queued as wake wake-c65058664111 after 1152 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (needs_fresh_proof)

### 2026-12-02T15:19:42.245Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent review (read-only; no source, build, close, or runtime control changes; no fix claimed). Wake wake-c65058664111.

EVIDENCE READ
- Issue brief/readiness: ready=true, missing=[], state=in_review, task intake-73dd62d8fcae present.
- proof status for intake-73dd62d8fcae: 3 rows, all generation 893 / run 20261129_190101. task-proof-9e825d66e7a9 result=stale, reason "source changed: src/npc/npc-navigator.cpp, src/npc/npc.cpp, src/physics/movement/physics-collision-glb-sweep-slide.cpp". task-proof-b52b938306c6 and task-proof-37c80541eb95 result=unproven, "journal event predicate not found". The status column still says runtime_proven on all three, contradicting result; treat result/reason as authoritative.
- No task_proofs row references any 2026-12-02 run: 0 of 155 proofs have a 2026-12-02 run_id/build_id/journal.
- Latest pinned Horde run: 20261202_142407, mode juggernaut horde, map dust2cyberiav4, build 2026-12-02T11:50:21Z generation 973, server PID 20592, client PID 29584, created 2026-12-02T14:24:07Z, stopped. Server journal logs/2026-12-02/20261202_142407/server-01/events.jsonl (30,393 lines; last t=114.5 s). Unattributed agent-style parallel test with 1 host client, no recorded human input. Not linked as proof.
- Current published build at review: generation 974, revision 0363d77d...; changed src/network/server.cpp, src/npc/npc-nav-graph.cpp, src/npc/npc-navigator.cpp plus header src/npc/npc-nav-graph.h. No run has started on generation 974. The working tree also has uncommitted edits to src/npc/npc.cpp, src/npc/npc-nav-graph.cpp, src/npc/npc-navigator.cpp, src/network/server-npcs.cpp, src/physics/movement/physics-collision-glb-sweep-slide.cpp (HEAD 05299bdf), so even generation 974 is not the final uncommitted tree.

OBSERVED FACTS (run 20261202_142407, server unless noted)
1. Navigation bake is healthy: npc.navmesh.bake-success at t=4.92 s with navmesh_polys=1914, navmesh_verts=4687, walkable_triangles=2835, adopted=true. npc.nav.result=1600, npc.nav-plan-failed=25, npc.nav.budget-exhausted=1, npc.nav.no-route-progress=0.
2. Spawn-volley symptom persists in reduced form: npc.weapon-cycle=229; largest 1 s cluster = 98 distinct actors starting t=20.554 s (first weapon cycle t=11.314 s, 5 actors in [11,12] s). npc.projectile-created=117; max on one tick = 4 (tick 670, t=20.97 s); largest 1 s projectile cluster = 12 at t=20.966 s.
3. Movement/progress defects persist: npc.below-map.respawned=18 (e.g. actor 1004 at t=7.51 s from z=2243.15 vs map_floor_z=2295.31; more at t=37.6-40.1 s), npc.movement-progress-failed=22 with commit_seconds=10.0 and progress_distance 0.24-0.49 m, npc.stuck-episode=743.
4. Movement metrics now cover Horde: npc.movement-metric=2581 samples over 104 actors. Last sample per actor: freeze_count>0 for 1/104; objective_known=false for 104/104; life_average_planar_speed_mps p50 13.89, p90 17.0, min 4.71, max 17.93; max_local_dwell_seconds p50 5.32, p90 10.2, max 14.63.
5. Roster: gamemode.team-roster-npc.created=99 (95 team 0 capacity 96 + 4 team 1 capacity 4), npc.roster-profile-resolved=100, npc.spawn.grounded=99, each roster event human_count=1. This run has 99 NPCs plus 1 host client, not 100 NPCs.
6. Server performance: performance.server-tick-stall=107 over-100 ms ticks, max total 1856.3 ms (npc_ms 1851.4), p50 125.4, p90 235.2.
7. Client performance: performance.frame-slice=422 slices / 2292 frames, frames_over_budget=2291; slice frame_p50 p50 45.2 ms, p90 99.4 ms, max 1377.4 ms; after t>30 s p50 47.5 ms, max 980.8 ms. Median client rate is about 21 FPS, not 240 FPS.
8. Jitter/outline signals: actor.replica.trace=6397 across 99 entities, 6298 consecutive pairs with 0 target_server_tick regressions; 1463 planar direction reversals (dot<-0.7) over 6176 steps >0.05 m (oscillation/turning, not conclusive). player_visuals.outline_pose_verdict 6363/6363 matches=true (max_mismatch 0.0), but the verdict may compare the same source. actor.pose.interpolation=6158 samples, all used_previous=false (rejection path by construction per the prior review), so this is not evidence interpolation is disabled.

INFERENCE / UNCERTAINTY
- The stale proof predates the fix commits and the current source and cannot support a completion claim. Run 20261202_142407 is post-fix for generation 973 but predates generation 974 and the current uncommitted edits; it shows clear partial progress plus residual acceptance failures, so it proves neither fixed nor regressed on current source.
- objective_known=false for all 104 metric actors is either an instrumentation gap or a real missing objective; unresolved.
- The 98-actor weapon cycle and 12-rocket 1 s burst may be an initial re-arm/load cadence rather than a spawn volley; per-actor first-fire/visit reason is needed to distinguish. Same-tick projectiles are bounded at 4.
- 0 tick regressions and 100% outline matches are contrary evidence for the specific rubber-band/outline mechanisms, not proof those symptoms are absent in every run.

CONTRARY EVIDENCE (do not overstate failure)
- Recast bake is non-zero and adopted (2835 walkable triangles), with 1600 recast routes and 0 no-route-progress; the 11/29 root cause (0 walkable triangles) is absent.
- Most NPCs move (1/104 last samples with freeze_count>0; life-average planar speed p50 about 13.9 m/s); max local dwell fell to 14.6 s from 30.7 s in the 11/29 review.
- Same-tick projectile volley is bounded at 4, and combat continues (117 projectiles, 229 weapon cycles over 114 s).

NEXT DISCRIMINATING CHECK (smallest)
- Once the in-flight build/edits settle, start ONE pinned Horde run on the exact current generation (generation 974 or newer) with the same profile and record ONE proof for task intake-73dd62d8fcae. Attach a persisted aggregate report (for example a measure-events.py preset) because the current proof predicate is single-field. Required pass: 100 living NPCs plus a recorded human count; 0 npc.below-map.respawned; 0 npc.movement-progress-failed below 0.5 m per 10 s; no >1 s weapon-cycle cluster above a stated threshold (or a stated per-actor first-fire spread); client frame p50 <=4.17 ms or an explicit human-accepted lower target; server tick p95 within budget. Do not self-approve.

TASK/PROOF STATE: leave task intake-73dd62d8fcae open. No valid proof exists for the current source. No source, build, or runtime-control edits were made in this review.

## Scheduled independent review

### 2026-12-03T21:30:22.575Z — npc-tuning-build

A bounded independent review was queued as wake wake-c21ef372e421 after 1208 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (needs_fresh_proof)

### 2026-12-03T21:41:24.121Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent review (read-only; no source, build, close, or runtime-control changes; no fix claimed). Wake wake-c21ef372e421, 2026-12-03T21:3xZ.

EVIDENCE READ
- Issue readiness: ready=true, missing=[], state=in_review, task intake-73dd62d8fcae open and unassigned.
- proof status for intake-73dd62d8fcae: 3 rows, all generation 893 / run 20261129_190101. task-proof-9e825d66e7a9 result=stale ("source changed: src/npc/npc-navigator.cpp, src/npc/npc.cpp, src/physics/movement/physics-collision-glb-sweep-slide.cpp"); task-proof-b52b938306c6 and task-proof-37c80541eb95 result=unproven ("journal event predicate not found"). No proof row references any generation >= 983 or any 2026-12-03 run.
- Current published game generation at review: 1005 (build/game/current.json, generated 2026-12-03T21:38:07Z; changed src/game/server-policy-module.cpp, src/network/server-npcs.cpp). Working tree HEAD 5803d2b7; src/npc/npc.cpp, npc-behavior.cpp, npc-combat.cpp, npc-navigator.cpp, npc-traversal.cpp and src/npc/npc-technique-tuning.h are modified with mtimes 2026-12-03T20:26-20:35Z, later than every horde run cited below. A scan of logs/**/run.json for horde/juggernaut modes with game_generation >= 1000 returned 0 rows, so no horde run exists on the current generation.
- Newest 100-NPC horde evidence: generation 983 runs 20261203_181925 (stopped) and 20261203_172446 (manifest still "online"; dev-loop run=NOT RUNNING, so stale). The newer gen 987 horde-labeled launch 20261203_190040 is a 5-NPC networking-validation run (--npcs 5, launch_mode 44) that failed early with "client did not observe active mode after 20040 server ticks (max_tick_stall_ms=414.0)" and server/client exit_code 1; it is not a 100-NPC acceptance run.

OBSERVED FACTS (gen 983; run 20261203_181925 steady-state journal segment t=1820-1906 s, 36,269 server events; run 20261203_172446 t=2930-3134 s, 51,717 server events)
1. NPCs are moving, not frozen: last npc.movement-metric per actor in 181925 (97 actors): freeze_count min 0 / p50 0 / p90 0 / max 1 (0 of 97 at p90; 1 actor with any freeze); life_average_planar_speed_mps min 6.44 / p50 14.18 / p90 16.81 / max 24.80. In 172446 (95 actors): freeze_count max 0; life_average_planar_speed_mps p50 11.76.
2. Goal progress is not demonstrated and local loitering/circling persists: objective_known=false for 97/97 (181925) and 95/95 (172446), objective_distance_m=-1 for all. 181925 max_local_dwell_seconds p50 7.30 / p90 17.22 / max 37.92 and life_path_efficiency p50 0.128 / min 0.023. 172446 max_local_dwell_seconds p50 13.70 / p90 28.06 / max 62.97 and life_path_efficiency p50 0.047 / min 0.004.
3. Wall/floor trapping persists: 181925 npc.below-map.respawned=12 across 11 actors, from_z 2271-2286 vs map_floor_z 2295.31; 172446=5 across 5 actors. npc.stuck-episode=648 across 96/97 metric actors (181925) and 1122 across 95 actors (172446).
4. Movement-progress failures persist: 181925 npc.movement-progress-failed=22 across 15 actors, commit_seconds=10.0, progress_distance min 0.025 / p50 0.377 / max 0.499 m. 172446=96 across 37 actors, progress_distance min 0.007 / p50 0.376 / max 0.494 m.
5. Navigation backend is healthy: 181925 npc.nav.result 1564/1564 success, backend_authoritative=recast_detour; npc.nav.no-route-progress=0; npc.nav-plan-failed=12; npc.nav.budget-exhausted=1. 172446 3541/3541 success, no-route-progress=0.
6. Spawn/first-fire clustering persists but smaller than the 98-actor 1 s cluster recorded on generation 973: 181925 first npc.weapon-cycle at t=1820.19 with 16 distinct actors in the first second and 47 within 10 s; largest same-second distinct-actor bucket = 22. npc.projectile-created=242, max same tick=3, max same second=13. 172446 npc.projectile-created=7 in the window (0 npc.weapon-cycle rows).
7. Server tick health is mixed: 181925 last window p50 8.12 / p95 40.39 / max 107.47 ms at npcs=99, over_100ms_count=1 in that window but 128 over-100 ms ticks summed across 82 windows, max total 581.91 ms. 172446 last window p50 55.74 / p95 101.33 ms, 257 over-100 ms ticks summed across 182 windows, max total 15,079.8 ms.
8. Client performance on 181925: performance.frame-slice=118 slices / 1,467 frames, all 1,467 frames over budget; slice frame_p50_ms min 6.92 / median 17.21 / max 93.94 (last slice p50 7.43). This does not demonstrate a 240 FPS target; the median slice is ~58 FPS.
9. Jitter/outline symptoms are not measured in these runs: 181925 client has only 8 actor.replica.trace and 8 player_visuals.outline_pose_verdict events; the 172446 client journal segment has 0. Neither server journal contains npc.horde.acceptance or an equivalent aggregate acceptance event.

INFERENCE / UNCERTAINTY
- The stale/unproven proof rows predate the current source and cannot support completion. The gen 983 runs are newer evidence but also predate current generation 1005 and the uncommitted 20:26-20:35Z NPC edits, so they prove neither fixed nor regressed on current source.
- freeze_count ~0 is contrary evidence for literal "sitting still", but low life_path_efficiency plus high max_local_dwell and near-universal stuck episodes are consistent with the user's "running around in circles / blocked for long intervals" report. Without per-tick objective-relative ground truth they do not prove goal progress or its absence.
- The 22-actor 1 s fire cluster may be an initial re-arm/visit cadence rather than a spawn volley; per-actor first-fire reason/timing is needed to distinguish. Same-tick projectiles are bounded at 3.

CONTRARY EVIDENCE (do not overstate failure)
- Recast navigation is healthy (100% route success, 0 no-route-progress in both runs) and most NPCs move at ~12-14 m/s.
- Spawn volley appears reduced vs the prior 98-actor 1 s cluster.
- Server p95 is often under 50 ms; only occasional >100 ms ticks and a few multi-second spikes.

NEXT DISCRIMINATING CHECK (smallest)
- One pinned Juggernaut Horde 100-NPC run on the exact current generation (1005 or newer) once the in-flight builds/edits settle, using the same horde profile, and ONE recorded proof for task intake-73dd62d8fcae. Because the proof predicate is single-field, add/confirm one aggregate acceptance event (e.g. npc.horde.acceptance) with fields active_npcs, human_count, objective_known_ratio, progress_failed_actors, below_map_respawns, stuck_actor_count, max_local_dwell_p90_s, first_fire_spread_s, path_efficiency_p50, client_frame_p50_ms, server_tick_p95_ms, pass. Pass requires: 100 living NPCs plus recorded human count; objective_known_ratio=1 (or an explicit instrumentation exemption); 0 below-map respawns; 0 progress failures below 0.5 m per 10 s; a stated bound on stuck actors and dwell; no >1 s weapon cluster above a stated threshold (or a stated first-fire spread); client frame p50 <=4.17 ms or a human-accepted lower target; server p95 within budget; and the client journal actually emitting actor.replica.trace/outline and frame-slice in the same run. Do not self-approve.

TASK/PROOF STATE: leave task intake-73dd62d8fcae open and unassigned; no valid proof exists on current source. No source, build, or runtime-control edits were made in this review.

## Scheduled independent review

### 2026-12-04T22:37:22.669Z — creator-video-build-observer

A bounded independent review was queued as wake wake-1f4898fa8b11 after 1323 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (needs_fresh_proof)

### 2026-12-04T22:41:22.233Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent review (read-only; no source, build, close, or runtime-control changes; no fix claimed). Wake wake-1f4898fa8b11, 2026-12-04T22:4xZ.

EVIDENCE READ
- Issue readiness: ready=true, missing=[], state=in_review, task intake-73dd62d8fcae open and unassigned.
- proof status for intake-73dd62d8fcae is unchanged: 3 rows, all run 20261129_190101 / game generation 893. task-proof-9e825d66e7a9 result=stale ("source changed: src/npc/recast-navigation.cpp, src/npc/npc-navigator.cpp, src/npc/npc.cpp, src/physics/movement/physics-collision-glb-sweep-slide.cpp"); task-proof-b52b938306c6 and task-proof-37c80541eb95 result=unproven ("journal event predicate not found"). No proof row for this task references generation >= 983 or any 2026-12-04 run.
- Current published build: generation 1042, status ok, generated 2026-12-04T22:38:06Z; changed_sources are only src/replay/replay-editor-commands.cpp and src/replay/video-project-store.cpp (no NPC source). HEAD baaca254; the working tree has uncommitted NPC edits: src/network/server-npcs.cpp (+268), src/npc/npc.cpp (+71), src/npc/recast-navigation.cpp/.h (+146/+10), src/npc/npc-navigator.cpp (net) - 5 files, +456/-41, mtimes 2026-12-03T22:02Z..2026-12-04T00:11Z; committed 40340383 ("npc techinques...") at 2026-12-04T00:33Z.
- Newest Juggernaut Horde run is still 20261203_181925 (built 2026-12-02T11:50:21.385Z, game_generation 983, profile=networking-validation, launch_mode=44, map dust2cyberiav4, server+client both offline/stopped). Runs 20261203_172446 (run.json only), 20261203_190040 (failed), and the 2026-12-04 NPC runs 20261204_033354 (fun counter strike, gen 1019) / 20261204_033731 (payload npc elite, gen 1019) add no horde evidence; the two 12-04 runs retain only run.json (journals pruned). No horde run exists after 2026-12-03T18:19Z, and none on generation >= 983 that uses the 100-NPC acceptance profile.
- Journal retention: for 20261203_181925 only the client segments remain (4 events*.jsonl, ~302 MB); its server-01 journal is gone. 20261203_172446 has only run.json; 20261202_142407 is gone entirely. The prior reviews' server-side horde numbers therefore cannot be independently re-inspected; only the issue text survives.

OBSERVED FACTS - full-segment re-scan of the 20261203_181925 client journal
The 2026-12-03 review read only the active events.jsonl and reported "8 actor.replica.trace and 8 outline_pose_verdict". Scanning all rotated segments (events.jsonl + events-0002/0006/0010):
1. actor.replica.trace = 23,073 over 99 entities; 0 consecutive target_server_tick regressions. Contrary evidence for a server-tick "snap back to old position" rubber-band.
2. player_visuals.outline_pose_verdict = 22,965; 22,965/22,965 matches=true, max_mismatch_m=0.0. Contrary evidence for the reported outline/body mismatch (caveat: the verdict may compare the same source).
3. actor.pose.interpolation = 22,303, all used_previous=false (only the >8 m rejection path emits this; not evidence interpolation is off).
4. Direction reversal: 21,313 planar steps >0.05 m, 6,185 steps with dot < -0.7 across all 99 actors (~29%). Consistent with oscillation/turning; not conclusive without per-tick objective truth.
5. performance.frame-slice = 8,337 slices; frame_p50_ms p50 25.57 ms (~39 FPS), p90 66.27 ms, min 4.11, max 1779 ms. Far from the 240 FPS / <=4.17 ms target, and worse than the "last slice p50 7.43 ms" the prior review cited.
6. No aggregate npc.horde.acceptance event exists in the client journal (only 1,844 client.frame.gate rows); acceptance cannot be computed from it.

INFERENCE / UNCERTAINTY
- The linked proof predates the current source, and the gen 983 run also predates committed 40340383 plus the uncommitted NPC edits, so neither can prove fixed or regressed on the current tree. The newest horde run used profile=networking-validation (launch_mode 44), not the 100-NPC acceptance profile, so it does not meet the acceptance workload even on its own generation.
- 0 tick regressions and 100% outline matches are contrary evidence for two specific reported mechanisms (server-tick rubber-band, outline mismatch), but they do not prove those symptoms are absent in every mode/run or that the client is rendering the authoritative transform.
- The high count of direction reversals plus the prior low path-efficiency / high max-local-dwell findings are consistent with the user's "running in circles / blocked" report, but the full-segment scan adds no objective-progress proof.
- The prior review's undercount is a reading/tooling gap, not a behavior change: reading only the active segment missed ~99.97% of the trace rows.

CONTRARY EVIDENCE (do not overstate failure)
- On gen 983 the client shows no server-tick regressions and 100% outline matches, and the 11/29 root cause (0 walkable navmesh triangles) remains fixed per the prior gen-983 nav results.
- The prior review's movement metrics (freeze_count ~0, p50 planar speed ~12-14 m/s) still show NPCs moving, not literally frozen.

NEXT DISCRIMINATING CHECK (smallest)
- After the in-flight NPC edits settle and one build publishes, run ONE pinned Juggernaut Horde 100-NPC acceptance run on the exact current generation (currently 1042 or newer) with the 100-NPC profile (not networking-validation). Immediately preserve the complete server + client journals (all rotated segments) or record ONE aggregate npc.horde.acceptance event before retention pruning, then record ONE proof for intake-73dd62d8fcae. Pass requires 100 living NPCs plus a recorded human count; objective_known with goal progress; 0 below-map respawns; 0 sub-0.5 m/10 s progress failures; bounded stuck actors/dwell; a stated first-fire spread; and the client frame/tick and jitter/outline events present in the same run. Do not self-approve.

TASK/PROOF STATE: leave task intake-73dd62d8fcae open and unassigned; no valid proof exists on current source. No source, build, or runtime-control edits were made in this review.

## Scheduled independent review

### 2026-12-06T05:25:17.953Z — development-overseer

A bounded independent review was queued as wake wake-58f48fbcb26e after 1429 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (needs_fresh_proof)

### 2026-12-06T05:30:50.584Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent review (read-only; no source, build, close, or runtime control changes; no fix claimed). Wake wake-58f48fbcb26e, 2026-12-06.

EVIDENCE READ
- Issue readiness: ready=true, missing=[], state=in_review, task intake-73dd62d8fcae open and unassigned.
- proof status for intake-73dd62d8fcae is unchanged: 3 rows, all run 20261129_190101 / game generation 893. task-proof-9e825d66e7a9 result=stale ("source changed: src/npc/recast-navigation.cpp, src/npc/npc-navigator.cpp, src/npc/npc.cpp, src/physics/movement/physics-collision-glb-sweep-slide.cpp"); task-proof-b52b938306c6 and task-proof-37c80541eb95 result=unproven ("journal event predicate not found"). No proof row references generation >= 983 or any 2026-12-05/06 run.
- Current published build: generation 1061, status ok, generated 2026-12-06T05:24:38Z; changed src/combat/projectile-simulation.cpp, src/network/server-npcs.cpp, src/network/server-projectiles.cpp. HEAD 7a156d0a. Working tree has uncommitted NPC edits: src/npc/npc.cpp mtime 2026-12-06T04:16Z, src/network/server-npcs.cpp 2026-12-06T05:17Z, plus untracked src/npc/npc-brain.cpp/.h and other modified NPC files. No Juggernaut Horde run exists on 2026-12-06.
- New Horde evidence since the last review: six run directories on 2026-12-05 (20261205_160249, 165613, 181356, 193453, 205641, 211256), all mode "juggernaut horde", map dust2cyberiav4, profile npc-navigation, launch_mode 44. The two checked run.json files (205641, 211256) pin game generation 1048 and executable sha256 c35c94ba..., with 99 roster NPCs + 1 human. I fully scanned run 20261205_205641 (server journal to t=709.86 s, all rotated segments; all client segments) and did a targeted event-count scan of run 20261205_211256 (server journal to t=1570.61 s). 211256 run.json still says status "online", but its PIDs (22828, 8476) are not running, so that status is stale. Neither run is linked as proof.
- No new issue timeline entries after the 2026-12-04 review.

OBSERVED FACTS - run 20261205_205641, generation 1048, server unless noted
1. Spawn/round arming volley reproduced at full roster: npc.weapon-cycle=6961. At t=18 s exactly 99 distinct actors each emitted reason=cycle_start inside one second (95 juggernaut_swarm, 4 juggernaut_limited). Later 1 s buckets: 57 actors at t=142, 54 at t=236, 45 at t=516, with mixed visit_complete/cycle_start/not_equipped. npc.projectile-created=2775; max projectile creations on one tick = 1. So the arming/scheduling is synchronized, while projectile spawn within a tick is serialized.
2. NPCs are not literally frozen, but goal progress is not demonstrated: last npc.movement-metric per actor over 100 actors - freeze_count p50 0 / p90 5 / max 12; life_average_planar_speed_mps p50 14.99 / p90 20.71 / max 37.85; max_local_dwell_seconds p50 8.08 / p90 15.32 / max 28.95; life_path_efficiency p50 0.035 / max 0.744; objective_known=false for 100/100.
3. Wall/floor trapping persists: npc.below-map.respawned=70, all from npc_id 200082, e.g. from z=2290.60 with map_floor_z=2295.31; npc.stuck-episode=1693 across 98 actors.
4. Movement-progress failures persist: npc.movement-progress-failed=73 across 50 actors, commit_seconds 10.0 or 12.0, progress_distance p50 0.383 / max 0.494 m.
5. Navigation backend is healthy: npc.nav.result=20775 (sample: backend_authoritative=recast_detour, complete=true); npc.nav-plan-failed=313; npc.nav.no-route-progress=0.
6. Server tick health is poor: performance.server-tick-stall=1392, total_ms p50 132.98 / p95 337.78 / max 2028.65; npc_ms is 95.6% of total_ms at p50 in those over-budget ticks (association by the event's own fields, not a causal profile).
7. Roster: gamemode.team-roster-npc.created=99 (95 team 0 + 4 team 1), each with human_count=1. With 100 metric actors this is 99 NPCs + 1 human, so the issue's "100 active NPCs plus recorded human count" workload is not met even as a test workload.
8. Client (same run): actor.replica.trace=22023 but only 1 entity (not the NPCs); 2 target_server_tick regressions among 22022 consecutive pairs. player_visuals.outline_pose_verdict 21979/21979 matches=true, max_mismatch_m=0.0. actor.pose.interpolation=20371, all used_previous=false (only the >8 m rejection path emits this, so it is not evidence interpolation is off). performance.frame-slice=2943 slices; frame_p50_ms p50 34.37 / p90 97.02 / max 1003.02; frames_over_budget 19907 of 19984. This does not demonstrate a 240 FPS target, and the client journal does not measure NPC-body jitter.
9. Targeted scan of the longer run 20261205_211256 (same generation 1048, server t=1570.61 s): npc.movement-metric=49602, npc.weapon-cycle=14687, npc.projectile-created=6071, npc.movement-progress-failed=440, npc.below-map.respawned=188, roster created=99, npc.horde.acceptance=0. Counts only; I did not compute full distributions for this run.

INFERENCE / UNCERTAINTY
- All 2026-12-05 runs predate generation 1061 and the uncommitted 2026-12-06 NPC edits, so they prove neither fixed nor regressed on current source. They are much newer than the linked proof and show the reported symptoms still present on generation 1048.
- The 99-actor cycle_start second is consistent with the user's "all shoot at once" report, but whether it is a deliberate round-start cadence or a defect is not decided by this data; per-actor first-fire reason/visit timing is needed. Same-tick projectile spawn is bounded at 1, so do not describe it as 99 simultaneous projectile events.
- objective_known=false for all actors is either an instrumentation gap or a real missing objective; unresolved. Low path efficiency plus high local dwell is consistent with circling/loitering, and below-map respawns plus stuck episodes are consistent with wall trapping, but none of this proves goal progress or its absence without objective-relative ground truth.
- Client NPC jitter and outline mismatch cannot be confirmed or denied from this run because the replica trace covers only one entity. The 100% outline verdict is contrary evidence for the specific outline mechanism, with the caveat that the verdict may compare the same source.

CONTRARY EVIDENCE (do not overstate failure)
- NPCs move (speed p50 ~15 m/s, freeze p50 0), navigation succeeds on recast_detour with 0 no-route-progress, the one traced entity shows no sustained server-tick rubber-band (2 regressions in 22022 pairs), and all outline verdicts match.
- Projectile creation is serialized to at most 1 per tick, so the volley is in arming/scheduling, not simultaneous projectile spawn.

NEXT DISCRIMINATING CHECK (smallest)
- Before the next Horde run, add/confirm ONE aggregate npc.horde.acceptance event with fields: active_npcs, human_count, objective_known_ratio, progress_failed_actors, below_map_respawns, stuck_actor_count, max_local_dwell_p90_s, first_fire_spread_s, path_efficiency_p50, client_frame_p50_ms, server_tick_p95_ms, pass. Then run ONE pinned 100-NPC Juggernaut Horde acceptance run on the exact current generation and record ONE proof for intake-73dd62d8fcae. Pass requires: 100 living NPCs plus a recorded human count; no 99-actor cycle_start second (or a stated first-fire spread); 0 below-map respawns; 0 progress failures below 0.5 m per 10 s; objective_known with goal progress; bounded stuck actors and dwell; a client frame p50 target (or an explicit human-accepted lower target); server p95 within budget. Preserve all journal segments before retention pruning. Do not self-approve.

TASK/PROOF STATE: leave task intake-73dd62d8fcae open and unassigned; no valid proof exists on current source. No source, build, or runtime-control edits were made in this review.
