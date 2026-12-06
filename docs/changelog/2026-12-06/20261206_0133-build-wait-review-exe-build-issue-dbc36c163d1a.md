# Build-wait review: exe-build over-budget wait at compiling (issue-dbc36c163d1a)

## Changes

- Reviewed over-budget build/test wait `issue-dbc36c163d1a`
  (`wait_id exe-build:52:2026-12-06T01:09:01.682Z`, elapsed 61.468s, budget
  60.0s). Appended review id 888, verdict `confirmed`, to the issue; it moved to
  `in_review`.
- Confirmed the occurrence from the dev-loop journal and the build resource
  summary. It is a true positive of the same systemic wait-policy friction
  already tracked at `issue-9a4503f6ed68` and the reason-text defect at
  `issue-6e08d89b55e3`; did not re-litigate or implement a fix.
- No source or shared-policy file edited and no file claimed. The fix set is a
  shared build-policy change (AGENTS.md gate 0e) requiring a spec/human decision,
  so it was left unowned and cross-referenced to the canonical issues.

## Review findings

- Occurrence confirmed: `dev-loop.wait.over_budget`
  `DEV_RUNTIME_f43ceadbb0db46d2bcf526da93b218e8` at 01:10:31.399Z and
  `dev-loop.wait.reviewer-wake` `DEV_RUNTIME_363c9f0d857c41889cfb19def1aca25e`
  (wake-cf07332c558e) at 01:10:31.398Z. Exactly one issue and one direct reviewer
  wake exist for this wait_id; acceptance is met.
- True positive, not a stall: in-flight attempt
  `exe-build-20261205T200901-6687d772` (request
  `2026-12-06T01:09:00.817Z-ff4a0c8b:mode3:cold`) had
  `build_script_seconds` 64.312 and `total_seconds` 74.843, and
  `dev-loop.build.completed` at 01:10:38.688Z with no error. The build was
  progressing and published ~7s after the wait tripped. Source changed during the
  build (source_generation 52 -> 55).
- Budget-below-cost (unchanged): the fixed 60s one-size `WAIT_ISSUE_SECONDS` is
  below the normal EXE compile cost for this attempt, so a healthy build crosses
  it.
- Resource context (correlation only): 61x1s samples, mean host CPU 96.753%,
  peak 100%, minimum available memory ~2.72 GiB while a live server
  (vehicle_freeplay) and client (89.3 FPS) ran. No matched pre-build baseline, so
  this is context, not a proven cause.
- Reason defect (unchanged): recorded reason is `compiling 0/0`; `build.py`
  writes compile progress with `compiled=0` and no `total`, so the wait reason
  carries no TU/progress (same as `issue-6e08d89b55e3`).
- Provenance defect (recurring): `evidence.build_id` is
  `2026-12-05T18:06:42.732797Z` (`state.latest_build`, the prior artifact), not
  the in-flight attempt id; the real attempt is only in `.dev/build-timings/`.

## Recommendations (re-affirmed, not implemented)

1. Stage-aware or raised `WAIT_ISSUE_SECONDS` above normal build cost; keep 60s
   for genuinely stalled stages.
2. Derive a readable reason from the parsed build event (carry TU / total).
3. Record the in-flight `build_attempt_id` as the wait `build_id` for
   `kind=exe-build`.
4. Dedup/roll up routine over-budget waits by kind+stage signature with a
   progress/stall check instead of one issue per attempt.

## Gate status

- Source: no source edited; issue review appended only.
- Build: none requested or performed.
- Runtime: no test run started.
- Proof: process/evidence review only; no runtime behavior proof claimed. The
  wait-policy fix remains open and unowned under `issue-9a4503f6ed68`.
