# Dev-loop delivery reliability and post-build verification

Status: ACTIVE (implemented 2026-12-15; see decision log for evidence)
Applies: root dev-loop daemon, watcher, build queue, normal launch path, game DLL hot swap.
Owner: root dev-loop (`devscripts/dev-loop.py`, `devscripts/dev-loop-watch.py`, `devscripts/dev_loop/state.py`, `devscripts/dev_loop/game_build.py`, `devscripts/agent-coord.py`, `devscripts/check-dashboard-launch.py`, `src/host/host-runtime.cpp`/`host-loader.h` where needed).
Supersedes: -
Last reviewed: 2026-12-15
Related: `docs/specs/dev-loop/dev-loop.md`, `docs/specs/dev-loop/launch-feedback.md`, `docs/specs/hotreload/hotreload.md`, `docs/specs/dev-loop/agent-build-queue.md`.

## Purpose

Make the normal human dev-loop path survive builds, hot swaps, transient filesystem locks,
and concurrent agents. A successful build is not complete until the normal delivery path has
been exercised. A failed hot swap must leave or restore the last known-good generation. An
unexpected process exit must be diagnosable without relying on a human to reconstruct it from
scattered console output.

## Scope and non-ownership

This contract owns dev-loop process lifecycle, health probes, exit reporting, build request
deduplication, and automatic post-build launch verification. It does **not** own RocketGPU
physics, vehicle/gameplay behavior, or game rules; those remain governed by their existing
specifications and must not change as part of this reliability work.

## Existing owners / reuse map

- Daemon loop and control server: `devscripts/dev-loop.py` (`DevLoop.run`, `control_loop`,
  `_status_lines`, `state`, `drain_game_build_completions`).
- Watcher and exit observation: `devscripts/dev-loop-watch.py` (`probe_daemon_status`,
  `_reconcile_daemon`, `observe_managed_clients`, `observe_daemon_exits`,
  `_publish_client_exit`).
- Durable JSON state IO: `devscripts/dev_loop/state.py` (`write_json`, `read_json`).
- Game build publication and progress: `devscripts/dev_loop/game_build.py`,
  `devscripts/game_build_worker.py`.
- Build request/approval and duplicate control: `devscripts/agent-coord.py` build request
  path and `devscripts/dev-loop.py` game build queue.
- Normal launch verification: `devscripts/check-dashboard-launch.py` and its tests.
- Hot swap host state machine: `src/host/host-runtime.cpp`, `src/host/host-loader.h`.

## Evidence contract

All events are canonical structured events in the active dev-loop `events.jsonl` or the
affected process journal. Paths and IDs are mandatory where applicable.

### R-DEVLOOP-STATUS-01 — status/health survives build telemetry contention

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | dev-loop daemon status and build telemetry | dev-loop daemon; `devscripts/dev-loop.py`, `devscripts/dev_loop/state.py` | - | 2026-12-15 |

The daemon MUST NOT exit because `build/game/progress.json` or another status-only JSON file is
transiently locked, truncated, or unreadable during a build. Status reads either return the last
known data or an explicit empty/default value and record a bounded diagnostic. The daemon
exposes a constant-time authenticated `health` action for liveness probes; a health response
includes `daemon_pid`, loop heartbeat timestamp, pending control count, active build/run phase,
and last status-read error.

Numbers: status retry attempts bounded (`4`), backoff <= `250 ms` total; health response target
< `1 s` under normal host load; watcher probe timeout `2 s`.

Good events: `dev-loop.control` accepted for `health`; `dev-loop.watcher.health` with
`status=healthy`; `dev-loop.status.progress-read-failed` bounded warning with `path`, `error`,
`action=defaulted`.

Bad events: daemon nonzero exit whose traceback contains `progress.json`; `PermissionError` or
`JSONDecodeError` uncaught from `_status_lines`; healthy daemon reported `unresponsive` solely
because the full status snapshot is slow during a build.

Falsifier: a locked or malformed `progress.json` makes the daemon process terminate or makes a
build-time health probe fail when the daemon loop heartbeat is fresh.

#### State writes, output pipes, and orphaned build workers

Durable state-write failures are bounded and non-fatal: the daemon records
`dev-loop.state.persist-failed`, retains the last known snapshot, and continues
reporting. After the configured consecutive failure threshold the daemon marks
durable storage unavailable, refuses to admit new builds with an explicit
`blocked_storage` detail and request wait reason, and preserves any active build
and its worker until it reaches a terminal state. A successful later write
records `dev-loop.state.persist-recovered` and restores admission.

Build progress recording MUST NOT block on stdout or stderr delivery. Worker
output uses a bounded, non-blocking writer; a full queue drops non-critical
lines and reports the drop count while progress/completion/timing/terminal
files continue. The root driver drains the worker pipe independently of its
output callback so a stalled consumer cannot fill the pipe and stop completion
recording.

After daemon death, a `building` request is adopted only after verifying PID,
creation time, executable, checkout worker command and attempt ID. A live PID
with a missing/mismatched attempt, creation time, executable or command is not
proof of a healthy worker: preserve it, report the specific mismatch, and do not
start a duplicate build. Fresh progress and verified process state are reported
separately. Only a re-verified stale worker may be stopped.

Good events: `dev-loop.state.persist-recovered`, `dev-loop.build.orphan-adopted`,
`dev-loop.build.orphan-recovered`, `dev-loop.build.orphan-stop`,
`dev-loop.build.admission-blocked`. Bad events: daemon exits on state replace
failure, new build admitted while state persistence is unavailable, worker
completion recording stops because stdout is full/closed, matching PID adopts a
different attempt/process, or an orphaned `building` request is silently marked
`stale_no_update`.

Falsifier: a blocked stdout consumer, persistent state write failure, or killed
test daemon causes lost completion recording, duplicate worker start, or an
unreported request state.

### R-DEVLOOP-BUILD-VERIFY-01 — successful builds trigger normal launch verification

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | game DLL builds and normal mode-60 delivery | root dev-loop; `devscripts/dev-loop.py`, post-build verifier, `devscripts/check-dashboard-launch.py` | - | 2026-12-15 |

Every successful non-no-op game DLL publication MUST automatically start a bounded delivery
verification against the normal dev-loop launch path. If a live mode-60 client/server pair
exists, verification requires the same client PID to hot-swap to the published generation,
reach `game.generation.first_tick` and `game.generation.first_snapshot`, and continue emitting
gameplay/network events after activation without exiting; server generation must match. If no
live mode-60 pair exists, verification invokes the normal `build-or-launch` dashboard control
path with no physics backend environment override, requires a terminal successful launch
report, live visible client, fresh journals, published generation identity, and gameplay
events, then leaves that run in service.

Good events: `dev-loop.post-build-verification.started`, `dev-loop.post-build-verification.passed`
with `generation`, `attempt_id`, `client_pid`, `same_pid`, `activation_event`, `gameplay_events`,
`server_generation`, `report_path`; `dev-loop.launch.stage` complete/succeeded for fallback.

Bad events: build published but no verification event/report; verification passes with old
generation, changed client PID when live pair existed, missing first tick/snapshot, zero
post-activation gameplay events, nonzero verification exit, or backend override present.
Falsifier: a successful publish leaves no verification report, or a verification report claims
pass while client PID changed / generation mismatch / gameplay stopped.

### R-DEVLOOP-HOTSWAP-ROLLBACK-01 — failed DLL hot swap preserves or restores last known-good

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | client/server generation swap | host runtime; dev-loop watcher/daemon recovery | - | 2026-12-15 |

Activation of a candidate DLL MUST preserve the previous generation until the candidate proves
it can initialize and tick, or restore the last known-good generation if the candidate fails
or the process exits during `swap_begin`/`old_shutdown`/`activation`. A failed swap MUST emit a
bounded failure/rollback event identifying failed and last-good generation/DLL. Normal launch
after a failed swap uses the last-known-good DLL until a new generation passes delivery
verification; a candidate that fails must never be recorded as last-known-good.

Good events: `game.generation.rollback` / `dev-loop.hotswap.failed` / `dev-loop.hotswap.restored`
with `failed_generation`, `last_known_good_generation`, `reason`, `path`; active generation
remains/returns to the last-known-good generation; client remains alive or is relaunched with
last-known-good identity.

Bad events: process exits during swap with no rollback/restore record; candidate becomes the
active/last-known-good generation after failing first tick/snapshot; last-known-good file
missing or overwritten by failed candidate.

Falsifier: forcing candidate validation/first-tick failure or process exit during swap leaves
the next launch/client on the failed generation or leaves no last-good evidence.

### R-DEVLOOP-UNRESPONSIVE-01 — unresponsive daemon produces actionable diagnostics

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | watcher health probing and recovery | `devscripts/dev-loop-watch.py`, daemon control server | - | 2026-12-15 |

Each failed authenticated health probe records probe phase (`connect`/`send`/`receive`/`decode`),
elapsed milliseconds, timeout/error type/message, response byte count/PID mismatch, consecutive
failure count, last successful probe age, daemon PID/identity, daemon heartbeat contents, latest
state summary, relevant log tail, and the diagnostic artifact path. A diagnostic file
`.dev/last-dev-loop-unresponsive.json` and a journal event `dev-loop.watcher.unresponsive` are
written on unresponsive transitions and failure-count changes. Recovery still preserves active
run/build processes unless the verified daemon is dead or non-working under policy.

Good events: `dev-loop.watcher.health` healthy after a slow build; on failure,
`dev-loop.watcher.unresponsive` with `probe_phase`, `error`, `elapsed_ms`, `heartbeat_age_ms`,
`diagnostic_path`.

Bad events: generic `authenticated status request failed` with no phase/latency/error/heartbeat
or no diagnostic file; watcher kills an active run/build because a status snapshot was slow.

Falsifier: a failed probe produces no actionable diagnostic file/event or kills an active
healthy daemon.

### R-DEVLOOP-EXIT-REPORT-01 — every unexpected exit is self-describing

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | client and daemon/watchdog process exits | watcher and daemon; `devscripts/dev-loop-watch.py`, `devscripts/dev-loop.py` | - | 2026-12-15 |

Every unexpected client or daemon exit report MUST include: exit code/hex, exit reason if
observable (classification or correlated termination intent), process identity (role, PID,
executable, build/run/instance identity and command line where available), active generation
and DLL, last lifecycle event (plus recent events), relevant log paths, crash artifacts list,
and observation timestamp/source. Reports are retained per exit in `.dev/exit-reports/` and
mirrored to existing `last-*` files. A daemon crash writes its own exception/traceback report
before exit where Python can catch it; watcher merges that report and never downgrades it to
`cause unknown`. Daemon-initiated client termination records an intent with PID and reason
before stopping the process so a nonzero client exit is classified as terminated, not a crash.

Good events: `dev-loop.instance.exited` and `dev-loop.watcher.daemon-exited` contain all fields;
`dev-loop.exit-report` path exists; correlated daemon cleanup reports
`exit_reason=terminated_by_daemon:<reason>`, `crash_artifacts=[]` with no fabricated crash.

Bad events: `classification="nonzero process exit; cause unknown"` when a matching daemon crash
or stop intent exists; missing generation/identity/log paths; report overwritten and lost;
unrelated crash artifact attached.

Falsifier: killing/terminating a client or crashing the daemon produces a report missing any
required field or mislabels a known termination as unknown.

#### Incident evidence for unexpected exits

The watcher and daemon attach a bounded summary of the latest observed failure
to an unexpected exit. Preserve the event name, reason, fields, timestamp and
journal path even when ordinary events follow it. Mark a render failure as
recovered if a later render-recovered event is observed. Keep the exit cause
unknown when only a preceding symptom is known. A recorded stop intent takes
precedence over inferred symptoms. Limit journal reads to a fixed byte budget
and tolerate missing or malformed records without delaying shutdown.

Good evidence includes process.crash or game.frame.render-failed with its
exception message and count when present. A missing dump remains explicit.
When the crash event is missing, use a bounded matching text report under
.dev/crashes for the same PID, retaining any preceding failure separately.
The summary identifies observed evidence and does not assert an allocation
site or a causal link to an unexplained exit. A later recovery must clear the
active failure classification. The journal remains the authoritative record.

Decision 2026-12-20, context codex-auto-crash-diagnostics-20261220: retain failure
evidence at the external exit-report owner. The map editor incident had
19,572 render failures but only ordinary render events in the final five rows.
A crash-handler-only approach misses caught exceptions and forced exits.
Check that an exit report retains a preceding failure across ordinary events,
and that a subsequent recovery prevents it being reported as active.

### R-DEVLOOP-BUILD-DEDUPE-01 — no redundant builds for one source snapshot

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | build requests and queue admission | `devscripts/agent-coord.py`, `devscripts/dev-loop.py` | - | 2026-12-15 |

A source snapshot fingerprint covers the tracked/untracked source inputs relevant to the game
DLL. At most one integration/agent build request may be in flight (`proposed`, `approved`,
`queued`, `building`) for the same snapshot. A competing request for that snapshot is rejected or
coalesced to the existing request with `reason=same_snapshot_in_flight` and the existing
request ID; it must not create a second queued build. A request matching the already-published
snapshot is rejected as redundant (`reason=snapshot_already_published`, existing generation)
instead of starting a no-op build. Explicit retries are allowed only after the source snapshot
changes or an operator override is recorded.

Good events: `coord.build.duplicate` / `dev-loop.build.duplicate-rejected` with `request_id`,
`existing_request_id` or `existing_generation`, `snapshot_fingerprint`; exactly one build
attempt per snapshot.

Bad events: two build attempts started for the same source snapshot; duplicate request approved
without coalescing; no snapshot fingerprint in build request/result.

Falsifier: two concurrent agents request the same source tree at the same time and two build
attempts are queued or launched.

## Failure modes and recovery

- Locked/corrupt status JSON: daemon remains alive, defaults telemetry, records bounded warning.
- Slow full status during compile: health probe uses constant-time endpoint and reports metrics.
- Daemon unhandled exception: per-exit report + stop intents before cleanup; watchdog restores
  daemon and retains evidence.
- Client killed or stalled during hot swap: last-known-good pointer is retained; failed
  candidate is never promoted; launch/recovery pins last-known-good until verified.
- Duplicate snapshot request: coordinator returns existing request/generation and emits evidence.
- Post-build verification fails: build remains published for inspection but verification event,
  report, and task/issue block closure; no silent pass.

## Acceptance

1. Unit tests cover status/progress lock resilience, health RPC, unresponsive diagnostics,
   exit report fields and termination intent correlation, hot-swap rollback/last-good pointer,
   duplicate snapshot rejection, and post-build verification pass/fail cases.
2. A real mode-60 normal launch with `MIMITA_RL_PHYSICS_BACKEND` unset reaches gameplay,
   survives a DLL hot reload on the same client PID, and continues gameplay with server/client
   generation matching the published generation.
3. A real build completion automatically writes a passing post-build verification report.
4. Before/after evidence distinguishes source, build, runtime, and human review claims.

## Decision log

### 2026-12-15 — P0 delivery failure repair

Decision: Fix the immediate daemon crash by making status telemetry reads non-fatal and adding a
constant-time authenticated health action with actionable watcher diagnostics; record structured
exit reports with termination intents; keep separate causes distinct; dedupe build requests by
source snapshot fingerprint; require automatic normal-launch/hot-reload verification after every
successful non-no-op build; preserve last-known-good generation on failed hot swap.

Rationale/evidence: builds `game-dll-20261215T054600099068Z-412b8d` (gen1277) and
`game-dll-20261215T062118626452Z-a7c48a` both ended with daemon PID 24464/29040 exiting code 1 on
`PermissionError` in `_status_lines` reading `build/game/progress.json`; daemon `finally`
terminated live clients PID 31736 (last event `game.generation.old_shutdown`, 05:49:56Z) and PID
1892 (driving, 06:23:50Z) with no crash artifact; watcher logged 30 and 15 unresponsive probes
during builds (idle status RPC measured 190-223 ms, timeout was 1s); same-snapshot requests
`efe9e02ba1f5` and `41fdd0feddd6` competed at 06:33:50Z and build failures named
`controller-curve.cpp` shadowing, `rl-input-probe.cpp` missing RocketGPU include, and
`toSimulationControls` link undefined. Rejected alternatives: treating client exits as crashes
or adding crash dumps (they were daemon cleanup, not client faults); silently restarting daemon
without preserving active work; letting failed swap fall back silently; requiring env override
for launch verification; allowing duplicate builds and relying on no-op. Contexts
`ctx-528a284916cc`; issue `issue-4192009048e0`.

### 2026-12-15 — Implementation notes discovered during delivery verification

- `HostRuntime::startFromEnvironment` now uses the manifest `generation` as
  the loaded generation identity instead of the module-local hardcoded value
  (`1`), so a fresh normal launch reports the published generation in
  `game.hotness.summary` and server/client generation evidence agrees. The
  `host-runtime.h` fanout was 8 sources.
- A committed candidate retains a distinct-path copy of the previous DLL under
  `.dev/hotswap-rollback/`. A candidate whose first tick fails is shut down and
  the previous generation is reloaded from that copy, with
  `game.generation.rollback` and `game.generation.restored` evidence; a failed
  candidate is never written to `build/game/last-known-good.json`.
- Normal launches resolve `.dev/hotswap-failed.json` against
  `build/game/last-known-good.json` before loading `build/game/current.json`, so
  a failed candidate cannot become the next launch's DLL.
- `build-request-f24aaa210432` published game generation `1284`; the daemon's
  automatic post-build verification observed the live mode-60 pair hot-reload
  on the same client PID (`10476`) with `first_tick`, `first_snapshot`, 10
  post-activation gameplay events, and server generation `1284`.
- Regression tests live in `devscripts/quality/test_dev_loop_reliability.py`
  and extend `devscripts/quality/test_dev_loop_watch.py`.
- Final resident EXE attempt `exe-build-20261215T025511-ef402e00` published
  artifact `2026-12-15T07:55:37.809763Z`
  (`1225901e7b51092e9b2fc42e9db1c6dc088079ecc911e887cdd916867f067d33`).
  Normal mode-60 `build-or-launch` check `2026-12-15T08:01:37.611Z` passed with
  client/server generation 1284, RocketGPU selected by default on both sides,
  gameplay probe true and no failures. A missing-candidate probe emitted
  `game.generation.rollback` on both client/server with failed 999 and LKG
  1284 while both processes stayed alive and LKG remained 1284. Locked
  `progress.json` produced `dev-loop.status.progress-read-failed` and a healthy
  health response on daemon PID `21004`.
- The first build-time health timeout was caused by a single-threaded control
  accept loop blocked behind a slow full-status RPC; control connections now
  run in independent threads and `test_control_health_is_served_while_slow_status_is_running`
  proves health responds while status is delayed. Final daemon PID `1992` /
  watcher PID `1232` matched their script hash with health probe `24.2 ms` and
  watcher failures `0`.

### 2026-12-15 — Rule trace acceptance

Falsifiable check: the regression suite and pinned mode-60 run demonstrate all six rule
contracts above with no forbidden fallback or unknown-cause exit when an observable cause exists.
