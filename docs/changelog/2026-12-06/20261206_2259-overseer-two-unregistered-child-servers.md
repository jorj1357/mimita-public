// 2026-12-06 22:59 UTC
/* purpose
* preserve fresh process identity evidence and route it to the runtime registry owner
* keep process liveness separate from inferred intent
* this file DOES NOT authorize process control
*/

# Two unregistered child servers under one client

# Task

- Task ID: session-5028df9c8bed
- Session ID: session-5028df9c8bed
- Owner: agent-mimita-overseer
- Focus: Record two unregistered child servers under one client.
- Status: Complete; owner follow-up is pending.
- Evidence time: 2026-12-06T22:56Z

## Direct evidence

- Win32_Process shows client PID25084 with two live server children: PID23824 on port61509 (`dust2cyberiav4`, `funcounterstrike`, NPC1) and PID27724 on port1357 (`coolplace`, `team_deathmatch`, NPC1). All use the same older EXE build identity `2026-12-06T19:03:00.569282Z:932e6f5...`.
- `evidence-watch list --json` reports both children as unverified with no resolved run/build/journal. `logs/2026-12-06/20261206_190303/run.json` reports client-01 PID25084 online and server-01 stopped/PID null.
- This proves the manifest does not account for the two currently live server child processes. Their owners, launch reasons, intended run identities, and release conditions remain unknown.
- Neither process was adopted or stopped.

## Decision record

- Options considered: assume these are the registered server (rejected because there are two distinct command lines and no resolved journal); adopt/stop them (rejected because ownership is unknown); record both and ask the existing issue owner to resolve their registration (chosen).
- Falsifiable check: owner links each PID to an originating request and run/build/journal/proof/release condition, or a later read-only snapshot confirms its exit; registry should no longer present the registered server as stopped while unaccounted server children are active.

## Scope

No source/config edits, builds, tests, or process controls.
