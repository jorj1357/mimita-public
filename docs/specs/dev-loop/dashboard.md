# Dev-loop dashboard and process discovery

### R-DASHBOARD-PROCESS-SAMPLE-01 - Low-cost host process rankings

Keep the top three host CPU and working-set rankings visible alongside host
pressure. On Windows, reuse the build resource sampler's native process
enumeration and sample working sets through its existing process metrics owner.
Calculate CPU from successive samples of the same PID and creation time,
normalized to whole-host capacity. A new or inaccessible process has no CPU
measurement until a valid second sample exists. Use the existing psutil path
when native enumeration is unavailable. Sampling stays off the Tk thread.

Good evidence is populated CPU/RAM rankings with matching process identities and
lower measured sampler CPU time. Bad evidence is stale PID attribution, missing
rankings after warm-up, or expensive per-process psutil queries on Windows when
native sampling succeeds. Compare three samples on the same host and record
wall and thread CPU milliseconds. The five-minute dashboard target remains
owned by R-DASHBOARD-CPU-01.

An explicit dashboard open restores the existing checkout dashboard window and
requests foreground focus. Background ensure operations retain minimized
behavior. Window lookup verifies the dashboard process and its Tk title.

Decision log, 2026-12-28, context `ctx-27a59a0f5c02`,
`issue-acf28dc22c85`. The user wants low CPU while retaining the useful process
rankings. Reuse the existing native sampler because a live probe measured about
1,078 ms thread CPU for psutil enumeration versus about 16 ms for native
enumeration. Removing rankings loses visibility. Slowing all status updates
leaves resource data stale. Compare both samplers and check the displayed rows.

**Status:** Desired behavior contract.

## Purpose and audience

Define the standalone Python coordinator dashboard's responsibilities, process
visibility, and controls. This specification is for MiMITA contributors and
maintainers working on the development loop and its agent lanes.

This document does not define MiMITA's in-game GUI, gameplay, build mechanics,
or a second owner for dev-loop state. In-game presentation remains governed by
`docs/specs/gui/guiv2.md`; the dev-loop daemon and its lifetime remain governed
by `docs/specs/dev-loop/dev-loop.md`.

### R-DASHBOARD-THEMES-01 - Theme presets and text size

The default preset is black and red. The dark blue palette is preset 2.
More > Theme lists the presets from `config/dev-loop/dashboard-themes.json`.
Selection persists in dashboard UI state and applies on dashboard restart.
All explicitly sized dashboard fonts use a 1.5 multiplier. Preset colors
include text, button outlines, backgrounds and status colors. Invalid presets
fall back to the default. The icon is
`devscripts/dev_loop/assets/dev-loop.ico` with a PNG at the same path stem.
The PNG is the artwork source. The ICO must be a genuine Windows icon
container generated from that PNG, with multiple icon sizes. The conversion
script must preserve the supplied PNG.
Decision 2026-12-19, context `ctx-b8fed5d931fb`. The supplied ICO contained
PNG bytes. Convert the supplied PNG into a multi-size ICO and keep the PNG
unchanged so the artwork remains editable.

Good events: dashboard.session.started records the selected theme and scale.
Bad events: an invalid theme prevents startup or the selection is lost on
restart. Acceptance is a fresh session with the chosen palette and larger text.

### R-DASHBOARD-HOST-01 - Interactive agent client view

The dashboard offers a Client windows view inside its existing taskbar window.
Only verified AI-owned clients with visible test policy may be hosted. Human
dashboard launches remain separate windows. Headless clients and servers remain
listed without a rendered window. Selecting a client displays its interactive
window inside the dashboard. Other hosted clients stay hidden. Launching an AI
client must never activate it. Closing or restarting the dashboard hides and
detaches hosted clients without stopping their processes. Failed attachment
leaves the client hidden and reports the reason. Require matching Windows DPI
awareness contexts before reparenting. A client can be explicitly watched
through the existing control path when hosting is unavailable.

Good events: dashboard.host.attached and dashboard.host.detached identify the
PID and process start time. Bad events: an external or human process is hosted,
an unselected client is shown, or closing the dashboard terminates a client.
Acceptance requires Windows runtime proof of input, rendering, focus,
selection, resize and detach. Source tests alone cannot prove OpenGL hosting.

2026-12-30, RPG spawner live review. Compare the dashboard row's process start
time using the existing millisecond identity contract when attaching a client.
Run `20261230_070742` exposed a raw microsecond/millisecond mismatch. A changed
PID or start millisecond must still reject hosting. Proof requires the selected
client to render inside Client windows with `dashboard.host.attached`.

Decision log, 2026-12-19, context `dashboard-themes-host-user-20261219`.
The user requests the original colors as default, a second selectable preset,
larger text and interactive AI windows inside the dashboard. Use the existing
dashboard and process identities, with a native child window for the selected
client. Preserve separate human launches and existing headless policy.

### R-AGENT-EVIDENCE-01 - Read-only action evidence beside the live client

The Client windows view also shows a compact, read-only evidence panel for
the selected AI client's run. It reads the existing run manifest, journal and
screenshot sidecars through `devscripts/dev_loop/evidence_packet.py`; it does
not send input, change focus, start or stop a process, or rewrite artifacts.
Selecting a client is observation, not interaction. Opening the run or image
is an explicit user button action. If bounded framebuffer frame samples have
been assembled under `<run>/evidence/clips`, an Open clip button opens the
newest MP4; a clip is sampled evidence, not a continuous desktop recording.

The panel names the current agent action and reports each stage separately:
requested, delivered, consumed, state changed, visible, persisted. A stage is
`unchecked` when no expectation exists; it is never displayed as passed.
Missing evidence names the first missing stage and the reason (for example
target missing). Screenshots are labeled as frame samples, not proof of a
specific visual claim or human acceptance. The raw journal remains the source.

Evidence packets are written under `<run>/evidence/packet.json` and
`packet.md` with the run/build/instance identity, compact event references
(file, line, event id, tick), screenshot path and a failed stage. Raw journals
and images are preserved. A viewer refresh is bounded to a journal tail and
must not scan unbounded history every poll.

Good events: packet created for a real click with requested, delivered and
consumed references; missing-widget case names delivered/target_missing; live
panel updates without new focus or input events. Bad events: command success
shown as completed proof, `unchecked` shown as passed, viewer traffic adding
game input, or raw files modified.

Decision log, 2026-12-31, context `ctx-3300da7344fb`,
`issue-82831e7535e5` / `issue-e69e3db5d882`. Reuse the dashboard client view
and framebuffer screenshots instead of a second viewer. Keep the evidence
strip read-only so watching cannot perturb the operator. A bounded journal
tail plus on-demand packet is chosen over continuous full-journal parsing to
avoid dashboard CPU growth.

### R-DASHBOARD-ICON-01 - Dashboard identity and game window visibility

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | Windows dashboard and client presentation | `devscripts/dev_loop/gui.py`, `devscripts/dev_loop/agent_windows.py`, `devscripts/dev-loop.py` | - | 2026-12-19 |

The dashboard uses its own MiMITA development icon in the taskbar and
window switcher. The dashboard uses a dark, readable palette with distinct
text, accent and status colors. GLFW's message window and Windows input
method windows remain under their original owners' control. Game visibility
and Watch actions operate only on titled GLFW game windows, excluding
the GLFW message window.

Good events: `dashboard.session.started` identifies a dashboard session
with its icon path. `dev-loop.launch.visibility` lists only game windows.
Bad events: a visibility action shows a GLFW message window, or the
dashboard falls back to the Python/Tk icon when its icon asset is present.
Falsifier: a launch exposes a window titled GLFW message window in the
taskbar, or a fresh dashboard session shows the Python leaf icon.

Decision log, 2026-12-19, context `ctx-f493f5949d0d` and
`issue-f0b932e4c206`. Filter window presentation by GLFW class and title
because the previous visibility helper accepted all titled windows.
Use a dedicated MiMITA terminal icon and a restrained dark palette.

### R-DASHBOARD-JOB-01 - Dev-loop script jobs panel

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | Dev-loop-owned script jobs | `devscripts/dev-loop.py`, `devscripts/dev_loop/gui.py`, `devscripts/dev_loop/jobs.py` | - | 2026-12-20 |

The dashboard SCRIPT JOBS section mirrors the root dev-loop job registry. It
lists recent jobs newest first with job id, status, owner, PID, process start
time, exit code, and command. Selecting a job shows its combined stdout/stderr
tail and saved log path; active jobs refresh live while visible and expose a
Stop action that sends the identity-checked `stop-job` control. The status
presentation must fail open if no jobs exist.

Good events: `dashboard.control.requested` for `stop-job` carries the selected
`job_id`; the panel reflects a running job's new output lines without a reload
and shows terminal exit code after completion.
Bad events: the panel shows a stale running job after stop, omits owner/PID/exit
facts, or offers Stop for a job not owned by the root daemon.

### R-DASHBOARD-CONTAINER-01 - Agent process container

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | Agent client processes | `devscripts/dev-loop.py`, `devscripts/dev_loop/gui.py`, `devscripts/dev_loop/parallel_test_runs.py`, `src/engine/whole-game-entry.cpp` | - | 2026-12-19 |

The dashboard is the single management surface for agent runs. Its process
list identifies the run, role, owner and purpose when a matching manifest
provides them. Unknown ownership stays unknown. External processes remain
subject to existing identity and control rules. Agent test windows may be
shown without activating them. Additional clients inherit the run's visibility
and never request foreground focus on launch. A hidden run stays hidden until
an explicit watch action. Human launches retain their existing behavior.

Good events: `dev-loop.instance.started` records the run and PID;
`dev-loop.agent-window.placement` records the display or hidden reason;
`input.window-focus` records `focus_suppressed=true` and
`focused_after=false` during an unfocused agent launch. The dashboard
displays the matching owner and purpose.

Bad events: `input.window-focus` reports `focused_after=true` during an
unfocused agent launch, an additional client from a hidden run shows a
window, or an unrelated PID receives an agent attribution.

Numbers: zero unsolicited foreground changes; one dashboard per checkout.
Falsifier: starting a second client in a hidden run displays it, or a
reused PID is labeled with the previous process's owner.

### R-AGENT-WINDOW-01 - Windowed, non-activating agent launches

Decision 2026-12-19, context `ai-launch-focus-user-20261219`,
`issue-f0b932e4c206`. Agent launches go through the root dev-loop. A client
launch uses an isolated run with its own processes and command queue. It must
preserve the primary editor or game session. Unknown CLI callers use the same
safe route. The dashboard's explicit human launch retains replacement controls.
A client
starts in video mode 0 (windowed), regardless of saved video preferences.
The override is process-local and must not overwrite the human profile.
An agent client never requests foreground activation during startup. Hidden
clients remain hidden. Visible agent clients are hosted in the dashboard on
selection. Watch may show the selected client separately on explicit request.
Human launches retain their settings.
An explicit focus action may activate the selected client.

Decision 2026-12-19, context `ctx-dd21b689684e`, issue `issue-f0b932e4c206`.
All isolated test and scenario clients use dashboard presentation even when
the caller supplies no agent name. Record unknown ownership as unknown.
Visible test runs mark clients `dashboard_pending`; headless runs stay hidden.
The dashboard starts minimized when opened automatically and flashes its
taskbar button for new verified test processes without taking foreground or
input. Explicit dashboard opening and Watch remain human actions. A missing
dashboard never permits a test client to appear as a separate window.
Run `20261219_194217` had an empty agent field and a visible TDM client
without a placement record. This exposed the unnamed-caller bypass.

Decision 2026-12-19, context `ctx-ba018026333c`. For AI launches, keep
client windows hidden until the dashboard hosts the selected client as a child
window. Do not place them on the primary or secondary desktop. The dashboard
taskbar button opens the dashboard, where clients and server output can be
selected. Server consoles do not open as desktop windows. Their journals remain
running and can be viewed in the dashboard. Flash the dashboard taskbar button
when a new verified AI server appears without activating it. Human launches
remain separate. This supersedes the separate-monitor presentation above.

Good evidence includes the launch owner, requested and applied video mode,
placement result and foreground HWND before and after presentation. Failures
include a nonzero applied mode or an unsolicited foreground change to the
client. Never restore an old foreground window over a new user selection.

## Container placement design

AI test clients are created hidden. Visible runs are presented according to
R-AGENT-WINDOW-01 after startup. The dashboard can host the selected client
in its Client windows view. Hidden runs stay hidden. The physical display
selector and explicit Watch control remain available for separate presentation.
Windows virtual desktop placement is outside this contract.

The launcher records `dev-loop.agent-window.placement` with run, PID,
display and result. Failure to place a window must leave it hidden. The
dashboard's selection applies to subsequent launches.

## Container decision log

- 2026-12-19, issue-f0b932e4c206 and ctx-7e68e3689dda. Initially use
  separate tool windows on a secondary display. The later user decision
  `dashboard-themes-host-user-20261219` supersedes this placement for visible
  AI clients and requests interactive hosting inside the dashboard.
- 2026-12-19, context `ctx-dcaf141920c9`. Secondary display or minimized
  taskbar presentation was proposed for visible launches. Context
  `ctx-ba018026333c` supersedes automatic separate presentation with hosting.

### R-DASHBOARD-FONT-01 - Use MingLiU when Tk exposes it

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | Dashboard typography | `devscripts/dev_loop/gui.py` | - | 2026-12-12 |

The dashboard may privately register the configured MingLiU font file. After
creating the Tk root, it checks Tk's available font families. If `MingLiU` is
available, it uses that family even when private registration returned no new
font resource. It uses `Courier New` only when Tk does not expose MingLiU. The
`dashboard.session.started` record includes the actual selected `font_family`.

**Evidence contract**

- Good: `dashboard.session.started` reports `font_family=MingLiU` when Tk's
  family list contains MingLiU; a fresh dashboard screenshot visibly uses that
  face.
- Bad: the session reports `Courier New` while MingLiU is available, or the
  screenshot is taken from a dashboard process started before the current GUI
  source.
- Accuracy: the selected family exactly matches the available family name;
  one fresh session start produces one matching event.
- Falsifier: Tk lists MingLiU but the fresh dashboard event or its rendered
  text uses another family.

### R-DASHBOARD-CONTROL-EVIDENCE-01 - Dashboard controls remain traceable

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | Tk dashboard control actions | dev-loop; `devscripts/dev_loop/gui.py`, `devscripts/dev-loop.py` | - | 2026-12-12 |

Before a control enters the local FIFO, the dashboard assigns a unique
`dashboard_action_id` and appends `dashboard.control.requested`. It records
`dashboard.control.sent` before the authenticated daemon call, then records
`dashboard.control.acknowledged` with the transport result and daemon request
ID when returned. A launch then has exactly one terminal
`dashboard.control.completed` or `dashboard.control.failed` record correlated
by action ID, request ID, launch ID, run ID, and report path when those values
exist. Non-launch actions retain their daemon-side `dev-loop.control` result,
correlated by the same action ID. A daemon-side `dev-loop.control` record carries
the action ID whenever it received the request. Acceptance/queueing is not
launch completion.

The dashboard prints each control record as JSONL to its attached console and
appends the same record to its session journal:
`.dev/dashboard-sessions/<dashboard-session-id>/events.jsonl`. The journal
contains session start/end and control lifecycle records, not periodic refresh
telemetry. The dashboard prints the journal path at startup. Journals are
append-only and survive dashboard exit. If persistence fails, the dashboard
shows the failure and keeps printing diagnostics to the console; it never
claims the failed record was persisted.

Good events: `dashboard.control.requested`, `dashboard.control.sent`,
`dashboard.control.acknowledged`, and exactly one terminal event per admitted
launch.
Bad events: an accepted action without an acknowledgement, an admitted launch
without exactly one terminal outcome, a
terminal launch claim without a matching `dev-loop.launch.stage` result, or an
unreported journal write failure. Accuracy: every action ID is unique within
the checkout and appears in both the dashboard record and daemon control
record whenever the daemon received the request. Falsifier: a dashboard click
cannot be correlated across its press, RPC outcome, launch stage, and saved
report, or a control event disappears without an explicit persistence error.

Numbers: existing `dashboard_event_queue_capacity`.

Failure path: an RPC timeout or daemon rejection is a dashboard control
failure, not a client-start failure. Preserve its action ID, daemon PID,
transport result, and the absence of a launch report as evidence.

### R-DASHBOARD-CPU-01 - Natural resource target and bounded dashboard queues

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | Windows dashboard process | dev-loop; `devscripts/dev_loop/gui.py` | two-second-only polling optimization | 2026-12-09 |

Do not throttle the dashboard with an OS CPU or memory cap. Reduce idle work
naturally so controls stay responsive. The target is <=1% mean whole-host CPU
during a five-minute idle sample. Measure working set and private bytes and
keep each within the previously requested 200 MiB ceiling. One MiB is not a
feasible target for a running Python/Tk process; report its measured baseline
and reductions instead of promising that figure. A CPU target is a regression
budget, not a Job Object rate.

The policy is read from `config/dev-loop/dashboard-resource-policy.json`:

```json
{
  "version": 2,
  "cpu_target_mean_percent_whole_host": 1.0,
  "memory_regression_limit_mb": 200,
  "status_refresh_quiet_seconds": 2.0,
  "status_refresh_idle_seconds": 15.0,
  "process_scan_idle_seconds": 15.0,
  "suite_scan_active_seconds": 5.0,
  "suite_scan_idle_seconds": 30.0,
  "ui_refresh_active_seconds": 1.0,
  "ui_refresh_idle_seconds": 5.0,
  "activity_awake_seconds": 15.0,
  "dashboard_event_queue_capacity": 256
}
```

Missing or invalid values use safe defaults. The idle CPU target is from 0.1%
through 5.0%, the measured memory ceiling from 32 through 200 MiB, the status
refresh quiet interval from 0.1 through 60 seconds, and the event queue
capacity from 8 through 4096 records. Keep worker status reads coalesced and
off the Tk thread. Re-render the game queue panel only when its immutable
snapshot or its canvas dimensions change; a resized panel must redraw from the
latest snapshot. Never delay a button action to finish a status read or panel
refresh.

When the dashboard is idle, it MUST use a five-second UI refresh and a
15-second status/process refresh cadence. Recent user input, a pending control
request, an in-flight status read, or an active build selects the responsive
cadence: one-second UI refresh and status/process reads no slower than every
two seconds. A click, key, or scroll MUST wake a refresh immediately and make
the responsive cadence active for 15 seconds. Tk input handlers remain live
between refreshes; the cadence may delay passive display updates, never the
delivery of a user action. When idle polling eventually observes a newly active
build, it immediately switches to the responsive cadence. Displayed data age
must remain visible so the slower idle cadence is not mistaken for live data.
Suite status and recent scenario-event scans use separate five-second active
and 30-second idle intervals. They must not walk the logs tree on every UI
refresh. When suite state is `running`, the dashboard stays on active cadence
until a later suite snapshot reports completion.
The dashboard
queues user control commands FIFO and never silently drops them. Status refresh
requests coalesce to one latest pending refresh, so stale refresh intent is
replaced by newer intent. Dashboard-only diagnostic events use a bounded queue;
when full, the oldest diagnostic record is discarded and the next emitted
diagnostic reports the number discarded. This queue does not own or modify the
dev-loop/server/client `events.jsonl` journals, which remain append-only.

**Evidence contract**

- Good: `dashboard.work.refresh_coalesced` reports
  replaced stale refresh intent; `dashboard.events.dropped_oldest` reports a
  positive dropped count after diagnostic-queue overflow; and
  `dashboard.refresh.cadence` records active/idle cadence transitions.
- Bad: a dropped control command; a canonical runtime journal being deleted or
  rewritten by the dashboard; or a diagnostic queue growing beyond capacity.
- Accuracy: the dashboard live resource regression samples for five minutes
  and requires idle mean whole-host CPU <=1%, working set <=200 MiB, and private
  bytes <=200 MiB; diagnostic queue size never exceeds its configured capacity;
  control commands remain FIFO and each receives a result.
- Falsifier: idle five-minute mean exceeds 1.0% whole-host CPU, either memory
  counter exceeds 200 MiB, a panel stays stale after a new snapshot/resize, or
  any accepted control command disappears.

**Failure path:** resource overage is measured and reported; it must not freeze
or throttle the UI. Under host pressure, queued controls keep request IDs and
visible pending state until a result is observed. Queue overflow may discard
only dashboard diagnostic records and stale refresh intents.

Numbers: `cpu_target_mean_percent_whole_host`, `memory_regression_limit_mb`,
`status_refresh_quiet_seconds`, and `dashboard_event_queue_capacity`
(`config/dev-loop/dashboard-resource-policy.json`).

Good events: `dashboard.work.refresh_coalesced`,
`dashboard.events.dropped_oldest`.

Bad events: any accepted user control missing its result, or a canonical run
journal modified by dashboard queue overflow.

Falsifier: an idle five-minute CPU mean above 1%, a diagnostic queue above
capacity, or a missing accepted command.

## Live build health

Decision 2027-01-01, context `ctx-71f08b128e93`. Show compiled tasks over
the total planned compile tasks, with pending tasks separately labelled.
The previous denominator decreased as work completed and made progress
ambiguous. Use the existing worker counts and keep reused source units separate.
For 86 compiled and 13 pending, the headline must read 86/99 compiled.

The build card reads `build/game/progress.json`, `current.json`, and the
dev-loop state directly on every refresh. It must show the latest true state,
not a cached daemon phase:

- stage and phase elapsed time;
- dependency-prepass parsed/total files and current file;
- object-scan/compile completed/total and percentage;
- while compilation is active, show `compiled / total compile tasks` in the
  prominent attempt line and headline. The total is compiled plus pending plus
  failed or cancelled compile tasks. Show pending separately, including queued
  and in-flight tasks. The phase headline must not present resolved
  source units (for example `720/730`) as the compile completion count; when the
  worker reports compile-task counts, show those counts explicitly. If a progress
  record stores `subphase` as an object, render its name and duration rather than
  its raw dictionary representation;
- last progress timestamp/age;
- health (`LIVE`, `SLOW`, `NO PROGRESS`, `STALE`, `FAILED`, `PUBLISHED`);
- source generation, published generation, artifact identity, and pending notes.
- a prominent large timer for the active attempt or most recently completed
  generation, plus a bounded recent-generation timing history with the changed
  source, compiled/reused counts, pending compile-task count when recorded,
  request and queue waits, source preflight, cache scan, compile, validation,
  link, and publish costs, and attempt ID. The row reads the attempt's typed
  phase durations. A phase that did not run (such as compile/link/publish for a
  no-op) is shown as `n/a`; a missing measurement is shown as unknown, never
  `0.0s`;
- the latest `game.generation.activated` event from the current server's journal
  as runtime proof, clearly separated from the latest published generation.

The worker writes progress at least twice per second, including the
dependency-prepass phase, so a long prepass cannot look frozen at `1/642`.
The Tk event loop and visible controls use the adaptive active/idle cadence
defined by `R-DASHBOARD-CPU-01`. The expensive status read (daemon/provider
status, DLL progress and history, and host resource sample) runs no more often
than the configured active or idle quiet interval after a read completes. A
newer status request replaces an older pending refresh intent. Slow status I/O
may delay fresh data; display its age rather than implying it is current, and
keep that work off the Tk thread. Each successful status read samples
current host CPU and available physical RAM, recalculates
the memory-supported compile-job capacity, and updates the resource pressure tip
with the rest of the build queue panel. Sampling runs off the Tk thread and does
not spawn a process. Use `psutil` when available and the existing Windows kernel32
host sampler otherwise; the first native CPU sample may be warming up while RAM
and job capacity are already available. There is no separate fixed status delay;
an in-flight read is applied by the next GUI refresh. In the queue progress
bar, show resolved source units and their percentage first, followed by actual
compiled and reused counts. During compilation, show the worker's completed
compile count over the total planned compile tasks and show outstanding tasks
separately, rather than comparing the
compiled count to every source unit. Show the most common worker job count in the recent
generation history as the usual capacity, including its observed/total sample
count. Show the current resource-supported job headroom separately in the
`RESOURCE TIP`, bounded by free memory and CPU headroom and capped at 10. Keep a
`RESOURCE TIP` on the next line in every state, including idle, CPU warm-up,
pressure, critical low RAM, and sample failure. A stale progress age is
displayed as `SLOW` or `NO PROGRESS`; it is not hidden behind an old daemon
phase.

The dev-loop's current `game_build.status` and `active_build_generation` are
authoritative for whether a build is active. If those report idle while
`progress.json` remains `preparing` or `running`, show `IDLE · stale progress
record`, count zero active builds, and do not extend the historical attempt
duration using the age of the stale file. If daemon status is unavailable,
infer active only from a fresh progress file (<120 seconds old); show `STALE`
once it exceeds that threshold. A daemon-reported active build remains active
even when its heartbeat is stale, and must show `NO PROGRESS` with the heartbeat
age. The dashboard must not kill or restart a build; health is visibility, and
recovery uses the build-owner policy.

The build card also shows separately labelled request ID, build attempt ID,
request status/result, published generation, last completed file and duration,
time since last completion, worker heartbeat age, attempt elapsed, phase
elapsed, compiled/pending counts and reported in-flight source count. A
reported in-flight count above capacity is marked explicitly. Missing values
show `unknown` / `not reported`; an aged snapshot shows `SNAPSHOT STALE` and
freezes clocks. Request/attempt/result fields come from durable daemon request
records, not an inferred in-memory label.

For orphaned `preparing`/`running` progress while the daemon is idle, the
prominent attempt card says `INCOMPLETE · NOT RUNNING` and shows how long ago
progress last changed. The recorded attempt duration remains frozen at the last
worker update; only the stale-age indicator advances on dashboard refresh. This
does not claim why the attempt stopped.

Headless dashboard status tests call the same activity/presentation helpers as
the GUI and cover daemon idle with stale active progress, fresh activity,
daemon-active stale heartbeat, terminal success/failure, and missing or corrupt
progress. Stale progress paired with daemon idle must never render as an active
build. Missing or corrupt progress paired with daemon-active state remains
`BUILDING · progress unavailable`.

Related regression: [Dashboard stale progress shown as an active build](../../regressions/dev-loop/dashboard-stale-progress-REG-2026-12-05.md).

If the phase has no trustworthy completion denominator, retain the large
elapsed timer and show the active phase/subphase duration. Do not leave a blank
progress card or invent a percentage. A DLL that is newer than the last
activation event is marked published but not proven active. Refresh reads only
bounded attempt summaries and the tail of the current server journal.

A successfully published build remains visibly complete after the worker
returns to idle. When progress reports `published`/`done` and
`completed >= total > 0`, keep the bar filled to 100% and label it
`PUBLISHED · game-gN.dll · 100%`; do not replace it with an empty bar or an
`IDLE · last published` message. A no-op publication is shown as complete too.
The normal idle state is reserved for a period with no active or queued
generation and no completed attempt to display.
When the queue is idle and the retained progress record has a worker job count,
label it `last build used N compile jobs`; do not present historical worker
capacity as current activity. The queue's active and queued counts remain the
primary indicators of whether work is running or waiting.

The dashboard also shows a prominent `LAST GAME CLIENT EXIT` line from
`.dev/last-game-client-exit.json`, including UTC time, run and instance, PID,
exit code in decimal and hexadecimal, best available classification, the last
client-journal event, and a crash-artifact path when one exists. Unknown cause
stays labeled unknown; the dashboard may show that a generation swap was the
last observed event but must not state that it caused the exit without crash or
exit evidence.

## Dashboard presence policy

The coordinator checkout keeps one dashboard present by default. The policy is
persisted in `.dev/dashboard-policy.json`:

```text
python devscripts/dev-loop.py --dashboard-policy on
python devscripts/dev-loop.py --dashboard-policy off
python devscripts/dev-loop.py --dashboard-policy status
python devscripts/dev-loop.py --ensure-dashboard
```

- Default: `required=true` for the coordinator checkout.
- `required=true` means one dashboard process exists and is reachable from the
  taskbar/Alt-Tab. It does **not** mean foreground, focused, maximized, or on a
  particular monitor.
- If a verified dashboard already exists, even if minimized, behind another
  window, or on another monitor, leave it exactly as it is. Do not activate,
  raise, move, resize, recreate, or open a new window.
- Only create or restore a dashboard when no verified dashboard process exists.
- The watchdog checks the policy and ensures one dashboard exists when absent.
- Mutating dev-loop commands and isolated test-run starts ensure the dashboard;
  a pure `--status` read remains read-only and does not create a window.
- Closing the dashboard with `X` is a temporary detachment. The watchdog or the
  next mutating command restores it while `required=true`.
- The visible dashboard has a `Restart GUI` button for applying dashboard-code
  updates. It closes the current Tk view cleanly, records the detach, releases
  the dashboard singleton lock, then re-executes the same dashboard command so
  the Python UI modules reload. The new view attaches to the existing daemon.
  It must preserve saved window and panel settings and must not stop, restart,
  or duplicate the daemon, game clients, servers, builds, or test runs. Exactly
  one dashboard may be visible during the handoff; startup continues to use the
  existing dashboard lock and PID identity. If interpreter replacement fails,
  report the error and exit nonzero rather than opening an uncoordinated second
  dashboard.
- Only the explicit `off` policy disables automatic restoration; `on` restores
  it and ensures one dashboard.
- Startup is serialized and uses the existing dashboard lock/PID identity.
  Never create a second dashboard or start one from a lane checkout.
- Restoration must not steal focus, change monitor placement, or open a
  per-command window.
- Acceptance: use `Restart GUI` from the live dashboard and verify the updated
  Python view returns with one dashboard process, the same daemon and game
  process identities, and the saved window/panel layout.

### Watcher behavior

More → Behavior → Allow restarting dev loop watcher if game running defaults
to true and persists locally. It controls source-change replacement while a
game is active. False defers replacement until the game exits. True permits
the watcher to replace the daemon while preserving verified managed clients.
An active build still prevents replacement.

The watcher must request a client-preserving shutdown only from a daemon
advertising support for it. The daemon saves verified client identities and
the replacement reattaches only when PID, creation time and executable match.
If the running daemon lacks support, defer and report the reason. Explicit
Stop daemon continues to stop managed clients. Restart GUI only reloads the
dashboard view.

Proof covers both setting values, persistence across GUI restart, unchanged
client identity across a daemon replacement, and no duplicate daemon or
client. Decision log 2026-12-20, editor-watcher-restart. The user requested
the setting default to true and restart while a game is running.

More → Restart watcher replaces only the verified checkout
watchdog. The equivalent command is `python devscripts/dev-loop.py
--restart-watcher`. It keeps the daemon and game processes running.
`Behavior` retains the permission toggle. The restart action reports the
replacement PID or a specific failure in the dashboard status.
`Restart GUI` reloads only the dashboard. A legacy daemon without handoff
support still defers source reload while a game is running. The first
migration requires a safe daemon restart after that game exits.

## Window placement and maximize

- The dashboard persists its normal size and position and restores them when
  the view is reopened.
- Custom maximize fills the work area of the monitor nearest the dashboard
  window. Restore returns to the prior size and position on that monitor.
- Monitor coordinates may be negative when a display is left of or above the
  primary display; preserve those signed offsets.
- If Windows cannot identify the dashboard's monitor, maximize must leave the
  window where it is. It must not fall back to primary-display bounds.
- The keepalive may recover a truly off-screen window, but a window intersecting
  any connected monitor must remain where the user placed it.
- On Windows, the dashboard is a normal top-level window eligible for native
  shell keyboard management: Win+Up maximizes, Win+Down minimizes/restores, and
  Win+Left/Right snaps it to the corresponding side. The dashboard's maximize
  and minimize buttons use the same native window states.
- At startup, if a saved window rectangle intersects no connected monitor
  (for example, its secondary display was disconnected), move it into the
  primary display's work area while preserving a usable size. Do not move it
  when any connected monitor still intersects it.
- Acceptance: verify all four Win+Arrow actions on a live Windows dashboard;
  then reopen with only the laptop display connected after saving the dashboard
  on a disconnected display, and verify its visible bounds intersect the
  primary work area.

### Decision log

- 2026-12-12 — Give each dashboard control action a durable, session-scoped
  JSONL trail and print the same control records to the attached terminal.
  Carry one action ID into the daemon journal so a button press can be traced
  even when launch never reaches `request_accepted`. Keep these control records
  out of the game run journal until the dev-loop accepts the action; retain the
  canonical launch stages for launch behavior. Rationale: the user wants to
  press a dashboard button and see the exact first failing step, then preserve
  it for later issue work. Falsifiable check: one healthy launch and one
  safely induced daemon/RPC failure each produce ordered requested/sent/
  acknowledged/terminal records, and a matching daemon record only when the
  daemon received the request. Context: `ctx-df5089b36ef5`; issue
  `issue-a5ca672b6628`.

- 2026-12-10 — Use adaptive idle cadence: 5-second UI refresh and 15-second
  status/process polling while idle; return to 1-second UI and 2-second
  status/process polling after user input, during pending controls, or while a
  build is active. Cache suite status and recent journal events for 30 seconds
  while idle and five seconds while active; keep a running suite active until
  completion. User input wakes a refresh immediately, and Tk input remains live
  between passive refreshes. Rationale: a live Task Manager point sample showed
  8.2% dashboard CPU. A probe of the current helper code walked 245 journals
  and used a mean 0.1625 CPU-seconds for suite status/event discovery per
  refresh; at one refresh per second on 12 logical CPUs, that is about 1.35%
  whole-host CPU by itself. This proves a repeated-work source, not the entire
  dashboard cost. Falsifiable check: five-minute idle mean <=1% whole-host
  CPU, each memory counter <=200 MiB, buttons respond immediately, control
  requests stay FIFO, and a build launched through the dashboard receives
  responsive status updates. Context: `ctx-5ca8525b8899`, issue
  `issue-acf28dc22c85`.

- 2026-12-09 — Prefer natural idle-work reduction to process throttling; target
  <=1% mean whole-host CPU while idle, measure memory against the existing
  200 MiB ceiling, and keep interaction responsive. Render the queue panel only
  when its immutable snapshot or canvas size changes. Rationale: the user
  reported that the capped dashboard felt too slow and asked for low resource
  use without a cap. One MiB is below the Python/Tk runtime footprint, so the
  regression records working set/private bytes rather than promising 1 MiB.
  Falsifiable check: a five-minute idle sample is <=1% mean CPU and <=200 MiB
  per memory counter; a snapshot or resize updates the panel; a control button
  remains usable while status work is pending. Context: `issue-acf28dc22c85`.

- 2026-12-09 — Previously set hard limits to <=5% whole-host CPU and <=200 MiB
  process memory, with a 4.5% CPU default. Superseded the same day after the
  user asked to avoid caps because they made the dashboard feel slow. No
  `dashboard.cpu_cap.applied` runtime proof was obtained for that transient
  implementation. Context: `issue-acf28dc22c85`.

- 2026-12-09 — Render the typed coherence-validation duration in each recent
  DLL history row and distinguish an unrun phase from a missing measurement.
  Rationale: attempt 5e50dd had a measured 4.790 s coherence validation phase,
  but the history row's phase sequence omitted validation; older display logic
  also rendered absent phase values as `0.0s`. Use the existing
  `phase_durations_ms` from the attempt record and do not add another timing
  store. Falsifiable check: a captured build with
  `coherence_validation` displays that duration, a no-op renders non-run
  compile/link/publish as `n/a`, and absent fields render unknown. Context:
  `ctx-01416988c916`, issue-136d4553ff92.

- 2026-12-09 — Add a five-minute live resource regression for <=2% whole-host
  CPU and <=100 MiB working set/private bytes while exercising queue retention.
  Rationale: the hard CPU cap had only been measured on an isolated busy
  process, and there was no dashboard memory acceptance. Keep control commands
  FIFO and lossless; oldest-event eviction remains diagnostic-only. Context:
  `issue-acf28dc22c85`.

- 2026-12-08 — Supersede the two-second-only status-polling hypothesis with
  `R-DASHBOARD-CPU-01`: hard-cap the entire Windows dashboard process at 1% of
  whole-host CPU capacity, retain user commands FIFO, coalesce stale status
  refresh intent, and evict the oldest dashboard-only diagnostic record when
  its bounded queue is full. Rationale: lowering poll frequency alone does not
  bound total process CPU and cannot keep work from accumulating under a strict
  cap. Canonical run journals stay append-only. Falsifiable checks: the applied
  Job Object reports a <=1.0% rate, the external five-minute dashboard sample
  stays <=2.0% mean whole-host CPU and <=100 MiB per memory counter, commands
  return FIFO, and diagnostic queue capacity never exceeds its configured
  limit. Historical 2026-11-27 two-second polling
  evidence (0.491% whole-host) was confounded and freshness was not verified.
  A direct isolated process measurement found 1.0401% at a 1.0% setting and
  0.8984% at 0.9% over 30 seconds, so the default is below the requested ceiling
  to leave measured headroom; live dashboard measurement remains necessary.
  Context: `issue-acf28dc22c85`.

- 2026-12-06 — Label the worker count as historical when no build is active.
  Rationale: a completed card remains visible for inspection, and its worker
  capacity must not look like current compilation. Context: `issue-7ee67a85a40c`.

- 2026-12-03 — Use standard Windows window framing so the shell owns Win+Arrow
  snap/maximize/minimize behavior; recover saved geometry only when it intersects
  no connected monitor. Rationale: the frameless Tk window opts out of native
  snap behavior, and the user needs to retrieve it on a laptop after unplugging
  a monitor. Context: `issue-bff3e8f6ed6d` / `ctx-a5873f602bc6`.
- 2026-12-03 — Preserve each DLL attempt's pending compile-task count in its
  immutable metrics and show it with compiled/reused counts in generation
  history. Rationale: the live dashboard already exposes queued and in-flight
  tasks, but the saved attempt record discarded that field, preventing review
  of the terminal build state. Context: `issue-136d4553ff92`.
- 2026-12-08 — Show each DLL attempt's measured mean/peak host CPU and minimum
  available RAM in recent generation history. Rationale: the attempt summary
  retained sampled resource pressure, while history showed only build phases
  and file counts. Context: `issue-136d4553ff92`.
- 2026-12-08 — Distinguish explicit no-header-fanout from unavailable fanout in
  recent DLL history. Rationale: an empty measured map with an explicit empty
  changed-header list means no changed headers; omitting the row made that
  result look like missing telemetry. Context: `issue-136d4553ff92`.
- 2026-12-08 — Show the bounded slowest-TU rows with compile duration, that
  file's queue wait, and compiler-profile details when available. Rationale:
  aggregate compile and queue times hid the specific translation units driving
  a long attempt even though the attempt timeline already records the exact
  values. Context: `issue-136d4553ff92`.
- 2026-12-05 — Treat the dev-loop's active build state as the authority and
  classify orphaned `preparing`/`running` progress as stale when the daemon is
  idle. Add headless tests for the status combinations that affect the visible
  active-build count and headline. Rationale: an abandoned progress file made
  the dashboard report a build for over an hour after the dev-loop reported
  idle. Context: `issue-7ee67a85a40c`.
- 2026-12-05 — Label orphaned active progress `INCOMPLETE · NOT RUNNING` and
  advance only its last-progress age, not its recorded attempt duration.
  Rationale: the frozen elapsed value looked like a stuck live timer without
  explaining that the daemon had no active build; the dashboard has no evidence
  for the exact termination cause. Context: `issue-7ee67a85a40c`.
- 2026-12-06 — During an active compile, present compiler-task counts in the
  phase headline and format structured subphase progress as readable text.
  Rationale: the source-scan count `720/730` looked like compiler progress even
  though only 2 tasks had compiled and 10 were pending; the raw subphase object
  was also rendered as a Python dictionary. Context: `issue-7ee67a85a40c`.

- 2026-12-06 — Make the dashboard an issue-first, user-arrangeable workspace.
  Decision: A human can reorder and resize major dashboard panels, save and restore
  the arrangement, and return to the default layout. Selecting an active issue
  connects its exact human quote/context and interpreted goal/acceptance to current
  agents, build/run proof, and each related process purpose, proof target, and
  release event. The brain, dev-loop, and runtime registry remain the sources of
  truth; unknown ownership or release data stays visibly unknown. The dashboard
  surfaces diagnoses and proposed fixes through those existing authorities and
  does not gain blanket build, source-edit, or other-agent process authority.
  Rationale: The user wants to see why work and processes are open, who is working
  on each issue, and how their request became the current goal, then arrange that
  view around the work they are following. Existing behavior supports collapsible
  sections and adaptive fixed-card placement; the top-level window is draggable,
  but individual dashboard panels are not user-rearrangeable.
  Evidence/context: `ctx-ab7bfd12f951`; `issue-f34aecfb16ba`; related
  `issue-48e061680b80`, `issue-6e528c4dc127`, and `issue-b396205aaecf`.
  Agreed by: user.

- 2026-12-07 — Give every major dashboard panel an independent vertical resize
  handle, a scrollable viewport, and a persisted height. Rationale: the user
  asked to resize each window inside the Dev Loop GUI up and down; the existing
  panels were content-sized and several embedded views had fixed heights.
  Context: `issue-f34aecfb16ba`.

- 2026-12-07 — Add a visible `Restart GUI` action that reloads dashboard code by
  cleanly detaching and re-executing the same dashboard command after releasing
  the singleton lock. Rationale: users need a direct way to apply dashboard
  updates without shutting down the dev-loop or disturbing live game
  processes. Context: `issue-f34aecfb16ba`.

## Python dashboard boundary

- Python owns the standalone coordinator dashboard presentation, process
  discovery view, and requests sent to dev-loop daemons.
- The dashboard is a view and control client. The single dev-loop daemon remains
  the source of truth for its checkout's builds, active runs, instance
  manifests, and actions. The coordinator dashboard reads the main checkout
  and every valid lane listed in `.dev/agent-lanes/`; it does not merge their
  run manifests or build state.
- The main checkout owns one visible coordinator dashboard process. Starting,
  ensuring, or running an agent lane never opens another dashboard. The shared
  view reconnects to each checkout's existing daemon and can restart without
  stopping a daemon or game process.
- The dashboard is separate from the build/run daemon's lifetime. Closing the
  window closes only the view.
- Python is suitable here because dashboard layout, status formatting, and
  process orchestration do not run in MiMITA's fixed-tick gameplay path.
- Dashboard animation and refresh work must remain bounded and must not delay
  daemon controls or build activity.
- Saving a dashboard Python file does not update code already loaded in a
  running dashboard process. Applying a dashboard edit may restart the
  dashboard view; it must reconnect to the existing daemon and preserve the
  game/server processes.
- Saving daemon code also does not hot-reload the running interpreter. Daemon
  source changes use the controlled restart and source-identity contract in
  `docs/specs/dev-loop/dev-loop.md` sections 19.2 and 19.3. Arbitrary in-place
  module reload is not required.
- JSON remains appropriate for configuration and data. Python owns dashboard
  behavior and layout; this does not make Python a replacement for the game's
  JSON-defined GUI presentation or C++ gameplay owners.

## Collapsible sections

Every major dashboard section is collapsible: build cards, WHOLE-GAME DLL BUILD
QUEUE, CHECKOUTS AND AGENT LANES, MIMITA PROCESSES, RUNTIMES, and LIVE BUILD AND
LOOP OUTPUT. Each header is a toggle with a visible `[-]`/`[+]` marker and stays
visible while its body is hidden. Collapsed sections keep their last header
summary but skip body rendering. Open/closed state persists in
`.dev/dashboard-ui.json` under `collapsed`, keyed by a stable section id. Toggling
a section must not stop the daemon or any game process.

Every major section, including COORDINATION, has a visible bottom drag handle
that changes its vertical viewport height independently. The viewport is
scrollable when its content is taller than its saved height; the outer dashboard
continues to scroll between sections. Panel heights are clamped to 72–1400
pixels and persist in `.dev/dashboard-ui.json` under `panel_heights`, keyed by
the same stable section id. A missing or invalid saved height uses the section
default, and an out-of-range value uses the nearest clamp. Resizing one section
does not change another section's height, collapse state, data refresh, or
process/build authority. The handle is hidden while its section is collapsed
and returns when expanded. The user can resize the top-level window
independently.

Acceptance: drag every section taller and shorter; verify each section's
overflow scrolls without moving the outer page, while the outer page still
reaches every section. Collapse and expand a resized section, close/reopen the
dashboard, and verify its height and collapsed state persist without overlap or
loss of content access.

The RUNTIMES section lists each independent runtime's id, launch mode, map,
server/client liveness, port, pinned generation, and journal, with Stop and
Reload actions and a Start runtime control.

## Coordination panel

The dashboard has one collapsible `COORDINATION` section in the main
dashboard. It is a read/write view over the shared coordination brain; the
brain remains the source of truth.

The section shows:

- a summary of active agents, open issues, active leases, and unread messages;
- the current focus (highest-priority open issue);
- each agent's name, status, last-seen age, task, issue, phase, current
  activity, paths, build ID, game generation, run ID, blocker, wait reason, and
  next step;
- each active work session's start, current phase, elapsed milliseconds, and
  per-phase totals where available;
- recent coordination messages with sender, recipient, kind, subject, body,
  timestamp, read state, and thread;
- open issues and recent decisions/notes.

The panel must not mark messages read while rendering. Message delivery still
occurs at the recipient's next activation or bounded `wait`; the panel must not
claim that a displayed message was seen by an idle agent.

The human may send a message to `all` or one registered agent from the panel.
The message is written through the coordination brain with sender
`human-dashboard` and is displayed immediately. The panel must validate the
recipient, record the audit event, and disable sending when the brain is
unavailable. It must not register the dashboard as an AI agent.

Rendering is bounded and cached: at most 50 agents, 80 messages, 100 issues,
30 notes, and 15 decisions per refresh. A missing or unavailable brain shows
`coordination unavailable`; build and process controls remain usable.

The section is a checkpoint view, not private chain-of-thought. It shows only
reported activity, messages, notes, decisions, and issue state.

## Checkout and process visibility

Show the main checkout and each registered lane in a compact overview. Each
row identifies its checkout/lane and shows build state, active build phase and
elapsed time, plus server and client counts. A registered lane whose daemon is
absent is `not started` or `unavailable`; a daemon whose saved status timestamp
is older than six seconds is `stale`. Keep other checkout rows visible when a
lane cannot be read.

Build, Launch, Server, and Client actions target the checkout/lane row's own
authenticated daemon. Never route a lane action to the main checkout by
default. Per-instance actions remain scoped to their owning run.

The process-panel **Start client** control starts a managed client without a
server when no healthy primary server is active. It omits the room/connect
arguments in that case, keeps the client's journal and process controls, and
reports the client as standalone. When the primary server is healthy, it
continues to connect the client to that server. The control label states this
fallback.

The dashboard presents two distinct groups:

1. **Active-run instances:** processes listed in the active run manifest. They
   use stable run-local instance IDs and the lifecycle/status rules in
   `multi-instance.md`.
2. **External MiMITA processes:** matching processes not listed in the active
   run manifest. Show these separately; do not assign them a run ID, instance
   ID, run journal, or active-run count.

For each process row, show the best available role, PID, process start time,
state, executable path, and identity evidence. Show build identity, command
line role evidence, journal, console/window status, and connection target only
when that information is actually available. Unknown values remain unknown;
the dashboard must not infer a healthy client from process liveness.

Classify a process as MiMITA only when its executable identity matches a known
MiMITA executable. Classify its role only when role evidence is available, such
as an explicit server command-line marker or matching run/journal identity. A
candidate without enough evidence is labeled unverified and must not be
presented as a confirmed client or server. Unrelated processes must not be
shown as MiMITA based only on a window title or a similar process name.

External rows never become active-run instances through discovery. A later
explicit launch creates a new managed instance through the normal dev-loop
launch path; discovery itself does not adopt or relabel an external process.

### R-DASHBOARD-PROCESS-SELECT-01 - Select all visible process rows

The MiMITA processes panel offers Select all. It checks every currently
displayed process row using the existing identity-based checkboxes. It does
not stop or restart processes. New rows arriving after selection remain
unchecked. Removed or replaced identities lose their selection on refresh.
Stop selected retains its existing identity checks and per-target results.
Single-process actions require a single selected process.

Good event: `dashboard.processes.select_all` records displayed and checked
counts. Bad events include a count mismatch or a process-control request
triggered by selection alone. Acceptance is a fresh dashboard click with all
displayed rows checked and no stop or restart request.

Decision 2026-12-20, context `ctx-c6ffdbbc438d`. Reuse row checkboxes so
existing stop validation remains authoritative. A persistent select-all mode
could silently select newly launched processes, so selection applies only
to the current rows.

### Refresh and running-process list

- The process panel has a visible **Refresh** button. Pressing it starts a new
  process scan immediately, without restarting the dashboard or dev-loop
  daemon.
- The panel also refreshes automatically. Keep one shared freshness indicator
  for the dashboard with a UTC ISO 8601 last-read timestamp and a monotonically
  increasing GUI refresh number. Increment the number after each successful
  status-provider read so a user can see the view updating while idle. Do not
  show separate last-updated timestamps for each checkout or process scan.
- Label the build data source as the main dev-loop status response and identify
  the run `events.jsonl` path used for loop activity. Keep build status data
  distinct from journal events and do not imply that the refresh number counts
  build lines.
- Show the total unique live MiMITA process count beside the shared indicator.
  If a process scan fails, show the error and keep the last successful list
  marked stale until a scan succeeds.
- Show the live root-checkout dev-loop daemon count and its verified PIDs in
  the MIMITA PROCESSES summary, with `expected 1` and an explicit duplicate
  warning when more than one matching daemon is alive. If daemon enumeration
  fails or command-line identity cannot be verified, show `count unknown` and
  the bounded scan error; never display an inferred zero. Discover daemons
  through native Windows process APIs rather than a PowerShell/WMI or optional
  package dependency, and match the checkout script path plus daemon role.
- Show root dev-loop whole-game DLL progress separately from the launcher/EXE
  build in a large queue panel. Show the current generation, source generation,
  attempt ID, revision, attempt start time, current phase, and an ISO 8601 `as of`
  timestamp. The root worker builds one game DLL at a time; edits during an
  active build coalesce into one next generation. Do not count coalesced
  request IDs as separate DLLs.
- During dependency scanning and compilation, show resolved source units over
  the worker's source total, with a percentage derived only from that
  denominator, and currently compiling source paths. During compilation, the
  prominent attempt line shows actual compiled source units and pending compile
  tasks; do not use elapsed seconds or the whole source count as the compile
  denominator. Show link,
  validation, publication, and runtime activation as named phases without
  inventing percentages for them.
- Explain `[CXX]` as compiled and `[SKIP]` as an existing dependency-clean
  object reused. Do not describe an object skip as a `ccache` hit. Show
  the source revision, changed paths when the matching change report exists,
  and published generation plus DLL SHA-256 after publication. Do not imply
  the dashboard knows an agent's natural-language change description unless
  it was explicitly written with `devscripts/build-note.py`. Show agent notes,
  changed paths, latest per-file results, dependency-check time, compiler queue
  wait, progress-write time, output-handler time, and the phase breakdown when
  the corresponding data is available. The dashboard reads the bounded live
  progress file; it does not parse the full per-attempt timing stream during
  refresh. Runtime activation is shown only when confirmed by the instance
  journal.
- The process list contains only processes confirmed alive by the current
  successful scan. Once a process exits, remove its row. Do not show an exited
  server as `stopped` in this live process list; keep final lifecycle history
  in the run manifest/journal and runtime summary instead.
- Count unique PIDs, so a run-owned instance and its matching OS process appear
  once. If enumeration fails, show the scan error; do not report zero or
  replace the last known list with an empty result.
- Each live process row has its own checkbox. Keep checked state attached to
  process identity (PID plus process start time) across refreshes. Remove the
  selection when that process disappears or its identity changes.

## Process controls and feedback

- Active-run instances use the start, stop, and restart controls defined by
  `multi-instance.md`.
- A verified external MiMITA process may expose **Stop**. Recheck its PID,
  process start time, executable identity, and role evidence immediately before
  acting so PID reuse or a changed process cannot redirect the action.
- **Stop selected** applies to every checked, currently running, verified
  process. Report a result per target; a failed stop of one process must not
  prevent attempts on the remaining checked targets.
- Keep **Start server** and **Start client** as type-specific launch actions.
  The running-process checkboxes do not start already-running processes.
- **Launch latest stable MiMITA.exe** is the quick-entry action: close existing
  same-checkout clients, then immediately open exactly one fresh client from
  the latest valid published build, even if newer source edits are waiting to
  build. Do not queue or wait for a build from this button; use **Build** for
  that. Retain a healthy matching server; replace it only when normal
  build/configuration checks require it. Use **Start client** to add another
  client without replacing the current clients.
- Stopping an external process targets that MiMITA process only. It does not
  close or terminate the terminal, shell, or unrelated parent application that
  launched it. External processes are not restartable through the active run
  unless a future specification defines a safe way to reconstruct their
  launch configuration.
- An unverified candidate has no Stop or Restart action. Show which identity
  evidence is missing.
- Preserve row selection by stable process identity across dashboard refreshes;
  do not silently retarget an action when rows move or disappear.
- Show each control request as sending, accepted/queued, completed, rejected,
  or failed. Keep the request ID and reason visible until the result is clear.
  Acceptance means the daemon queued the request; completion requires an
  observed result.
- For Stop, report success only after confirming that the selected MiMITA PID
  exited. If it remains alive, show the failure reason and current identity.
- Record request ID, target identity, action, result, and reason in the
  dev-loop journal using categorized structured events. Never claim that an
  external process has a per-run journal when it does not.

## Acceptance

- The Refresh button starts a scan immediately. Automatic scans update the
  same process count and shared freshness display in place; while the dashboard
  is open, the UTC timestamp and refresh number advance even when build state
  is idle.
- The main checkout and every registered lane remain visible with a clear
  live, stale, unavailable, or not-started state. Build phase and elapsed time
  update while a build runs.
- With no running MiMITA processes, the panel says `0 running MiMITA
  processes`. A stopped server row disappears from the live list.
- Checked rows can be stopped together. Each target has a visible result, and
  the existing Start server and Start client controls remain available.
- A separately launched MiMITA client with verifiable executable and role
  identity appears as external with its PID; an unrelated application does not
  appear as MiMITA.
- A verified external process can be stopped without closing its terminal or
  affecting unrelated MiMITA processes. The dashboard confirms the selected
  PID exited or gives an actionable failure.
- An unverified candidate is clearly labeled and cannot be stopped from the
  dashboard.
- External processes never enter the active run manifest or its server/client
  counts.
- Dashboard restart reconnects to the same daemon and refreshes current status
  without restarting healthy game processes.
- Ensuring or starting multiple agent lanes leaves exactly one dashboard
  window. Each lane can be built, launched, or used to start a server/client
  through its own daemon.
- Process rows identify their lane, role, PID, state, and connection target
  when known; a process without role evidence remains unverified.
- Daemon source changes are distinguishable by source identity after its
  controlled restart; no claim of in-place Python hot reload is made.
- The COORDINATION section shows active agents, current task/issue/phase, files,
  build/run, blockers, wait reasons, next steps, recent messages, and open
  issues without blocking the dashboard.
- Rendering the coordination section does not mark agent messages read.
- A human can send a message to `all` or one registered agent; it is written
  through the brain, appears immediately, and is delivered at the recipient's
  next activation or bounded wait.
- A missing coordination brain shows an unavailable state while build and
  process controls remain usable.
- Every fresh dashboard session reports its selected font family. When Tk lists
  MingLiU, the dashboard uses it rather than falling back because private font
  registration returned zero.


## Single dashboard and explicit terminal relaunch (2026-11-15)

- A normal or scripted invocation must not create a Windows Terminal window.
- The dashboard is opened in place, or an existing dashboard is reused.
- Only an explicit `--relaunch-terminal` (or explicit environment opt-in) may
  start Windows Terminal.
- Before relaunching, the entry point checks for an existing dashboard PID and
  attaches/reuses it.
- AI command/scenario calls must not create a second dashboard or a per-command
  console window. While `dashboard_required=true`, they ensure the one existing
  coordinator dashboard is present and reuse it.
- Acceptance: repeated `python devscripts/dev-loop.py --command ...` calls leave
  exactly one dashboard and no additional Python/Terminal windows.

## Decision log

- 2026-12-20 — The dashboard exposes a SCRIPT JOBS panel mirroring root
  dev-loop job records (owner, PID, start time, status, exit code, command),
  selected-job combined stdout/stderr tail, and identity-checked Stop for
  active jobs. Rationale: a background script must be observable and stoppable
  from the single management surface without opening a console window. Rejected:
  per-job popup consoles/terminals (focus stealing) and log-only CLI inspection
  (no live GUI visibility). Falsifiable check: `dashboard.session.started`
  succeeds with the jobs section, a running job's new output appears in the
  panel on refresh, and Stop sends `stop-job` with the selected `job_id`.
  Context `ctx-73f37cef7bad`.

- 2026-12-12 — Select MingLiU from Tk's available family list after creating
  the root window, even when `AddFontResourceExW` returns zero. Rationale: the
  configured font file exists, but Windows already exposes MingLiU to Tk and
  the private registration call returns zero; the current conditional therefore
  incorrectly selects Courier New. Falsifiable check: a fresh dashboard
  session reports `font_family=MingLiU` and the visible window renders the
  dashboard text in that face. Context: issue `issue-6772ff949164`.


### R-DASHBOARD-CRASH-01 - Explain unexpected game exits

The dashboard shows the latest unexpected exit, its observed failure and the
confidence of any causal explanation. A Crash details control opens a readable,
copyable report with available stack, allocation location, memory, recent
operations, dump outcome and artifact paths. Missing fields are explicitly
unavailable. Normal exits and requested stops remain identified as such.
The dashboard reads the exit report and never infers a root cause from the
last ordinary event. Rendering the report must not block the polling thread.

Good events are a visible report matching the persisted incident evidence and
an explicit unknown-cause display for external termination. Crash details show
the exact saved report fields, including unavailable values, and offer copyable
evidence paths. A recovered earlier failure is labeled recovered and never
presented as the cause of a later exit. Bad events include claiming a proven
cause from a preceding symptom, hiding a failed dump, displaying a reconstructed
summary instead of the saved report, and uncopyable evidence paths. Acceptance
requires a controlled crash report and a visible Windows dashboard review,
plus formatter tests for missing evidence.

Decision 2026-12-20, issue issue-7508a39c4d54, context ctx-b8897aa79f21.
Use the existing exit report and a separate details window to keep the
dashboard compact while making evidence available for people and agents.

Decision 2026-12-20, issue issue-7508a39c4d54 (user additions): Crash details
must show the exact saved report fields (including unavailable values), expose
copyable evidence paths, and label a recovered earlier failure as not the exit
cause. The details control is bound to the newest persisted exit report even
when the visible queue panel does not re-render.


Decision log 2026-12-20, issue-2791810bc8df, context ctx-871d244ed309:
The build queue card must expose the actual build phase, elapsed clocks, last
completion, heartbeat age, request/attempt IDs and published generation
separately so a fresh heartbeat with stalled completions or a recovered orphan
attempt is visible without guessing. Tests in test_dashboard_build_state.py
cover stale frozen clocks, explicit unknown values, in-flight capacity
warnings, request/attempt identity and published generation.

### R-DASHBOARD-BUILD-REQUEST-01 - Build request attempts

The dashboard shows recent build control requests with UTC ISO 8601 attempt
timestamps, attempt numbers, elapsed seconds, status and reason. A failed
connection before sending is retried up to five times with bounded backoff.
A daemon acknowledgement means queued, and final acceptance or rejection is
reported separately when available. A failure after sending has an unknown
outcome and must not automatically submit a duplicate build. Rejections are
terminal. Existing approval and root dev-loop build authority remain required.

Good events: build.control.attempt, build.control.acknowledged and
build.control.result carry the request identity and reason. Bad events include
duplicate dispatch after an ambiguous send and missing rejection reasons.
Acceptance requires a refused connection followed by recovery and a visible
history entry, plus terminal rejection and ambiguous-send checks.

Decision log 2026-12-24, context codex-build-request-status-user-20261224:
Reuse the existing control path and dashboard. Retry only before sending because
the current daemon has no durable duplicate suppression. Preserve uncertainty
after a send and show it in the history.

Decision log 2026-12-24, context codex-timeout-trace-user-20261224:
Provide a launcher request entry point that reports the local health probe
phase and invokes the existing approved dev-loop request once. A healthy
watchdog probe can coexist with an unreachable client endpoint in a different
execution environment. The entry point cannot repair network isolation and
must preserve the dev-loop's approval and retry authority.

  Decision log 2026-12-24, context codex-dev-loop-connectivity-20261224,
  issue-80dfb9ab9c5c: Use the authenticated health action for readiness.
  A full status response contains the growing state document and can fail
  independently of the health endpoint. Readiness requires the returned daemon
  PID to match the state file. Report the failed control phase when health
  fails. Keep dispatch on the existing approved build path. Historical
  endpoint-unavailable records lack phase evidence, so process isolation
  remains unconfirmed. Acceptance requires health and status to be
  distinguishable and an unreachable endpoint to refuse duplicate startup.

  Decision log 2026-12-24, context ctx-1e116fe90393, issue-80dfb9ab9c5c:
  The user identified the execution access mode as the difference. The earlier
  ChatGPT session (reported as GPT 6 Luna medium) lacked access to the local
  daemon and reported a TCP connect timeout. The full-access Codex session
  reached the watchdog's daemon at 127.0.0.1:58673 (PID 24232) and received
  authenticated health and status responses. A newly approved launcher request
  later completed through the root dev-loop. Treat access mode as the reported
  explanation for the earlier failure. The restricted session's exact network
  policy was not independently inspected.

  When a local probe times out, report the phase and check the execution
  environment's access to the checkout and loopback endpoint. If access is
  unavailable, use an authorized host/Codex session for the request. Preserve
  the same daemon, build approval and root dev-loop authority. A successful
  watchdog probe alone does not establish client access.

### R-DASHBOARD-BUTTON-01 - Button outlines and pointer feedback

Dashboard buttons, including section toggles, have a visible outline using
the selected theme's border color. In the default black and red theme, the
outline is red and the background changes from RGB (0, 0, 0) to
RGB (40, 40, 40) while the pointer is over the button. Leaving restores the
normal background. Disabled buttons remain disabled and do not show hover.
Keyboard focus remains visible.

Decision log 2026-12-24, user dashboard button request. Use the shared button
helper and theme colors so section toggles match other buttons. Acceptance
requires observing the outline and hover/leave transitions in the dashboard.

R-DASHBOARD-BUTTON-01 requires a two-pixel rectangular border around the
entire clickable widget, including padding. The border and text retain the
theme color during pointer entry, press and exit. Keyboard focus is indicated
by underlining the focused button label. The option selector and process
selectors use the same border thickness.

### R-DASHBOARD-SCROLL-01 - Pointer-owned scrolling

The nearest scrollable viewport under the pointer owns each wheel event.
A section viewport scrolls independently of the outer dashboard, including
when the section reaches its limit. Outside a section, the outer dashboard
scrolls. Nested text views and lists take precedence over their containing
section. Hovering any part of a viewport highlights its associated scrollbar.
Leaving restores the normal scrollbar appearance. Wheel events must be
handled once, with small consistent increments and no outer-page movement
while an inner viewport owns the event.

Decision 2026-12-24, user pointer-scroll request. Resolve ownership through
widget ancestry so clipped areas and nested views follow the visible widget.
Good evidence is the inner viewport moving while the outer offset stays fixed,
and the matching scrollbar highlighting. Bad evidence is double scrolling,
scrolling a covered viewport, or a large jump from a single wheel notch.

### R-DASHBOARD-BUILD-OVERVIEW-01 - Build overview and navigation

The first visible build panel shows the published generation, the generation
currently building, status, elapsed time, phase, and a live progress bar.
Failed is red, building is yellow and published is green. Use measured phase
progress where available and an indeterminate indication otherwise. A completed
publication stays at 100%. Technical details remain available in collapsible
sections. Each section can be resized independently in width and height and
retains its size and collapsed state across dashboard restarts.

Ctrl+wheel scrolls the nearest hovered viewport horizontally. The wheel alone
retains its existing vertical behavior. Ctrl+left-drag pans the hovered
viewport in both axes in the direction of the pointer. Normal clicks and
resize handles retain their existing behavior.

The host box shows live active C++ translation units / maximum compile jobs,
the admitted capacity, host CPU and RAM utilization, and the three highest CPU
and RAM process users with names and PIDs. Active units come from the worker's
active source list, capacity from its jobs field, and the hard maximum is ten.
Idle or stale progress must never be shown as active jobs. Missing samples are
labelled unavailable. Process CPU is normalized to whole-host capacity.

Good evidence is a visible status transition and increasing measured progress,
active source counts matching the worker snapshot, and independent resizing
and panning in both directions. Bad evidence is historical capacity presented
as live activity, fabricated percentages, or normal clicks and wheel events
being intercepted. Compare displayed CPU/RAM and process rows to the sampled
snapshot. Build admission should aim for ten jobs where resources permit and
reduce concurrency under sustained pressure.

Decision log, 2026-12-27. User dashboard clarification
`codex-01a2b83f-e13e-7320-bbe3-54bafafdda22-dashboard-answers` requests a
compact build view, independent panel sizing and resource-aware concurrency.
Use the existing worker progress and resource sampler rather than a second
build-state owner. Verify the displayed active count against active sources
and exercise the controls in the live Tk dashboard.

The worker samples pressure every five seconds during compilation. Two
consecutive CPU samples at or above 90% reduce the admission limit by two
slots. Two samples below 75% restore up to two slots within the memory and
configured limits. Below 512 MB available RAM, admit one slot and interrupt
up to two of this worker's active compiler processes per sample while keeping
one running. Interrupted translation units are retried after admission and
partial outputs are removed. The limit never exceeds ten. Other processes
remain outside the worker's control.

### R-DASHBOARD-ICON-01 startup clarification

Decision 2026-12-29, dashboard shortcut investigation. Windowless Python may have no standard streams. Dashboard startup must tolerate missing console streams. A fresh windowless launch should emit dashboard.session.started and show a titled window.

The dashboard startup regression check launches the real dashboard with
windowless Python and absent standard streams. It requires a new session event
and a visible window owned by the launched PID. It fails on early exit or
timeout and preserves diagnostic evidence. When a dashboard already exists,
the check reports that a fresh launch was not tested and leaves it alone.
The check closes only its own dashboard process. This check covers dashboard
startup; the separate dashboard launch check covers launching the game.
Run `python devscripts/check-dashboard-startup.py` for the Windows live check
when no dashboard is open. Windows CI runs
`python -m unittest discover -s devscripts/quality -p test_dashboard_startup.py`
to guard the missing-stream failure on every pull request and mainline push.

Decision 2026-12-29, dashboard startup regression follow-up. The user requests
coverage to prevent recurrence. Use the existing session event and window
identity to verify startup. A terminal helper unit test alone cannot establish
that Tk appeared. Check that a missing-stream exception fails the live check.

### R-AGENT-OPERATOR-01 / R-AGENT-EVIDENCE-01 multi-client and rotated journals (2026-12-31)

Context `issue-d5ea6b6b7baf`, `issue-e69e3db5d882`. Evidence packets read sealed
`events-*.jsonl` rotation segments before the active `events.jsonl` and assign a
monotonic combined line per instance so waits/correlation survive 100 MB
journal rotation. GUI owner mappings cover Map Editor Part Actor/Play Test/
Add Script/Open Script/collision buttons, `actorfield_*` focus events and code
editor close/run. The bounded operator accepts per-step `client`,
`visible_clients`, `record_clients`, caches journals incrementally, enqueues
through the existing dev-loop command queue, and supports `--resume` for
already-evidenced steps. `agent-clip.py --client` restricts sampled frames to
one client. Good evidence: 35/35 operator steps and two-client pose comparison
on generation 1775; bad evidence: a rotated journal hiding command events, a
`target_missing` click, or treating sampled frames as continuous video.
Proof: `docs/evidence/primitive-actor/20261231-bounded-operator-primitive-actor-proof.md`.
