# Planning ultra mode: recon, evidence, and a cold-start plan

Status: agreed 2026-12-04 for the reporting slice; planning-packet phases are in
use and may be amended by evidence. Owner: coordination (`work-metrics`).
Companions: `agent-coordination.md`, `agent-proof-and-verification.md`,
`agent-issue-contract.md`, `agent-self-improvement.md`,
`docs/workflows/issue-intake-and-triage.md`.

## Purpose

Make the issue tracker the only durable memory an agent needs. A fresh agent
should be able to receive `do issue <id>`, read one brief, and reproduce the
problem, see what was already tried, and run the next discriminating check
without re-reading chat or rediscovering the repository.

Planning is a first-class, measured phase, not an unrecorded prefix to editing.
It has the same evidence standard as implementation: observed facts carry a
generation, run ID, journal path, and date.

## Scope / does not

In scope:

- the `recon` → `evidence` → `plan` activation shape;
- what a plan-mode agent may do (read, and run isolated tests on already
  published artifacts) and may not do (edit source/config, start builds);
- the planning packet, `plan_ready` state, and the cold brief;
- per-issue time, wait, age, timeline, and estimate-vs-actual reporting;
- the metrics used to lower total agent time.

Out of scope:

- build scheduling, approval, and postmortem mechanics (`dev-loop.md`,
  `build-why-and-postmortem.md`);
- proof semantics (`agent-proof-and-verification.md`);
- feature roadmaps.

## Spec as a magic wand

If this spec is implemented 1:1, a cold agent claims a `plan_ready` issue and
reaches a first real observation without asking a human or another agent a
question that the brief already answers, and the board shows how much time the
issue consumed and how long it has existed. If that is not true, this spec is
wrong and must be amended.

## Evidence contract

Coordination events stay in the coordination journal; they never enter game
journals.

### Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `coord.work.started` | an activation opens a work session | `agent`, `session_id`, `issue_id` | the activation is attributable |
| `coord.work.phase` | a phase boundary | `agent`, `session_id`, `phase`, `wait_reason` | active vs wait time is separable |
| `coord.work.ended` | the activation ends | `agent`, `session_id`, `state`, `elapsed_ms` | the session closes exactly once |
| `coord.issue.plan_ready` | a plan packet passes the gate | `issue`, `packet`, `estimate_hours` | the issue is claimable cold |
| `coord.issue.attempt` | a build/run/proof attempt is recorded | `issue`, `result`, `build_id`, `run_id`, `first_error` | rework is visible, not repeated |
| `coord.issue.updated` | an append-only issue note | `issue`, `kind` | the issue gained durable context |
| `coord.evidence.recorded` / `.verified` | an evidence or proof row | `evidence_id`, `result` | completion is gated on proof |

### Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `coord.issue.plan_ready` rejected | readiness or packet is missing | `issue`, `missing` | the packet is not a plan |
| `coord.work.phase` with empty `wait_reason` in a wait phase | a wait is hidden | `agent`, `phase` | wait time is unattributable |
| session open across two activations | one agent has two active sessions | `agent`, `sessions` | time is double-counted |
| issue closed with `result != proven` and no exemption | completion gate bypassed | `issue` | proof was skipped |
| `issue brief --cold` with missing fields | a cold agent must rediscover | `issue`, `missing` | the brief is not self-contained |

### Accuracy indicators

- `actual_hours` per issue equals the sum of its phase milliseconds, and
  `active_ms + wait_ms` equals `total_ms`.
- every open issue has a non-empty `age_bucket` derived from `created_utc`;
- `estimate_variance_hours = actual_hours - estimate_hours`, reported but never
  used to close an issue;
- time-to-first-evidence and time-to-proof are reported as median and p95 over
  at least five completed issues before any target is claimed;
- `plan_ready` count without a packet path is zero.

## Current state (facts)

- `work_sessions` and `work_phases` already record `elapsed_ms`, phase, build,
  and run; `work summary` groups them.
- `issue_evidence` and `task_proofs` already gate completion.
- `issue brief --prompt` renders the Definition of Ready and last attempts
  (`agent-issue-contract.md`).
- `issues` rows carry `created_utc`, `updated_utc`, state, owner, and paths but
  no plan packet, estimate, or time roll-up.
- In 2026-12-04 measurements the survive-core issue existed about 4.8 h and had
  one recorded activation, because activations were not attached to issues.

## Terms

- **Activation**: one agent session from receiving work to ending it.
- **Active time**: measured phase time outside `build_wait`, `test_wait`,
  `waiting`, and `blocked`.
- **Wait time**: measured time with a wait reason or a wait phase.
- **Age**: wall-clock time since `created_utc`; `state_age` is time since the
  last state change. Buckets: `<1h`, `<1d`, `<1w`, `<1m`, `<1y`, `>1y`.
- **Planning packet**: the durable document a cold agent reads before editing.
- **First evidence**: the first pinned observation (generation, run, journal)
  that reproduces or disproves the reported behavior.

## Design / desired behavior

### Activation shape

1. `recon` — read the issue brief, routed specs, code owners, prior attempts,
   open leases, and any live checkout process (`evidence-watch.py list`).
2. `evidence` — with an isolated test run on an already published generation,
   capture a journal and label each claim observed / inferred / hypothesized /
   disproved / unknown. A plan activation may start such a run; it may not edit
   source or config, start a build, or start a second dev-loop.
3. `plan` — write the packet, append it to the issue, then
   `issue plan-ready <id> --packet <path> --estimate-hours <n> --next-check "..."`.
   A builder later claims the issue and changes code.

An activation that only reads and writes the packet records
`recon`/`evidence`/`plan` phases. An activation that edits code follows the
normal `editing`/`build_wait`/`test_wait` phases.

### Planning packet template

```markdown
# <issue id>: <title>
State at <UTC date> · generation <n> · run <id> · journal <path>

## What is wrong or missing
## Observed (pinned)
## Inferred
## Unknown / needs a check
## Hypotheses (falsifiable, one variable each)
## Smallest next check
## Acceptance predicates
## Proof plan (command, run, event, expected fields)
## Estimate and cost drivers
## Risks and rollback
## Do not retry
```

The packet is append-only after review: later evidence is added as a new dated
section, never by rewriting earlier claims.

### Reporting

Read-only commands; none of them writes to an issue:

| Command | Shows |
|---|---|
| `issue time <id>` | active, wait, total, estimate, actual, variance, runs, builds |
| `issue age <id>` | age, age bucket, age text (`4d 3h`), state age, idle, stale flag |
| `issue timeline <id>` | append-only stream: created, quote, review, evidence, build, work start/end, proof |
| `issue report --aged` | open issues ordered by age, with stale flag |
| `time report [--by-issue|--by-agent]` | where activation time went |
| `issue brief <id> --cold` | brief plus timeline, reviews, evidence |
| `issue brief <id> --prompt` | one self-contained `do issue` prompt |

## Ordering / authority / ownership

- The coordination brain is authoritative for time, age, and state. Markdown
  issue docs are the append-only narrative and are derived from it.
- A plan activation may start an isolated test run only through the root
  dev-loop and only against an already published game-DLL generation or EXE
  artifact. It records the run ID in the packet before ending.
- Plan mode never approves a build, never edits a compiler input, and never
  starts a second dev-loop.
- Only a readiness-true issue can become `plan_ready`; the command refuses
  otherwise. The owner stays empty until a builder claims it.
- Time is a diagnostic. It never replaces proof as the completion gate.

## Failure modes

- Missing `issue_id` on a work session: time is counted in the global report but
  not on the issue; the activation must re-run with `begin --issue`.
- Clock skew or a missing `ended_utc`: the summary uses the current time for an
  open phase and marks the session active; a stale open session is a bad event.
- A packet path that does not exist: `plan-ready` refuses.
- A test run started in plan mode that needs a build: the activation stops,
  records a build-friction issue, and hands off; it does not compile.
- An issue with no evidence stays visible in `issue report` and cannot be
  closed without an exemption and a reason.

## Performance budgets and measurement

Measured, not promised, until baselines exist:

- time-to-first-evidence: median over the last five completed issues;
- time-to-proof: median and p95;
- wait share = `wait_ms / total_ms`, reported per issue and per agent;
- activations and build/test cycles per completed issue;
- rework count = attempts with `result=fail` for the same first error.

The reporting commands and the coordination journal are the measurement
method; journals are pruned, so numbers quoted in an issue or changelog are the
durable record.

## Acceptance

- `issue time`, `age`, `timeline`, `report`, `time report`, and `brief --cold`
  return the fields above for a real issue and for a synthetic test issue.
- `begin --issue <id>` attaches the activation, and `issue time` then shows
  `activation_count > 0` and split active/wait time.
- `plan-ready` refuses an unready issue, a missing packet, and a missing
  `--next-check`; it sets state `plan_ready`, the packet path, and the estimate.
- A cold agent reads only `issue brief <id> --cold` and can state the next
  check, the proof, and the do-not-retry list.
- No reporting command modifies issue content or game state.
- The router sends planning work here, and the companion specs name the same
  fields.

## History: attempts and related regressions

- 2026-12-04: core survive work recorded four build requests and one evidence
  row but zero activations, because `begin` had no issue argument. Fix:
  `begin --issue`, plus `issue time`.
- 2026-12-04: `issue report` first reported every age bucket as `<1m` because it
  used one threshold; corrected bucket boundaries and added a test.
- Earlier: issue review and cold brief existed but no timeline, estimate, or
  time roll-up; agents re-read chat to recover what had been tried.

## Open decisions

1. Should `plan_ready` require at least one evidence row (a pinned observation)?
   Current: readiness fields only; evidence is strongly recommended in the
   packet but not enforced. Resolve with data on how often plans lack evidence.
2. Should a plan activation be allowed to start a test run whose profile needs a
   build to exist? Current: no; it must already be published. Resolve if cold
   planning is blocked too often.
3. Should wait time include human-approval wait for owner/human seal actions?
   Current: yes when recorded as a wait phase with a reason.

## Review checklist

- [ ] `agent-coordination.md` lists the same time/age/timeline commands and
      `plan_ready`.
- [ ] `agent-proof-and-verification.md` keeps proof as the close gate and
      references the cold brief.
- [ ] `issue-intake-and-triage.md` uses the planning packet and estimate.
- [ ] `agent-self-improvement.md` names time-to-first-evidence as a metric.
- [ ] Tests cover time split, age bucket, timeline, report, and plan-ready
      refusal paths.
- [ ] No reporting command writes to an issue, a build, or a runtime.

## Migration phases

1. Reporting (done): time, age, timeline, report, `time report`, `brief --cold`,
   `begin --issue`, tests.
2. Planning gate (done): `plan_ready` state, packet path, estimate, logger
   event, refusal paths.
3. Adoption: route new issues through a plan activation; backfill packets for
   open high-priority issues.
4. Measurement: baseline time-to-first-evidence and time-to-proof over five
   completed issues; set one target and one experiment.
5. Automation: append attempts automatically from build/run/proof events
   (`agent-issue-contract.md`).

## Decision log

| Date | Decision | Rationale | Context | Agreed by |
|---|---|---|---|---|
| 2026-12-04 | Plan activations may run isolated tests on already published artifacts; never builds | evidence-before-implementation without build queue pressure | user request "planning ultra mode"; `issue-397c6c6d0e90` retro | human |
| 2026-12-04 | Track active vs wait time per issue, plus age buckets and estimate vs actual | exposes where agent time goes without making time a completion gate | user request "track how long in hours/day/week/month a issue might exist" | human |
| 2026-12-04 | Issue tracker is the cold-start handoff; chat is not | removes rediscovery cost | `agent-issue-contract.md` | human |
