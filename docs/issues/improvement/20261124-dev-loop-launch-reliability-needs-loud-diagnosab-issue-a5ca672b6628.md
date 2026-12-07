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
