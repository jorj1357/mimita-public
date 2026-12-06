# Build-wait review: game-dll-build over-budget wait at game_build (issue-7f7b7d9d04b7)

## Changes

- Reviewed over-budget build/test wait `issue-7f7b7d9d04b7`
  (`wait_id game-dll-build:2026-12-06T20:09:55.157Z`, elapsed 60.808s, budget
  60.0s). Appended review id 987, verdict `needs-evidence`, to the issue; it
  moved to `in_review`.
- Confirmed the occurrence, the single reviewer wake, and the terminal outcome
  of the waited-on build from the dev-loop journal and the attempt summary.
- Appended one occurrence note to the canonical wait-policy issue
  `issue-9a4503f6ed68`. Did not re-append the resource gap evidence: gap_key
  `build-resource-sampling:game-dll-20261206T200955366332Z-257463` is already
  recorded on `issue-b9edd402e658`, `issue-ca5eb16d9e21` and
  `issue-9e89c73e5209`.
- No source or shared-policy file edited and no file claimed. The fix set is a
  shared build-policy change (AGENTS.md gate 0e) requiring a spec/human
  decision, so it was left unowned and cross-referenced to the canonical issues.

## Review findings

- Occurrence and exactly one wake: `dev-loop.wait.reviewer-wake` and
  `dev-loop.wait.over_budget` at `logs/2026-12-06/20261206_190303/dev-loop/events.jsonl:1192-1193`
  (wall 20:11:24.179Z); `wake-0a5b24e3c63a` queued 20:10:56.669Z and is the only
  wake request for this wait. `_wait_issue` dedupes by `evidence.wait_id`.
- Not a stall: in-flight attempt `game-dll-20261206T200955366332Z-257463`
  succeeded and published generation 1076 at 20:13:40.321Z; total 224.521s
  (compile 174.329s, link 22.1s, object_scan 13.087s), 2 compiled / 729
  skipped. `server-npcs.cpp` alone compiled 138.098s, and translation units
  completed during the wait window. The wait fired at ~27% of the attempt wall
  time.
- Provenance defect (recurring): `evidence.build_id` is
  `2026-12-06T19:03:00.569282Z` (prior EXE/artifact id, not the DLL attempt) and
  `generation` is null; the real attempt id appears only inside the 240-char
  reason tail. Source: `dev-loop.py:3939` and `:3943-3944`. Same class as
  `issue-7d3dcfd7433b`.
- Reason defect (unchanged): reason is the tail of the
  module-identity-provider `[GAME_FILE]` row, not a readable stage summary;
  tracked on `issue-6e08d89b55e3`.
- Wake delivery: codex claimed/launched 20:11:23.850Z/20:11:23.970Z, fallback
  retry 20:18:17.632Z, opencode launched 20:25:37.854Z, session
  20:25:48.705Z. Queue-to-opencode-launch 14m41s, above the <=5 min target;
  tracked on `issue-84c584957e65`.
- Resource context (correlation only): 216x1s samples, mean/peak host CPU
  96.237%/100%, minimum available memory 1,763,278,848 B (1681.6 MB), 12
  logical CPUs. The summary marks the matched prebuild baseline, commit
  charge/limit, and journal-aligned mode/workload metrics unavailable; no
  causality is inferred.
- Recurrence: 392 game-dll wait issue documents exist (15 dated 2026-12-06)
  plus 48 exe-build wait documents; dedupe is per `wait_id`, so each attempt
  mints a new issue.

## Recommendations (re-affirmed, not implemented)

1. Classify by build progress (record `progress_age_seconds`) and gate or scale
   the budget instead of a flat 60s for whole-game builds; decision remains on
   `issue-9a4503f6ed68`.
2. Record the in-flight `build_attempt_id` and intended generation in the wait
   evidence (`issue-7d3dcfd7433b`).
3. Derive a readable reason from the parsed build event
   (`issue-6e08d89b55e3`).
4. Dedupe/roll up routine over-budget waits by kind+stage signature with a
   stall check instead of one issue per attempt.

## Gate status

- Source: no source edited; issue review and one issue suggestion appended.
- Build: none requested or performed.
- Runtime: no test run started.
- Proof: process/evidence review only; no runtime behavior proof claimed. The
  wait-policy fix remains open and unowned under `issue-9a4503f6ed68`.
