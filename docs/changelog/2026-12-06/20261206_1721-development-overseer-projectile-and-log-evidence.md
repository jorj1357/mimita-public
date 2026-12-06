# MiMITA projectile cost and journal evidence oversight

## Task

- Task ID: work-ee8c3f07bd7d
- Session ID: session-09f55782e39d
- Owner: development-overseer
- Focus: issue-2be3a893dc5e, issue-3f776ce60511, issue-879697346dab
- Summary: Routed a new projectile-cost user direction to the existing issue/spec, recorded a current acceptance miss, and updated the journal-size and retention issues with live measurements.
- Status: complete
- Date, time, timezone: 2026-12-06T17:21:00+00:00
- Branch: codex/creative-studio
- Base commit: 3f73dd6f2cd66568c8627c0e46a86a2fe88794b1
- Final commit: 3f73dd6f2cd66568c8627c0e46a86a2fe88794b1

## Pre-existing shared changes

At final inspection, unrelated shared changes were present and preserved:
- Modified: devscripts/blender-ai; devscripts/dev-loop.py; docs/issues/bug/20261121-payload-arcade-npcs-fall-through-the-world-issue-1d1b9c62ac08.md.
- Untracked: docs/changelog/2026-12-06/20261206_170933-runtime-verification-contract.md; docs/changelog/2026-12-06/20261206_171500-mimita-pipes-performance-checkpoint.md; docs/gold/2026-12-06-mimita-pipes-anti-hitching-checkpoint.md.
- The shared HEAD was the same at start and completion of this activation. Its commit time was 2026-12-06T17:08:36Z, before the 17:09:56Z coordinator begin.

## User direction and durable routing

- Shared context ctx-416e03b712b1 preserves the exact user quote: “i think we should cut projecitle cost regardless”.
- Linked the context to high-priority issue-2be3a893dc5e and added the fresh pinned-run measurements and current acceptance miss.
- Sent an explicit cross-agent signal to npc-server-perf with the user direction, run identity, measurements, and a question about preserving projectile-cost and damage/lifetime targets. Path matching also notified melee-parity and random-web-game-listing. The subsequent sync showed no reply yet.
- Added a Decision log entry to docs/specs/weapons/projectile/deathball.md. It records projectile CPU cost as an independent target while preserving actor contact/damage and world pass-through lifetime behavior; issue-2be3a893dc5e remains the source for mechanism and proof.
- Appended fresh journal-size evidence to issue-879697346dab and over-cap inventory evidence to issue-3f776ce60511. A direct owner message was sent to codex-log-space-efficiency (message msg-4a93e728ffa0); no reply was present in the subsequent sync.
- The coordination-generated docs/issues/README.md index now includes rows for issue-3f776ce60511 and issue-2be3a893dc5e. This is an index refresh, not creation of either issue.

## Runtime and build evidence

- Live run: 20261206_170635; map mimita-pipes; mode “Payload - mimita-pipes 24 actors (1 client + 23 NPCs) server perf”.
- Server PID 24780 and client PID 29064 use executable C:\mimita-v9\.dev\current\mimita.exe, EXE identity 2026-12-06T14:16:35.666221Z:904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4, source generation 28. Both run-manifest entries have build_match=true. module_generation 1065 appears in server npc.phase-window events.
- At 2026-12-06T17:14:41Z, three server.world-phase-window records measured projectile work at 321.9454, 371.3219, and 370.2797 ms over 51, 51, and 48 ticks: approximately 6.31, 7.28, and 7.71 ms per simulated tick. Corresponding server.tick.rate records were 51.19, 50.31, and 46.19 Hz with 9, 10, and 12 dropped steps. These measurements miss issue targets of <=3 ms/tick and >=59 Hz.
- At approximately 17:18:35Z, evidence-watch still showed both processes live. Client journal bytes were 119,974,120; server bytes were 328,429,421 across current and rotated segments. The run’s last event timestamps were within seconds of the query.
- journal-status.py at approximately 17:18:35Z reported the selected run at 448.2 MB (client 119.8 MB in 2 segments, server 328.3 MB in 4 segments). Largest event families were npc.technique 61.8 MB / 83,104 rows; npc.movement-metric 33.9 MB / 11,231; anim.state.changed 32.8 MB / 36,915; server.projectile.tick-cost 31.3 MB / 28,324; collision.capsule-world.solve 16.8 MB / 12,855; npc.collision.fall-sample 16.3 MB / 12,766; server.damage.policy_check 16.1 MB / 24,166; npc.nav.result 14.4 MB / 11,537.
- Total logs root was 10.44 GB (149.2% of the configured 7.0 GB cap), with 27.99 GB free disk. At the earlier approximate 17:14 sample, the tree was 10.23 GB and selected run 243.4 MB. The estimated run growth of 204.8 MB over roughly four minutes (~52.5 MB/min) is an unsynchronized interval estimate, not a controlled rate.
- Dev-loop remained running with the same EXE marked published_stale and game-build idle. It reported one unspecified job at CPU 38% / RAM 4554.7 MB; without aligned process/resource samples this does not prove host pressure caused the gameplay measurements.
- Runtime evidence demonstrates an acceptance miss in the observed windows, not a completed optimization or human-visible acceptance. Actor-damage and wall-pass lifetime equivalence remain unverified. No process was controlled and no build was requested or started.

## Decision record

- Problem/evidence: user says to reduce projectile cost regardless; current pinned 24-actor run measured 6.31–7.71 ms of projectile work per tick and 46–51 Hz server rate, missing the issue targets. The same live run grew to 448.2 MB while the total logs tree reached 10.44 GB against a 7 GB cap.
- Options considered: leave the statement only in chat (rejected because the user direction must be durable); create duplicate projectile or storage issues (rejected because issue-2be3a893dc5e and issue-3f776ce60511 already own these concerns); change source/config or start a build now (rejected because this oversight activation records and routes evidence, while the existing issue owns implementation and the proof must protect damage/lifetime behavior); update the matching issue threads and Deathball spec decision log (chosen).
- Chosen option: link the user context to the existing projectile issue, append live data to the existing projectile, event-size, and retention issues, and record the interpreted priority in the Deathball spec.
- Why: preserves user intent and distinguishes runtime cost from journal bytes without weakening current projectile behavior or claiming unverified proof.
- Falsifiable check: on a pinned 24-actor payload run, compare server.world-phase-window projectiles_ms and server.tick.rate against <=3 ms/tick and >=59 Hz; verify actor pass-through damage, wall-pass lifetime, and exact narrowphase for non-pass-through projectiles. For logging changes, compare per-family bytes and counts on representative runs while preserving all required proof events and reducing the logs root to its configured cap through safe retention.

## Validation and limits

- python devscripts/spec-lint.py --changed --json returned no errors, warnings, or pending items.
- No source/config changes, builds, or tests were made. Changelog validation is recorded after running python devscripts/changelog.py --validate on this file.
- Retention cause, cost attribution under matched host conditions, and projectile damage/lifetime acceptance remain unverified.

