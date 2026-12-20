# Dashboard icon and immediate client exit

- Session ID: session-1269bb561d24
- Owner: dashboard-icon-format
- Focus: R-WINDOW-CLOSE-01, dashboard icon
- Status: Source updated, runtime build blocked
- Context: ctx-b8fed5d931fb, ctx-871a16aafbe9, issue-f0b932e4c206

## Decision record

- Problem and evidence: The supplied ICO contained PNG bytes. The user requested immediate process-local exit for X, Alt+F4 and console exit to avoid waiting for shutdown.
- Options considered
  1. Keep graceful teardown - rejected because teardown can hang.
  2. Convert the supplied PNG and use resident process termination for explicit close - chosen.
- Why this option: The icon retains the supplied artwork and the resident window can handle close before another game frame.
- Falsifiable check: Windows loads the multi-size ICO and each delivered close or exit request terminates the exact client PID within 1000 ms.
- Rollback: Revert only this session's changes after checking shared edits.

## Specifications

- `docs/specs/dev-loop/dashboard.md`
- `docs/specs/input/host-window-capability.md`

## Validation

Five focused dashboard tests passed and Windows Tk loaded the converted ICO. The PNG was unchanged. Source diff whitespace checks passed.

Build request `build-request-8715b2f0a69f` was approved. Batch control was acknowledged but never consumed before daemon restarts. Watchdog logs `.dev/dev-loop-watch-26680.log` and `.dev/dev-loop-watch-25020.log` report health timeouts and ambiguous daemon identity with a live run. No new build or runtime proof exists. Preserve the live run and restore a healthy single control endpoint before sealing the batch.

Explicit close discards unsaved state. Windows must deliver the close message for the handler to run. A fully hung window may still need Task Manager End task.
