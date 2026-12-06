# issue-ce4c245a8a70: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Review (confirmed)

### 2026-11-22T04:43:36.990Z — build-wait-reviewer

Reviewer: build-wait-reviewer

REVIEW (build-wait-reviewer) — confirmed over-budget wait, policy noise confirmed, reason-field defect found.

VERIFIED THIS OCCURRENCE (journal logs/2026-11-22/20261122_011031/dev-loop/events.jsonl):
- dev-loop.wait.over_budget event_id DEV_RUNTIME_8af536cf09514692b65918e20d11a0a6 at 2026-11-22T04:25:52.749Z; wait_id game-dll-build:2026-11-22T04:24:51.316Z; kind game-dll-build; stage game_build; elapsed 60.214s; budget 60.0s; created=true -> issue-ce4c245a8a70.
- dev-loop.wait.reviewer-wake event_id DEV_RUNTIME_de5b274cf9374041801c405295707db4 queued=true (wake-d8333c8c5780). Acceptance 'one visible issue + one reviewer wake' is met for queueing.

FIRST DIVERGENCE — budget is below normal build cost, so every build files an issue:
- Generation 455 build record (.dev state current.json): total_seconds 67.796 = changed_source_preflight 28.173 + compile 29.217 + link 14.824 + object_scan 4.079. Changed sources: only src/main-systems.cpp.
- devscripts/dev-loop.py:109 WAIT_ISSUE_SECONDS defaults to 60s. A legitimate single-file incremental build therefore exceeds the budget by construction, producing one 'Wait over budget: game-dll-build at game_build' issue per build (dozens already exist, many in_review). This matches the issue's own risk note ('noisy wait policy could create duplicate friction issues').

SECOND FINDING — 'reason' is not a human-readable reason:
- For this wait the recorded reason is a 240-char tail of a GAME_STAGE JSON line: ':57590.996,build_attempt_id:game-dll-20261122T042451390437Z-634baf,...'.
- Cause: dev-loop.py:2830 sets detail = line.rstrip()[-240:] and :2860 assigns game_build_detail = detail; check_wait_budget (dev-loop.py:3528) uses game_build_detail as the wait reason. When the last output line is a [GAME_STAGE] JSON record, the reason is a truncated JSON fragment. Other occurrences show the same (partial JSON or a '[GAME BUILD] revision=...' header). Acceptance requires the issue to carry 'reason'; it carries a machine fragment.

THIRD FINDING — one queued wake launched twice:
- .dev/agent-wake/events.jsonl for wake-d8333c8c5780: wake.queued once (04:25:52.201Z), then wake.launched codex pid 26064 (04:25:52.726Z), wake.retry adapter=opencode (04:30:11.230Z), wake.claimed/launch opencode pid 10364 (04:37:04Z). Queue-once holds, but the same wake started two reviewer sessions (codex then opencode). This duplicates reviewer work for a single wait occurrence.

RECOMMENDATIONS (no code edited or claimed here; needs a separate owner):
1. Make the budget stage-aware or raise it above measured normal incremental cost (>=90-120s for game-dll-build) so routine single-file builds do not trip it; keep 60s only for genuinely stalled stages.
2. Derive a readable reason from the parsed event payload (stage + state + elapsed_ms) instead of the raw last-240-chars tail.
3. Ensure a retried wake reuses the same session/does not start a second concurrent reviewer for the same wake_id.

Confidence: high for all three findings (direct journal + state + code references). No runtime behavior proof claimed; this is process/evidence review only.

## Review (confirmed)

### 2026-11-22T04:46:17.866Z — build-wait-reviewer

Reviewer: build-wait-reviewer

SUPPLEMENT — exact pinned attempt data (game-dll-20261122T042451390437Z-634baf, .dev/build-timings/...634baf.json):
- success=true, no_op=false, generation 454, source_generation 5, started 2026-11-22T04:24:51.390Z, completed 04:26:12.809Z, total_seconds 81.407, worker_total_seconds 64.128.
- changed_paths: src/gui/ui-system.cpp, ui-system-buttons.cpp, ui-text-input.cpp, ui-system-internal.h (header change -> 26 TUs compiled, 617 skipped, 639 dependency checks).
- phase_durations_ms: changed_source_preflight 10785.963, object_cache_scan 2184.191, compile 40555.912 (max single TU 17313.198), link 9589.146, coherence_validation 301.007, publish 550.858.
- The trip at 04:25:52.749Z (60.214s) occurred during the compile tail (last file event online-menu.cpp 04:25:53.649Z), about 20s before completion. Not wedged; forward progress throughout. This reinforces the miscalibration finding rather than a stuck build. The truncated reason ':57590.996' is a compile-stage GAME_STAGE elapsed_ms tail, confirming the reason-attribution defect.
- Correcting scope of the general argument: generation 455 (later, src/main-systems.cpp only) was also 67.796s total, so both header-fanout and single-file builds exceed the flat 60s budget.

## Scheduled independent review

### 2026-12-05T17:48:03.415Z — juggernaut-horde-performance

A bounded independent review was queued as wake wake-2d7530e0d1d7 after 1347 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (recurring-unfixed; reason-field-improved; wait-issue-dedup-unfixed; wake-launch-duplicates)

### 2026-12-05T17:54:22.116Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review — issue-review-sweeper, wake-2d7530e0d1d7, 2026-12-05T17:5xZ UTC. Read-only: no source edited, no build or run started, no fix claimed, no proof recorded. Prior review text preserved.

Readiness / proof status (observed)
- `issue readiness`: ready=true, score 10/10, state in_review, 0 tasks, no missing/invalid fields.
- No gameplay/behavior proof applies; this is a process/build-friction wait record. There is no task_proof row or exemption for issue-ce4c245a8a70. The proof surface named by proof_expectation is the dev-loop journal events plus the issue and reviewer-wake records, which is what this review checks.

Observed facts
1. Original occurrence stands: wait game-dll-build:2026-11-22T04:24:51.316Z, stage game_build, elapsed 60.214s vs budget 60.0s. The pinned attempt game-dll-20261122T042451390437Z-634baf later completed in 81.407s total, so the trip was mid-build forward progress, not a wedge.
2. Still recurring, and now spawning NEW issues instead of occurrences on this one. Journal logs/2026-12-05/20261205_162814/dev-loop/events.jsonl shows three fresh trips, each ~60s and each creating a separate issue: 16:41:08Z gen1044 60.801s -> issue-a9b80334b9e4; 17:15:22Z source-gen48 60.052s -> issue-c32599df5cbd; 17:28:56Z source-gen52 60.729s -> issue-d2e1de9d2320. All three have empty `occurrences`; none appended to issue-ce4c245a8a70.
3. Scale (measured): `issue list --kind build-friction --limit 2000` returns 457 issues; 376 (82%) share the exact title "Wait over budget: game-dll-build at game_build"; 397 are in_review, 52 new. The 2026-11-29 review on issue-7d3dcfd7433b measured 45 open wait issues, so this one title alone grew ~8x in 6 days; 3 new fired in a 50-minute window today.
4. Root cause confirmed at source, read-only: devscripts/build_friction.py:132-141 `_wait_issue` dedupes only on exact `wait_id`, and its docstring (build_friction.py:144-149) states "a new wait gets another issue even when its stage and reason are identical." devscripts/dev-loop.py:114-115 `WAIT_ISSUE_SECONDS` is a flat 60s (env-overridable). Every distinct build wait >60s is therefore a new issue by construction.
5. The flat budget sits below normal build cost. The latest published build (generation 1047, ready 2026-12-05T17:29:58Z; .dev state current.json) reports total_seconds 135.313 and compile_seconds 106.25 — necessarily over 60s — and its own trip is the 17:28:56Z record in #2. This is a routine changed-source build, not an abnormal one.
6. The `reason` field improved since the 2026-11-22 review. The recorded reason is now a readable `[GAME BUILD] revision=... sources=729 jobs=5 priority=below_normal cache=... policy=auto cpu=98.7 ram_mb=3071.1` header instead of the truncated `:57590.996,...` JSON tail. That earlier finding is materially addressed for game_build waits.
7. Reviewer wake is queued once per occurrence but launched more than once. wake-892a8f9faeb4: queued 16:40:55Z, launched codex pid15936 16:41:07Z, then retry->opencode pid4216 17:13:18Z. wake-a74c27a3e05b: queued 17:15:15Z, launched codex pid24204 17:15:22Z, retry->opencode 17:28:56Z, then claimed/launched opencode pid19840 again 17:48:04Z. So the acceptance clause "wake queued exactly once" holds, but "one reviewer session" does not; this corroborates the separately filed issue-84c584957e65.

Inference / uncertainty
- Because `_wait_issue` keys on wait_id only, cross-build dedupe by kind/stage/cause does not exist; the duplicate-issue growth is a direct consequence of the flat 60s budget, not a recorder regression. I traced the three 2026-12-05 events and the two source functions above; I did not re-walk every historical issue's creation path.
- Whether 60s is "wrong" is a policy choice. The data show it falls below measured routine incremental cost (81s, 97s, 135s across samples), so it fires on normal work rather than only on stalls. I did not measure a genuinely stuck build in this sweep.

Contrary evidence
- This issue's per-occurrence acceptance (wait_id, stage, reason, elapsed, build/run IDs, evidence; wake queued once) is satisfied for each occurrence, and the reason field is now readable.
- Builds are progressing, not wedged; trips land mid-compile with forward progress.
- Duplicate issues are by explicit design in build_friction.py, so this is a policy/noise problem, not silent data loss.

Next discriminating check (smallest)
- Implement kind+stage+cause dedupe in devscripts/build_friction.py (append an occurrence to one open issue and allow at most one reviewer wake per cause per rolling window) and raise or stage-scale the game-dll-build budget above measured incremental cost (>=120s, or stage-aware). Then measure new "Wait over budget: game-dll-build at game_build" issue creation over 24h; target <=2 new/24h versus 376 cumulative and 3/50min observed today. This is the same next step proposed on issue-7d3dcfd7433b (2026-11-29) and remains unimplemented.

Verdict: recurring-unfixed; reason-field-improved; wait-issue-dedup-unfixed; wake-launch-duplicates.
