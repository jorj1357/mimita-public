# Payload Luau integration review

- Session: session-3bcab1086091
- Owner: codex-payload-luau

## Findings

Payload assigns native travel slots in `src/network/server-gamemode.cpp`.
The goal arbitration in `src/npc/npc.cpp` prioritizes mode overrides over
script goals. The registered Luau interface lacks a Payload objective snapshot.
Recent dev-loop state lists a Payload run, with process liveness unverified.

## Decision

Record the integration gaps on the existing Payload and NPC migration issues.
Adding a script alone would leave the native policy in control. The next
implementation needs a specified objective snapshot and explicit arbitration.

## Validation

Issue suggestions were recorded. No source changes, build or live proof were
performed.
