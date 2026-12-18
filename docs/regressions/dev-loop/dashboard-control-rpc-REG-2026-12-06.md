# Dashboard Launch Failed While Dev-Loop Control RPC Was Unresponsive

- Recorded: 2026-12-06
- Status: RECOVERED, THEN RECURRED 2026-12-06T18:43Z — the daemon RPC
  unresponsiveness repeated during a saturated game-DLL build and the daemon
  and client exited with code 1. The exact daemon exit cause remains
  unresolved; the repeat GUI check is now automated.
- User report: “can u  launch mimita thru the dashboard on screen and trace why itsn ot working and when u figure it out  add to accumulatd knowledge somehow  exaactl what why brkoe  how u fixed it  and then a test that we run each time afterawrd to prove that it isnt broken whewn we do gui tests”
- Issue: [issue-601b415c9ecc](../../issues/bug/20261206-dashboard-launch-failed-while-dev-loop-control-r-issue-601b415c9ecc.md)
- Related contract: [Launch feedback and diagnosis](../../specs/dev-loop/launch-feedback.md)

## What happened

The on-screen Coordinator Dashboard initially showed no live MiMITA processes.
Clicking **Launch latest stable MiMITA.exe** returned:

```text
Launch failed: ack 2042 ms · client not started · readiness 2.04s
```

The dashboard's dev-loop daemon was PID `28496`. From 18:10:53Z through
18:12:14Z, the watcher repeatedly reported:

```text
dev-loop daemon health=unresponsive ... reason=authenticated status request failed
dev-loop daemon health=blocked ... reason=active game run or build; preserved
```

This identifies the first failed step: the dashboard's request/control path did
not receive a healthy authenticated response from the daemon. At this point,
there was no evidence that the selected executable itself had failed to start.

## Cause and recovery

**Observed:** PID `28496` exited normally at `2026-12-06T18:12:19.670Z`, but
the exit report says `caller unknown`. The watcher started PID `31168`, detected
that the on-disk `dev-loop.py` hash (`8bbe25fb4d37…`) differed from the loaded
daemon hash (`5beaea171735…`), then replaced it with PID `22996` using the
current source hash. The immediate launch failure was a daemon control-RPC
failure while the watcher was preserving an active run/build.

**Most likely explanation, not proven:** the stale loaded daemon was associated
with the repeated authenticated status-RPC failures. No evidence identifies
what made the RPC fail or why PID `28496` exited. Do not record the hash
mismatch as the proven internal cause.

**Recovery performed:** no game source or build setting was changed. The
existing watcher replaced the exited/stale daemon while preserving the launch
path. After recovery, clicking the same dashboard button was accepted in
`68.9 ms` and completed successfully in `16,057.8 ms`.

## Verified successful launch

- Run: `20261206_181335_01`
- Dashboard request: `dashboard-4d6b4f8a`
- Daemon: PID `22996`
- Selected artifact: `2026-12-06T14:16:35.666221Z`
- Build ID: `2026-12-06T14:16:35.666221Z:904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4`
- Mode/map: Vehicle Arena — Rocket League Free Play / `rl_arena`
- Server/client: PIDs `16740` / `10596`; `run.json` recorded both online with
  the same build ID.
- Launch timeline: `request_accepted` 68.9 ms; artifact validation succeeded;
  server logger and gameplay readiness passed; client logger readiness and
  connection passed; build identity matched; `complete/succeeded` at 16.06 s.
- Client journal: `logs/2026-12-06/20261206_181335_01/client-01/events.jsonl`.
  It recorded `network.client.snapshot.applied` after connection.
- Server journal: `logs/2026-12-06/20261206_181335_01/server-01/events.jsonl`.
- Visual check: the `mimita.exe` window was brought forward and showed the
  Rocket League Free Play scene on `rl_arena`, including the “Press F to enter
  driver seat” prompt.

The following is separate evidence and did not cause the dashboard RPC
failure: a concurrent game-DLL build failed source-coherence validation because
`src/physics/physical-entity.cpp` changed during that build. It must be handled
under that build attempt's issue; it is not evidence that the selected EXE
failed to launch.

## Later process-discovery recheck

After the visible render check, a later CUA window inventory no longer listed a
MiMITA game window. `evidence-watch list` returned no processes and
`evidence-watch show 20261206_181335_01` reported no running process matched,
while `.dev/state.json` still retained the run ID and old server/client PIDs as
alive/ready. PowerShell CIM process queries were denied and `tasklist` returned
an authentication error in this environment. This does not establish whether
MiMITA exited, was closed, or the process observers failed; the reason is
unknown. The GUI launch and visible render were verified once, but sustained
live-process availability is **not verified**. A current check must fail
closed if the window/process rows are absent or stale, even if the old run
manifest still says online.

## Recurrence 2026-12-06T18:39-18:43Z: RPC failures and daemon/client exit during a game-DLL build

A second dashboard-path launch was exercised to validate the repeat check.

Direct observations:

- The launch request was accepted; the stale EXE was rebuilt first (45 TUs,
  published `2026-12-06T18:38:57.817489Z`, build
  `2026-12-06T18:38:57.817489Z:825327c9...`), then launch
  `2026-12-06T18:39:01.411Z` reached `complete/succeeded` in 11.5 s. Run
  `20261206_183901`, mode 60, `rl_arena`.
- Server PID `30740` and client PID `29224` were online with the same build ID;
  the client journal recorded `network.client.snapshot.applied`; the
  `mimita.exe` window owned by PID `29224` was visible.
- Concurrently another agent (`rl-physics-evidence`) queued game-DLL build
  `build-request-46de88d41507` at 18:39:57 (4 jobs, host CPU 98-100%,
  minimum available memory 596 MB).
- The watcher (PID `22564`) logged authenticated status RPC failures for daemon
  PID `11352` from 18:40:35 through 18:42:55 (23 consecutive), each followed by
  `blocked ... active game run or build; preserved`.
- The build failed at `18:42:56.464Z` compiling `src/audio/music-manager.cpp`
  (`std::string has no member named 'string'` at line 603).
- The client's last journal event is `18:42:56.452Z`; the watchdog observed its
  exit at `18:43:00.931Z` with exit code 1 and no crash artifacts
  (`.dev/last-game-client-exit.json`).
- Daemon PID `11352` exited with code 1 at `18:43:00.938Z`
  (`.dev/last-dev-loop-exit.json`); the watcher restarted daemon PID `9664` at
  `18:43:03.110Z`. Server PID `30740` was retained.
- The same signature occurred earlier: daemon PID `22996` exited code 1 at
  `18:31:05Z` after 152 consecutive authenticated RPC failures
  (`.dev/dev-loop-watch-22564.log`).
- It repeated again: daemon PID `9664` reached 64 consecutive RPC failures by
  `18:53:54Z` and exited code 1 at `18:55:00Z`. The watcher restarted `22536`,
  then replaced it with `28136` at `18:55:11Z` because the on-disk
  `dev-loop.py` hash changed. Three daemon processes exited code 1 in 24
  minutes, each after a run of authenticated status-RPC failures while game
  work was active.

Interpretation, labelled:

- Direct: the authenticated status RPC repeatedly times out while a game-DLL
  build saturates the host and a game run is active; the daemon then exits
  code 1; the client exits in the same second.
- Inference, not proven: the 1 s watcher probe timeout may be too short under
  100% CPU saturation, so `unresponsive` may overstate a merely slow daemon.
  The daemon exit may be an unhandled exception (memory pressure or build
  failure handling), and the client may be terminated as a consequence of the
  daemon exit. Neither is established.
- Unknown: the daemon's exception/traceback. The watcher started it with
  stdout/stderr = `DEVNULL`, so no stderr exists. `dev-loop-watch.py` now
  appends daemon output to `.dev/dev-loop-console.log` so the next exit keeps
  its traceback.
- Direct: after the `20261206_184657` game processes stopped (last server
  event `18:49:54Z`), `.dev/state.json` (updated `18:47:26Z`) still reported
  `run_alive`/instances `online`, so the watcher kept answering
  `blocked ... active game run or build; preserved` and would not repair the
  unresponsive daemon. Inference: stale run state can delay recovery until a
  new daemon rewrites the state; the watcher trusts cached liveness instead of
  verifying the instance PIDs.

`check-dashboard-launch.py --check-only` fails this run (client gone, manifest
offline, no window), which is the intended fail-closed behavior.

## Later launch 2026-12-06T19:03Z: client heap corruption

- Direct: launch `2026-12-06T19:03:03.564Z` succeeded (run `20261206_190303`,
  server PID `3096`, client PID `29888`, visible `mimita.exe` window recorded at
  19:03:13Z, client snapshots applied).
- Direct: the client exited at `19:13:37.721Z` with exit code `3221226356`
  (`0xC0000374`, Windows exception: heap corruption)
  (`.dev/last-game-client-exit.json`). The earlier code-1 exits are a different
  signature.
- Direct: at 19:15 the daemon PID `28136` had 46 consecutive authenticated RPC
  failures and the watcher still reported `blocked ... active game run or
  build; preserved`; `check-dashboard-launch.py --check-only` reported client
  dead, window absent, manifest 270.6 s stale, and the daemon control port
  refusing connections.
- Inference, not proven: heap corruption after a long run can come from a
  stale object/module layout, a signature already recorded for NPC/startup
  crashes (for example `docs/issues/bug/20261203-server-hits-...` and the
  cache-incoherence notes). The next discriminating check is a clean-cache
  rebuild for the current flags identity, then the same launch and
  `check-dashboard-launch.py`.

## Repeat this GUI launch check after each GUI test

### Automated check

`python devscripts/check-dashboard-launch.py` is the executable form of this
check (`--check-only` to validate the newest existing report, `--json` for
machine output). It fails closed on: the authenticated daemon status RPC; a
fresh terminal launch result; all required launch stages without a failure;
the live run manifest with matching server/client build identity; live
server/client PIDs; fresh server/client journals and manifest; a visible titled
window owned by the client PID; and a post-launch
`network.client.snapshot.applied`. Exit code 0 only when every check passes.
Keep the manual steps below for the visual/interactive part.

Run this check after each GUI test that launches or exercises MiMITA, when no
other human or agent run depends on the same checkout clients. The dashboard's
stable-launch button may replace same-checkout clients, so do not use it to
interrupt another active test.

1. Bring **MiMITA Coordinator Dashboard — mimita-v9** to the foreground. Confirm
   it shows one main dev-loop daemon and the intended checkout.
2. Click **Launch latest stable MiMITA.exe** once. Do not click again while the
   first request is queued or waiting for an acknowledgement.
3. Wait up to 30 seconds for a terminal launch result. The bottom status must
   say `Launch succeeded`; the fresh launch timeline must end at
   `complete/succeeded`, not merely `request_accepted` or `client_process_start`.
4. In Process detail, confirm one server and one client are currently `online`,
   their event ages are fresh, and both use the same build ID. Confirm the run
   ID and journal paths match the new launch, rather than a previous green run.
5. Bring the new `mimita.exe` window to the foreground. Confirm the selected
   mode/map is rendered and interactive. Do not accept a covered, hidden, or
   headless window as visual proof.
6. Check the run's client journal for `network.client.snapshot.applied` after
   connection. Preserve the run ID, build ID, launch timeline, and both journal
   paths with the GUI test result.

**Pass:** all six observations succeed within 30 seconds and refer to the same
fresh run/build. **Fail:** RPC timeout, missing terminal report, non-success
stage, stale process rows, mismatched build, absent snapshot event, an exited
client/server, or no visible rendered game window. On failure, stop repeating
the launch button; capture the daemon PID, request/run ID, failure stage/code,
watcher health lines, and report/journal paths in this issue. If the watcher
shows `blocked` or `unresponsive`, record that state and preserve any active
run rather than stopping it just to force a pass.

## Remaining gap

This entry proves one successful operational recovery after daemon replacement;
it does not explain the low-level cause of the authenticated RPC failure or
prove the game process remained available afterward. Keep the issue open until
a later matching failure is either prevented by a reviewed change or the
control path passes repeated GUI checks while the watcher preserves active
runs/builds.
# Recurrence — 2026-12-17

The dashboard session `20261216T203804.416057Z-pid7784-deb6666b`
recorded two `build-or-launch` requests at 19:02:37Z and 19:04:05Z.
Both failed before launch admission after approximately 2.05 seconds, with
`daemon_rejected`, no request ID, and the unhelpful reason `live`. A subsequent
`start-client` also failed. See
`.dev/dashboard-sessions/20261216T203804.416057Z-pid7784-deb6666b/events.jsonl`.

The daemon console separately records an unhandled `No space left on device`
exception in `save_state` for PID 22760 at 13:40:54Z. The watcher log records
failed writes and failed daemon restarts at 13:41Z. This establishes a prior
daemon crash, though the exact origin of the later `live` response is unknown.
The watcher later referenced a missing `dev-loop/events.jsonl` directory.

`--ensure-running --no-dashboard` reported startup at 19:06Z, but
`python devscripts/check-dashboard-launch.py` then failed with WinError 10061
for daemon PID 24408. No new successful launch was proven. The historical
successful check is insufficient for this recurrence. Preserve the console and
watcher logs and verify a fresh successful launch after restoring the daemon.
The observed watcher log was approximately 1.43 GB. Disk space was available
at investigation time, so the earlier disk-full condition is historical.

## Recovery investigation — 2026-12-17

After ensuring the daemon and running the check in the same invocation, launch
`2026-12-17T19:10:30.684Z` reached complete/succeeded with visible client PID
1904 and server PID 24628. Run `20261217_191030_01` has fresh snapshots. The
check still failed because both loaded generation 1354 while current.json lists
1355. The client emitted `game.generation.restored` with reason
`previous_failed_swap`. The fallback is intentional.

The underlying post-build report
`.dev/post-build-verification/game-dll-20261217T012223281788Z-681ec1.json`
shows generation 1355 activated on PID 23624 and produced a first tick and
snapshot. Verification rejected the attempt because initial client PIDs
[23624, 25732] became [23624]. It recorded a failed-swap marker, restoring
1354 as the launch fallback. The reason PID 25732 disappeared is unknown.

Repair requires determining whether 25732 was an intentionally closed client,
a stale inventory entry, or an unexpected crash. Keep genuine unexpected
client loss a failure. Verify the intended live clients individually using
PID-scoped activation and post-activation evidence; handle explicitly recorded
client exits according to the lifecycle contract. Once 1355 is proven healthy,
use the normal verified publication/rollback workflow to clear its failure
marker. The launch check should report the selected fallback and reason while
still requiring the expected selected generation on both processes.

## Permanent source repair — 2026-12-17

The 1355 verification used one client journal while requiring every initial
client PID to remain alive. The report showed 23624 activated 1355 and received
a snapshot; 25732 disappeared. Its exit cause was not established. The verifier
rolled back to 1354, and the dashboard check compared against published 1355
without accounting for the recorded rollback. The separate disk-full daemon
crash remains a resource failure to monitor.

The verifier now checks each live client's PID-scoped journal. An exited client
is excluded only with a matching daemon/run stop intent issued during the
verification. Unexpected exits, missing evidence, and zero remaining clients
still fail. Successful verification retires only the matching failed-swap
marker and preserves it in the last-known-good record. The launch check reports
the selected generation and rollback reason and checks both processes against
that selection. Candidate verification still requires the candidate generation.

Regression tests cover missing per-client evidence, intentional stops, unexpected
exits, marker retirement and selected fallback identity. The live launch check
passed at 19:19:51Z with published/selected/client/server generation 1357, visible
window and five snapshot events. Run `20261217_191951_01`, report
`.dev/launch-reports/2026-12-17T19-19-51.965Z`. The historical 1355 attempt was
not re-promoted. A live multi-client hot-swap with a deliberate stop remains
needed to verify that specific path end to end.
