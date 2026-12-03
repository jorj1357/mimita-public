# issue-fb98607e1910: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (reviewed)

### 2026-12-03T19:11:26.405Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded review of wait game-dll-build:2026-12-03T18:34:43.976Z (dev-loop run 20261203_181844, issue-fb98607e1910).

Acceptance check against the stated criteria (wait_id, stage, reason, elapsed, build/run IDs, evidence; one reviewer wake queued exactly once):
- wait_id/stage/elapsed: present (game-dll-build / game_build / 60.539s vs budget 60.0s).
- reason: READABLE this time, not a JSON tail: "[GAME BUILD] revision=4f5a3d7d... sources=659 jobs=2 priority=below_normal cache=build\game\objects\b10e3a31b3ae8637 seeded=0 policy=auto cpu=100.0 ram_mb=1898.3".
- identity: generation=985 and source_generation=53 match the in-flight attempt; request_ids=[build-request-7bc153e2130f]. Evidence.build_id=2026-12-02T11:50:21.385428Z is the prior published EXE artifact, NOT the waiting DLL attempt. The actual attempt is game-dll-20261203T183444091090Z-ffecfc (.dev/build-timings, started 18:34:44.091Z). So the "build IDs" part is only partially met: the in-flight DLL attempt id is absent from the issue record (recoverable from build-timings by request id/start time). This stale-build_id defect is already tracked in issue-7d3dcfd7433b; occurrence appended there.
- dev-loop journal: both dev-loop.wait.over_budget and dev-loop.wait.reviewer-wake exist for this wait (logs/2026-12-03/20261203_181844/dev-loop/events.jsonl lines 81-82). No journal loss.
- reviewer wake queued exactly once: YES - wake-e21c6b7ff186 queued once at 18:35:45.546Z (.dev/agent-wake/events.jsonl). But dispatch failed the bounded/one-launch target: codex claimed/launched 18:36:02.204/18:36:02.364Z (pid 6768) then exited; wake.retry "previous adapter process exited; trying fallback" 18:54:56.940Z; opencode claimed/launched 19:02:42.308/19:02:42.351Z (pid 23388, this run). Queue-to-final-launch 1616.805s (~26m57s); wait-start-to-final-launch 1678.375s. Two wake.launched events for one wait_id (request attempts=2): exactly-once queue held, one-launch did not. Tracked in issue-84c584957e65; occurrence appended there.
- wake attribution: the dev-loop.wait.reviewer-wake launch_result embeds this wake (wake-e21c6b7ff186), issue-fb98607e1910, log and pid 6768 - no misattribution. The value is still a mid-prompt tail (build_friction.py:250 stdout[-2000:]), a known sibling in issue-6e08d89b55e3.

Underlying build is real work, not a stall: attempt game-dll-20261203T183444091090Z-ffecfc ran 1082.711s and failed at attempt_timeout ("whole DLL build attempt exceeded 1080s during worker"). Postmortem: peak host CPU 100%, minimum free memory 322.1 MB, max per-TU queue wait 507.297s, jobs=2. The 60s wait correctly flagged a genuinely long/starved build; the build failure cause is resource pressure, matching the postmortem suggestion to move concurrent builds/tests off the critical path.

Result: issue record and dev-loop journal are complete; wake was queued exactly once and correctly attributed. The remaining defects are the known stale build_id (issue-7d3dcfd7433b) and the late/duplicate reviewer dispatch (issue-84c584957e65), both external to this occurrence. No source changed; no fix claimed. Confidence: high (issue record + dev-loop journal + agent-wake journal + build-timings cross-checked).
