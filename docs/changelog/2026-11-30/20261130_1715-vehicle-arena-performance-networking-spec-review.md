# Vehicle Arena, performance and networking spec review

**Date:** 2026-11-30
**Scope:** Documentation and issue coordination only. No source implementation, build, or runtime behavior was changed or claimed.

## Changes

- Updated the Vehicle Arena behavior contract to make Rocket League references hypotheses and separate runtime proof from human acceptance. Human-driven review comes first for unfamiliar handling, with one user-visible slice per review pass.
- Added a long-horizon target of 1,000,000 concurrent actors under 240 FPS client and 60 Hz authoritative tick budgets. The human/NPC mix and meaning of “one server” remain unresolved; topology proposals remain hypotheses.
- Added a matched investigation method for the report that looking toward NPCs lowers FPS. No causal finding was made.
- Clarified that client/server work must be audited by measured owner, that authoritative gameplay outcomes do not move wholesale to clients, and that visible rocket launch/cooldown and damage outcomes must be traced to server acceptance and timely health state.
- Reaffirmed the existing single-clock damage direction and bounded exceptional overflow handling.
- Linked user context `ctx-ac600809297f` to scale, NPC performance, current 67-NPC performance, shot/damage reconciliation, and bad-connection issues. Added issue discussion proposals for human-first Rocket League proof, matched NPC-facing performance measurement, no normal damage backlog, and JSON bad-connection coverage.

## Evidence and limits

- User report and interpreted decisions are recorded in the shared coordination context and linked issue discussions.
- Documentation diff checked. `git diff --check` reported a pre-existing trailing-whitespace line in `config/movement/movement-source.json:100`; that unrelated file was not changed here.
- No build or gameplay runtime was performed. The 1M actor target, 240 FPS/60 Hz under that load, and the reported NPC-facing FPS cause remain unproven. Existing mode physics issues remain subject to human live acceptance.
