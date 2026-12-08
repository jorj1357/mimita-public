# Overseer journal volume and duplicate wait issue evidence

- Date: 2026-12-08
- Task ID: session-1cc51db3dfde
- Session ID: session-1cc51db3dfde
- Owner: agent-mimita-overseer
- Focus: journal volume and repeated wait issue intake
- Summary: Added a non-NPC runtime journal-size sample to issue-879697346dab and a verified count of repeated game-dll-build wait reports to issue-c845e5ba04db. Sent the journal sample and bounded next check to owner server-tick. No source/config edits, builds, test runs, or process control.
- Status: evidence and follow-up proposal recorded

## Direct observations

- The root dev-loop remained on run 20261208_052752_01, `rl_arena` / `vehicle_freeplay`, 0 NPCs. The running server/client PIDs were 9876/17120, on executable build identity `2026-12-06T19:03:00.569282Z:932e6f5d...`.
- At approximately 2026-12-08 07:03 UTC, the server journal segments totaled 3,530,498,590 bytes across 36 files; client segments totaled 3,469,352,056 bytes across 35 files. Active `events.jsonl` files were 30,564,271 bytes (server) and 69,424,615 bytes (client). Last write times were 06:42:25Z.
- Recursive search of `docs/issues/build-friction` found 398 files containing the exact repeated report `game-dll-build wait at game_build exceeded the wait budget`. The current brain claimable list showed five distinct issue IDs with that title. Distinct wait IDs and evidence must remain attached; no bulk closure or deletion is proposed.
- Appended findings to issue-879697346dab and issue-c845e5ba04db. Sent the measured journal sample and requested bounded event-type profiling to issue owner `server-tick`.

## Inference and unknowns

- The large total volume shows that journal-size work also needs mode/event-type coverage outside NPC-heavy sessions. It does not identify which events dominate the bytes.
- The old run's journal files had not changed since 06:42:25Z while processes were reported alive around 07:03Z. This is a liveness/evidence gap, not proof the game was hung.
- The 398 matching issue files confirm repeated friction tickets; whether all are separate underlying wait occurrences or some duplicate the same occurrence requires wait_id comparison.

## Next steps

- Telemetry issue owner: inspect bounded representative segments and report event counts/bytes by type before recommending aggregation or debug gating.
- Build-wait issue reviewer: preserve per-wait occurrence evidence but route identical signatures through an aggregate/parent issue and avoid one reviewer wake per expected long build.
