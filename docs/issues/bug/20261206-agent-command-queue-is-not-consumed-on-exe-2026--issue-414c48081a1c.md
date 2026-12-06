# issue-414c48081a1c: Agent command queue is not consumed on EXE 2026-12-06T14:16:35 in isolated runs

## Human report (verbatim, immutable)

> Observed 2026-12-06T18:18-18:25Z: two isolated payload runs (20261206_181806, 20261206_182126) on EXE 2026-12-06T14:16:35.666221Z + generation 1067 received queued player_control ai commands in .dev/agent-command-*.jsonl but the client journal contains no dev-loop.command.* events and no player.control.mode; direct dev-loop --command returned delivered=False.

