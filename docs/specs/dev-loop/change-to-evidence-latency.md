// 2026-11-20
/* purpose
* define the measured time from an idea or edit to runtime proof in events.jsonl
* make build, queue, activation, and test latency first-class improvement issues
* keep measurement honest: zero is the direction, not a completion claim
* this file DOES NOT define gameplay behavior or build authority
* this file DOES NOT make a build result proof that a feature works
*/

# Change-to-evidence latency

## Audience and authority

This specification is for the root dev-loop, its EXE and candidate game-DLL
builds, isolated agent test runs, the shared coordination brain, and any agent
trying to prove a change.

It supplements [build-time observability](build-time-observability.md),
[agent coordination](agent-coordination.md), and the build authority in
[agent lanes and build authority](agent-lanes-build-authority.md). The root
dev-loop remains the only builder. This document does not grant direct compiler
access.

## Definition

`change_to_evidence_ms` is measured from the moment a change intent becomes
concrete to the moment the expected runtime event is observed in the exact
pinned executable's `events.jsonl`.

Record these monotonic stage boundaries:

1. `intent_utc` — user request or agent idea/decision.
2. `edit_saved_utc` — the source or config change is saved.
3. `build_requested_utc` — an agent or the auto-watcher requests a build.
4. `queue_wait_ms` — time waiting for a bounded build slot or source coherence.
5. `worker_started_utc`.
6. `built_utc` — compile/link finished.
7. `published_utc` — immutable artifact or candidate generation published or
   ready.
8. `activated_utc` — the pinned runtime activated that exact build.
9. `evidence_utc` — the required event and field predicate were observed.
10. `stopped_utc` — the run reached its decisive result and was stopped.

Report both `intent_to_evidence_ms` and `edit_to_evidence_ms`. Build time is one
stage, not the whole metric.

For agent work-time measurement, record observable wall-clock boundaries for
message/intent receipt, activation and task phases, tool calls, and completion.
Report tool, build/test wait, and other external wait intervals separately so
they are not attributed to agent work. Do not label elapsed activation time as
model thinking time: internal inference duration is recorded only when the
platform exposes a reliable measurement. Use the phase data to find and remove
avoidable work over time.

## Issue work clocks and two completion levels

An issue may represent an idea long before implementation begins. Preserve
`idea_created_utc` separately from `ready_for_work_utc` and
`first_intentional_work_utc`. The delivery work clock starts when a person or
agent begins purposeful issue work, including planning, specification,
investigation, or editing. Merely creating, reading, claiming, or assigning an
issue does not start this clock. The first transition into a purposeful issue
phase records it once; later activations do not reset it.

Track two independent endpoints:

- **Level 1 (`runtime_proven`)**: all required runtime proof predicates and
  required regression checks for the issue pass on the exact pinned artifact
  and run. Store `level1_proven_utc`, build/generation/run identities, journal
  references, and regression result references. A build success alone cannot
  satisfy Level 1.
- **Level 2 (`human_accepted`)**: Level 1 evidence plus a human records
  acceptance of the same observed result. Store `human_accepted_utc`, human
  reviewer identity, and the accepted artifact/run. A Level 1 issue without
  human acceptance remains in the human-review queue; it is not silently
  treated as Level 2.

The current coordination CLI records the caller and supplied reviewer name but
does not authenticate a human identity. Agents must never submit Level 2 for
themselves; they present the review queue and wait for an explicit user action.
Until the caller is authenticated by a trusted UI/session, Level 2 is an
auditable acceptance claim, not cryptographic proof of who accepted it.

Report `idea_to_work_start_ms`, `ready_to_work_start_ms`,
`work_start_to_level1_ms`, `idea_to_level1_ms`, `work_start_to_level2_ms`, and
`idea_to_level2_ms` independently. A missing milestone is pending/unknown, not
zero. Keep issue age, active agent effort, external wait, and wall-clock
delivery latency as separate measures. Parallel agents may have overlapping
effort intervals; do not sum overlapping wall intervals and label the result
elapsed time.

## Millisecond interval accounting

Every lifecycle transition is an append-only event with a stable event ID,
issue/task/agent identity, stage name, status/result, canonical UTC ISO 8601
timestamp, and monotonic elapsed milliseconds when measured in one process.
Store new UTC timestamps to millisecond precision (or better when available).
Use a monotonic clock for within-process durations and UTC timestamps for
cross-session, restart, and long-lived issue spans. Record the clock/process
identity needed to interpret each monotonic interval. Do not subtract monotonic
values across process restarts.

From `first_intentional_work_utc` to Level 1, assign elapsed intervals to named
stages such as planning, editing, review, build queue, build, test queue, test,
blocked, waiting for an owner, and runtime investigation. Between activations,
the issue ledger must show its persisted waiting/blocked/review state rather
than leaving an unexplained gap. Each closed interval records start, end, and
`duration_ms`; open intervals are visible as open and compute elapsed duration
from the current clock. Use stage boundaries to account for elapsed time at
millisecond resolution; do not emit one event per millisecond. If clock
correction, missing events, machine downtime, or telemetry failure prevents
reliable allocation, expose the interval as `unknown` with its bounds and
reason. Never invent precision beyond the clock source.

The issue timeline exposes idea, readiness, first purposeful work, stage
changes, Level 1 proof, and Level 2 human acceptance as separate events. The
review queue lists issues with Level 1 proof whose Level 2 acceptance is
pending, together with the exact artifact/run and remaining human check.

## Change classes

Measure classes separately so an unavoidable cold link is not hidden inside a
fast hot-edit average:

| Class | Examples |
|---|---|
| `docs` | documentation-only edits; evidence is a doc/diff check, not a gameplay event |
| `config` | hot-reloadable JSON/config changes; evidence is the owning config/runtime event |
| `hot_source` | one game-owned translation unit |
| `hot_header` | header change with fan-out |
| `candidate_dll` | explicit per-agent candidate game-DLL build |
| `cold_exe` | resident/bootstrap/launcher/ABI change requiring an EXE |
| `warm_scenario` | scenario run against an already-warm pinned runtime |

Store the class, agent, request ID, build ID, game generation, run ID, and
journal path on every sample. A sample without a matching journal can record
build latency but cannot prove runtime latency.

## Budgets and outliers

- Report rolling median and p95 per class, per agent, and per build stage.
- Use measured per-class budgets. The current target is under one second from
  accepted request to validated ready DLL for a no-op and for every C++ edit,
  including all fan-out and cold/full cases. Measure the request-to-ready
  interval, not only worker time; queue wait, scanning, compilation, linking,
  validation, and publication remain inside it. The under-10-second warm
  single-leaf `.cpp` target is an interim milestone, not a substitute for the
  universal target.
- There is no hard zero-second requirement. The objective is to drive the
  measured value toward zero without making a false claim about compile, link,
  storage, or process startup.
- A value above the current class budget or a large negative trend is an
  outlier and creates a `build-friction` issue.
- A human may set or approve a budget change. Agents may propose changes; they
  do not lower a budget to make a result pass.

## Build-friction issues

Every build and test request records queue wait. The dev-loop and agent test
tooling must surface:

- why the request waited;
- which slot, source coherence, memory guard, disk guard, or process retained it;
- build stage durations and the dominant stage;
- selected artifact/generation and whether the source changed during the build;
- the expected class budget and the observed value;
- the smallest proposed change.

Rules:

- Auto-create a `build-friction` issue when a change requires an EXE build,
  when a classification is `COLD`/`COLD_ABI`/`HEADER_REVIEW`, when a build's
  `build_cause` is `header_fanout`/`rebuild`/`identity`, or when a measured
  stage exceeds its class budget.
- Record every wait, including waits below budget. Auto-create an issue for an
  avoidable wait or a wait above budget. An agent may also create an issue for
  any wait it considers unnecessary.
- When an agent estimates or observes that a build/test wait will exceed 60
  seconds, treat it as an immediate investigation trigger: record the elapsed
  wait or estimate, current phase, blocker, and evidence; create or link a
  `build-friction` issue; and inspect why the queue/worker is waiting rather
  than only promising to wait. Continue independent review while the wait is
  investigated.
- Before creating an issue or starting work from a repeated user report, search
  open issues for the same request, build/run, or root cause. If one already
  exists, append the new quote/evidence and continue its existing open tasks;
  do not create a duplicate issue or repeat completed work. Create a separate
  issue only for a distinct cause or independently actionable work.
- Auto-created issues begin in `new` and are claimable; they are never
  auto-completed. They contain the exact build/run IDs and timing references.
- The root dev-loop now invokes the wait-issue path automatically. Any active
  EXE build, queued EXE build, or game-DLL build that remains over budget for
  60 seconds records one `build-friction` issue for that exact wait occurrence,
  appends later observations, and queues one reviewer wake. The wait ID is the
  deduplication key, so a long wait does not create an issue every minute and a
  new wait does create a new issue.
- `python devscripts/build_friction.py --create --agent <name>` remains the
  manual detection fallback for an observed friction that the dev-loop did not
  capture. It must use the requesting agent identity.
- Any agent may triage, reproduce, review, or propose a solution. A human makes
  the final decision on a resolved build-friction issue.
- The issue doc is append-only; the original observation is preserved.

## Build and run shape

- One EXE build at a time. Agent requests are accepted and queued.
- Candidate game-DLL builds may be requested as often as needed, bounded by
  available CPU and memory. They must not overwrite the normal published
  `build/game/current.json` or `ready.json`.
- Each test run pins one EXE artifact and one game-DLL generation/path. A pinned
  run does not need to wait for another agent's build to finish.
- One checkout and one source tree are current policy. Per-agent source
  isolation is deferred and must be specified separately before worktrees or
  source overlays are introduced.
- A warm per-agent runtime is the preferred fast path: start once, keep the
  mode active, activate candidate DLLs at the hot-reload safe point, then run
  bounded event assertions. A fresh isolated run remains available when process
  isolation is required.

## Evidence classes

A change is complete only with the evidence its class can produce:

| Change | Required evidence |
|---|---|
| Gameplay/network behavior | pinned runtime journal proving the expected event, fields, and absence of forbidden behavior |
| Config/hot-reload behavior | config load/apply event and the owning runtime event |
| Build/test tooling | tooling test plus a real command/run showing the new path |
| Documentation only | doc/diff check and links; no gameplay event is fabricated |

Build success is never runtime proof. A timeout is a failure reason, not
evidence of success.

## Improvement loop

Every build-friction issue is reviewed by at least one agent other than its
owner where practical. The owner may run isolated probes and tests to gather
evidence for or against a proposed fix. The final solution is presented to a
human reviewer. Approved work becomes tasks, not automatic policy changes.

See [agent self-improvement](agent-self-improvement.md).

## Acceptance

- A hot change records edit, build, activation, and event stages with exact
  identities.
- A no-op build records its queue and worker stages and does not create a new
  generation.
- A queue wait has a reason and is visible in the activity board.
- An over-budget or EXE-required change creates a triageable build-friction
  issue.
- A pinned candidate test can run while another EXE or candidate build is
  pending without using a stale unpinned executable.
- The spec contains a measured budget and outlier rule, not a zero-second
  promise.
- A new issue has separate idea, ready, first-work, Level 1, and Level 2
  timestamps; planning counts as purposeful work while issue creation/claiming
  alone does not.
- Level 1 requires pinned runtime predicates and regression checks; Level 2
  records explicit human acceptance of that same result and appears in the
  review queue until accepted.
- Agents do not record their own Level 2 acceptance; the recorded reviewer
  identity is clearly labeled as unauthenticated by the current CLI.
- Lifecycle reports expose stage intervals in integer milliseconds and every
  unallocated interval as unknown with a reason; effort, waits, and wall-clock
  latency remain distinct.

### R-WORKFLOW-AUDIT-01 — Daily delivery audit

Provide a read-only UTC-day report using the coordination brain's work sessions,
phases, build requests, and proof milestones alongside the existing build timing
records. Report recorded phase durations and counts, request and proof identities,
build compile/scan/preflight/link time and header invalidation evidence. Preserve
unknown fields and distinguish overlapping agent effort from elapsed time.
Do not infer a causal link between an issue and a build without a recorded ID.
The report must work without starting a build or a runtime.

Good evidence is a reproducible report with source paths, UTC window, counts,
phase units and explicit coverage gaps. Bad evidence includes treating missing
milestones as zero, attributing all build time to header fan-out, or summing
parallel agent time as wall time. Header changes require measured affected sets
and a pinned build comparison under the header hygiene contract. A report alone
does not prove a faster build.

## Decision log

| Date | Decision | Rationale | Context | Agreed by |
|---|---|---|---|---|
| 2026-12-22 | Audit the complete delivery workflow before selecting a header reduction. Prioritize reusable creative tools and Luau game/UI authoring after workflow latency | Separate observed build fan-out from planning, coordination, proof and unknown time; creative work includes making the tools that make games | User context ctx-4c4a533777b8 | human |
| 2026-12-07 | Start the delivery work clock on the first purposeful issue phase; report Level 1 runtime/regression proof and Level 2 human acceptance separately | Preserves time spent planning, measures automation progress before human review, and creates an explicit review queue | User clarification in this session; issue-136d4553ff92 | human |
| 2026-12-08 | Target under one second from accepted request to validated ready DLL for no-op and every C++ edit, including arbitrary fan-out and cold/full builds; retain warm single-leaf under-10-second as an interim milestone | The active goal sets the universal sub-second end state; the accepted-request clock prevents queue and worker setup from disappearing from the result | User's active build-observability goal; issue-136d4553ff92 | human |
