# issue-d9a6456bcf78: Player gets trapped in geometry after NPC contact and position corrections repeat

## Human report (verbatim, immutable)

> also need to ensure that  im not having network errors like can u add to the goal that we need a persistent good test that proves taht im not getting stuck inside geometry adn npcs arent stuck inside geometry either? like no npc inside blocsk ithappens most th etime  when i run into a npc and i bounce off o fhtem i get tuck in the wall and a lot of position eorrrs happen&#x20 so this  u prob can add to the goal of getting good tests and getting them to pass and then networking errors ensureing those dont happen is part of the tests, and ensure these are tests built like we get them to work  here and then they are passed and if in teh future theyre passed  that means the behaivior we are 99.99% confident the behavior is good if just the test psases


## Agent suggestion

### 2026-12-05T18:36:57.784Z — juggernaut-horde-performance

Test-owner review (2026-12-05): existing records already provide the starting owners: devscripts/scenarios/npc_wall_containment_v1.json and docs/regressions/collisions/npc-wall-containment-REG-2026-11-03.md cover NPC-in-closed-solid checks but are not a player/NPC bounce-to-wall test; docs/specs/dev-loop/scenario-input-recording.md requires reconstructable per-tick actor state and distinguishes containment unknown from outside. The client reconciliation owner already emits movement.position-correction.applied with predicted, authoritative, applied positions, error_m, server_tick, transform_epoch, and geometry_revision in src/network/multiplayer-reconcile.cpp. The new regression should preserve that event and correlate it with authoritative actor/tick/solid containment evidence; do not classify every single correction as an error until the existing tolerance and accepted human route establish the expected range. Current visible Horde run 20261205_181356 did not inject the reported route and remains NOT TESTED for this bug. Follow-up is to capture the real route and add a persistent scenario-backed check plus negative controls, then prove it on future pinned visible candidates.

## Review (coverage-gap-confirmed)

### 2026-12-05T18:53:55.058Z — juggernaut-horde-performance

Reviewer: juggernaut-horde-performance

Coverage review: existing devscripts/scenarios/npc_wall_containment_v1.json is configured with visibility=headless and exercises four NPC spawns beside the reported closed block for a 30-second soak. It asserts a collision probe sees the solid and rejects npc.pose.reset / npc.pose.penetration. It does not exercise player-to-NPC bounce toward a wall, record per-tick player containment, compare authoritative and replicated state, or bound movement.position-correction.applied. Therefore it remains useful server-side containment evidence but cannot pass the newly required visible collision/network gate. The visible Horde run 20261205_181356 exercised 99 NPCs and one player but did not inject the reported contact route; that route remains NOT TESTED. Next work must retain this test as the NPC control, add the user-reported player/NPC/wall route through the established scenario recording owner, and prove the negative controls for penetration, NPC containment, and repeated corrections.

## Review (visible-regression-configured-runtime-pending)

### 2026-12-05T19:04:01.269Z — juggernaut-horde-performance

Reviewer: juggernaut-horde-performance

Update 2026-12-05: changed launch.visibility in devscripts/scenarios/npc_wall_containment_v1.json from headless to visible, retaining its block probe, four NPC spawn points, 30-second soak, and existing reset/penetration absence assertions. Static scenario explanation still parses all steps and assertions. No runtime was launched, so this does not yet prove the window appeared or the assertions passed. The scenario still does not cover the player-to-NPC bounce-to-wall route or position-correction convergence; those remain NOT TESTED. Keep the live visible runtime evidence separate from this configuration change.

## Review (false-pass-detected)

### 2026-12-05T19:23:52.735Z — juggernaut-horde-performance

Reviewer: juggernaut-horde-performance

Visible runtime review: run 20261205_191006 used --visible and had an active window (manifest logs/2026-12-05/20261205_191006/run.json). The configured scenario returned passed=True, but its server command line included --no-npcs; server game.hotness.summary reported npcs=0 and the client client.npc.viewport-window / network.client.snapshot.applied reported remote_npcs=0. The four npc_spawn_legacy commands returned terminal.command.completed success=true only; src/devtools/npc-spawn-commands.cpp:23-30 drops their queue while MP_CONTEXT.active. No NPC containment behavior was exercised, so this is a false pass, not regression proof. A later positive control on the same visible run ran npc_spawn_near 2.5 4: server npc.server-phase-window and game.hotness.summary reported npc_count/npcs=1, and the client reported remote_npcs=1, model_loaded=true. The persistent scenario now uses server-routed npc_spawn and requires a positive server NPC count plus a received client NPC before its absent failure-event assertions. It probes the named block but currently does not reproduce player/NPC bounce into that wall; player collision/network convergence remains NOT_COVERED. Evidence paths: logs/2026-12-05/20261205_191006/{run.json,server-01/events.jsonl,client-01/events.jsonl}.

## Review (partial-regression-gate-passed)

### 2026-12-05T19:27:44.014Z — juggernaut-horde-performance

Reviewer: juggernaut-horde-performance

Corrected-scenario evidence (2026-12-05): run 20261205_192415 executed with --visible; Get-Process PID 2680 reported MainWindowHandle 7015248. EXE build c35c94ba93ff3647865232197772c317b858f479a9e48e710c9dce0778dd6fbd; server actor-state diagnostics identify DLL generation 1048; map dust2cyberiav4. Server journal logs/2026-12-05/20261205_192415/server-01/events.jsonl has 69 npc.server-phase-window records and npc_count reaches 1 after npc_spawn 4; client journal logs/2026-12-05/20261205_192415/client-01/events.jsonl reports remote_npcs=1 and model_loaded=true; collision.probe at [-588.7,89.1,2361.1] says inside_closed_solid=true. All six scenario assertions passed: probe, positive server count, positive client receipt, and absence of npc.pose.reset, npc.pose.penetration, npc.collision.stuck. Assertion replay over both exact journals (13,020 records) passed; mutations raising required NPC count to 100000 and injecting each of reset/penetration/stuck evidence all failed the gate. This validates the bounded scenario oracle only. NPC spawn is map-point based and not at the probed block; no player/NPC bounce into wall, per-tick player containment, or correction convergence was exercised. Do not close the issue or claim user's report fixed.

## Review (visible-npc-map-soak-passed-with-route-gap)

### 2026-12-05T19:49:28.970Z — juggernaut-horde-performance

Reviewer: juggernaut-horde-performance

Final configured-scenario run 20261205_192908 used the corrected file now requesting 
pc_spawn 1 (not the discarded npc_spawn_legacy route). It ran visible through the root dev-loop; server npc.actor-state records identify game generation 1048. Server journal logs/2026-12-05/20261205_192908/server-01/events.jsonl shows npc_count=1 across server phase windows; client journal logs/2026-12-05/20261205_192908/client-01/events.jsonl reports remote_npcs=1. The block probe returned inside_closed_solid=true. Six live scenario assertions passed; replaying the exact two journals (20,192 events) also passed. Against those same records, mutating server NPC minimum to 100,000 and injecting each of npc.pose.reset, npc.pose.penetration, and npc.collision.stuck caused the assertion suite to fail. Thus the positive actor requirement and three NPC failure-event oracles are sensitive on this bounded run. One NPC spawned at a map spawn point, not at the probed block; no player/NPC contact into a wall, per-tick player containment, authoritative-client convergence, or repeated/stale correction check was exercised. The user's reported bug remains NOT_TESTED; do not close issue or claim the report fixed.

## Review (controlled-repro-authorized)

### 2026-12-05T20:01:10.098Z — juggernaut-horde-performance

Reviewer: juggernaut-horde-performance

User explicitly authorized us to construct and run the reported player/NPC/wall collision sequence in a visible Juggernaut Horde runtime on dust2cyberiav4; do not wait for a separate human recording. This is scoped to the user's report, not a global change to scenario recording policy. The test remains secondary to performance but required before release. Continue with real server-authoritative movement/collision, visible client replication/reconciliation, and complete per-tick evidence; current one-NPC map-soak is not coverage of the reported bounce.

## Review (horde-network-regression-signal-observed)

### 2026-12-05T20:09:27.547Z — juggernaut-horde-performance

Reviewer: juggernaut-horde-performance

Pinned visible Horde run 20261205_193453 network evidence for exact performance common window 2026-12-05T19:35:41.886Z through 19:36:45.903Z (64.178 s), EXE build c35c94ba93ff3647865232197772c317b858f479a9e48e710c9dce0778dd6fbd, DLL generation 1048, dust2cyberiav4, 99 NPCs + 1 player. Direct client journal observations: 15 client.snapshot.chunk-timeout events (expected_chunks=17, received_chunks=7, timeout_ms=1000); 55 actor.collision.reconcile events with error_m min 0.0777, median 1.2409, max 6.5549; 40/55 >=0.5m and 17/55 >=2m. Existing code logs movement.position-correction.applied=0 and network.client.snapshot.gap=0 in the same window, demonstrating those event-absence checks alone miss these corrections/timeouts. network.metrics.window remained Connected in the sampled records. Existing default config hard_snap_distance=999.0 and code CORRECTION_LOG_DISTANCE=0.5; no causal claim or threshold change made. Performance gates failed on the same pinned run. Client journal: logs/2026-12-05/20261205_193453/client-01/events.jsonl; server tick/window journal is rotated across logs/2026-12-05/20261205_193453/server-01/events-0001.jsonl and events.jsonl. Add these existing timeout and actor-correction signals as required negative/failure evidence in issue-d9a6456bcf78 and its persistent Horde regression. Correlated cause remains unknown.

## Review (network-oracles-specified-pending-scenario)

### 2026-12-05T20:11:59.709Z — juggernaut-horde-performance

Reviewer: juggernaut-horde-performance

Requirement update for this issue only: the user authorized a controlled visible Horde route (issue-specific exception in docs/specs/dev-loop/scenario-input-recording.md). The persistent regression must fail on any client.snapshot.chunk-timeout or network.client.snapshot.gap, and on actor.collision.reconcile error_m >= the existing 0.5m correction-log threshold; also retain reconnect/transport failures, corrections, side, and tick identity. This derives directly from 20261205_193453: 15 timeouts and 40/55 reconciliations >=0.5m in the 64.178s common window. This is not implemented in the scenario yet; current scenario only proves one server/client NPC map soak. No threshold or game code changed.
