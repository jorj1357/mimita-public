// 2026-11-20
/* purpose
* specify the shared build queue, rotating build owner, per-agent/cohort DLL pointers,
* and preview overlays for concurrent MiMITA agents
* make integration the shared truth and preview an optional isolated build
* this file DOES NOT grant compiler authority to agents
* this file DOES NOT change the one-EXE/one-game-DLL Cutover-1 contract
*/

# Agent build queue and per-agent DLLs

## Authority and scope

The root dev-loop remains the only build authority. Agents submit requests,
review/approve them, and pin published artifacts. Agents never run a compiler,
`build.py`, a module worker, or a second loop.

This specification covers:

- build requests
- rotating build-owner role
- resource-aware queueing
- integration and preview builds
- immutable per-agent/cohort DLL pointers
- preview overlay source views
- host-ABI/EXE boundary

It does not cover gameplay behavior, map content, or the hot-layer architecture.

## Build request

A build request is a durable record in the coordination brain:

```text
build_request_id
agent
cohort (optional)
issue_id
kind: integration | preview
priority: high | normal | low
base_generation (preview only)
requested_paths
overlay_paths (preview only)
purpose
dependencies
resource_estimate
status
build_attempt_id
generation
dll_path
dll_sha256
snapshot_path
wait_reason
created_utc
updated_utc
```

Statuses:

- `proposed`
- `approved`
- `queued`
- `building`
- `published`
- `failed`
- `rejected`
- `superseded`
- `excluded` (host ABI/EXE change; shared build required)

### Integration request

An integration build snapshots the current saved project source and links one
complete game DLL. It is the shared truth.

- Default request kind.
- Multiple integration requests coalesce.
- All agents may test the published integration generation.
- Proof for issue closure requires an integration generation.
- **Snapshot/live coherence is fail-closed (2026-12-04).** The worker compares
  the live compiler inputs to the manifest/snapshot during
  `coherence_validation`. If any live source differs, it fails with
  `source_changed_during_build` naming the path and both SHA-256 prefixes and
  does not publish. A generation may never silently omit a save made after its
  snapshot. This is `issue-df4cf4a36f14`.

### R-BUILD-TRAIN-01 — N agents, one integration build

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | shared-checkout integration builds | root dev-loop scheduler + coordination brain | `R-COORD-BUILD-WINDOW-01` (write-blocking window) | 2026-12-10 |

**Desired behavior (magic wand).** Any number of agents edit the shared
checkout concurrently. Each joins one **train** with the paths it intends to
land. When every joined agent is ready and no edit conflict remains, the train
**seals** an immutable path/hash manifest and the root dev-loop builds exactly
one generation from that manifest. Editors keep editing while the build runs;
their edits go into the **next** train. No agent waits for the build slot to
edit, and no agent's integration build can omit another joined agent's edit. A
failed train returns one error and postmortem to every participant; the sealed
manifest is retained so the same inputs can be retried or the fixes can go into
the next train.

**Train record.**

```text
train_id
issue_id / purpose
participants[]            # agent, joined_utc, ready_utc, paths[]
changed_paths[]           # path, before_hash, after_hash, target, owner_intent
conflicts[]               # conflict_id, path, agents[], state, resolution
state                     # open | joined | ready | sealed | building | published | failed | closed
sealed_manifest           # path hashes + net delta + source revision
build_request_id          # one per train
generation / dll_sha256
created_utc / sealed_utc / terminal_utc
```

**Lifecycle and seal.**

1. `train open` creates the train for an issue/purpose.
2. Each agent `train join --paths ...` records intent. A path may be joined by
   more than one agent; that creates a conflict record, not a hard lock.
3. `train ready` means that agent has finished editing the joined paths for this
   train and will not touch them until it joins the next train.
4. Seal requires: every joined agent ready; every conflict resolved (see
   [`edit-conflicts-and-history.md`](edit-conflicts-and-history.md)); no
   `halt`/`freeze`; and a valid manifest.
5. Seal captures the path hashes and the net source delta. The build consumes
   **only** that sealed manifest.
6. A quiet window (config, default 60 s with no joined-agent edit) may seal once
   all joined agents are ready, so a disappeared agent cannot deadlock the
   train; the reaped participant and reason are recorded.
7. One train may be sealed and queued while another is building. It starts
   after the active build reaches a terminal state; editors never wait to edit.

**Edits during a build.** Editing, saving, and testing are allowed while a train
builds. The train is immutable; edits after the seal do not enter it and go into
the next train. Snapshot/live coherence compares the build to the sealed
snapshot, not to the current live tree.

**Integration vs preview.** Integration uses a train. `agent-build` remains for
preview overlays and explicitly pinned work; it is not an integration path and
cannot close an issue. A preview that should land joins the next train.

**Failure.** A failed train never publishes partial objects or a partial
generation. It records the first error, failed phase/TU, postmortem, and the
sealed manifest, then notifies every participant. The train may be retried with
the same manifest after a cache/toolchain fix, or closed and replaced by the
next train that includes the fixes.

**Events.**

Good: `train.opened`, `train.joined`, `train.ready`, `train.sealed`,
`train.build.started`, `train.build.published`, `train.build.failed`,
`train.next.sealed`, `train.participant.reaped`.
Bad: `train.conflict` (unresolved overlap), `train.seal.deadlock`,
`train.snapshot.mismatch`, `train.edit.lost` (a joined edit is absent from the
sealed manifest), `train.build.partial` (a participant's path was not built).

**Numbers and acceptance.**

- Exactly **one** integration build per sealed train, regardless of how many
  agents joined (target: N agents → 1 build).
- Zero per-agent integration build requests; `agent-build` integration is
  superseded by trains.
- Zero edits silently omitted from a sealed manifest; every participant path is
  present with its hash or the seal fails.
- Edits are accepted during a build; the next train picks them up.
- Seal-to-build-start ≤ 5 s when the host is idle and no build is active.
- A failed train notifies all participants with the same error/postmortem.
- Train state and participants are visible on `agent-coord board`.

**Open decisions.** Quiet-window length; participant reaping rules after
heartbeat/lease expiry; whether a retry may reuse a sealed manifest after a
cache-only fix; whether one train may carry preview overlays.

Numbers: exactly one integration build per sealed train; seal-to-build-start
≤ 5 s when idle; one quiet-window config default of 60 s; zero omitted joined
paths.

Good events: `train.opened`, `train.joined`, `train.ready`, `train.sealed`,
`train.build.started`, `train.build.published`, `train.next.sealed`.
Bad events: `train.conflict`, `train.seal.deadlock`, `train.snapshot.mismatch`,
`train.edit.lost`, `train.build.partial`.
Falsifier: two joined agents' edits are not both present in the built manifest,
or an editor must wait for the build slot to save, or more than one integration
build runs for one train.
Pending: `issue-141261659b8e` (train protocol implementation and proof).

### Preview request

A preview build starts from a base integration generation and overlays only the
requesting agent/cohort files.

- Optional; lower priority than integration.
- Used for isolated debugging, A/B comparison, and keeping an agent productive
  while integration is broken.
- Preview proof cannot close an issue.
- Promotion to integration is a separate integration request.

## Build approval policy (2026-11-27)

Approval is policy-driven; no human approval is required. The requester runs
`agent-coord.py build request --auto`; the brain evaluates the request and
records the decision and evidence in `build_approvals`.

- Active peers are agents with `status='active'` and a heartbeat
  (`last_seen_utc` / `activity.updated_utc`) within **5 minutes**, excluding the
  requester.
- An idle peer (no unexpired edit lease, no live registered runtime, not in a
  building/editing/testing phase) does not block.
- A working peer or a lease on a requested path produces `ask`: the requester
  messages the peers. One non-requester approval or the build owner approves.
  After two asks with no response, record both asks and `no_response`, then
  approve as `auto:no_response`. Do not sleep or poll between asks.
- Another request in `approved`, `queued`, or `building` produces `wait`
  (`build_in_progress`). Amend the active request; do not open a duplicate.
  An active request whose `updated_utc` is older than the stale window
  (default 30 minutes) is proven abandoned by the coordination tools and is
  superseded by the next auto-approval with a `coord.build.superseded` event;
  the reaping request, age, and reason are recorded in the evidence.
- CPU above 90%, less than **2048 MB** available RAM, or active paging does
  not reject or discard
  an approved request. The root dev-loop accepts it as durable `queued` work,
  samples host CPU and available RAM asynchronously, and starts it automatically
  after two consecutive samples at or below 90% CPU, at or above **2048 MB**
  available RAM, and no pagefile/paging pressure. Unknown readings fail closed
  and remain queued. The loop must
  rehydrate durable queued requests after restart. Halt/freeze, another active
  build, EXE/cold build conflicts, and preview validation remain dispatch gates.
  The request becomes `building` only when the worker is actually launched.
- A resource wait is bounded so the queue cannot starve indefinitely while the
  host stays busy. After `MIMITA_BUILD_RESOURCE_WAIT_BUDGET_SECONDS` (default
  60 s), if a concrete sample is available, paging pressure is absent, and at
  least `MIMITA_BUILD_DEGRADED_MIN_RAM_MB` (default 512 MB) is free, the daemon
  admits one degraded compile job. It records
  `dev-loop.build.resource-wait-expired` with the sampled values, waited time,
  and `admission=single_job_degraded`; the worker's memory-aware minimum of one
  compile job remains authoritative. Before the budget expires, pressure still
  queues explicitly. Missing readings and paging pressure keep failing closed.
- `halt` or `freeze` produces `reject`.
- No active peers produces `auto:no_peers`; active-but-idle peers produces
  `auto:peers_idle`.

Every approval and rejection is an append-only `build_approvals` row with the
actor (`auto:*`, `peer:<agent>`, `owner:<agent>`, `human`), reason, and evidence.
The requester never approves its own request.

## Rotating build owner

The owner remains a tie-breaker, auditor, and resource monitor; it is not a gate.

- Rotation occurs after publish/failure or a configured short interval.
- The role is visible on `agent-coord board`.
- The role does not grant compiler authority or permission to edit another
  agent's files.
- The owner records/objects to approvals, rejections, coalescing, waits, and
  resource decisions.
- A requester that is also the owner still needs a different agent to approve a
  peer-active request; the alone case is `auto:*` and does not need the owner.

### Owner/agent/user consultation

Escalate to a short agent thread or the user when:

- a shared header or host ABI is touched;
- two overlays disagree;
- the host is under heavy external load;
- the runtime cap is reached;
- a preview would delay integration;
- an irreversible or critical class change is proposed;
- a previous build attempt failed with an unresolved cause.

The escalation records: attempts, options, recommendation, missing input, and
why the owner cannot proceed safely.

## Resource-aware concurrency

Active game-DLL builds are bounded by measured resources:

```text
active_builds = clamp(
  (available_memory - reserve) / measured_build_rss,
  min=1,
  max=physical_cores / minimum_compile_jobs
)
```

Rules:

- Queue length may be unbounded; active concurrency is bounded.
- Reserve memory and CPU for the OS, active test runtimes, and the editor.
- Integration has priority over preview.
- Start with one active game-DLL build. Permit a second only after measurement
  shows tests and builds remain responsive.
- A second build must use reduced jobs or an isolated resource budget.
- No build starts while a halt/freeze forbids agent work unless the request is
  explicitly human-authorized.
- Record `wait_reason`, queue age, and resource snapshot.
- Resource-pressure waiting is automatic: the dev-loop keeps the request in its
  durable queue and retries dispatch on its normal event loop. It does not
  require another approval or a second user command after pressure falls.
- Good events: `coord.build.updated(status=queued, wait_reason=resource_pressure)`
  while blocked, then `coord.build.updated(status=building)` only after healthy
  resource admission and worker launch. Bad events: worker launch while CPU is
  above 90%, available RAM is below 2048 MB, paging pressure is active, resource
  data is unknown, or a second build is active.
- Agent wakes are a competing host workload and obey the same budget: no wake
  starts while a build is active or pending, and no more than
  `max_active_wakes` are live otherwise. The wake policy keeps available RAM at
  the two-compile-job floor, so a queued wake never costs the build a job
  (`agent-wake.md`, "Host admission and build protection").

## Decision log

- 2026-12-05: An approved request submitted to the root dev-loop is durable
  queued work during resource pressure and auto-dispatches after two healthy
  samples. Rationale: avoid losing intent or requiring repeated manual requests
  while preserving the existing resource caps. Context: `ctx-4a795e57728d`,
  issue `issue-9e89c73e5209`.

## Immutable DLL pointers

Each successful build publishes an immutable generation and atomic pointers:

```text
build/game/generation-N/game-gN.dll
build/game/agents/<agent>/current.json
build/game/cohorts/<cohort>/current.json
```

Pointer fields:

```text
generation
dll_path
dll_sha256
snapshot_revision
snapshot_path
base_generation
build_request_id
issue_id
created_utc
```

Rules:

- Pointer writes are atomic.
- Pointers reference one immutable DLL.
- Subagents inherit the cohort pointer unless they explicitly request a preview.
- A runtime or proof pin keeps its generation/pointer alive.
- Older unreferenced pointers/generations are pruned only after active runtime,
  proof, and retention checks.

Runtime selection:

```text
agent-runtime start --runtime <id> --agent <agent> --game-generation N
agent-runtime start --runtime <id> --agent <agent> --dll <path>
```

The runtime verifies the DLL hash and records the generation in `run.json`.

## Preview overlay source view

A preview build source view is:

```text
base integration snapshot
  + overlay files from the requesting agent/cohort
```

Implementation requirements:

- Base source is immutable; prefer content-addressed blobs or hardlinks.
- Only overlay files are copied/refreshed.
- Build manifest is computed from the preview tree.
- Compile changed TUs and affected dependents; link the complete DLL.
- The preview must not silently include another agent's current unrequested
  changes.
- A shared-header overlay requires dependent recompilation and a coordination
  decision.
- If the base generation is missing or invalid, the preview fails before
  compilation with a concrete reason.

## Host ABI and EXE boundary

A per-agent game DLL cannot carry:

- host ABI changes;
- EXE-owned source changes;
- packet/wire schema changes that alter the host contract;
- production/deployment changes.

These requests must be `excluded` from the per-agent DLL path and resolved by a
shared EXE/cold build with a coordinated pause.

## Waiting policy

Waiting is the enemy. The target is to reduce avoidable waits toward zero, not
to hide them.

Track at minimum:

- request-to-approval latency
- queue age
- approval-to-build-start latency
- compile, link, and publish duration
- publish-to-first-runtime-event latency
- runtime startup and readiness
- proof verification latency
- time an agent is idle solely because another build/test is running

Every wait record must name the blocker and the removal option:

```text
slot_busy -> coalesce, prioritize, or add measured capacity
memory -> reduce jobs, prune, or wait for the user's heavy app
shared_header_conflict -> split, serialize, or decision
runtime_cap -> stop idle runtimes or queue a bounded test
link -> split/incremental link or accept the measured floor
compile -> header split, smaller TU, or cache improvement
```

Any avoidable wait or wait above the measured budget creates a
`build-friction` issue. Repeated waits must propose a concrete engineering
change and a metric target.

Waiting is a tracked defect, not an invisible delay.

Every request records:

- queue entry time
- preferred start time
- wait reason
- resource snapshot
- build slot time
- compile/link duration
- post-publish latency

If a wait exceeds its budget or is avoidable, the system creates a
`build-friction` issue with evidence.

Agents should use wait time to test the previous generation, review a decision,
or work on a disjoint task. They should not idle solely because a build is
running.

## Evidence and observability

Every request and generation records:

- agent, cohort, issue, purpose
- snapshot revision/path
- changed paths and build cause
- cache hits/misses
- compile/link/publish timings
- wait reasons
- DLL hash/generation
- pointer publication
- runtime/proof links

The dev-loop journal remains the terminal build record. Coordination records the
request, owner decision, queue, and pointer state.

## Acceptance

- Two agents can request disjoint integration work; requests coalesce safely.
- A preview contains only its base plus requested overlay files.
- Preview proof cannot close an issue.
- Integration proof can close an issue.
- The build owner records every approval, rejection, wait, and resource reason.
- Per-agent/cohort pointers are atomic and immutable.
- A pinned runtime loads exactly the recorded DLL/generation.
- Host ABI/EXE requests are excluded from per-agent DLL-only builds.
- Resource-aware concurrency does not starve live tests.
- Avoidable/over-budget waits create build-friction issues.
- No agent invokes a compiler, `build.py`, or a second dev-loop.

## Open review questions

- Should a build owner be allowed to auto-approve its own low-risk request, or
  must a second agent approve it?
- What is the default wait budget before auto-creating a build-friction issue?
- Should preview requests be allowed while an integration build is queued, or
  only when the integration queue is empty?
- Should cohort pointers be created automatically at cohort creation, or only
  on first successful cohort build?
- What exact memory reserve should be kept for active tests and the editor?
## Revision gate and retry latch

### R-BUILD-DISPATCH-01

An explicit agent-build submission must persist an approved request as queued
before acknowledging it. The root daemon reconciles queued requests on startup
and during its normal loop, even if a control notification is lost. It must
deduplicate requests already pending or building and retain the existing
single-worker, approval, revision and resource admission gates. Failed or
rejected requests must not be retried by reconciliation.

Distinct explicitly submitted revisions remain in the durable queue in
submission order until the build slot is free. Requests for the same revision
can share a build. The lower-level worker queue may still supersede pending
automatic revisions.

Emit dispatch evidence with the request ID and distinguish queued, resource
waiting, building and terminal states. A disconnected control endpoint must
leave the durable request visible for recovery. A daemon that is stopped cannot
build until the normal dev-loop service is running.

Proof requires queueing with the notification absent, reconciling once,
reconciling again without duplication, and observing a real build attempt or an
explicit resource wait. A completed request must never be redispatched.

A dispatched request MUST persist the actual `build_attempt_id` as soon as the
worker is admitted, before completion. Every attached request (including
requests that join an active revision later) receives that attempt ID and the
terminal `published`/`failed` result. Coordination update failures must not
silently discard terminal state.

After daemon death or restart, a durable `building` request is reconciled
explicitly. A live worker is adopted only when process identity is verified by
PID, process creation time, executable, checkout worker command, attempt ID and
matching attempt progress; fresh progress is shown separately from verified
process identity. An unverified or ambiguous process is preserved and reported,
never stopped or duplicated. A verified stale worker may be stopped only after
re-verification and records the termination result. A dead worker with a durable
terminal result finalizes the request from that attempt; a dead worker without
a terminal result fails the request with its actual attempt ID and reason. A
`building` request must never be silently superseded as `stale_no_update`.

Queued requests waiting for another revision or an adopted orphan record a
specific wait reason. Persistent daemon state-write failure blocks new build
admission and is reported while preserving any active build; admission resumes
after a successful durable write.

Proof also requires: two distinct agent identities requesting the same revision
coalesce to one request/attempt with no duplicate worker; losing notification
recovers once; a controlled test daemon killed mid-build adopts or finalizes the
verified worker without duplication; process identity mismatch never stops the
process.

Decision log 2026-12-20, editor-build-queue. Control receipt previously
acknowledged an in-memory queue before execution. Persist explicit submissions
and reconcile the existing coordination queue to recover lost notifications.

Queued integration requests are coalesced by source revision. A new revision
supersedes older pending requests; the active build is never duplicated. After
completion, at most one follow-up build runs for the newest revision.

A failed revision is latched until the source changes or an explicit retry is
requested. Compile failures never auto-retry. Transient disk, permission, or
publication failures may retry once after the resource condition clears. The
queue records superseded request IDs and the failed signature so no agent has
to infer whether a retry is pending.
- 2026-12-10 — Integration builds are **build trains**, not per-agent builds.
  All joined agents edit freely, mark ready, and one sealed manifest is built
  once; edits during the build go to the next train. Rationale: seven
  phase-1 attempts were spent on stale ledgers, unqualified types from
  concurrent edits, a 653 s slot wait, and a link cache fault; the successful
  clean build was 58 s. Per-agent integration requests let one agent's snapshot
  omit another's edit and make agents wait behind each other. Context:
  user decision 2026-12-10 (build train discussion), `issue-5534074d9309`;
  conflict protocol in `edit-conflicts-and-history.md`.



Decision log 2026-12-20, issue-2791810bc8df, context ctx-871d244ed309:
generation 1417's request stayed `building` without an attempt ID after the
daemon died, while all 1006 existing requests had empty attempt IDs. Bind
actual attempt IDs, recover/report building requests with verified process
identity, and never silently stale-supersede an active build.
