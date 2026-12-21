# Agent issue contract and attempt ledger

For substantial investigations, use [issue research packets](issue-research-packets.md)
to collect source leads and organize the agent's findings before updating the issue.

Status: active — implemented 2026-12-04; structured workflow extended 2026-12-21.
Owner: work-metrics. Consumers: every agent, build-runtime-subagents,
issue-review-sweeper, verification/invariants, dashboard-coordination.

## Purpose

A cold agent must be able to receive only `do issue <id>` and have the best
possible chance to solve it on the first attempt. Today `issue brief` checks
fewer fields than `issue readiness`, there is no per-issue attempt history, and
build/run/proof outcomes do not update the issue.

## Definition of Ready

One field contract is shared by `issue add`, `issue readiness`, and
`issue brief`:

1. `title`, `summary`, verbatim `human_quote` (or linked quote rows).
2. `expected_behavior`: observable player behavior, not only code intent.
3. `reproduction`: pinned build/generation/run/journal, steps, expected vs
   actual, and the first missing/incorrect step in the input-to-output chain.
4. `evidence`: counts, journal paths, screenshots; each claim labelled
   observed/inferred/hypothesized/disproved/unknown. `good_events` and
   `bad_events` are recorded here.
5. `paths`: affected owners/files and invariant ids.
6. `acceptance`: machine-checkable predicates.
7. `proof_expectation`: exact command/run and the expected invariant report.
8. `risk`: rollback/authority risk and dependencies.
9. One next discriminating check and a do-not-retry list (attempt ledger).

`issue add` rejects a missing required field. `issue readiness` and
`issue brief` use the same list. `issue brief` reports the missing fields.

## Attempt ledger

Append-only table `issue_attempts`:

`id, issue_id, agent, hypothesis, files, build_id, game_generation, run_id,
result, first_error, evidence_path, next_step, lesson, created_utc`.

- Manual: `agent-coord.py issue attempt add <issue> --hypothesis ... --result
  pass|fail|blocked|unknown --build-id ... --game-generation ... --run-id ...
  --first-error ... --next-step ... --lesson ...`.
- List: `agent-coord.py issue attempt list <issue> [--limit N]`.
- Automatic hooks: append one attempt when an issue-linked build
  starts/publishes/fails, a test run starts/stops, a proof verifies, or an
  invariant fails/passes. Deduplicate by `(issue, source, ref)`.
- Implemented hooks: `build_request` (requested), `build_update`
  (building/published/failed/rejected/superseded/excluded), `runtime_register`,
  `runtime_update`, `proof_verify`, and `invariant-watch --issue`.
- Corrections are new rows; history is never rewritten.

## Repair and metrics

- `issue repair <id>` strips C0 control characters and DEL from legacy issue
  text and appends a repair note. `issue add`/`issue context` reject new control
  characters; readiness treats a field containing them as invalid.
- `issue metrics [--limit N]` reports first-attempt success, attempts per issue,
  reopen rate, and time-to-green from the ledger. It always includes issues
  that have attempts even when they are older than the limit.
- The dev-loop coordination panel shows a red banner for current failing
  high/critical invariants, a stale label for old alerts from a run that is not
  the newest run, and an attempt timeline from the ledger.

## The `do issue <id>` prompt

`agent-coord.py issue brief <issue> --prompt` prints one self-contained text
prompt:

- state, owner, priority, readiness and missing fields;
- human quote, desired behavior, reproduction, evidence (including good/bad
  events), acceptance, proof, risk, paths;
- tasks and latest proof;
- last five attempts with hypothesis/result/build/run/first error/next/lesson;
- active leases and the one next action;
- the rules: claim only when ready, edit leases, build note/request, record the
  attempt and invariant report, no completion without runtime proof or a
  reasoned exemption.

## Claim gate

`next --claim` does not claim an issue whose readiness is false. It returns the
issue with `not_ready=true`, the missing fields, and the instruction to complete
the brief or mark `needs_clarification` with a question. Read-only discovery
(`next` without `--claim`) is unchanged.

## Auto-update

- Invariant failure opens or updates one issue, deduplicated by
  `(invariant, generation)`, with owner, paths, blame, dirty files, active
  leases, and dump paths.
- Invariant recovery appends a resolved attempt; the failure record stays.
- A build/run hook appends an attempt even when it fails before proof.

## Metrics

Report first-attempt success, attempts per issue, reopen rate, and time-to-green.
"99.99% first-time" is a target, not a claim; the ledger is how the template is
improved.

## Structured workflow (2026-12-21)

Legacy issues (`workflow_stage=''`) keep the Definition-of-Ready contract above.
New issues may opt into the structured workflow without a second database:

- `issue intake` creates an incomplete issue from a verbatim quote/context and
  stable source reference, links the context once, and leaves readiness false.
- `issue finding add` appends structured findings (interpretation, walkthrough,
  related issues, current code, missing capabilities, hypotheses, alternatives,
  events, external references, implementation, tests, Gate 1, Gate 2) to the
  shared brain. `issue research check` validates source evidence against the
  current checkout and records stale/moved/missing results.
- `issue research complete` requires the structured sections or an explicit
  `not-needed` reason. `issue stage` advances `intake -> research ->
  implementation -> gate1 -> gate2 -> closed`; it refuses uninvestigated issues.
- Readiness reports specific `missing_evidence` and `stale_evidence` entries.
  `next --claim` refuses an unready issue. `issue brief --cold` and
  `issue brief --prompt` render the same structured fields, original reports,
  related issues, gates, stale evidence, attempts, and next action.
- Gate 1 requires verified Level 1 runtime/regression evidence and a passing
  `technical_review` finding covering evidence, coverage, duplication,
  regressions, and efficiency. Gate 2 requires an explicit `human_review`
  decision by a human reviewer, separate from Gate 1 and agent review; no
  automatic human approval is recorded.
- `issue render <issue>` generates report-first readable Markdown; existing
  append-only `docs/issues/...` detail files remain usable and unchanged.

## Decision log

- 2026-12-21 — Extend the existing issue coordinator instead of adding a second
  issue database. Append-only `issue_findings` and `issue_finding_checks` live
  in `brain.db`; `workflow_stage` is opt-in so legacy issues and tests retain
  their original readiness contract. Rationale: user asked for one shared brain,
  readable Markdown, full original transcript preservation, stale-evidence
  visibility, and separate Gate 1/Gate 2 records without breaking historical
  issue commands. Falsifiable check: legacy issue tests pass; a multiline quote
  linked to two issues appears verbatim in both readable views once per
  context; a changed source file makes readiness fail with `stale_source:*`; a
  cold brief for complete research includes code, hypotheses, events, tests,
  gates, and next action. Context: handoff
  `docs/handoffs/2026-12-21-issue-workflow-handoff.md`.

## Acceptance

- `add`, `readiness`, and `brief` agree on the same issue at the same instant.
- A cold agent receives only `issue brief --prompt` and can reproduce the
  failure and run the next check without rediscovery.
- Every build/run/proof for the issue appears exactly once in the ledger.
- A forced build failure and a forced invariant failure each append one attempt
  and one issue update.
- `next --claim` refuses an unready issue and leaves the owner empty.
