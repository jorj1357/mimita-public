# MiMITA events.jsonl size investigation

## Task

- Task ID: work-b12b9d651f3d
- Session ID: session-c264f3ee8aec
- Owner: agent-mimita-overseer
- Focus: issue-879697346dab
- Summary: Measured a live run’s journal footprint and appended an evidence-based size and telemetry proposal to the existing issue.
- Status: complete
- Date, time, timezone: 2026-12-06T17:05:00+00:00
- Branch: codex/creative-studio
- Base commit: 00d731575221effe0cfd1f3b83ca7d8367f6f69f
- Final commit: 00d731575221effe0cfd1f3b83ca7d8367f6f69f

## Pre-existing changes

- Existing unrelated modified paths observed after work: config/analytics.json, devscripts/blender-ai, docs/issues/README.md, docs/issues/bug/20261121-payload-arcade-npcs-fall-through-the-world-issue-1d1b9c62ac08.md, docs/issues/bug/20261206-coordinator-board-leaves-missing-pid-sessions-ma-issue-abe5a6214901.md, docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md, and docs/specs/vehicles/rocket-league-recovery-plan.md.
- Pre-existing untracked paths: docs/changelog/2026-12-06/20261206_164131-mimita-overseer-build-and-liveness-check.md, docs/changelog/2026-12-06/20261206_164800-rocket-league-report.md, and docs/specs/gamemodes/squid.md.
- These paths were preserved and are not part of this session’s edits.

## Requested behavior

The user asked how to reduce events.jsonl while retaining useful evidence, asked how large the actual files are, and asked for brainstorm suggestions or an issue.

## Work and evidence

- Read-only coordination: sync returned brain_check and user context; inbox was empty. The board showed several active agents. Dev-loop status reported lifecycle running, published_stale EXE, no active game-DLL build, and run 20261206_163217_01 live.
- Runtime identity: run 20261206_163217_01, map rl_arena, mode Vehicle Arena - Rocket League Free Play; client PID 26944 and server PID 26128; EXE identity 2026-12-06T14:16:35.666221Z:904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4. Run manifest did not identify the loaded game-DLL generation.
- At 2026-12-06T17:01:22Z, evidence-watch counted 1,402,270,909 client bytes plus 1,676,151,884 server bytes across each process’s current journal and rotated segments: 3,078,422,793 bytes total (~2.87 GiB). Active events.jsonl files were 73,662,365 client bytes and 53,929,927 server bytes at that sample. Rotated segments were approximately 100,000,000 bytes each; config/debuglogger.json sets 100,000,000 bytes per segment and a 7,000,000,000-byte total log-tree cap.
- A bounded sample (last up-to-2 MB from each of the three newest current/segment files per role) parsed 2,010 client rows and 1,849 server rows. vehicle.physics.tick accounted for 4,511,507 bytes / 911 rows client-side and 4,896,346 bytes / 995 rows server-side, averaging about 4.9 KB/row. Sample is not a run-wide event histogram or an exact write-rate measurement.
- Source leads: src/vehicles/vehicle-system.cpp around line 7006 writes vehicle.physics.tick; src/physics/physical-entity.cpp around line 2790 writes arena.ball.state.
- devscripts/events-query.py already supports --stats, --json, --top, --instance, --event, and --out. Only --help was inspected; no full-run analyzer report was produced.
- No source/config edits, build, runtime control, or runtime proof was performed.

## Durable record

Appended a proposal and the exact current user request to docs/issues/improvement/20261206-compact-npc-observation-telemetry-event-size-bud-issue-879697346dab.md. Reused this existing issue because it already owns event-size budgeting, tiered telemetry, and events-query.py. Follow-up discovery in the issue confirms the existing analyzer should be exercised before creating another tool.

## Decision record

- Problem and evidence: a live, zero-NPC Rocket League free-play run accumulated 3,078,422,793 journal bytes across current files and rotated segments in about 29 minutes; a bounded sample showed vehicle.physics.tick as the largest event by bytes on both processes.
- Options considered: create a duplicate issue (rejected because issue-879697346dab already covers event size and telemetry); edit logging code/config immediately (rejected because required evidence fields and sampling tolerances are not yet agreed, and this request asked for suggestions); append evidence and a bounded proposal to the existing issue (chosen).
- Chosen option: append measured evidence and a tiered capture proposal to issue-879697346dab; leave implementation unowned for telemetry owners to review.
- Why: this preserves the user’s request and measured evidence in the existing forum without deleting potentially necessary proof or changing shared logging behavior.
- Falsifiable check: use events-query.py on representative pinned runs and compare bytes/minute and per-event counts; a later implementation must show all required proof events and trigger windows remain present while meeting an explicitly agreed profile budget.

## Validation and limits

- Confirmed issue discussion contains the exact user request, live run identity, measured sizes/sample, direct-versus-inference labels, proposal, risks, and existing-analyzer discovery.
- Changelog validation is recorded after running python devscripts/changelog.py --validate on this file.
- No build or test was run. The full-run event distribution and impact of reducing logs remain unknown.

