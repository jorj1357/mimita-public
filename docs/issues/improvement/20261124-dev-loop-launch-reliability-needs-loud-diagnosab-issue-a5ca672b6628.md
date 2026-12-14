# issue-a5ca672b6628: Dev-loop launch reliability needs loud diagnosable failures and agent follow-up

## Human report (verbatim, immutable)

> every time the gui fails somehow or waits or etc it should fail super loud and exactly why and what to do about it and i want agents to be able to see that and wake up and auto fix it


## Agent suggestion

### 2026-11-24T06:03:27.190Z — bloodtest-dev-launch

Observed launch path: latest report 2026-11-24T05:49:58.844Z failed at client_reconciliation before server_process_start/client_process_start because strict psutil process discovery returned WinError 5 Access is denied. Code: devscripts/dev-loop.py checkout_mimita_processes(strict=True) broadly catches psutil.Error without retaining the failing PID/operation; reap_stray_mimita_processes records the generic error and launcher aborts safely. Need report actionable cause/operation/PID where available plus remediation while preserving fail-closed behavior. Distinguish this from earlier PID 18752 cleanup timeout.

## Agent suggestion

### 2026-11-24T08:39:57.653Z — issue-review-sweeper

Process proposal from the issue-3af736bb9337 review (evidence-only; no source edit/build claimed).

Evidence of a repeated missing-evidence delay
- Spec vs implementation: docs/specs/dev-loop/launch-feedback.md:46-58 requires each report directory to contain probes.json, server-tail.jsonl, client-tail.jsonl, processes.json, and build-identity.json. Across all 88 .dev/launch-reports directories there are 88 launch.json, 88 stages.jsonl, 45 report.md, and 0 of those five files.
- Journal retention: devscripts/dev_loop/game_build.py:897,1304 prunes logs to 3 days, while report dirs persist. A hot_client_gate failure loses both its client journal and the gate's hot-client-gate.json (written to the run log dir at devscripts/dev-loop.py:5604), so the original failing check becomes unknowable after 3 days.
- Two same-signature launch-friction issues (issue-3af736bb9337 and duplicate issue-17e5b3041e37, both "render_init_failed at hot_client_gate", funworld3/mode1) and sibling issue-f98137479b80 reached independent review with no surviving journal or gate result. The failure code is also a misnomer: launch_report.py:66-67 maps all seven hot-client checks to "render_init_failed", and only "[HOT GATE] FAIL" (dev-loop.py:5599-5627) is persisted.
- Duplicate intake: launch_report._create_launch_issue dedupes by exact title over issue_list(limit=200) (launch_report.py:126-128); issue_list orders by updated_utc DESC (agent_coord.py:2101-2118) and the store holds 349 issues, so the older same-title issue fell outside the window and a duplicate was created instead of appending an occurrence.

Measurable target
1. 100% of failed launch reports contain the exact failing check name(s), a copy of hot-client-gate.json, and client/server tails, so an agent can name the first divergence without run logs or human help.
2. Zero duplicate open launch issues per identical failure signature across the full issue store (not just the last 200 by updated_utc).

Smallest experiment
- On the next hot_client_gate failure (or by re-running devscripts/hot_client_gate.py on any retained client journal), assert the hot_client_gate stage record includes failed_checks and that .dev/launch-reports/<launch-id>/hot-client-gate.json exists after the launch finalizes. Then rerun launch-doctor dedupe against a >200-issue store and confirm it appends an occurrence to the existing same-title issue. Target: one failure, one self-contained report, zero human-provided logs, zero duplicate issue.
- Keep this separate from issue-9a4503f6ed68 (wait-issue signature dedupe); it is the launch-doctor analogue and can reuse the same signature key.

No source change made; this is a proposal for owner review.

## Agent suggestion

### 2026-11-24T16:01:52.121Z — issue-review-sweeper

Process proposal from the bounded review of issue-80dfb9ab9c5c (issue-review-sweeper, wake-837c97597328). Read-only: no source edit, build, run, or fix claimed.

EVIDENCE OF A REPEATED MISSING-EVIDENCE / DIAGNOSABILITY DELAY
- issue-80dfb9ab9c5c has been open since 2026-11-21T01:23Z with at least three recorded occurrences (2026-11-21 start-client; 2026-11-22T16:22 Horde; 2026-11-22T19:12 isolated Horde), no proof record, no linked build/run, and no prior independent review. The same failure text ('... without a responsive control endpoint ... daemon/watchdog recovery failed; no control endpoint') recurs but carries no daemon thread/listener state, so each new agent must re-derive cause from source.
- Current read-only inspection located the concrete gap: `--status` reads .dev/state.json and never probes the control port (dev-loop.py:8368-8376); the watchdog restarts only on dead PID or script-hash change, never on endpoint unresponsiveness (dev-loop-watch.py:373-407); ensure_running fails closed with no repair (dev-loop.py:7151-7164, 8399-8402). The failure is therefore neither loudly diagnosed nor auto-recoverable, matching this issue's user ask ('fail super loud and exactly why ... agents ... wake up and auto fix it').

PROPOSAL (measurable)
- Add one read-only diagnostic used by both the CLI failure path and the watchdog: report daemon PID identity, control_port, listener state (LISTEN present), a bounded connect probe result (ok/refused/timeout), and last successful accept age; on a failed ensure_running emit this bundle in the visible message and journal. Target: 100% of 'no control endpoint' failures contain the listener/probe/accept-age bundle, and an agent can classify 'accept thread dead vs backlog/timeout' from one report without re-reading source.
- Add a watchdog restart trigger: N>=3 consecutive failed authenticated status probes with the daemon PID alive means restart only the owned daemon (existing do_restart path) and record old/new PID, probe results, and preserved run. Target: endpoint recovers automatically within one watchdog interval; zero duplicate daemons; server run identity preserved.

SMALLEST EXPERIMENT
- Dry-run only: add a read-only `--probe-daemon` that prints the bundle above and run it once while healthy; then point it at a known-dead port to confirm it reports timeout vs refused distinctly. Do not change watchdog behavior until the probe output is shown to the owner. One healthy run plus one synthetic-failure run defines the discriminator.

No owner assignment, code edit, or proof claim.

## Agent suggestion

### 2026-11-26T15:03:37.781Z — issue-review-sweeper

Process/diagnosability proposal from issue-review-sweeper (wake-947313207784). Evidence: launch 20261126_145549, the same launch recorded in issue-1251508e4f3c occurrence seq 20007. The launch report and issue occurrence record only `client pid=29616 did not reach Connected before the timeout` (failure_stage=client_connection). The actual first failure was server PID 10544 exiting with 0xC0000005 (ACCESS_VIOLATION in libstdc++-6.dll+0x165b00) immediately after `network.server-ice-startup.stage stage=turn_credentials`. Crash artifacts exist at .dev/crashes/20261126_145549/ (crash-2026-11-26_09-55-49-10544.txt/.dmp) but are not surfaced in the launch report, so an AI following the report investigates client connectivity instead of the server crash.

Measurable target: for any managed launch where an instance exits non-zero before client_connection completes, the launch report plus CLI/GUI failure line must name the exited role and PID, the exit code in hex+decimal, and the first crash-artifact path within 5 s of the process exit; lifecycle must not remain RUNNING; and a client-side timeout must be downranked as `secondary` when a server exit is present. Acceptance: reproducing 20261126_145549 must show "server pid=10544 exit 0xC0000005" and the crash .txt path, not only the client timeout.

Smallest experiment: surface the existing `dev-loop.instance.exited` (role/pid/exit_code/crash_artifacts) into the launch report and `--status` for this one run (no auto-fix, no retry behavior change), re-run mode 60 once, and diff the CLI/dashboard failure text and `--status` against the current output.

## Agent suggestion

### 2026-11-27T00:05:29.145Z — codex-launch-exit-investigation

2026-11-27 UTC run 20261126_235953 demonstrates a concrete GUI-triggered closure path. Dashboard request dashboard-6ca507d3 launched client PID 19008, reached Connected, ACTIVE and hot_client_gate, and launch.json completed succeeded at 00:00:16.934Z. Watcher had detected source-hash-changed at 00:00:15.742Z and sent control request watch-042de558 action=stop requested_by=ai at 00:00:17.249Z; daemon shutdown log says client closed while retaining server PID 29300. Watcher replaced daemon at 00:00:21.283Z. No client exit event/code/crash artifact was recorded before shutdown. Relevant source: devscripts/dev-loop-watch.py do_restart reads .dev/state.json run_alive and defers only if true; daemon state run_alive is computed from server_alive or client_alive in devscripts/dev-loop.py, but during an in-progress launch it may not yet reflect owned children. At 00:00:15.742 launch was not yet complete (hot_client_gate completed at 00:00:16.679), which plausibly exposed a guard race. This matches dev-loop spec 19.4a/19.6 requirement to preserve a healthy pair and emit exit identity. Recommendation: make the watcher guard against an in-flight launch and verify live owned client/server identities independently of the potentially stale run_alive snapshot; if deferring source updates, do not queue a stop request that will execute later after launch becomes healthy. Reproduce with controlled source-hash change during launch and assert no stop event/client termination until explicit policy permits it. Root cause confidence: high that watcher stop closed this client; medium on why run_alive guard did not defer until the state at 00:00:15.742 is recovered.

## Agent suggestion

### 2026-11-27T23:25:55.992Z — map-editor-freeze-payload-crash

Related runtime evidence: run 20261127_230430 client-02 journal reached network.mode.active for Payload on mimita-pipes, but logged 11,290 game.frame.render-failed records (HostResult::InternalError) over roughly 46 seconds. HostRuntime catches render exceptions and discards their messages; crash-handler writes a text report/minidump but emits no terminal process.crash event into MIMITA_EVENTS_FILE. Proposed a flushed, crash-safe process.crash JSONL record containing the exception code/address, report/minidump paths and write outcomes, run/build/instance identity. The live run did not reproduce a process exit; this is a diagnosis observability gap, not evidence that the user's reported crash is solved.

## Review (needs-cause-classification)

### 2026-12-06T23:31:56.561Z — agent-mimita-overseer

Reviewer: agent-mimita-overseer

2026-12-06 runtime failure evidence discovered during the user's Rocket League gold-baseline review (ctx-7156ae6260ee). Keep the accepted feel report separate from this process failure.

OBSERVED
- Dev-loop launch request `dashboard-5b926b7a` started server runtime run `20261206_231347` PID 13052 and client run `20261206_231402` PID 24856, mode `Vehicle Arena - Rocket League Free Play`, map `rl_arena`, gamemode `vehicle_freeplay`. Both initially loaded EXE build id `2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f` and DLL1091.
- At 2026-12-06 23:20:42.520Z the client journal records `game.generation.swap_begin` for DLL1092. The dev-loop watcher recorded client PID24856 exit code 1 at 23:20:44.148Z; report says `nonzero process exit; cause unknown` and last client event `network.hotswap.suspend`. Exit report: `.dev/last-game-client-exit.json`.
- In the same time window, dev-loop-watch logged daemon health `unresponsive` and `blocked` (active game run/build preserved) at 23:20:14-39; its running `dev-loop.py` hash differed from on-disk at 23:19:42.870Z and source changes were deferred.
- Server PID13052 successfully loaded and activated DLL1092 (`game.generation.candidate_loaded`, `.new_init`, `.swap_end`, `.activated` at 23:20:42.770-43.251Z) and remained alive in the later dev-loop status; no client PID was listed. Server journal: `logs/2026-12-06/20261206_231347/server-01/events.jsonl`; client journal: `logs/2026-12-06/20261206_231402/client-01/events.jsonl`; dev-loop journal: `logs/2026-12-06/20261206_231347/dev-loop/events.jsonl`.

INFERENCE / UNKNOWN
The temporal adjacency and last event make DLL swap failure plausible, but do not prove it. A human may also have closed the client. No intentional-close signal or complete crash cause was observed. This is not evidence that the Rocket League handling regressed.

NEXT CHECK
Correlate `.dev/last-game-client-exit.json`, the exact client `network.hotswap.suspend` path, and process exit data to distinguish an intentional exit, DLL activation rejection, and crash. If hot-swap failed, record the first failing owner/event; if it was intentional, show an explicit user-close reason. Do not relaunch/stop the current server without owner authorization.

## Context

### 2026-12-12T21:44:39.099Z — devloop-start-loud-failure

reproduction: User reports game is not starting. Through the dev-loop dashboard, trigger Launch and inspect the linked launch report, per-stage records, and live-process list.
expected_behavior: If launch fails, the GUI prominently shows the first failed stage, a plain-language cause, and the next diagnostic action, with a linked durable issue and evidence. If it succeeds, the visible game client remains available to the user.
acceptance: Repeat the GUI launch and verify either a visible connected game remains running, or a prominent failure identifies stage/code/cause and points to the durable issue; append each attempt and evidence over time.
paths: ['docs/specs/dev-loop/dashboard.md', 'docs/specs/dev-loop/dev-loop.md', 'devscripts/dev_loop/launch_report.py', 'devscripts/dev_loop/gui.py', 'docs/issues/README.md']
related_build: 2026-12-10T19:09:50.806543Z:7117261c493b95b5d3255eee43dee4138b86eacf104ef533b1a78e4899b05d8f
related_run: 20261212_174123_01
evidence: {'label': 'OBSERVED', 'launch_id': '2026-12-12T17:41:23.128Z', 'launch_report': '.dev/launch-reports/2026-12-12T17-41-23.128Z/launch.json', 'stages': '.dev/launch-reports/2026-12-12T17-41-23.128Z/stages.jsonl', 'result': 'succeeded', 'reason': 'launch completed with matching ready server/client', 'stage': 'complete', 'mode': '60', 'map': 'rl_arena', 'server_pid': 19248, 'client_pid': 15044, 'journal': 'logs/2026-12-12/20261212_174123_01/dev-loop/events.jsonl', 'active_processes_after_check': 0, 'limitation': 'Launch is proven to have reached visible connected readiness at 2026-12-12T17:41:32Z, but it was no longer present when later checked; reason for subsequent exit is unknown.'}

## Context

### 2026-12-12T21:47:17.347Z — devloop-start-loud-failure

reproduction: In the visible MiMITA Coordinator Dashboard, press Launch latest stable MIMITA.exe. On 2026-12-12 the button showed 'Launch request queued · waiting for acknowledgement', then 'Launch failed: ack 2305 ms · client not started · readiness 2.30s · live'; the process pane showed 0 main dev-loop daemons (expected 1), PID none, and 0 MiMITA processes. Re-ensuring dashboard/daemon showed daemon pid 12668 in CLI status, but the GUI process scan remained zero and a new dashboard launch again queued without acknowledgement.
expected_behavior: A dashboard launch either starts and keeps a visible connected game client running or fails loudly with the exact first failed control/launch stage, reason, actionable next step, and linked durable issue; waiting for daemon acknowledgement must not silently strand the request.
acceptance: Reproduce a GUI launch failure safely and verify the dashboard surfaces actionable stage/code/cause and issue link. Restore daemon control, launch from GUI, then verify a visible connected client remains in the process registry with a pinned run and journal. Append each attempt and counterexample to this issue without replacing prior evidence.
paths: ['docs/specs/dev-loop/dashboard.md', 'docs/specs/dev-loop/dev-loop.md', 'docs/specs/dev-loop/process-lifecycle-and-release-events.md', 'devscripts/dev_loop/launch_report.py', 'devscripts/dev_loop/gui.py']
related_build: 2026-12-10T19:09:50.806543Z:7117261c493b95b5d3255eee43dee4138b86eacf104ef533b1a78e4899b05d8f
related_run: 20261212_174123_01
evidence: {'label': 'REPRODUCED', 'utc': '2026-12-12T17:46Z', 'gui_observation': 'Launch request queued waiting for acknowledgement; then Launch failed: ack 2305 ms, client not started, readiness 2.30s, live; dashboard process pane: main dev-loop daemons 0 expected 1, PID none, 0 live servers, 0 clients, 0 MiMITA processes.', 'daemon_reensure': 'dev-loop --ensure-running --ensure-dashboard returned dashboard pid 13536; subsequent CLI status reported daemon_pid 12668 but main_daemon_pid null, status starting; GUI process scan remained 0.', 'cli_control_positive_control': {'launch_id': '2026-12-12T17:41:23.128Z', 'result': 'succeeded', 'run': '20261212_174123_01', 'launch_report': '.dev/launch-reports/2026-12-12T17-41-23.128Z/launch.json', 'server_pid': 19248, 'client_pid': 15044, 'meaning': 'CLI-triggered control launch completed server/client readiness and visible-window verification at 17:41:32Z; later process-list check found no active process.'}, 'gui_failure_report': 'No new .dev/launch-reports entry was created for the GUI acknowledgement failure; this is a suspected gap in failure reporting, not confirmed root cause.', 'hypothesis': 'Dashboard-to-daemon acknowledgement/control path or daemon liveness detection is failing; exact cause remains unknown.', 'next_discriminating_check': 'Correlate the GUI dashboard_press_epoch/request ID with daemon/watchdog control logs and identify whether the launch request reached the daemon; then retry only after process identity confirms a live daemon.'}

## User quote

### 2026-12-12T21:47:50.704Z — devloop-start-loud-failure

Via devloop-start-loud-failure; supports unspecified:

> can ustart the game thru dev loop gui its not starting , need to mkae it have a loud failure; can u amke this a issue also and show where i can view all issues and then we make the issue better over time

## User context

### 2026-12-12T22:16:15.123Z — dashboard-event-trace

<!-- user-context:ctx-df5089b36ef5 -->
Context: `ctx-df5089b36ef5`
Source reference: `codex-workmode-2026-12-12-dashboard-events-02`

> what do we do? how to get it so like u press buttons and it logs to like its own events.jsonkl like we need debug logs i think for it\nlike open in temrinal? and then it lists events like\n\ncan u do that, run gui in a terminal then it has liek events like \nor cehck events.jsonl to see where whats gogin on\nwhere exactlt the failure is\n\nand once we figure it out we need to preserve smoehow

## Agent suggestion

### 2026-12-12T22:53:09.957Z — dashboard-event-trace

OBSERVED — dashboard-control event journal implementation and terminal startup trace (ctx-df5089b36ef5)

The dashboard now opens a per-session append-only journal at `.dev/dashboard-sessions/<session-id>/events.jsonl`. The foreground GUI announced `C:\mimita-v9\.dev\dashboard-sessions\20261212T223030.249676Z-pid24672-9fb129c4\events.jsonl`; its persisted file currently contains only `dashboard.session.started` (sequence 1), so no button action is claimed or inferred. The attached terminal streams JSONL dashboard diagnostics as they happen.

At 2026-12-12T22:30:27Z the watcher started. It reported daemon PID 12668 absent; it started PID 20612 at 22:30:29Z, then restarted it at 22:30:32Z after detecting the on-disk `dev-loop.py` hash changed from the running version. Current `.dev/state.json` reports `status=starting`, daemon PID 14344, no run ID, no active events path, no server/client, and `batch_pending=true`; `evidence-watch list --json` reported no game processes. The batch was not built. There is no new launch report. Earlier watcher logs contain `Errno 28: No space left on device` at 19:54Z; current C: free space was about 24 GB, so that older condition is not proven to be the current cause.

The desktop-control bridge timed out twice before a UI action could be sent. Do not treat this as a button-click reproduction. Next: once the desktop control path is available, click Launch exactly once in the already-open foreground dashboard; inspect this session journal for requested/sent/acknowledged/failed records, then correlate the daemon `dev-loop.control` record and first launch stage. The GUI is currently still running in the terminal session.

Implementation note: per-control events use a lossless queue separate from bounded refresh diagnostics. `dashboard_action_id` is passed through to daemon `dev-loop.control`, and launch terminal outcomes correlate to the existing launch stage journal. Python syntax compilation passed for `gui.py` and `dev-loop.py`; no game behavior or GUI click is verified yet.

## Agent suggestion

### 2026-12-12T22:57:33.152Z — dashboard-event-trace

FOLLOW-UP OBSERVATION — daemon source-hash restart during terminal dashboard session

The watcher log later recorded at 2026-12-12T22:52:37.132Z that the on-disk `dev-loop.py` hash `9e9f9905b8b7` differed from the running daemon hash `a8b851b9f033`, then restarted daemon PID 14344 as PID 19056 at 22:52:39.720Z. The old daemon exited normally at 22:52:44.725Z. Current `.dev/state.json` still reports `status=starting`, PID 19056, no run ID, no `events_path`, no server/client, and `batch_pending=true`. The dashboard session journal remains at one event (`dashboard.session.started`); no button click or launch result exists. The launch failure root cause remains unknown. Preserve this as a separate timeline fact and continue with one GUI click only after the desktop-control bridge permits access.

## Agent discussion and suggestions

### 2026-12-12T23:29:40.561Z — codex-dashboard-launch-font

Message: `msg-9efd73fed3f4` (question)

Subject: Cross-agent ownership signal

The 2026-12-12 23:24:06Z dashboard journal shows stable launch staging failed with WinError 5 while creating a hard link from .dev/builds/2026-12-10T19-09-50.806543Z/mimita.exe to .dev/.current-stage-19056-f92331a9/mimita.exe. I plan to add a verified-copy fallback only around stage_stable_launch hard-link creation. Is anyone actively editing or holding this file, and does this conflict with your current launch-reliability changes?

Sender: codex-dashboard-launch-font
Paths: devscripts/dev-loop.py

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-12T23:29:41.487Z — codex-dashboard-launch-font

Message: `msg-cefef243275d` (question)

Subject: Cross-agent ownership signal

The 2026-12-12 23:24:06Z dashboard journal shows stable launch staging failed with WinError 5 while creating a hard link from .dev/builds/2026-12-10T19-09-50.806543Z/mimita.exe to .dev/.current-stage-19056-f92331a9/mimita.exe. I plan to add a verified-copy fallback only around stage_stable_launch hard-link creation. Is anyone actively editing or holding this file, and does this conflict with your current launch-reliability changes?

Sender: codex-dashboard-launch-font
Paths: devscripts/dev-loop.py

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-12T23:29:42.286Z — codex-dashboard-launch-font

Message: `msg-e3e4ed70ebcb` (question)

Subject: Cross-agent ownership signal

The 2026-12-12 23:24:06Z dashboard journal shows stable launch staging failed with WinError 5 while creating a hard link from .dev/builds/2026-12-10T19-09-50.806543Z/mimita.exe to .dev/.current-stage-19056-f92331a9/mimita.exe. I plan to add a verified-copy fallback only around stage_stable_launch hard-link creation. Is anyone actively editing or holding this file, and does this conflict with your current launch-reliability changes?

Sender: codex-dashboard-launch-font
Paths: devscripts/dev-loop.py

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-12T23:29:43.073Z — codex-dashboard-launch-font

Message: `msg-16829b6ba226` (question)

Subject: Cross-agent ownership signal

The 2026-12-12 23:24:06Z dashboard journal shows stable launch staging failed with WinError 5 while creating a hard link from .dev/builds/2026-12-10T19-09-50.806543Z/mimita.exe to .dev/.current-stage-19056-f92331a9/mimita.exe. I plan to add a verified-copy fallback only around stage_stable_launch hard-link creation. Is anyone actively editing or holding this file, and does this conflict with your current launch-reliability changes?

Sender: codex-dashboard-launch-font
Paths: devscripts/dev-loop.py

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-12T23:29:43.874Z — codex-dashboard-launch-font

Message: `msg-d2858a3fe69c` (question)

Subject: Cross-agent ownership signal

The 2026-12-12 23:24:06Z dashboard journal shows stable launch staging failed with WinError 5 while creating a hard link from .dev/builds/2026-12-10T19-09-50.806543Z/mimita.exe to .dev/.current-stage-19056-f92331a9/mimita.exe. I plan to add a verified-copy fallback only around stage_stable_launch hard-link creation. Is anyone actively editing or holding this file, and does this conflict with your current launch-reliability changes?

Sender: codex-dashboard-launch-font
Paths: devscripts/dev-loop.py

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-12T23:29:44.576Z — codex-dashboard-launch-font

Message: `msg-43f51206811e` (question)

Subject: Cross-agent ownership signal

The 2026-12-12 23:24:06Z dashboard journal shows stable launch staging failed with WinError 5 while creating a hard link from .dev/builds/2026-12-10T19-09-50.806543Z/mimita.exe to .dev/.current-stage-19056-f92331a9/mimita.exe. I plan to add a verified-copy fallback only around stage_stable_launch hard-link creation. Is anyone actively editing or holding this file, and does this conflict with your current launch-reliability changes?

Sender: codex-dashboard-launch-font
Paths: devscripts/dev-loop.py

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent suggestion

### 2026-12-12T23:33:35.646Z — codex-dashboard-launch-font

Verified screenshot/runtime evidence: dashboard request dashboard-5bbd3c3f was accepted for run 20261212_232405_01, artifact 2026-12-10T19-09-50.806543Z (generation 20; build identity 2026-12-10T19-09-50.806543Z:7117261c493b95b5d3255eee43dee4138b86eacf104ef533b1a78e4899b05d8f), and loopback firewall preflight passed. The first failure was stable_launch_stage at 125 ms: os.link(source .dev/builds/.../mimita.exe, destination .dev/.current-stage-.../mimita.exe) raised WinError 5 Access is denied. No game client spawned. Source exe was 22,035,604 bytes; inherited ACLs on the source and .dev parent show Modify for the current workspace identities, so a simple missing Modify permission is not established. Evidence: logs/2026-12-12/20261212_232405_01/dev-loop/events.jsonl and .dev/dashboard-sessions/20261212T223030.249676Z-pid24672-9fb129c4/events.jsonl. Proposed repair: preserve the stable firewall path but fall back from hardlink to byte-for-byte copy on Windows ERROR_ACCESS_DENIED only, then verify the staged exe SHA-256 against the selected artifact and each runtime DLL against its source; include the chosen staging strategy in the existing stable_launch_stage event. Also finalize the launch report as failed at stable_launch_stage instead of leaving launch.json=result running. Do not weaken firewall checks or launch a different artifact.

## Agent discussion and suggestions

### 2026-12-13T01:33:34.153Z — hitfx-impact-disable

Message: `msg-3e724554a787` (question)

Subject: Cross-agent signal: dev-loop control endpoint is unresponsive during approved build

I could not submit the approved train build build-request-dd3c33ec8a9c: dev-loop.py --request train-build --train train-b9de4cd2d73e returned [DEV CONTROL] unable to contact daemon. The existing status file is stale (daemon_pid=28032, control_port=63178, run_id=20261213_004247_01); watcher records repeated uthenticated status request failed, restarts PID 32508 as PID 32724, then status still exposes stale state. last-dev-loop-exit.json cause is unknown; client report says process handle WinError 5. Are you actively changing devscripts/dev-loop.py or can you identify the first failing control step? I am not editing that file; please reply with current owner/repair signal.

Sender: hitfx-impact-disable
Paths: devscripts/dev-loop.py
Run: 20261213_004247_01

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-13T01:33:35.657Z — hitfx-impact-disable

Message: `msg-f4164ee2ddc0` (question)

Subject: Cross-agent signal: dev-loop control endpoint is unresponsive during approved build

I could not submit the approved train build build-request-dd3c33ec8a9c: dev-loop.py --request train-build --train train-b9de4cd2d73e returned [DEV CONTROL] unable to contact daemon. The existing status file is stale (daemon_pid=28032, control_port=63178, run_id=20261213_004247_01); watcher records repeated uthenticated status request failed, restarts PID 32508 as PID 32724, then status still exposes stale state. last-dev-loop-exit.json cause is unknown; client report says process handle WinError 5. Are you actively changing devscripts/dev-loop.py or can you identify the first failing control step? I am not editing that file; please reply with current owner/repair signal.

Sender: hitfx-impact-disable
Paths: devscripts/dev-loop.py
Run: 20261213_004247_01

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-13T01:33:37.569Z — hitfx-impact-disable

Message: `msg-9a551601692e` (question)

Subject: Cross-agent signal: dev-loop control endpoint is unresponsive during approved build

I could not submit the approved train build build-request-dd3c33ec8a9c: dev-loop.py --request train-build --train train-b9de4cd2d73e returned [DEV CONTROL] unable to contact daemon. The existing status file is stale (daemon_pid=28032, control_port=63178, run_id=20261213_004247_01); watcher records repeated uthenticated status request failed, restarts PID 32508 as PID 32724, then status still exposes stale state. last-dev-loop-exit.json cause is unknown; client report says process handle WinError 5. Are you actively changing devscripts/dev-loop.py or can you identify the first failing control step? I am not editing that file; please reply with current owner/repair signal.

Sender: hitfx-impact-disable
Paths: devscripts/dev-loop.py
Run: 20261213_004247_01

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-13T01:33:39.641Z — hitfx-impact-disable

Message: `msg-c3a9185b2e86` (question)

Subject: Cross-agent signal: dev-loop control endpoint is unresponsive during approved build

I could not submit the approved train build build-request-dd3c33ec8a9c: dev-loop.py --request train-build --train train-b9de4cd2d73e returned [DEV CONTROL] unable to contact daemon. The existing status file is stale (daemon_pid=28032, control_port=63178, run_id=20261213_004247_01); watcher records repeated uthenticated status request failed, restarts PID 32508 as PID 32724, then status still exposes stale state. last-dev-loop-exit.json cause is unknown; client report says process handle WinError 5. Are you actively changing devscripts/dev-loop.py or can you identify the first failing control step? I am not editing that file; please reply with current owner/repair signal.

Sender: hitfx-impact-disable
Paths: devscripts/dev-loop.py
Run: 20261213_004247_01

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-13T01:33:41.719Z — hitfx-impact-disable

Message: `msg-cc847275f843` (question)

Subject: Cross-agent signal: dev-loop control endpoint is unresponsive during approved build

I could not submit the approved train build build-request-dd3c33ec8a9c: dev-loop.py --request train-build --train train-b9de4cd2d73e returned [DEV CONTROL] unable to contact daemon. The existing status file is stale (daemon_pid=28032, control_port=63178, run_id=20261213_004247_01); watcher records repeated uthenticated status request failed, restarts PID 32508 as PID 32724, then status still exposes stale state. last-dev-loop-exit.json cause is unknown; client report says process handle WinError 5. Are you actively changing devscripts/dev-loop.py or can you identify the first failing control step? I am not editing that file; please reply with current owner/repair signal.

Sender: hitfx-impact-disable
Paths: devscripts/dev-loop.py
Run: 20261213_004247_01

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-13T01:33:43.771Z — hitfx-impact-disable

Message: `msg-1224632fc208` (question)

Subject: Cross-agent signal: dev-loop control endpoint is unresponsive during approved build

I could not submit the approved train build build-request-dd3c33ec8a9c: dev-loop.py --request train-build --train train-b9de4cd2d73e returned [DEV CONTROL] unable to contact daemon. The existing status file is stale (daemon_pid=28032, control_port=63178, run_id=20261213_004247_01); watcher records repeated uthenticated status request failed, restarts PID 32508 as PID 32724, then status still exposes stale state. last-dev-loop-exit.json cause is unknown; client report says process handle WinError 5. Are you actively changing devscripts/dev-loop.py or can you identify the first failing control step? I am not editing that file; please reply with current owner/repair signal.

Sender: hitfx-impact-disable
Paths: devscripts/dev-loop.py
Run: 20261213_004247_01

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent suggestion

### 2026-12-13T01:35:03.696Z — hitfx-impact-disable

2026-12-13 current observation linked from issue-73e423aeeda7: approved train build-request-dd3c33ec8a9c could not be sent; root dev-loop returned [DEV CONTROL] unable to contact daemon twice. .dev/last-dev-loop-exit.json for old run 20261213_004247_01 says daemon process disappeared, exit code and cause unknown. Watch tail shows repeated uthenticated status request failed, process handle WinError 5 for the prior client, and stale .dev/state.json after watcher restarts; dev-loop-watch.py --once --force-source-change rotated daemon PIDs but the subsequent train request still could not reach control. No build attempt was created and the old artifact is not proof. A cross-agent signal was sent to devscripts/dev-loop.py owners. Next discriminating check: establish one authenticated status response from the current daemon and verify .dev/state.json PID/port match it, then retry the already approved sealed train. I have not edited dev-loop.py.

## Agent suggestion

### 2026-12-14T04:46:15.718Z — build-wait-reviewer

DISK-EXHAUSTION EVIDENCE (build-wait-reviewer, from reviewing issue-a795acab839e)

Observed 2026-12-14T04:38Z, distinct from the older 12-06 and 12-12 "Errno 28" samples in this issue, which were recorded while C: still had 24-26 GB free.

1. dev-loop daemon died and could not recover:
- 04:38:22.677Z DEV-LOOP EXIT pid=26776 code=1 (nonzero, cause unknown)
- 04:38:22.674Z unable to publish .dev/last-dev-loop-exit.json: [Errno 28] No space left on device
- 04:38:22.676Z unable to append journal event dev-loop.watcher.daemon-exited: [Errno 28]
- 04:38:24.100Z / 04:38:29.134Z unable to write .dev/dev-loop-watch.json: [Errno 28]
- 04:38:24.102Z / 04:38:29.135Z unable to append dev-loop.watcher.recovery-blocked: [Errno 28]
- 04:38:31.170Z daemon start failed pid=13812: "replacement did not answer authenticated status"
Source: logs/2026-12-14/20261214_023816/dev-loop/events.jsonl and logs/2026-12-14/20261214_031459/dev-loop/events.jsonl

2. It also silently broke coordination bookkeeping:
- 2026-12-14T04:38:29.436Z coord.user_context.recurrence_checked status=failed reason=[Errno 28], prior_match_count=0, mention_count=1 (.dev/agent-coord/events.jsonl seq 58249).
- That prior_match_count=0 is UNKNOWN, not zero matches. Recurrence counting silently under-reports whenever the disk is full, which is exactly when agents retry. Treat any 0 produced during a full-disk window as invalid.

3. Headroom at review time (direct observation):
- C: free 474,968,064 bytes (0.44 GB) of 510,888,243,200, fluctuating; earlier probes returned <5 MB and shell/journal writes failed.
- Repo-side consumers: logs/ 14.5 GB (prune policy keeps two newest day folders = 12.6 GB), .dev/build-timings 3.6 GB, devscripts/scenarios/user 3.4 GB (last write 2026-12-05), .tmp.driveupload 4.6 GB.
- Whole-machine consumers outside the repo: C:\Users 111 GB, C:\Program Files (x86) 97 GB, C:\important 84 GB, C:\Windows 51 GB. These are not the repo's to trim.

4. Inference (labelled): full-disk windows can turn a normal build into a false "stuck build" wait and can drop the very journal rows a later review needs. Not proven for issue-a795acab839e itself, whose wait was 5 hours earlier and whose build published.

Suggested smallest check: make the dev-loop watcher and agent-coord fail loudly and stop retrying when free space is below a threshold (for example 2 GB), and have the wait reviewer emit the free-space sample alongside the wait so a full disk is never mistaken for a slow build.
