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

## Safety

- one active wake per issue/agent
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
- `sync`, `send`, `ask`, and `reply` surface current/claimable issue context.
- Issue-linked message bodies and standalone suggestions are durably appended.
- No issue is assigned solely because an agent viewed or discussed it.
## High-priority user context

A high-priority `user_context` record may queue one manual wake request for each
active agent, excluding the source agent. The wake prompt names the context and
asks the agent to review the linked issue, acknowledge the context, or repair
its routing. Normal user context does not wake an idle agent; it is delivered at
the next `sync`/activation. All context is also broadcast as a `user-context`
message, so waking is an urgency mechanism, not the only delivery path. While
the wake queue is paused or the coordination halt is active, no context wake is
queued; the context still arrives through `sync` at the next activation.

## Decision log

- 2026-12-01: Add a persisted all-adapter pause switch
  (`agent-wake.py pause|resume|status`, `.dev/agent-wake/paused.json`,
  `MIMITA_WAKE_DISABLED`) and make the global halt suppress automatic wakes.
  Rationale: the spec already required that a human can stop automatic wake,
  but no implemented switch existed; every trigger site launched directly.
  Requested by the human in the shared-user context for this activation.
