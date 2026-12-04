# Agent issue contract, attempt ledger, and `do issue` prompt

Date: 2026-12-03. Issue: `issue-3100aa7b5807` (issue context completeness and
readiness). Spec: `docs/specs/dev-loop/agent-issue-contract.md`.

## What changed

- **One required-field contract.** `ISSUE_REQUIRED_FIELDS` now drives
  `issue_add`, `issue_readiness`, and `issue_brief`. `risk` is required at
  creation, and `summary`/`title` are checked by readiness. This fixes the
  2026-11-22 review finding where `readiness` said ready=true while `brief`
  reported a missing summary.
- **Append-only attempt ledger.** New `issue_attempts` table and
  `agent-coord.py issue attempt add|list`. Each row records agent, hypothesis,
  files, build id, generation, run id, result, first error, evidence path, next
  step, and lesson. `issue show`/`issue brief` include the last attempts.
- **`issue brief --prompt`.** Prints one self-contained `DO ISSUE <id>` payload:
  readiness/missing fields, human quote, desired behavior, reproduction,
  evidence (including `good_events`/`bad_events` when present), acceptance,
  proof, risk, paths, leases, tasks/latest proof, last five attempts, next
  action, and the claim/build/proof rules.
- **Claim gate.** `next --claim` refuses an issue whose readiness is false and
  returns `not_ready`, the missing fields, and the instruction to fill the brief
  or mark `needs_clarification`; it leaves the owner empty.
- **Docs/naming.** Added the contract spec, linked it from
  `docs/workflows/issue-intake-and-triage.md`, and added the canonical
  `issue_attempts`, `issue attempt add|list`, `coord.issue.attempt`,
  `DO ISSUE <id>`, and spec-name rows to
  `docs/architecture/naming/canonical-names.md`.

## Evidence

- `python -m unittest` for the new tests:
  `test_issue_attempt_ledger_and_prompt`,
  `test_claim_refuses_unready_issue`,
  `test_issue_brief_includes_tasks_and_next_action`, and
  `test_issue_context_readiness` — 4/4 OK.
- Full `devscripts/quality/test_agent_coord.py`: 53 tests, 1 failure,
  `test_build_auto_approves_under_idle_host_pressure` (`no_peers` vs
  `resource_pressure_idle`). That test depends on host pressure and is unrelated
  to this change.
- Live CLI:
  - `issue readiness issue-3100aa7b5807` now reports `ready=false`,
    `missing=["summary"]`, score 9/10 — the ready-but-incomplete contradiction
    is gone.
  - `issue brief issue-3100aa7b5807 --prompt` prints the full prompt.
  - `issue attempt list issue-3100aa7b5807` returns an empty ledger.

## Not done in the first slice (implemented in the second slice below)

- Automatic hooks from build/run/proof/invariant events into `issue_attempts`.
- Dashboard attempt timeline and red-invariant banner.
- First-attempt success metric report.
- Control-character validation for `reproduction` and other text fields.

## Second slice: hooks, dashboard, metrics, control characters

Implemented after the first slice:

- **Automatic attempt hooks** in `devscripts/agent_coord.py`:
  `build_request`, `build_update`, `runtime_register`, `runtime_update`, and
  `proof_verify` append one attempt when an issue is linked. Deduplication is
  `(issue_id, source, ref)`; a repeated publish or proof does not duplicate.
- **Invariant hook**: `devscripts/invariant-watch.py --issue <id>` appends one
  pass/fail attempt per invariant, deduplicated by
  `invariant:generation:status`. `--no-alerts` still works.
- **Control-character validation**: `issue add` and `issue context` reject C0
  controls and DEL; readiness reports `invalid` fields; `issue repair <id>`
  cleans legacy rows append-only. Repaired live `issue-3100aa7b5807`.
- **Metrics**: `issue metrics` reports first-attempt success, attempts per
  issue, reopen rate (over all issues), and time-to-green; it always includes
  issues that have attempts even when older than the limit.
- **Dashboard**: the coordination panel now has an `ATTEMPT TIMELINE` text area,
  a red summary banner for current high/critical invariant failures, a stale
  label for alerts that are not from the newest run, and first-try/attempts-per-
  issue metrics in the summary line.

## Evidence (second slice)

- Focused tests: `test_issue_attempt_hooks_from_build_run_and_proof`,
  `test_control_characters_are_rejected_and_repairable`, and the occurrence
  metrics assertion in `test_issue_occurrence_records_recurrence` pass.
- Full `devscripts/quality/test_agent_coord.py`: 57 tests, 1 failure —
  `test_build_auto_approves_under_idle_host_pressure` (`no_peers` vs
  `resource_pressure_idle`), a host-pressure test unrelated to this change.
- Live CLI:
  - `issue repair issue-3100aa7b5807` -> repaired `reproduction`;
    readiness now `ready=true`, score 10/10.
  - `issue attempt add` + `issue metrics --limit 30` -> 1 attempt, 1 issue with
    attempts, first-attempt success rate 1.0.
  - `coordination_snapshot` returns 1 attempt and 5 invariant alerts marked
    `stale=true` because the newest runs have no alerts file.
  - `invariant-watch.py --run 20261203_193622_01 --issue <temp>` against a
    temporary coordination root appended 11 `source=invariant` rows (5 pass,
    6 fail) with dedupe refs.
  - Dashboard restarted alone to load `gui.py`: old PID 23380 -> 27912 -> 18504
    (`--dev-loop-role=dashboard`); daemon 27932, watchdog 26992, and game run
    `20261204_004708` were preserved. Dashboard log shows no error after
    restart; `dashboard.status.stage` refreshes continue.

