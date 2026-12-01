# Add a persisted all-adapter pause kill switch for automatic agent wake

- Timestamp: `2026-12-01T17:18:00Z`
- Agent: `wake-kill-switch`
- Task: implement the user-requested way to stop automatic agent wake
- Issue: `issue-fda5511c9e63`
- Spec: `docs/specs/dev-loop/agent-wake.md` (Pause and resume),
  `docs/specs/dev-loop/agent-coordination.md`

## Source

- `devscripts/wake_state.py` (new) — one owner for the persisted
  `.dev/agent-wake/paused.json` state and the ephemeral
  `MIMITA_WAKE_DISABLED` override.
- `devscripts/agent-wake.py` — `pause`, `resume`, and `status` commands;
  `pause --cancel-pending`; a paused no-op in `run_once`; a hard `launch`
  backstop; `add` refusal; daemon pause/resume transition events.
- `devscripts/build_friction.py` — `wake_reviewer` stops before queuing when the
  wake queue is paused or coordination is halted.
- `devscripts/agent_coord.py` — public `halted()`; the issue-review scheduler
  and high-priority context wakes stop while paused or halted without advancing
  scheduler cadence.
- `devscripts/quality/test_agent_wake.py`,
  `test_agent_coord.py`, `test_build_friction.py` — focused pause/halt tests.
- `docs/specs/dev-loop/agent-wake.md`,
  `docs/specs/dev-loop/agent-coordination.md` — documented behavior and
  decision log.

## Build

No build. Changes are devscripts, tests, and specs only; no compiler input,
DLL, or EXE was produced.

## Tests

- `python -m unittest devscripts.quality.test_agent_wake devscripts.quality.test_build_friction`
  — 12/12 OK.
- `python -m unittest devscripts.quality.test_agent_coord` — 50/51. The failing
  `test_build_auto_approves_under_idle_host_pressure` expects
  `resource_pressure_idle`, but current code deliberately treats resource
  pressure as advisory and returns `no_peers` (`agent_coord.py:3673-3685`).
  This is pre-existing and unrelated to the wake change.

## Runtime evidence

Live pause/resume in the shared checkout:

- `wake.paused` `WAKE_202ceb1c05e34623b5549f1061a51d22` at
  `2026-12-01T17:16:39.541Z` (reason `live kill-switch verification`).
- `agent-wake.py run --once` returned `{"disabled": true, "reason": "live
  kill-switch verification"}`.
- `agent-coord sync --agent wake-kill-switch` reported
  `scheduled_issue_review: {due: true, paused: true, scheduled: false}`.
- `.dev/agent-wake/events.jsonl` `wake.queued` count stayed 930 -> 930 and
  `wake.launched` stayed 1333 -> 1333 across the paused sync.
- `wake.resumed` `WAKE_131f9d1dc63b48299fce2e09a026703f` at
  `2026-12-01T17:17:20.433Z`.

## Residual notes

- `pause` does not kill already-launched child sessions; `--cancel-pending`
  cancels only queued and claimed requests.
- No game or dev-loop runtime was started or stopped for this change.
