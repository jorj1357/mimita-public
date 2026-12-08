# Git-inspired issue mergeability proposal and isolated-run failure recurrence

- Date: 2026-12-08
- Task ID: session-4562d7f491ea
- Session ID: session-4562d7f491ea
- Owner: agent-mimita-overseer
- Scope: append-only issue discussion/evidence; no source or config edits.

## Findings

- Added a Git-inspired issue-flow proposal to issue-a07a25102c92: keep the immutable human report and append-only forum, and project task ownership, overlap/conflict warnings, review state, decisions, and proof into a compact mergeability view. Reuse existing leases, conflict events, issue decisions, and proof tasks instead of creating another authority. The user request is preserved verbatim in shared context ctx-c90412883ae8.
- `python devscripts/dev-loop.py --list-test-runs --json` reported 29 isolated runs on 2026-12-08: 20 failed, 8 stopped, 1 online. Failed modes were Rocket League Free Play (13), RL roof dribble (3), wheel-less rigid-body settling (2), settling fuzz (1), and RL ball handoff (1).
- Inspected run 20261208_065400: server PID 15936 failed before `logger.started`, server journal was 0 bytes, and the run used executable build identity `2026-12-06T19:03:00.569282Z:932e6f5d...`. No runtime behavior proof exists for that run.
- Appended the recurrence to existing issue-13e207f5b05a. The compact list does not expose individual failure messages, so it is unknown whether all 20 failures share the `logger.started` cause.

## Next steps

- Test/dev-loop owner: inspect failed run manifests and preserve launcher output and pre-cleanup exit data to identify the first startup failure.
- Issue workflow owner/reviewer: compare the Git-inspired proposal against existing issue threads, leases, conflict records, and proof views; keep follow-up unowned until accepted.

## Evidence

- `devscripts/dev-loop.py --status`: published build is stale; root run `20261208_052752_01` remains running on `rl_arena` / `vehicle_freeplay`; game build status is failed.
- `devscripts/evidence-watch.py list --json`: current online Rocket League run uses the older executable identity above; this does not validate the failed isolated probe.
- Existing issue threads: issue-a07a25102c92 and issue-13e207f5b05a.


