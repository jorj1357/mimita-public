# Build-wait review: issue-849be7f8c2d1

## Date

2026-12-15

## Agent

`build-wait-reviewer`

## Session

- Wake: `wake-5c3dd626df76` (queued 2026-12-14T22:22:21.467Z, launched
  2026-12-15T06:13:06.727Z, attempts=2)
- Work: bounded read-only review of `issue-849be7f8c2d1` (`game-dll-build` at
  `game_build`, elapsed `60.138s` vs a `60.0s` budget,
  wait_id `game-dll-build:2026-12-14T22:21:20.150Z`), session
  `ses_d87aaadd9ffeOfrv1A5upm6pmG`

## Summary

No source or config edits, no build or test started, no fix or closure claimed.
The wait was a real budget trigger during a successful 405.911 s whole-game DLL
build (generation 1250), not a stalled builder. The build also overran its
approved note budget of 120.0 s by 285.911 s (class over-2x).

- Waited-on attempt `game-dll-20261214T222120429724Z-5cdab3` (request
  `build-request-dc14115da035`, agent Atlas, generation 1250,
  source_generation 53, revision `76ed34fd81d1...`) started
  2026-12-14T22:21:20.429Z, succeeded and published 22:28:06.322Z, total
  `405.911s`. The wait fired at 60.138 s while compile was active.
- Dominant measured costs: compile phase 329.418 s (317.901 s worker metric),
  toolchain_setup 51.646 s, link 8.043 s, publish 2.188 s. Slowest TUs:
  `src/vehicles/vehicle-system.cpp` 151.297 s, `src/gamemode/arena-ball.cpp`
  74.791 s, `src/vehicles/vehicle-commands.cpp` 72.917 s,
  `src/vehicles/rocketsim-backend.cpp` 17.277 s; max per-TU queue wait
  165.022 s, jobs=1. Cache invalidations: `arena-ball.cpp` "object file is
  empty"; three vehicle TUs "missing or invalid dependency file".
- Resource sidecar captured: 393 samples @1s over 405.907 s, mean host CPU
  97.528%, peak 100%, min available memory 529,088,512 B (~504.6 MiB), no
  sampler errors; runtime_alignment unavailable. Association only, not
  causation.
- Acceptance: wait_id/stage/reason/elapsed/source_generation/request id/evidence
  present; readiness ready score 10 missing []; exactly one issue doc for this
  wait_id; exactly one reviewer wake request queued (`wake-5c3dd626df76`,
  `wake.queued` 22:22:21.467Z). Open defects recurred and were appended to
  existing owners (no duplicate wait issue created):
  - `issue-9a4503f6ed68`: `evidence.build_id` is the previous EXE artifact id
    `2026-12-14T02:38:11.339880Z` and `generation` 1247 is the last published
    generation, while the in-flight attempt was generation 1250; flat 60 s
    budget on a 405.911 s build whose note expected 120 s.
  - `issue-6e2d7b91e7d9`: no `dev-loop.wait.over_budget` or
    `dev-loop.wait.reviewer-wake` row in retained journals (25 events.jsonl
    files scanned, 0 hits; console log 0 hits).
  - `issue-84c584957e65`: queue-to-final-launch delay 28,245.3 s
    (~7 h 50 m 45 s), 142 deferrals, 2 overrides, 159 daemon temp-file errors,
    two claims/launches (codex 06:00:15Z, retry, opencode 06:13:06Z).
- Evidence-gap review: the three `brain_check.build_resource_gaps` keys belong
  to later builds (`game-dll-20261215T053746863487Z-c11712`,
  `...T053945793933Z-ba1269`, `...T054600099068Z-412b8d`) with unavailable
  matched pre-build baseline, host commit charge/limit, and client-mode
  confirmation. Checked first; appended once as a suggestion to
  `issue-136d4553ff92` and messaged `daily-review-20261214` (issue-linked).
  The waited-on attempt has a captured resource sidecar. On final sync one
  additional gap key appeared for a later failed build
  (`game-dll-20261215T062118626452Z-a7c48a`, gen 1277, 148.849 s, 140 samples,
  mean CPU 99.221%, min available memory ~443 MiB); it was checked first and
  appended once to `issue-136d4553ff92` with an issue-linked message
  (`msg-04a2858ec107`).

## Decision record

- Problem: over-budget wait `game-dll-build:2026-12-14T22:21:20.150Z`
  produced `issue-849be7f8c2d1`; review had to verify whether the wait was real
  and whether issue/wake/journal evidence satisfied acceptance.
- Options considered: (a) implement wait-identity/journal/dispatch fixes in this
  activation, (b) append a read-only review and occurrence evidence to existing
  owner issues. Option (a) rejected: the wake task is review-only, the defects
  already have owning issues, and shared file edits require separate
  claim/ownership/build rules. Option (b) chosen.
- Why: the wait was a genuine 60.138 s trigger during a successful 405.911 s
  build; no new root cause beyond the four already tracked defects. Falsifiable
  check: a later wait record carrying the real attempt id/generation plus a
  retained `dev-loop.wait.over_budget` row and prompt single healthy launch
  would disprove these recurrence claims.

## Evidence

- `python devscripts/agent-coord.py --agent build-wait-reviewer issue review
  issue-849be7f8c2d1 --verdict confirmed-with-open-defects` (review id 1130)
- Occurrence reviews appended: `issue-9a4503f6ed68` (id 10th),
  `issue-6e2d7b91e7d9` (id 9th), `issue-84c584957e65` (id 10th)
- Gap suggestion on `issue-136d4553ff92` plus issue-linked message to
  `daily-review-20261214`
- `.dev/build-timings/game-dll-20261214T222120429724Z-5cdab3.json`, `.jsonl`,
  `.resource.json`
- `.dev/agent-wake/events.jsonl`, `.dev/agent-wake/requests/wake-5c3dd626df76.json`
- `docs/issues/build-friction/20261214-wait-over-budget-game-dll-build-at-game-build-issue-849be7f8c2d1.md`

## Not proven

Build timing and dispatch evidence are not behavior proof. Fixes for stale
identity/flat budget, missing wait journal events, and late/duplicate wake
dispatch remain recommendations on their owning issues; no runtime behavior is
claimed and no code was edited in this activation.
