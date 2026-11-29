# issue-4872213c9034: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed-real-build-over-budget; wake-once-ok; stale-generation-and-missing-journal-evidence)

### 2026-11-29T21:22:34.243Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Bounded independent review by build-wait-reviewer (wake-e4d7bf42e464) at 2026-11-29T21:1xZ. Read-only: no source edit, no build/test started, no fix claimed, no process stopped.

ACCEPTANCE / PROOF CHECK (observability friction, not a behavior claim)
- Issue record complete: wait_id game-dll-build:2026-11-29T20:44:50.921Z, kind game-dll-build, stage game_build, elapsed 60.108s vs budget 60.0s, started_utc 20:44:50.921Z, generation 900 (see identity defect), source_generation 23, request_ids [2026-11-29T20:44:50.014Z-716f9df5:mode3:game], build_id 2026-11-29T20:18:47.249742Z. Readiness missing=[], ready=true, score 8/8.
- Reviewer wake: exactly one wake.queued for this issue (wake-e4d7bf42e464, 2026-11-29T20:45:51.766Z = the coord.issue.opened time 20:45:51.098Z + drain). No duplicate issue and no duplicate reviewer. Acceptance "wake exactly once" holds.
- Proof expectation is only partially met: the issue record + single wake exist, but the dev-loop journal half (dev-loop.wait.over_budget / dev-loop.wait.reviewer-wake) is absent. `rg` for this wait_id and issue id across logs/2026-11-29 and .dev returns only `.dev/agent-wake/requests/wake-e4d7bf42e464.json`; the retained run journals (20261129_204129, 204543, 204856, 205103) contain no wait rows. Same class as issue-6e2d7b91e7d9 (root dev-loop drops runtime journal events). Recorded as an occurrence there; not re-filed.

MATCHED ATTEMPT AND WHY THE WAIT FIRED (true positive, not a stall)
- Attempt game-dll-20261129T204451025649Z-30cb88, started 20:44:51.052Z, completed 20:50:55.083Z, success=true, generation 901, revision ab6fe83b9998121be93ea3544b6af22f576503265908e9f84f6c498e2a0a8948 (matches evidence.reason), changed path src/vehicles/vehicle-system.cpp, jobs=1, compiled=2, skipped=655.
- Timing: total 364.032s, worker 325.349s, compile 274.865s (compile_sum 270.844s), src/vehicles/vehicle-system.cpp 268.833s, module-identity-provider 2.011s; changed_source_preflight 272.094s; link 25.888s; publish 2.152s; queue_wait max 0.535s / mean 0.268s.
- Resource: mean host CPU 98.015%, peak 100%, minimum available memory 437,833,728 bytes (~417.6 MiB). Evidence.reason at the 60s trigger: cpu=100.0, ram_mb=1054.5. Postmortem (rocket-rl-parity, expected 120s) class over-2x, overrun 244.032s.
- Conclusion: the compile of one heavy TU under a single-job (`jobs=1`, priority below_normal) build with a saturated host is the animating cause. The detector fired correctly at 60s; this build needed 364s. No hang, no cache fault, no missing TU.

WAIT-RECORD IDENTITY DEFECT (concrete first divergence)
- evidence.generation=900 is the previously published DLL generation; the attempt being waited on is generation 901. The rest of the record (started_utc, request_ids, reason revision ab6fe83) correctly identifies attempt 901, so the record is self-inconsistent.
- Owner: devscripts/dev-loop.py:3917 emits `self.game_build_generation`, which is assigned only after completion at dev-loop.py:3277; `game_build_started_utc`/`active_game_build_request_ids` are set at 3181/3184 from the in-flight attempt. A reviewer trusting `generation: 900` would inspect the wrong build. No run_id is stored.
- This is the same stale-wait-identity class already owned by issue-7d3dcfd7433b (prior occurrences at 2026-11-26T17:20Z and 2026-11-27T16:54Z). Occurrence appended there; not re-filed.

RECURRENCE / BUDGET CALIBRATION
- The flat 60s budget is below routine incremental whole-game DLL cost: the follow-on generation 902 attempt (game-dll-20261129T205239542784Z-e2813c) succeeded with total 78.809s, and its single src/vehicles/vehicle-system.cpp TU alone took 63.603s. So any changed-source build trips 60s. Dozens of identical "Wait over budget: game-dll-build at game_build" issues are already open in_review. The noise class is tracked by issue-9a4503f6ed68 (60s trigger design) and the build-speed work by issue-136d4553ff92. No new issue created.

REVIEWER-WAKE DISPATCH (late)
- Wake-e4d7bf42e464 queued 20:45:51.766Z; codex claimed/launched 20:45:53.105/176Z then exited; wake.retry switched to opencode 20:53:41.047Z; opencode claimed/launched 21:06:08.121/424Z (this reviewer). Queue-to-usable ~1216.7s (~20m17s). Same no-persistent-daemon-drains-fallback pattern as issue-84c584957e65; occurrence appended there.

CONFIDENCE
- High: wait fields, matched attempt, 364.032s success, jobs=1/CPU-100%/417 MiB, exactly-once wake, generation-field mismatch (900 vs 901), and absence of journal rows.
- Medium: exact attribution of the 268.8s TU slowness to host contention (single-job build + concurrent live pair) vs intrinsic TU cost; the recorded resource sidecar supports contention but a matched pre-build baseline is unavailable.
- No runtime or gameplay proof is claimed or required; this is build/tooling friction. No fix implemented and no shared file edited.
