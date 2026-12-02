# issue-826fe9a82a57: Wait over budget: exe-build at compiling

## Human report (verbatim, immutable)

> exe-build wait at compiling exceeded the wait budget


## Review (review-cold-budget-true-positive-with-stale-identity)

### 2026-12-02T07:14:45.030Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (wake-31d2488019bc). Read-only: no source edit, no build/test started by this agent, no fix/close/proof claimed.

ACCEPTANCE CHECK (observability record, not a behavior claim)
- wait_id exe-build:5:2026-12-02T07:03:25.245Z; kind exe-build; stage compiling; elapsed 60.815s vs budget 60.0s (+0.815s); started 07:03:25.245Z.
- request_ids [2026-12-02T07:03:23.231Z-7a7778ee:mode3:cold]; source_generation 5; changed path src/network/server.cpp.
- Journal logs/2026-12-02/20261202_061614_01/dev-loop/events.jsonl: exactly one dev-loop.wait.over_budget (created=true, issue issue-826fe9a82a57, line 153) and exactly one dev-loop.wait.reviewer-wake for this wait_id (queued=true, adapter=codex, wake-31d2488019bc, line 152). One issue, one wake per occurrence confirmed.
- Field completeness: wait_id, stage, reason, elapsed, generation, source_generation, request_ids present. BUT evidence.build_id = 2026-12-02T06:31:40.956610Z is the PREVIOUS EXE artifact, not the in-flight attempt (see identity defect). No run_id is stored.

WHAT THE WAIT WAS (real progressing cold build; it succeeded)
- Trigger: explicit Mode 3 batch seal request 2026-12-02T07:03:23.231Z-7a7778ee targeting cold (dev-loop.batch.sealed line 144). Cold = full ~45-TU EXE rebuild even though only src/network/server.cpp changed.
- The wait fired at ~60s while the build was still on its first TU ("compiling 0/45 [CXX] src\network\server-ice.cpp").
- The build did NOT fail: dev-loop.build.completed (line 157) build 2026-12-02T07:05:02.993568Z, duration_seconds 98.262, build_script_seconds 93.172, published. So the >60s signal is elapsed only; the build was progressing and completed.

RESOURCE EVIDENCE (direct vs unavailable)
- Direct in-build host samples (93 samples over 98.249s, .dev/build-timings/exe-build-20261202T020325-5ecbc024.resource.json): mean_host_cpu_percent 98.597, peak_host_cpu_percent 100.0, minimum_available_memory_bytes 3,389,538,304 (~3.39 GB).
- unavailable_fields: matched_prebuild_resource_baseline, host_commit_charge_and_limit, journal_aligned_live_mode_workload_and_frame_tick_metrics. These are UNKNOWN, not zero; host saturation "caused" the overrun is plausible but not proven from an aligned baseline.

FIRST DIVERGENCE
The flat WAIT_ISSUE_SECONDS=60 (devscripts/dev-loop.py:114-115) is applied unconditionally to the exe-build branch (dev-loop.py:3870-3888) with no build-target/mode awareness. The request was mode3:cold, whose routine cost is >60s; the 60s crossing is a policy/budget artifact, not a compile stall.

IDENTITY DEFECT (same class as umbrella issue-7d3dcfd7433b)
- evidence.build_id 2026-12-02T06:31:40.956610Z is the prior EXE build; the in-flight attempt is exe-build-20261202T020325-5ecbc024, which only got its published id 2026-12-02T07:05:02.993568Z at completion. Because check_wait_budget reads self.latest_build, a reviewer/metric that trusts build_id inspects the wrong build. generation=5 is correct here (it is the source generation) but build_id is stale and there is no run_id.

RECURRENCE / CROSS-LINKS
- Same wait class as the prior exe-build-at-compiling issues (e.g. issue-d2ae350aee21: mode3:cold, 61.015s) and the momentarily-list sibling review of issue-63ee521eafcd (game-dll build in the same run).
- Budget/stage-aware fix tracked in umbrella issue-9a4503f6ed68; wait identity defect in umbrella issue-7d3dcfd7433b. Occurrent appended to both; no duplicate issue created.

CONFIDENCE
- High: exactly-once wait/wake, field set, cold target, 98.262s successful build, direct host CPU/RAM numbers, and the stale build_id.
- Medium: that host saturation (vs the cold rebuild alone) explains the exact 0.815s overage; correlation only, no matched pre-build baseline.

NEXT DISCRIMINATING CHECK (smallest)
1. Classify exe-build wait evidence by build target (cold vs incremental) and correlate; if every exe-build over-budget occurrence is mode3:cold, change the policy to a cold-aware budget (or start the wait clock at first compile-progress) instead of hunting a compiler stall.
2. Populate evidence.build_id/generation/run_id from the in-flight attempt id (active_build request) rather than self.latest_build, then re-check one cold build to confirm the record names the attempt that overran.
3. Emit an early per-TU compile-progress heartbeat so "0/45" is distinguishable from a genuinely stalled counter.
