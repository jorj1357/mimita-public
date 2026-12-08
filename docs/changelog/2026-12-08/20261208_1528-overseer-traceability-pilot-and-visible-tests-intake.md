# Overseer: Git-inspired traceability pilot and visible-test intake

## Task

- Owner: agent-mimita-overseer
- Session: work-4935fb3af85d
- Date: 2026-12-08
- Result: read-only audit evidence recorded; new user requirement filed, unowned

## Decision record

### Keep issue/conflict tracking as one coordinator record and pilot traceability before changing it

- Observed: 68 conflict records exist; all 68 have empty `task_id`. The conflict schema stores a summary and a decision id, while leases store the base hash separately. The 30-record `in_review` sample had 24 issues ready at 10/10 and 6 not ready.
- Options: (1) copy GitHub/GitLab issue mechanics or add branches/worktrees, rejected because MiMITA already has append-only issue forums and current policy mandates one shared checkout; (2) pilot a read-only view that joins issues, edit conflicts, leases, decisions, and proof state, chosen.
- Why: the evidence shows missing links between existing records, not a need for another tracker or authority system. Legacy gaps should remain visibly unknown rather than be invented.
- Falsifiable check: on 30 newly observed conflict records and 30 `in_review` issues, measure owner/task/path/base/current/resolution provenance and readiness; require issue lifecycle/readiness totals to reconcile, then compare conflict-resolution time and time to find the next claimable issue with a baseline.
- No coordinator schema, shared authority, source, spec, build, or runtime behavior was changed.

### Track the user's all-regression-test visibility request separately from the existing performance-only contract

- Observed: `docs/specs/performance/performance.md` and `devscripts/dev_loop/parallel_test_runs.py` already require isolated runtime test runs to be visible by default, with `--test-headless` as an explicit opt-in. The repository search found no single issue or verified contract covering every regression entry point, non-runtime tests, or live per-test event/pass/fail display.
- Options: (1) link the request only to the existing 240-FPS/60-Hz gate, rejected because that issue covers one performance scenario; (2) create one unowned cross-harness issue and link the performance/dashboard issues as related, chosen.
- Why: this preserves the full user scope while reusing current visible-run behavior where it already exists.
- Falsifiable check: inventory all regression entry points; run representative runtime and non-runtime tests without visibility flags, verify visible progress/events/results, force one controlled failure, then explicitly opt into headless and verify it is labeled.
- The exact user context is `ctx-9585988dcb70`, linked primary to `issue-84b95fcaa40a` and related to `issue-e69d9b2c3837` and `issue-6e528c4dc127`.

## Evidence and records

- `issue-91e3384b219b` now has a bounded read-only pilot: 68 total conflicts (55 open, 13 resolved); the newest 30 by timestamp contain 24 open and 6 resolved; every row has empty `task_id`; all 30 summaries contain only the path-change warning. Source rows at `devscripts/agent_coord.py:342-350` omit lease/base/current hash, editor session, diff reference, and resolved file hash. Open records do not prove the file remains conflicted.
- The first 30 results from `issue list --state in_review` are a coverage sample, not random or representative. The readiness command returned 24/30 at 10/10 and 6/30 below ready; 29 entries have no named owner. The issue note records missing-field counts and the limitations.
- `issue-84b95fcaa40a` is a complete, unowned issue with readiness 10/10. The intake command's initial quote argument normalized whitespace; the canonical quote remains exact in shared context `ctx-9585988dcb70` and was added to the append-only issue quote ledger with a correction note. No original context was rewritten.
- Current dev-loop check found the RL run `20261208_150457` still live, server mode `Vehicle Arena - Rocket League Free Play`, map `rl_arena`, with client/server journals. This oversight work did not control those processes or request a build.

## Limits and next step

- The conflict pilot cannot determine which open rows still represent unreconciled files; the current row schema lacks the evidence needed to tell.
- No claim is made that all regression paths are currently visible. Existing isolated-run defaults are confirmed; other harnesses and live result presentation remain to be audited under `issue-84b95fcaa40a`.
- Both follow-ups remain unowned. No source change or build is authorized by this intake.
