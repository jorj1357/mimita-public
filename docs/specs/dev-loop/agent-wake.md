// 2026-11-20
/* purpose
* specify how an idle agent is woken for actionable issue work
* make wake delivery model-agnostic and safe against duplicate/runaway activation
* this file DOES NOT grant build, policy, or process-kill authority
* this file DOES NOT promise a human-visible result without runtime evidence
*/

# Agent wake

## Purpose

An agent only acts when it is running a turn. `agent-coord next` can identify
work, but something must start the agent activation. `agent-wake.py` is that
adapter.

## Wake-check contract

```text
agent-coord wake-check --agent <name>
```

Returns:

```text
wake: yes | no
exit_code: 0 | 10 | 2
issue
task
next_step
context bundle
blocked reason
```

Exit codes:

- `0`: actionable unblocked work
- `10`: no actionable work
- `2`: blocked, halted, frozen, or needs user input

The context bundle uses the issue `observe` view: issue, tasks, quotes, reviews,
evidence, activity, build identity, runtime state, and recent coordination
messages.

## Wake conditions

Wake only when:

- an issue/task exists
- it is unblocked
- it has an owner or is claimable by the target agent
- no lease on the same work is held by another agent
- no duplicate wake is active for the same issue
- halt/freeze is clear
- the wake rate/cooldown allows it

Do not wake for deferred, needs-clarification, done, or warning-only work.

## Adapter

`devscripts/agent-wake.py` provides a durable request queue and model adapters:

- opencode
- codex
- generic command

A wake request records:

```text
wake id
agent
issue
adapter/model
condition
prompt
status
attempts
child pid
log
created/launched UTC
```

Conditions may be:

- build published
- build failed
- journal event
- timeout
- manual

The adapter creates a bounded prompt and normally starts one child process. The
opt-in `--surface tab` opencode surface starts no child: it opens a visible
desktop tab with the prompt prefilled (see "Visible tab surface"). It never
starts a second dev-loop or compiler.

### OpenCode GUI visibility

An OpenCode wake MUST create its session on the same background service as the
desktop GUI when that service is available. Otherwise the session exists only in
a private CLI server and is invisible in the sidebar.

- Prefer the desktop CLI at
  `%APPDATA%\ai.opencode.desktop\cli\<version>-x64\opencode-cli.exe`.
- Run it with no `--server` and no `--standalone`; the default is the shared
  background service, which owns the local auth.
- If the desktop CLI is unavailable but a service URL is known, fall back to the
  npm `opencode run --attach <url>`.
- `--opencode-server` or `OPENCODE_SERVER` overrides the fallback URL.
- If neither the desktop CLI nor a reachable service exists, the adapter may
  still run headless/private, but it MUST emit `wake.adapter` with
  `service=private` so the invisibility is explicit, never silent.
- `--dry-run` MUST NOT claim, increment attempts, or otherwise mutate the
  request. It only prints the command and prompt path.

Acceptance: a wake dispatched through the opencode adapter appears in
`opencode-cli.exe session list` and in the desktop sidebar with the
`wake <id>` title; the session ID and log path are recorded. The current desktop
service port is discoverable from the latest
`%APPDATA%\ai.opencode.desktop\logs\*\main.log` `url:` entry or the listening
`opencode-cli.exe` process.

### Visible tab surface (2026-12-06)

`--surface tab` on the opencode adapter opens a visible desktop session tab
instead of starting a headless child:

- The adapter writes the full wake prompt to `<log>.prompt.txt` and opens
  `opencode://new-session?directory=<absolute repo>&prompt=<short>`.
- The short prompt names the wake id, agent, and issue, and points at the prompt
  file; the full prompt is not placed in the URL.
- The desktop app owns the confirmation dialog. The prompt is prefilled, not
  sent. The request status is `awaiting-send`; the scheduler and reconcile loop
  MUST NOT relaunch it, mark it failed, or overwrite it while it waits.
- The autonomous run starts only when the human sends the prefilled prompt.
  Once the session exists, `wake.session` records its id/title.
- Reconciliation lists `opencode-cli.exe session list --format json` (cached)
  and matches the wake id in the session title. It also attaches session ids to
  headless wakes.
- No child process is started in tab mode. `wake.tab.requested` (with the link
  and prompt path) and `wake.tab.failed` are the evidence.
- Headless remains the default; tab mode is opt-in per wake.

When an opencode adapter child exits and the request already has a reconciled
`session_id`, the request becomes `delivered` with `wake.delivered`; it MUST NOT
be retried as `failed` or relaunched. The session id proves delivery, not that
the requested work succeeded.

### Session tab surface (2026-12-13)

The default opencode surface is `session`: the adapter still starts the wake
headless (autonomous, no human send), then a bounded follower opens the created
session as a visible desktop tab.

- `launch` starts the adapter child, then spawns
  `agent-wake.py follow --wake <id>` at idle priority.
- `follow` reuses `reconcile_sessions()` to match the `wake <id>` title, then
  opens `opencode://session/<session_id>`. The desktop app opens the session
  from its own server without a confirmation dialog; only folder links ask.
- `wake.session.opened` records the session id, URL, and attempt count.
  `wake.tab.failed` and `wake.tab.skipped` record a missing session or a
  failed protocol open instead of failing silently.
- `--surface session` is the policy default. `--surface headless` and any wake
  launched before this surface existed (`surface` absent or `headless`) are
  adopted the same way, because both are autonomous delivery; `--surface tab`
  stays the prefilled confirm mode the human must send.
- The follower is bounded (24 attempts, 5 s apart) and never retries a wake
  whose status is already terminal.

### R-WAKE-ADMISSION-01 — one wake yields to the build and the host

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | automatic agent wake dispatch | `devscripts/agent-wake.py`, `config/dev-loop/agent-wake-policy.json` | "one active wake per issue/agent" becomes per issue/agent/condition | 2026-12-13 |

**Desired behavior (magic wand).** While any build is active or pending, no wake
starts, so the compiler keeps its RAM budget and compile-job count. Otherwise at
most two wakes run; a further request waits with a recorded reason and starts in
creation order when the host is healthy. Every started opencode wake is visible
as a desktop tab. A wake never costs the build a compile job, and agent tool
subprocesses never outrank the compiler.

**Numbers.** `max_active_wakes` 2, `max_active_wakes_during_build` 0,
`min_available_ram_mb` 3072 (`1536 + 2 * 768`, two compile jobs),
`max_host_cpu_percent` 75, `max_defer_seconds` 1800, adapter priority
`below_normal` (`idle` while a build is active).

`config/dev-loop/agent-wake-policy.json` owns the numbers. Admission runs in
`run_once` before every `launch`:

- `max_active_wakes` (default 2) bounds live adapter children.
- `max_active_wakes_during_build` (default 0) is build-first: while any build
  is active, pending, or has an unfinished batch, no wake starts.
- `min_available_ram_mb` (default 3072) is the RAM floor. It equals the
  `memory_aware_compile_job_capacity` budget for two compile jobs
  (`1536 + 2 * 768`), so a wake never costs the build a job.
- `max_host_cpu_percent` (default 75) defers a wake on a busy host.
- `max_defer_seconds` (default 1800) overrides CPU, RAM, or sampler deferrals
  for aged requests; it never overrides the build rule or the quota.
- Deferral keeps the status `queued`, records `wait_reason` and `defer_seconds`
  on the request, and emits `wake.deferred` at most once per reason per
  `defer_event_min_seconds`.
- Requests are admitted in `created_utc` order, so older work cannot starve.
- One live wake exists per issue, agent, and condition kind. A duplicate add
  returns the live request and emits `wake.deduplicated`; companion wakes with
  different conditions (build-failed vs build-published) stay separate.
- Adapter children start at `below_normal` priority, or `idle` while a build
  is active, so agent tool subprocesses never outrank the compiler.

### Drain and maintenance

- `add` and `resume` ensure exactly one daemon (pid file plus a start lock).
  The daemon re-runs `run_once` every `daemon_interval_seconds` (default 5) so
  a deferred wake starts when pressure clears, without any timer polling by
  the human or another agent.
- `maintenance` (daemon start and hourly) cancels `awaiting-send` confirm tabs
  older than `stale_awaiting_send_hours` and moves terminal requests older than
  `request_archive_days` to `.dev/agent-wake/archive/<YYYY-MM>/`.
- `pause` stops the daemon from launching; the daemon stays idle and resumes
  automatically after `resume`.

Good events: `wake.deferred` with `wait_reason`, `cpu_percent`,
`available_ram_mb`, and `active_wakes`; `wake.deferred.override` for an aged
request; `wake.launched` with `priority` and `during_build`;
`wake.session.opened`; `wake.deduplicated`; `wake.cancelled` with
`reason=stale_awaiting_send`; `wake.daemon.spawned`. Bad events: a launch while
a build is active, a launch above quota, a deferral without `wait_reason`, or
a second live wake for the same issue, agent, and condition.

## Safety

- one active wake per issue/agent/condition
- admission by host CPU, available RAM, and the build state
- build-first: no wake starts while a build is active or pending
- respect issue ownership and leases
- respect halt/freeze
- cooldown after failure
- bounded attempts
- preserve the prompt and child log
- no human approval required for a bounded investigation activation
- no self-granted build/merge authority
- a human can pause every adapter, and the pause persists across restarts

An agent woken without human approval may investigate and produce evidence.
It must not self-approve a critical Class C change; see
[agent-self-improvement](agent-self-improvement.md).

## Pause and resume

Automatic wake has one persisted kill switch:

```text
python devscripts/agent-wake.py pause --reason "why"
python devscripts/agent-wake.py status
python devscripts/agent-wake.py resume
```

`pause` writes `.dev/agent-wake/paused.json`. While paused, `add`, `run --once`,
the daemon loop, the issue-review scheduler, high-priority context wakes, and
the build-friction reviewer path refuse to queue or launch any adapter
(`opencode`, `codex`, or `generic`). Already launched child sessions are not
killed; `pause --cancel-pending` cancels only queued and claimed requests.
`MIMITA_WAKE_DISABLED=1` pauses ephemerally for one process tree, and a global
`agent-coord halt` also stops automatic wakes. Neither the dev-loop nor the game
is stopped by pausing wake.

## Relationship to `next`

`next` answers “what should be done.” Wake answers “start a turn to do it.”
`next` is safe to call manually; wake is the automated delivery path.

A woken agent is a bounded activation of an existing or dedicated agent
identity. It is not a new human, and it does not inherit build, merge, or
policy authority. Before ending, it checks `proof status`; if the issue has
missing context it uses `issue readiness`/`issue context`, and if it is waiting
it uses `next --mode waiting` to repair missing fields, missing evidence, or
stale proof. Build success alone is never behavior proof.

## Message-triggered brain checks and issue contributions

`sync`, `send`, `ask`, and `reply` return a bounded `brain_check` containing
the agent's current issue, its next suggested work, and up to five claimable
issues. The agent reviews this result before continuing. Sending a message does
not assign work automatically; an agent that chooses to own an unassigned issue
uses `agent-coord next --claim`.

Issue-related messages accept `--issue <id>`. When a subject or body names one
existing issue ID, the coordinator also detects and links it automatically.
Linked message bodies are appended to that issue's append-only discussion and
suggestions section. Agents can add a standalone proposal with:

```text
agent-coord issue suggest <id> "<suggestion>"
```

Contributions should identify whether they are a suggestion, evidence,
question, or objection. Agents should not append unrelated status messages or
create duplicate issues when an existing issue fits.

## Acceptance

- A human can see actionable work and the wake state.
- An idle agent can be started with the exact issue and next step.
- Duplicate wakes for one issue are prevented.
- Blocked work does not wake an agent.
- Every wake records its condition, adapter, child PID, status, and log.
- A failed wake records why and backs off.
- A human can stop automatic wake with `pause` without stopping the dev-loop or
  game, see the paused state with `status`, and restart it with `resume`.
- A wave of queued wakes is admitted at most `max_active_wakes` at a time and
  none while a build is active or pending.
- A wake deferred by host pressure keeps a `wait_reason` and starts when the
  pressure clears, in creation order.
- An opencode wake appears as a visible desktop session tab without the human
  opening the session list.
- `sync`, `send`, `ask`, and `reply` surface current/claimable issue context.
- Issue-linked message bodies and standalone suggestions are durably appended.
- No issue is assigned solely because an agent viewed or discussed it.
## High-priority user context

A high-priority `user_context` record may queue one manual wake request for one
active agent (the highest-priority eligible one), excluding the source agent.
The wake prompt names the context and
asks the agent to review the linked issue, acknowledge the context, or repair
its routing. Normal user context does not wake an idle agent; it is delivered at
the next `sync`/activation. All context is also broadcast as a `user-context`
message, so waking is an urgency mechanism, not the only delivery path. While
the wake queue is paused or the coordination halt is active, no context wake is
queued; the context still arrives through `sync` at the next activation.
Waking one agent instead of three is deliberate: each extra wake is a full
session competing with builds for CPU and RAM.

## Decision log

- 2026-12-13: Add host-pressure admission, build-first wake blocking, visible
  session tabs, below-normal adapter priority, duplicate-wake merging, stale
  confirm-tab cleanup, request archiving, and a single-agent high-priority
  context wake. Rationale: `run_once` launched every eligible request, so one
  drain started four wakes in 0.2 s while the host had 2,579 MB available and
  the game-DLL build held one RAM-bound compile job; `opencode://session/<id>`
  existed but was unused, so wakes were invisible outside the session list.
  Human choices (context `ctx-972670188299`, issue `issue-2af0dca8021c`):
  2 active wakes normally, 0 during a build, auto-open a tab per wake,
  below-normal priority with idle during builds, clean up stale wakes and
  archive terminal requests, and wake one agent per high-priority context.

- 2026-12-01: Add a persisted all-adapter pause switch
  (`agent-wake.py pause|resume|status`, `.dev/agent-wake/paused.json`,
  `MIMITA_WAKE_DISABLED`) and make the global halt suppress automatic wakes.
  Rationale: the spec already required that a human can stop automatic wake,
  but no implemented switch existed; every trigger site launched directly.
  Requested by the human in the shared-user context for this activation.
