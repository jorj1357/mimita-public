# issue-7e3fc63e695f: report time-to-first-evidence and time-to-proof

Planning packet, 2026-12-04 UTC. No code was changed to write this document.
Plan activation: read-only. No build was requested and no test run was started;
this packet is based on existing coordination rows and journals.

## What is wrong or missing

`issue time` reports active, wait, total, estimate, and actual hours per issue.
`issue timeline` has the raw stamps. Nothing computes how long an issue waited
for its first pinned evidence or for a proven result, so no agent-time
improvement can be measured or falsified.

## Observed (pinned)

- `agent-coord issue time issue-397c6c6d0e90` returned
  `activation_count=0`, `active_ms=0`, `total_ms=0`, `evidence_count=1`,
  `build_count=4`, `age_seconds≈17534` at 2026-12-04T01:10Z. The issue existed
  about 4.9 h and still had zero attributed activations because the work was
  recorded before `begin --issue` existed.
- `agent-coord time report --by-issue` lists only rows with a session; the
  top row was `issue-136d4553ff92` with `active_ms=24984658` (≈6.94 h) from one
  session.
- `issue timeline issue-397c6c6d0e90` shows `issue.created`,
  four `build.request` rows, and one `issue.evidence` row but no derived
  first-evidence or first-proof latency.
- Source: `devscripts/agent_coord.py` `_issue_time_summary` and `time_report`.
  `issue_evidence` has `created_utc` and `verified_utc`; `issues` has
  `created_utc`, `plan_ready_utc`, `estimate_hours`.

## Inferred

- The first evidence row for an issue is usually the first honest signal that a
  cold agent found the real failure; time from creation to that row is a better
  rediscovery measure than time to first edit.
- Time from first evidence to a proven row includes build and test wait, which
  is already separated, so the two metrics answer different questions.

## Unknown / needs a check

- How many open issues have evidence rows without an owning session; this
  decides whether the metric needs a fallback to the earliest event.
- Whether `verified_utc` is always later than `created_utc` in current rows.

## Hypotheses (falsifiable, one variable each)

1. Median time-to-first-evidence is dominated by issues that were opened before
   a plan activation existed. If true, backfilled and new issues will separate
   into two clear groups.
2. Time-to-proof correlates with build_count more than with wait_ms. If false,
   the bottleneck is process, not build supply.

## Smallest next check

Run one read-only query over `issues` + `issue_evidence` and print, for the five
most recently completed issues, `created_utc`, first evidence `created_utc`,
first proven `verified_utc`, and the issue's `build_count`. If fewer than five
completed issues have evidence, mark the metric `insufficient-sample` and stop.

## Acceptance predicates

- New command/report prints per-issue `first_evidence_utc`,
  `time_to_first_evidence_ms`, `first_proof_utc`, `time_to_proof_ms`.
- Aggregate prints median and p95 plus sample size; fewer than five samples
  prints `insufficient-sample` instead of a target.
- Unproven issues are counted as a gap and excluded from time-to-proof.
- The command is read-only and covered by a unit test with known timestamps.

## Proof plan

- Tooling-only unit test in `devscripts/quality/test_agent_coord.py` with two
  synthetic issues and evidence rows asserting exact millisecond deltas.
- Quote the `time report` output in the issue; no game runtime event is
  applicable, so the close uses unit evidence or a reasoned tooling exemption.

## Estimate and cost drivers

Estimate: 3.0 h. Drivers: query correctness and clock parsing (1 h), report
shape and insufficient-sample behavior (1 h), tests (1 h). Risk of rework: low;
all data already exists.

## Risks and rollback

- Bad timestamps distort the aggregate. Mitigation: print raw stamps and sample
  size; skip rows with a missing/invalid stamp and count them.
- The metric could invite closing issues fast. Mitigation: keep it paired with
  proof state and never gate closure on time.
- Rollback: remove the report method and its test; no schema change is needed.

## Do not retry

- Do not compute latency from chat or changelog timestamps; only coordination
  rows are authoritative.
- Do not include `build_only` or `unproven` evidence in time-to-proof.
- Do not start a build to obtain timestamps; the rows already exist.
