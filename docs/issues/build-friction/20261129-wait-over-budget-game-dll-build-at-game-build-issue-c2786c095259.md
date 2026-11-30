# issue-c2786c095259: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-build-timeout)

### 2026-11-29T21:31:39.588Z — rpg-profile-sync

Reviewer: rpg-profile-sync

Direct evidence: build attempt game-dll-20261129T210459478159Z-86ea1c started 2026-11-29T21:04:59.478Z and timed out at 2026-11-29T21:23:04.453Z after 1084.975s, exceeding the 1080s worker timeout and 600s build-note estimate by 484.98s. Current artifact remains generation 902; no generation 903 was published. The attempt covered 657 candidates; detailed event log shows object_cache_scan took 378.179s, module-identity-provider.cpp compiled in 324.778s, then multiplayer-projectiles.cpp started but did not complete. The generated postmortem summary incorrectly reports compile/object_scan/compiled all as zero despite those events. Resource sidecar: 889 samples at 1s, 12 logical CPUs, mean host CPU 99.92%, peak 100%, minimum available RAM 76.1MB. At 2026-11-29T21:13:59.313Z peak, top processes included RobloxPlayerBeta PID 28180 at 218.611% of one logical CPU / 18.218% whole-host; MiMITA Payload server PID 21912 at 195.642% / 16.303% (run 20261129_205522, 23 NPCs/1 player, map mimita-pipes, server tick window 36 ticks/600.1668ms); client PID 27072 at 106.468% / 8.872%; Code PID 21144 5.540% host; OpenCode PID 24384 4.436%; rg PID16564 2.297%. At low-memory sample 2026-11-29T21:15:15.490Z, CPU was 100%, free RAM 76.1MB; concurrent RPG Goblin server PID31672 (run 20261129_211419, atdm, 5 NPCs/0 players) used 73.278% one CPU / 6.106% host and client PID6024 22.084% / 1.840%. Journals: logs/2026-11-29/20261129_205522/server-01/events.jsonl and client-01/events.jsonl; logs/2026-11-29/20261129_211419/server-01/events.jsonl and client-01/events.jsonl. Resource summary lacks a matched pre-build baseline, host commit limit, and fully paired journal alignment, so attribution of the timeout to host pressure is an inference, not proven causation. Action: no new build request until the source batch is complete and host pressure is lower; keep the next attempt focused, inspect actual JSONL phase events because the postmortem counters underreported, and avoid overlapping builds/tests where owners can schedule them.

## Review (confirmed-true-positive-wait-on-successful-build;wake-once-ok;wait-identity-stale-and-incomplete;reason-truncated;journal-evidence-missing;reviewer-dispatch-late;prior-review-cross-attached-sibling-attempt)

### 2026-11-29T21:44:05.965Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review by build-wait-reviewer (wake-a259b1ac7a0a) at 2026-11-29T21:44Z. Read-only: no source edit, no build/test started, no fix claimed, no process stopped.

ACCEPTANCE / PROOF (observability friction, not gameplay)
- Issue record complete and ready: wait_id game-dll-build:2026-11-29T21:24:35.338Z, kind game-dll-build, stage game_build, elapsed 60.524s vs budget 60.0s, started_utc 2026-11-29T21:24:35.338Z, request_ids [build-request-7a4a3b914971], source_generation 13. issue readiness missing=[] ready=true score 8/8.
- Reviewer wake queued exactly once: one wake.queued (wake-a259b1ac7a0a) at 2026-11-29T21:25:36.438Z in .dev/agent-wake/events.jsonl; requests/wake-a259b1ac7a0a.json is the only request. No duplicate issue and no second wake request. "wake queued exactly once" holds.
- Proof expectation is only partly met: the issue record and single wake exist, but no dev-loop.wait.over_budget or dev-loop.wait.reviewer-wake row for this wait_id or issue id exists in any logs/**/dev-loop/events.jsonl (checked logs/2026-11-29 and a repo-wide wait_id scan). Same missing-journal-half class as issue-6e2d7b91e7d9.

MATCHED ATTEMPT / TRUE POSITIVE (not a stall)
- The waited attempt is game-dll-20261129T212435353676Z-42d160, started 2026-11-29T21:24:35.354Z; artifacts .dev/build-timings/game-dll-20261129T212435353676Z-42d160.json/.jsonl and .resource.json.
- It SUCCEEDED: completed 2026-11-29T21:26:30.425Z, success=true, generation 904 published, total 115.071s (worker 103.207s), compile 87.043s, link 8.349s, object_scan 3.834s, publish 0.646s; 9 TUs compiled, 649 skipped, jobs 7, queue_wait_max 48.231s. build/game/current.json and ready.json both show generation 904, status ok/ready, dll build\game\generation-904\game-g904.dll.
- At the 60.5s trigger the worker was still inside compile (compile alone 87.0s) with a 48.2s max per-TU queue wait, so this is a genuine >60s build, not a hang. Postmortem budget class "under" vs its 300s note estimate (overrun -184.929s), why_missing=false; postmortem suggestions flag resource pressure and the 48.2s max queue wait.
- Resource sidecar: 112 samples at 1s, 12 logical CPUs, mean host CPU 87.689%, peak 100%, minimum available memory 314.3MB (329,592,832 bytes). It has no matched pre-build baseline, no host commit limit, and no paired journal alignment (runtime_alignment unavailable), so attributing the duration to host pressure is an inference, not proven causation.

WAKE DISPATCH (late; one queue, two launches)
- Queue 21:25:36.438Z; codex claimed/launched 21:25:50.121/50.196Z (pid 19072); wake.retry "previous adapter process exited; trying fallback" 21:27:01.637Z; opencode claimed/launched 21:36:36.420/36.445Z (pid 3608, this activation); requests/wake-a259b1ac7a0a.json attempts=2. Queue-to-usable ~660.0s (~11m), above the <=5 min target, with two wake.launched events for one wake id (the exactly-once queue held; the one-launch target did not). Tracked by issue-84c584957e65.

FIRST DIVERGENCE / IDENTITY DEFECT
- evidence.generation is null, no run_id or first-class attempt_id is stored, and evidence.build_id is the previous artifact 2026-11-29T20:18:47.249742Z, not in-flight attempt 42d160. Source: dev-loop.py:3908-3919 builds the game-dll wait from self.game_build_generation (set only on completion) and self.latest_build. Same stale-wait-identity class as issue-7d3dcfd7433b.
- evidence.reason is not a readable stage summary; it is a mid-JSON tail: `12.411,"build_attempt_id":"game-dll-20261129T212435353676Z-42d160","source_generation":13,"generation":904,"revision":"5cb0ee8b...","progress_write_ms":16.463,"record_overhead_ms":18.008}`. Source: dev-loop.py:3112/3142 detail=line.rstrip()[-240:], read at dev-loop.py:3912. It happens to embed the correct in-flight attempt id and generation 904, which is how the attempt above was matched, but it is truncated and unreadable. Tracked by issue-6e08d89b55e3.

PRIOR REVIEW ON THIS ISSUE IS FOR A DIFFERENT OCCURRENCE (contrary evidence)
- Review id 653 by rpg-profile-sync at 2026-11-29T21:31:39.586Z (verdict confirmed-build-timeout) describes attempt game-dll-20261129T210459478159Z-86ea1c (started 21:04:59.478Z, timed out at 1084.975s, last generation 902, no gen 903). That is the sibling wait game-dll-build:2026-11-29T21:04:59.384Z / issue-737538a723b2, not this issue's attempt 42d160. Its timeout and 484.98s-overrun facts do not describe this wait, whose build succeeded at 115.071s and published generation 904. This is a cross-attached review of the wrong occurrence; this review supersedes it for this issue's wait.

RECURRENCE / BUDGET
- Flat WAIT_ISSUE_SECONDS=60 (dev-loop.py:114) remains below routine incremental whole-game DLL cost (this 9-TU, 649-skip build took 115.1s). Wait-trigger design is tracked by issue-9a4503f6ed68; build speed by issue-136d4553ff92. No new issue created.

CONFIDENCE
- High: fields/readiness, exactly-once wake, matched attempt, success/generation 904, phase timings, jobs/queue-wait, resource mean/peak/min-memory, null generation and missing run_id, reason truncation, missing journal rows, late dispatch, sibling-review misattribution.
- Medium: causal split between host contention and intrinsic compile cost (no matched pre-build baseline).

VERDICT: confirmed-true-positive-wait-on-successful-build; wake-once-ok; wait-identity-stale-and-incomplete; reason-truncated; journal-evidence-missing; reviewer-dispatch-late; prior-review-cross-attached-sibling-attempt.
