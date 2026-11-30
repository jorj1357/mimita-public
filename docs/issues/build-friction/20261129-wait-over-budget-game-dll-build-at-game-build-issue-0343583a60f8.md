# issue-0343583a60f8: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-true-positive-wait-on-a-130s-compile-that-failed; wake-once-but-dispatched-38.8min-late; reason-truncated; identity-stale/null; journal-evidence-missing; per-occurrence-issue-duplicate-policy)

### 2026-11-29T23:03:12.912Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review by build-wait-reviewer (wake-defa09f45334) at 2026-11-29T22:5xZ. Read-only: no source edit, no file claim, no build/test started, no process stopped, no fix claimed, issue not closed. All prior text preserved.

ACCEPTANCE / PROOF
- Record complete and ready: wait_id game-dll-build:2026-11-29T22:15:15.310Z, kind game-dll-build, stage game_build, elapsed 60.047s vs budget 60.0s, started_utc 2026-11-29T22:15:15.310Z, request_ids [build-request-58287722ff97], source_generation 2, build_id 2026-11-29T21:54:01.275042Z, generation null. `issue readiness` missing=[] ready=true score 8/8; no registered proof task for this issue.
- Reviewer wake queued exactly once: `.dev/agent-wake/events.jsonl` has one `wake.queued` for wake-defa09f45334 / issue-0343583a60f8 at 2026-11-29T22:16:16.608Z; one request file requests/wake-defa09f45334.json (attempts=2). No duplicate wake queue for this wait.
- Exactly one issue exists for this wait_id (only issue-0343583a60f8 carries evidence.wait_id game-dll-build:2026-11-29T22:15:15.310Z); wait_id dedupe held.
- The journal half of the proof expectation is MISSING: no `dev-loop.wait.over_budget` and no `dev-loop.wait.reviewer-wake` row for this wait_id, issue id, or attempt id exists in any logs/**/dev-loop/events.jsonl or `.dev` journal (`rg` over logs/ and .dev). `.dev/state.json` has events_path="" and run_id=""; the most recent root dev-loop journal logs/2026-11-29/20261129_214849/dev-loop/events.jsonl last wrote 2026-11-29T22:02:05Z, before this 22:15Z wait. record_runtime_event no-ops when self.events_path is empty (dev-loop.py:2347-2374). Same class as issue-6e2d7b91e7d9.

MATCHED ATTEMPT / TRUE POSITIVE (not a stall)
- In-flight attempt game-dll-20261129T221515327402Z-ec4183, started 2026-11-29T22:15:15.327Z, revision 5c798b493a9d... (source_generation 2), one changed source src/network/server-gamemode.cpp plus dependency invalidation from src/network/packets.h. The attempt completed at 2026-11-29T22:17:25.602Z, total 130.275s, 7 TUs compiled / 584 skipped, and FAILED at compile (`success=false`, failed_phase=compile): ambiguous copyName overload at src/network/multiplayer-tick.cpp:1692 (worker_errors). The 60.047s wait fired mid-compile of a build that really ran ~130s; it was not a hang.
- Slowest TUs: multiplayer-tick.cpp 72.24s (failed), reliable-gameplay-events.cpp 71.805s, reconnect-visuals.cpp 66.341s, remote-entity-lifecycle.cpp 65.02s, pending-victim-damage.cpp 64.258s; queue_wait_max 71.885s, queue_wait_mean 22.087s, jobs=8.
- The failing TU has since been edited in the working tree: src/network/multiplayer-tick.cpp:1692 now calls copyTickName(...) and no `copyName(` overload remains in the file (`git status` shows it modified by another agent). The ec4183 compile failure is therefore historical, not a persistent blocker on this wait issue; confirm on the next generation rather than from this record.

RESOURCE (direct sample; causal split not proven)
- .dev/build-timings/game-dll-20261129T221515327402Z-ec4183.resource.json/.jsonl: status=captured, 126 samples @ ~1s over 130.255s, 12 logical CPUs / 16.80 GB RAM, provider windows_kernel32_host_and_process. Peak host CPU 100% at 2026-11-29T22:16:11Z (56s in, ~4s before the 60s trigger) with 1.64 GB available; minimum available memory 638,976 B (~0.61 MiB) at 2026-11-29T22:17:00Z (104s in) with host CPU 99.6%; postmortem mean host CPU 80.96%. At the trigger the build was memory/CPU saturated during compile.
- Process attribution is unavailable: top_processes names and cpu_percent are null (`process_attribution_status=warming_up`, process_discovery_age ~19568s); the only attributable data point is an unidentified PID 28180 holding ~2.9 GiB RSS. runtime_context run_id is null and reported mode is empty (`warming_up`), so there is no journal-verified live mode/workload for this window and no matched pre-build baseline / host commit limit. Host pressure is a direct observation and a plausible contributor to the >60s crossing, but is NOT proven as the cause; the 7-TU compile cost plus packet.h invalidation is the intrinsic work.

FIRST DIVERGENCE / DEFECTS
1. evidence.reason is a truncated mid-JSON tail, not a readable stage summary: `":53044.352,\"build_attempt_id\":\"game-dll-20261129T221515327402Z-ec4183\",\"source_generation\":2,\"generation\":907,\"revision\":\"5c798b...\",...}`. Source unchanged: dev-loop.py:3130 `detail = line.rstrip()[-240:]`, assigned :3160 `self.game_build_detail = detail`, read :3915 `reason=self.game_build_detail or self.last_message`. Tracked by issue-6e08d89b55e3.
2. Structured wait identity is stale/null: evidence.build_id=2026-11-29T21:54:01.275042Z (previously published artifact), evidence.generation=null, while the in-flight attempt ec4183 / target generation 907 survive only inside the free-text reason. Same class as issue-7d3dcfd7433b / issue-9a4503f6ed68.
3. Journal half of proof absent (above), tracked by issue-6e2d7b91e7d9.
4. Wake dispatch was late: wake-defa09f45334 queued 2026-11-29T22:16:16.608Z, codex `wake.launched` 22:16:17.478Z, `wake.retry` to opencode 22:26:19.370Z, opencode claimed/launched 22:55:02.7xxZ. Queue-to-usable = 2326.1s (~38.8 min), far over the <=5 min target, and there are two `wake.launched` rows for one wake id. This occurrence DOES reproduce late dispatch (issue-84c584957e65), unlike the sibling 21:57 wait.
5. Per-occurrence issue policy: a new issue is created per wait_id (`build_friction._wait_issue` / `record_wait_incident`), so a progressing build spawns a new issue and auto-wake each time it crosses 60s. ~309 open issues already share the exact title "Wait over budget: game-dll-build at game_build". This conflicts with the reviewer prompt's "add the occurrence instead of creating a duplicate issue" and is tracked by issue-9a4503f6ed68. (Not re-litigated here.)

NOT A STALL
- The detector correctly flagged a genuinely slow, still-progressing compile that then failed on a real compile error; the wait itself is a true positive, not a hang.

NEXT DISCRIMINATING CHECK (owners: wake-proof-wait issue-9a4503f6ed68; build duration issue-136d4553ff92)
On one game-DLL build that crosses 60s, require: (a) structured `build_attempt_id` + `generation` + stage equal the in-flight attempt (not latest published, not null); (b) one open issue per kind+stage with the occurrence appended (0 new duplicate titles for a progressing build); (c) a real no-progress stall is still surfaced; (d) the `dev-loop.wait.over_budget` row is present in a durable journal with matching wait_id and issue id; (e) one wake launch with queue-to-usable <=5 min. Success = all five on one build. Optional second check: record jobs vs minimum-free-memory on the wait so contention and intrinsic compile cost can be separated without a matched pre-build baseline.

CONFIDENCE
- High: field completeness/readiness, exactly-once wake queue, single issue per wait_id, matched attempt and outcome, phase/TU/queue numbers, resource min-free/peak-CPU timestamps, truncated reason, stale/null identity, missing journal rows, late dispatch (38.8 min), duplicate policy.
- Medium: causal split between host memory/CPU saturation and intrinsic compile cost (no matched pre-build baseline, no process attribution, no journal-aligned live mode).

CROSS-REFERENCES (do not re-file)
- issue-6e2d7b91e7d9 missing wait/reviewer-wake journal rows (this wait appended).
- issue-6e08d89b55e3 truncated reason (this wait appended).
- issue-84c584957e65 late reviewer dispatch (this wake appended).
- issue-9a4503f6ed68 wait-hook design / per-occurrence issue policy; issue-7d3dcfd7433b wait-stage measurement; issue-136d4553ff92 build lifecycle/duration; issue-df524cc6a291 host-pressure build overrun.

VERDICT: confirmed-true-positive-wait-on-a-130s-compile-that-failed; wake-queued-once-but-dispatched-38.8min-late; reason-truncated; structured-identity-stale/null; journal-evidence-missing; per-occurrence-issue-duplicate-policy.
