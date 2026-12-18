// 2026-11-20
/* purpose
* define launch-stage timing, failure taxonomy, diagnostic reports, and the one-button launch contract
* make every failed launch investigatable by an AI without asking the human for logs
* this file DOES NOT grant process-kill, firewall, build, or deployment authority
* this file DOES NOT replace the dev-loop or scenario validation specs
*/

# Launch feedback and diagnosis

## Successful-launch contract

A launch is successful only when:

- the exact artifact and build identity are validated;
- the server and client use the same build identity;
- the server is ready/reused;
- the client is created;
- the client connects;
- the map loads;
- the mode starts;
- the first frame renders;
- required runtime events are present.

A live process alone is not a successful launch.

A launch is not ready unless `room_code_ready_utc`, `client_spawned_utc`, and
`mode_started_utc` are present. `client_spawned_utc` means the server marked the
player Active and the client applied the authoritative spawn, not merely that a
socket connected. If the room-code file is empty, the client retries it for a
bounded window and the launch reports `room_code_timeout` instead of showing an
empty room code. Runtime invariants
([`invariants.md`](invariants.md)) are evaluated on the same run; a red critical
invariant blocks "ready".

## Launch timeline

Persist one record per launch:

```text
launch_id, request_id, press_utc,
accepted_utc, artifact_selected_utc, artifact_validated_utc,
server_reused_or_started_utc, server_logger_ready_utc,
server_gameplay_ready_utc, room_code_ready_utc,
client_spawned_utc, client_logger_ready_utc, client_connected_utc,
map_loaded_utc, mode_started_utc, first_frame_utc,
runtime_ready_utc, complete_utc,
result, failure_code, failure_stage, failure_detail,
build_id, generation, dll_sha256, server_pid, client_pids,
server_journal, client_journals
```

Each stage records monotonic elapsed, UTC time, result, reason, and identity.

Report directory:

```text
.dev/launch-reports/<launch-id>/
  launch.json
  stages.jsonl
  report.md
  probes.json
  server-tail.jsonl
  client-tail.jsonl
  processes.json
  build-identity.json
```

## Failure taxonomy

Every failure has one code:

```text
no_artifact
artifact_invalid
artifact_stale
stable_launch_path_failed
launch_config_invalid
firewall_blocked
server_spawn_failed
server_logger_timeout
server_gameplay_timeout
room_code_timeout
client_spawn_failed
client_logger_timeout
client_connect_timeout
map_load_timeout
mode_start_timeout
identity_mismatch
server_exit
client_exit
render_init_failed
first_frame_timeout
crash
stale_lock
resource_exhausted
timeout
unknown
launch_exception
```

Reports include the first failed stage, exact reason, and next safe probes.
An uncaught exception during launch is finalized as `launch_exception`, with
its exception type/message, last completed stage, terminal failed report, and
the normal automatic issue link. It must never leave that attempt looking
`running` after control has returned with failure.

## One-button launch

### R-LAUNCH-GENERATION-EVIDENCE-01 - Report the selected generation

The published DLL and the normal-launch selection can differ after a failed
hot swap. Resolve the selection through `hotswap.resolve_launch_generation`.
Report both identities and the rollback reason. A launch using the fallback
can pass the launch checks only when both processes prove the selected DLL.
The latest published candidate remains unverified until it passes its own
delivery verification. Missing selection or mismatched runtime evidence fails.

Good evidence includes a fresh connected pair, matching selected generation,
and the fallback reason when applicable. Bad evidence includes claiming the
failed candidate loaded or silently accepting an arbitrary older DLL.

Decision log 2026-12-17 — Separate stable launch success from candidate
delivery verification. The 1355 rollback exposed a check that compared the
runtime against the published pointer despite an explicit 1354 fallback.
Context issue-601b415c9ecc.

When a build is pending, launch the last known good artifact immediately and
show that newer source/build is pending. Do not silently wait for a build.

If no valid artifact exists, show that result and start the explicit build path.
Build, launch, and test stages remain separate.

### R-LAUNCH-STABLE-STAGE-01 - Keep stable launch staging byte-identical

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | Immutable published artifact to stable launch path | dev-loop; `devscripts/dev-loop.py` and `devscripts/dev_loop/launch_report.py` | - | 2026-12-12 |

The launch pipeline first stages the selected published executable and runtime
DLLs under `.dev`, then activates the stable path used by the existing firewall
policy. It must not change the selected artifact or weaken that policy. Create
hardlinks where Windows permits them. If creating a hardlink fails with Windows
`ERROR_ACCESS_DENIED` (error 5), copy only the affected file into the private
stage directory and verify byte equality before activation. Other errors remain
failures. The staged executable must pass the existing executable identity
check and match the selected artifact SHA-256. The runtime DLLs must remain
byte-identical to the same published artifact.

**Evidence contract**

- Good: `dev-loop.launch.stage` reports `stable_launch_stage/succeeded`, the
  selected artifact identity, `staging_strategy` (`hardlink` or
  `verified_copy_fallback`), and the staged executable SHA-256. A copy fallback
  reports its file names and total copied bytes.
- Bad: an access-denied hardlink failure aborts before attempting the verified
  copy; any staged byte differs from its source; or a failed stage leaves the
  launch report marked `running` after the request returns.
- Accuracy: staged executable SHA-256 equals the selected artifact SHA-256;
  copied files compare byte-for-byte; reported fallback bytes equal the sum of
  the copied source file sizes.
- Falsifier: a successful stage has a different artifact hash, a runtime DLL
  differs from its published source, or a failed stage has no terminal report
  with `failure_stage=stable_launch_stage` and
  `failure_code=stable_launch_path_failed`.

**Failure path:** If a copy or verification fails, keep the published artifact
and existing stable launch path intact, report the exact failure, finalize the
launch report as failed, and do not start a client with a partial bundle.

## Dashboard pre-launch control failures

A button press is a dashboard control action before it is a game launch. The
dashboard's own session journal records the action ID and each transport/daemon
transition. If the authenticated RPC fails or the daemon is unavailable before
`request_accepted`, report `dashboard.control.failed` with the control layer,
daemon PID, elapsed acknowledgement time, and exact error. Do not label this as
`client_spawn_failed`, infer an executable failure, or fabricate a launch
report. If the daemon received the request, its `dev-loop.control` record and
the dashboard journal share `dashboard_action_id`; later launch stages match
through the returned request ID. Preserve the absence of a launch report as
explicit evidence when failure preceded launch admission.

## Launch doctor

A rotating launch-doctor role may:

- inspect the report and journals;
- run safe read-only probes;
- retry a known-transient launch once;
- relaunch dev-loop-owned processes when identity still matches;
- clear a stale dev-loop-owned lock;
- select the last known good artifact;
- request a rebuild through the dev-loop;
- create/append one issue per failure signature.

It must not auto-approve firewall dialogs, kill unrelated processes, change
policy, lower readiness/proof gates, or hide failures.

## Feedback to agents

`dev-loop --launch-report <id>`, `--last-launch-report`, and
`--launch-doctor <id>` expose bounded JSON/text reports. `observe`/status/board
include launch result, failure stage/code, report path, build/queue/runtime
state, and next probe.

## Acceptance

- Every launch has a complete stage timeline.
- Every failure has a code and first failed stage.
- Stable bundle staging records its strategy and verifies copied bytes; a failed
  stage ends with `stable_launch_path_failed` and a terminal launch report.
- An AI can diagnose without human-provided logs.
- A pending build does not block the last stable launch.
- A failed launch creates/updates one issue per signature.
- Safe transient failures may retry once and record the attempt.
- No generic “failed” status is accepted when a stage/code is available.
- A successful launch includes connection, map, mode, first frame, and events.

### GUI launch regression check

After each GUI test that exercises MiMITA, run the dashboard launch check in
[`dashboard-control-rpc-REG-2026-12-06.md`](../../regressions/dev-loop/dashboard-control-rpc-REG-2026-12-06.md)
before calling the GUI test complete. The check MUST verify a fresh terminal
`dev-loop.launch.stage` result of `complete/succeeded`, a currently online
server/client pair with matching build identity and fresh journals, and a
visible rendered MiMITA window. A previous successful report, stale process
rows, a queued request, or a request-acceptance event alone is not a pass.
Authenticated status/launch RPC timeouts MUST be recorded as failed checks with
the daemon PID and the launch failure stage/code; they must not be inferred as
game startup failures. The executable form is
`python devscripts/check-dashboard-launch.py` (exit code 0 only when every
check passes); the manual steps remain for the visual and interactive part.

## Decision log

- 2026-12-12 — Preserve the stable firewall path while falling back from a
  denied Windows hardlink to a byte-verified copy, and finalize the launch report
  when stable staging fails. Rationale: the observed launch selected a valid
  published artifact and passed the firewall preflight, then stopped at
  `os.link` with WinError 5 before any client started. Falsifiable check: a new
  GUI launch reports the staging strategy, launches the same artifact after a
  verified copy fallback, and emits successful client/server runtime evidence;
  a failed fallback ends with a terminal `stable_launch_path_failed` report.
  Context: issue `issue-a5ca672b6628`.

- 2026-12-12 — Separate dashboard-to-daemon acknowledgement failures from
  failures inside the executable launch pipeline. Preserve pre-admission
  failures in the dashboard session journal; correlate admitted launches to
  the existing launch timeline. Rationale: the latest dashboard showed
  “client not started” while the daemon liveness/control path was unhealthy,
  and no fresh launch report existed. Falsifiable check: a control-RPC fault
  records a dashboard terminal failure and creates no fake launch stage; a
  healthy launch correlates to `request_accepted` and a terminal launch stage.
  Context: `ctx-df5089b36ef5`; issue `issue-a5ca672b6628`.

- 2026-12-06 — Add one dashboard launch check after every GUI test that
  exercises MiMITA. A user-visible launch failed while the dashboard's daemon
  control RPC was unresponsive, and the screen did not distinguish that control
  failure from a client that had not started. The repeat check requires fresh
  launch-stage, process, journal, build-identity, and visible-window evidence.
  Context: `ctx-cd53166bd84a`; issue `issue-601b415c9ecc`.
