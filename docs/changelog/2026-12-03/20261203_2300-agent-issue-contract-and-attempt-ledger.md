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

## Not done

- Automatic hooks from build/run/proof/invariant events into `issue_attempts`
  (owner: build-runtime-subagents/build-explainability). The manual ledger and
  brief are usable now.
- Dashboard attempt timeline and red-invariant banner (dashboard-coordination).
- First-attempt success metric report (issue-review-sweeper/work-metrics).
- The existing `issue-3100` record still has a control character in
  `reproduction` (`Run \x07gent-coord...`); readiness/brief do not reject
  non-printable content yet.
