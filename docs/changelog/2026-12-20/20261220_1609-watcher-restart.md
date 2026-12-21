# Watcher restart behavior

- Session `editor-watcher-restart`
- Status source implemented and unit-tested, live restart pending

# Decision record

- Problem and evidence. Restart GUI reloads the dashboard only. The watcher deferred daemon source reload with a live game, leaving the previous build request queued. The watcher PID was inaccessible from this session.
- Alternatives. Forced legacy daemon replacement was rejected because closing a managed game would disrupt the session. Restarting the dashboard alone was rejected because dashboard reloads cannot load daemon code.
- Chosen option. Add the default-on Behavior setting, verified watcher restart, and client handoff for capable daemons.
- Why this option: A watcher can restart independently. A capable daemon can reattach clients using executable and creation-time identity.
- Falsifiable check: Toggle the setting, restart the watcher, and verify the same client PID and creation time after a daemon reload. Observe a build attempt for the queued request.
- Specification `docs/specs/dev-loop/dashboard.md`.

# Changes

| Path | Change |
| --- | --- |
| `devscripts/dev-loop.py` | Verified watcher restart and client handoff |
| `devscripts/dev-loop-watch.py` | Apply restart policy and preserve supported clients |
| `devscripts/dev_loop/gui.py` | Behavior menu and watcher restart action |
| `devscripts/dev_loop/cli.py` | Restart watcher argument |
| `devscripts/dev_loop/client_handoff.py` | Client identity and handoff helpers |
| `devscripts/dev_loop/watcher_behavior.py` | Persistent default-on policy |
| `devscripts/quality/test_dev_loop_watch.py` | Policy and handoff checks |
| `devscripts/quality/test_build_coordinator.py` | Restart safeguards |

# Verification

- 63 focused tests passed.
- `--restart-watcher` failed safely because PID 26776 was unavailable to this session. No verified watcher was stopped.
- The live daemon does not advertise handoff support. Build request `build-request-0e75c6d12566` remains queued with notification pending. No new build attempt or GUI restart was verified.
