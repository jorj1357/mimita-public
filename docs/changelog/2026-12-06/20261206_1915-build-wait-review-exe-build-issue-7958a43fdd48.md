# Build-wait review: exe-build over-budget wait at compiling (issue-7958a43fdd48)

## Changes

- Reviewed over-budget build/test wait `issue-7958a43fdd48`
  (`wait_id exe-build:5:2026-12-06T18:36:50.884Z`, elapsed 60.289 s, budget
  60.0 s). Appended review id 958, verdict `confirmed`, to the issue; it moved
  to `in_review`.
- Confirmed the occurrence from run `20261206_183650`'s dev-loop journal and
  the EXE build resource summary. It is a true positive of the flat 60 s wait
  policy, not a stalled build: the healthy EXE build finished in 127.235 s.
- Appended the late reviewer-wake occurrence (20m32s queue-to-launch) to the
  existing `issue-84c584957e65` as an occurrence; no duplicate issue created.
- No source or shared-policy file edited and no file claimed. The wait-policy
  and provenance fixes remain with `issue-9a4503f6ed68` (owner
  `wake-proof-wait`), and the shared policy change needs a spec/human decision
  under AGENTS.md gate 0e.

## Review findings

- Occurrence confirmed: `dev-loop.wait.over_budget`
  `DEV_RUNTIME_92c2183080e6432a9a43c86856c6b5d7` and
  `dev-loop.wait.reviewer-wake`
  `DEV_RUNTIME_b70e328854764bd4851262510886bf23` in
  `logs/2026-12-06/20261206_183650/dev-loop/events.jsonl`. Exactly one issue
  carries this wait_id and exactly one wake was queued for it; acceptance for
  the issue record and single wake is met.
- Not a stall: attempt `exe-build-20261206T133650-b901424f` started
  18:36:50.901Z and completed 18:38:58.132Z (127.235 s), `error` empty, source
  unchanged during the build.
- Budget-below-cost: the flat 60 s `WAIT_ISSUE_SECONDS`
  (`devscripts/dev-loop.py:115-116`) is below routine full EXE rebuilds; the
  last eight measured EXE builds were 2.1, 85.5, 26.6, 56.2, 74.8, 45.8, 127.2
  and 268.2 s.
- Provenance defect (recurring): `evidence.build_id` is the previous published
  EXE build (`2026-12-06T14:16:35.666221Z`), not the in-flight attempt, and the
  issue evidence has no `run_id`.
- Same-signature recurrence: `issue-6ebd9213279f` (exe-build at compiling,
  60.897 s) was created 18:59:34Z.
- Wake delivery: queued 18:37:51.729Z, codex launched 18:38:02.943Z, fallback
  retry 18:46:56.955Z, opencode launched 18:58:24.186Z, session 18:59:37.639Z.

## Decision record

- Problem and evidence: a healthy 127.235 s EXE build crossed the flat 60 s wait
  budget at 60.289 s while compiling 2/45, creating one issue and one reviewer
  wake; the wake then took 20m32s to launch because the codex primary adapter
  exited and the opencode fallback was drained late
  (`.dev/agent-wake/events.jsonl` lines 6521-6550).
- Options considered: (a) tune the budget now, rejected because the 60 s policy
  is a shared user-directed rule and a per-kind budget is a policy change that
  requires a spec and human decision (gate 0e); (b) implement the provenance fix
  (in-flight attempt id and run id in the wait payload) in this wake, rejected
  because it changes shared build-friction evidence and is already recorded as
  an open defect under `issue-9a4503f6ed68`, outside this bounded review's
  ownership; (c) append the review and the wake occurrence to the existing
  issues without claiming a fix.
- Chosen option: (c).
- Why this option: it preserves the append-only record, avoids duplicate
  issues, leaves shared policy to its owner, and gives the next owner exact
  measured evidence.
- Falsifiable check: the review id 958 is visible on
  `issue-7958a43fdd48` with this wait_id, and `issue-84c584957e65` shows a new
  occurrence for wake-bc7bfb93e971 with the 1128 s-scale dispatch delay.

## Gate status

- Source: no source edited; issue review and coordination records only.
- Build: none requested or performed.
- Runtime: no test run started.
- Proof: process/evidence review only; no runtime behavior proof claimed.
