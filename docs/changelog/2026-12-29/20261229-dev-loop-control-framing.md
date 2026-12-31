# Dev-loop control message framing

## Summary

Read complete newline-delimited control messages across TCP chunks. Report
the failed control phase and recover a connection failure before transmission.
The watchdog retains its existing single-daemon and game-preservation policy.
No game source or GUI event behavior was changed.

## Decision record

- Problem and evidence. A live status response measured 74,949 bytes while
  the old client called recv(65536) once. A command reply can include the
  same state. A prior snapshot succeeded on retry, so the exact cause of the
  earlier failed request remains unconfirmed.
- Options. Retrying every command was rejected because an accepted mutation
  could execute twice. Restarting the game was rejected because the transport
  belongs to the dev-loop and the existing client was healthy.
- Chosen. Use one bounded newline-framed reader for the daemon, CLI, watchdog
  and build-control client. Retry once through the existing recovery path only
  when connecting failed before sending.
- Why. TCP can split a message anywhere, including inside UTF-8 characters.
  The shared reader decodes only after receiving the terminator.
- Falsifiable check. Fragmented 160-KiB UTF-8 responses must decode intact,
  incomplete frames must reject, and a live client snapshot must complete
  without changing the client or server PID.
- Specification. [Control messages and recoverable failures](../../specs/dev-loop/dev-loop.md#control-messages-and-recoverable-failures)
  records the decision under R-DEVLOOP-STATUS-01 and R-DEVLOOP-UNRESPONSIVE-01.

## Changed files

The shared checkout already contained unrelated edits. Only the following
control-transport changes belong to this session.

| File | Before | After |
|---|---|---|
| devscripts/dev-loop.py | `raw = connection.recv(65536)` | `request = receive_control_message(connection)` |
| devscripts/dev-loop.py | `data = connection.recv(65536)` | `response = receive_control_message(connection)` |
| devscripts/dev-loop.py | `[DEV CONTROL] unable to contact daemon` | `[DEV CONTROL] daemon reply unavailable phase=` |
| devscripts/dev-loop-watch.py | `raw = connection.recv(65536)` | `response = receive_control_message(connection, result)` |
| devscripts/dev_loop/control_retry.py | `raw = connection.recv(65536)` | `response = receive_control_message(connection)` |
| devscripts/dev_loop/control_transport.py | No prior text | `def receive_control_message(connection, metrics=None):` |
| devscripts/quality/test_control_transport.py | No prior text | `def test_fragmented_large_reply(self):` |
| devscripts/quality/test_control_retry.py | `return json.dumps(self.response).encode()` | `return (json.dumps(self.response) + "\\n").encode()` |
| devscripts/quality/test_dev_loop_watch.py | `connection.recv.return_value = json.dumps(response).encode()` | `connection.recv.return_value = (json.dumps(response) + "\\n").encode()` |
| docs/specs/dev-loop/dev-loop.md | No prior text | `### Control messages and recoverable failures` |

Current line locations for the changes above

- `devscripts/dev-loop.py` lines 66, 3425, 8982, 10483, 12600–12623
- `devscripts/dev-loop-watch.py` lines 53, 720, 1117
- `devscripts/dev_loop/control_transport.py` lines 1–26
- `devscripts/dev_loop/control_retry.py` lines 11, 134
- `devscripts/quality/test_control_transport.py` lines 1–49
- `devscripts/quality/test_control_retry.py` line 28
- `devscripts/quality/test_dev_loop_watch.py` line 84
- `docs/specs/dev-loop/dev-loop.md` lines 3805 onward

## Evidence

- 28 focused Python tests passed, including fragmented UTF-8 and incomplete
  messages. Python compilation and git diff whitespace checks passed.
- Live run 20261229_172228, client PID 2320 and server PID 19924.
  Daemon PID 24144 answered health in 541 bytes and status in 74,949 bytes.
  `agent.snapshot final-control-check` completed at tick 8792.
- Client journal `logs/2026-12-29/20261229_172228/client-01/events.jsonl`.
  Watchdog log `.dev/dev-loop-watch.log` records the daemon replacements.
- The earlier failure was not captured with a transport phase. No claim is made
  that every unreachable condition has the same cause. OS shutdown, explicit
  stop and a hung process can still interrupt the endpoint.
