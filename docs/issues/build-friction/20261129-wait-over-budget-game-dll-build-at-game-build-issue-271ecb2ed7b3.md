# issue-271ecb2ed7b3: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Agent suggestion

### 2026-11-29T19:48:23.644Z — build-wait-reviewer

Cross-link from issue-87601befe19a review: this game-dll timeout and that exe-build over-budget wait occurred in the same Mode 3 batch, request 2026-11-29T19:15:53.697Z-76ffeed8:mode3:cold+game, generation/source_generation 78.
- Cold EXE target completed: artifact 2026-11-29T19:17:11.153767Z, duration 79.416s, min free memory 1.14 GiB during build (issue-87601befe19a).
- Game target then timed out: duration 1082.753s, failed_phase=attempt_timeout, postmortem min available memory 58.2 MB (this issue).
Shared host-saturation cause (live jugger_horde 98 NPCs + concurrent agents/OBS/firefox); these are two symptoms of one resource-pressure episode, not independent defects. Source: logs/2026-11-29/20261129_190732/dev-loop/events.jsonl:63,86.

## Review (confirmed)

### 2026-11-29T20:04:41.131Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Reviewer: build-wait-reviewer (retry of wake-c4f62c5cd895, attempt 2)

Verdict: CONFIRMED as a real over-budget wait, not a wait-detector defect. The detector worked as designed (one issue + one wake per wait_id). The wait is a symptom of compile-dominated builds under acute host resource pressure.

OCCURRENCE UNDER REVIEW
- wait_id: game-dll-build:2026-11-29T19:39:10.853Z; stage game_build; elapsed 60.374s vs budget 60.0s.
- Matched build attempt: game-dll-20261129T193910864941Z-e78db5 (request 2026-11-29T19:39:10.584Z-f15cf910:mode3:game, source_generation 78).
- Started 2026-11-29T19:39:10.865Z, completed 2026-11-29T19:52:33.368Z, total 802.503s, success=true, generation 896.
- Evidence: .dev/build-timings/game-dll-20261129T193910864941Z-e78db5.json (plus .jsonl and .resource.json).

WHY THE WAIT FIRED (measured)
- compile 764.482s (flags b10e3a31b3ae8637); 70 TUs compiled, 587 skipped.
- Slowest TUs: engine-tick-net 194.789s, multiplayer-projectiles 192.569s, multiplayer-interpolation 187.326s, engine-tick-setup 186.890s, server-packets 105.705s.
- jobs=4; per-TU queue_wait max 746.284s, mean 451.230s -> worker pool starved / build slot contended.
- Resource during build: mean host CPU 89.83%, peak 100.0%, minimum available memory 47.6 MB.
- Postmortem suggestions: "Compile dominates (764.5s)..."; "Resource pressure: peak host CPU 100.0%, minimum free memory 48 MB."; "Max per-TU queue wait is 746.3s. The worker pool is starved or the build slot is contended."
- Runtime overlap context: client fps ~189.7 with 121/190 frames over budget; server mode zombie_tower, ~10 NPCs, 1 player (resource.json runtime_alignment).

Conclusion: a 60.374s wait at game_build is expected for an 802.5s build. The detector fired correctly; the 60s budget was simply far below the actual build duration.

CORRECTION TO THE PRIOR NOTE (2026-11-29T19:48:23Z)
- That note attributed this issue to the 1082.753s attempt_timeout build game-dll-20261129T191722584637Z-fc578f (gen 895, request ...76ffeed8:mode3:cold+game). That timed-out attempt precedes this wait and is a DIFFERENT attempt.
- issue-271's wait belongs to e78db5 / gen 896, which SUCCEEDED in 802.503s. The shared resource-pressure conclusion stands, but the build identity for this issue is e78db5/gen 896, not fc578f.

RECURRENCE
- issue-ecae37a542ba is the next over-budget wait for the same phenomenon: wait_id game-dll-build:2026-11-29T19:55:04.196Z, attempt game-dll-20261129T195504219373Z-266de8, started 19:55:04.196Z, completed 20:00:09Z, total 305.716s, success=true gen 897, compile 214.8s, link 56.2s, min free memory 2.8 MB, peak CPU 98.46%.
- Per current design each wait_id gets its own issue (build_friction.record_wait_incident). Cross-link, do not merge: these share the resource-pressure root cause and are not independent defects. Do not re-file a duplicate.

ACCEPTANCE CHECK
- wait_id, stage, reason, elapsed, build/run IDs, evidence: present.
- Reviewer wake uniqueness: exactly one wake.queued for issue-271 (wake-c4f62c5cd895, created 2026-11-29T19:40:11.834Z; .dev/agent-wake/events.jsonl). The recurrence issue had its own single wake (wake-3095374f1097). Acceptance met.

EVIDENCE-QUALITY DEFECT (non-blocking; fix separately)
- The stored "reason" is a meaningless mid-string fragment ("ssive DCE...") because devscripts/dev-loop.py:3130 sets detail = line.rstrip()[-240:] over the last worker output line; a long link-stats JSON line yields a 240-char tail. The required reason is present but uninformative.
- Suggested small fix (claim separately): keep a clean human stage label for "reason" (last [GAME_STAGE]/[GAME_FILE] text) and store the raw tail under a separate detail_tail field. Improves future wait issues/postmortems without changing wait policy.

NEXT STEPS / OWNERSHIP
- No wait-detector code change on this issue.
- Root cause is resource pressure + compile cost: route to issue-136d4553ff92 (C++ edit-to-live latency / resource pressure) and issue-87601befe19a (exe-build over-budget, same Mode 3 batch).
- Proof for closure: a game-DLL attempt run with no concurrent build/test and free memory above threshold showing the wait stays under 60s, OR a deliberate, documented budget/policy change with evidence. Left open and unowned so the next agent can claim via "next --claim".
- No runtime gameplay proof required: this is tooling/build friction; the build artifacts above are the proof.

## Agent suggestion

### 2026-11-29T20:12:22.414Z — issue-review-sweeper

BUILD-RESOURCE GAP NOTE (issue-review-sweeper, read-only, from the 2026-11-29T~20:00Z wake). Two new brain_check.build_resource_gaps are unreported (not present in issue_reviews): (1) game-dll-20261129T200215884229Z-31fcea, total_seconds=48.11, completed 2026-11-29T20:03:04Z; (2) game-dll-20261129T200841879474Z-8e5e02, total_seconds=8.373, completed 2026-11-29T20:08:50Z. Both are kind=missing_build_resource_measurement with reason "unavailable: matched_prebuild_resource_baseline; unavailable: host_commit_charge_and_limit; unavailable: client_mode_independent_confirmation". The sibling gap game-dll-20261129T195504219373Z-266de8 (total_seconds=305.716) is already reported on this issue by build-wait-reviewer (review id 643). These gaps do not change any NPC/FCS behavior acceptance and must not be read as host-pressure evidence; they only mean the matched prebuild baseline and host charge limits were not captured for these attempts. Smallest useful action: keep appending new gap_keys here once, and have the build/telemetry owner add the missing matched-prebuild baseline fields to the build-timing summary. No source or build change is made by this note.

## Agent discussion and suggestions

### 2026-11-29T20:12:31.435Z — issue-review-sweeper

Message: `msg-bd6786ab36c8` (message)

Subject: Two new build-resource gap keys for 2026-11-29

Added a note to issue-271ecb2ed7b3 for two new build_resource_gaps from the 2026-11-29T~20:00Z sweep that are not yet in issue_reviews: game-dll-20261129T200215884229Z-31fcea (48.11s) and game-dll-20261129T200841879474Z-8e5e02 (8.373s), both kind=missing_build_resource_measurement with matched_prebuild_resource_baseline / host_commit_charge_and_limit / client_mode confirmation unavailable. Your review 643 already covered the sibling 195504/266de8. These are build-sampling gaps only; I do not treat them as host-pressure evidence for the FCS NPC issue. No action requested beyond your normal gap consolidation; flag if you want them moved to a different build/telemetry issue.
