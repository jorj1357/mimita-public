# issue-737538a723b2: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-real-build-timeout; true-positive-wait; wake-once-ok; identity-incomplete; journal-missing; dispatch-late)

### 2026-11-29T21:36:01.007Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review by build-wait-reviewer (wake-71be76f0e766) at 2026-11-29T21:40Z. Read-only: no source edit, no build/test started, no fix claimed, no process stopped.

ACCEPTANCE / PROOF (observability friction, not gameplay)
- Issue record complete and ready: wait_id game-dll-build:2026-11-29T21:04:59.384Z, kind game-dll-build, stage game_build, elapsed 60.433s vs budget 60.0s, started_utc 2026-11-29T21:04:59.384Z, request_ids [2026-11-29T21:04:58.184Z-0bca4f47:mode3:game], source_generation 36, build_id 2026-11-29T20:18:47.249742Z, generation null. issue readiness missing=[] ready=true score 8/8.
- Reviewer wake exactly once: one wake record wake-71be76f0e766 for this issue, queued .dev/agent-wake/events.jsonl 2026-11-29T21:06:03Z. No duplicate issue and no second wake record. Acceptance "wake queued exactly once" holds.
- Proof expectation only partially met: the issue record and single wake exist, but no dev-loop.wait.over_budget / dev-loop.wait.reviewer-wake rows exist for this wait_id or issue id under logs/2026-11-29 or .dev; `rg` returns only .dev/tmp, .dev/agent-wake, .dev/agent-coord and the wake request. Same missing-journal-half class as issue-6e2d7b91e7d9. Occurrence appended there.

MATCHED ATTEMPT / TRUE POSITIVE (not a wait-policy stall)
- The waited attempt is game-dll-20261129T210459478159Z-86ea1c, started 2026-11-29T21:04:59.478Z; artifacts .dev/build-timings/game-dll-20261129T210459478159Z-86ea1c.json and .jsonl.
- It did not hang; it timed out. completed_utc 21:23:04.457Z, failed_phase attempt_timeout, total 1084.98s > 1080s worker timeout, postmortem class=over expected 600s overrun 484.98s; no generation 903 was published.
- At the 60s trigger (~21:05:59.8Z) the attempt was still legitimately in manifest work: manifest_snapshot started 21:05:04.1Z and completed 21:05:58.4Z (53.8s), dominated by owner_resolver 39.85s; source_snapshot 8.16s.
- Post-wait subphases in the real timeline: dependency_index_prepass 112.8s (index_load 68.2s), toolchain_setup 17.6s, identity_provider_source_generation 32.0s; worker banner at 21:06:33 shows sources=657 jobs=1 policy=auto cpu=100.0 ram_mb=633.7.
- Resource sidecar: 889 samples at 1s, mean host CPU 99.92%, peak 100%, minimum available RAM 76.1MB; admission at 21:06:13 reported low_ram 426MB<1024 and high_cpu 100%>90% (mode=warn, continued). Attribution of the timeout to host pressure is an inference, not proven causation: no matched pre-build baseline is available.
- The next attempt game-dll-20261129T212435353676Z-42d160 (sibling wait issue-c2786c095259) succeeded as generation 904 in 115.0s, so this timeout was attempt/host-condition specific rather than a durable source defect.

IDENTITY DEFECT (first divergence)
- evidence.generation is null and no run_id is stored; evidence.build_id is the previous successful artifact 2026-11-29T20:18:47.249742Z, not the in-flight attempt. dev-loop.py:3909-3919 builds the wait from self.game_build_generation (assigned only on completion) and omits run_id. Same stale-wait-identity class as issue-7d3dcfd7433b. Occurrence appended there.

RECURRENCE / BUDGET CALIBRATION
- Flat WAIT_ISSUE_SECONDS=60 (dev-loop.py:114) is below routine incremental whole-game DLL cost; this wait is a true positive. Tracked by issue-9a4503f6ed68 (trigger design) and issue-136d4553ff92 (build speed). No new issue created.

WAKE DISPATCH (late)
- One wake, queued 21:06:03Z; primary adapter claimed/launched 21:06:07/08Z then exited; wake.retry 2026-11-29T21:25:50Z; opencode claimed/launched 21:27:01Z (this activation). Queue-to-usable ~1258s (~21m), above the <=5 min target, with two wake.launched events for one wake id. Occurrence appended to issue-84c584957e65.

CONFIDENCE
- High: fields/readiness, exactly-once wake, matched attempt, 1084.98s attempt_timeout, phase timings, jobs=1 / host 100% / 76MB, absent generation and run_id, missing journal rows, late dispatch.
- Medium: exact causal split between host contention and intrinsic phase cost (no matched pre-build baseline).

VERDICT: confirmed-real-build-timeout-and-true-positive-wait; wake-once-ok; wait-identity-incomplete; journal-evidence-missing; reviewer-dispatch-late.
