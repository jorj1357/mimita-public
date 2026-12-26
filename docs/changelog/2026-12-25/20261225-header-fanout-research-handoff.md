# Header fanout research handoff

- Session ID: codex-header-fanout-research-20261225
- Owner: header-fanout-research
- Issue: issue-25f5d7eea1d8
- Context: ctx-bdc573674984
- Status: research requested, implementation unclaimed

# Decision record

- Problem and evidence: The previous fanout pass reduced structured-log.h from 420 to 268 affected sources, physics-types.h from 338 to 326, and packets.h from 201 to 197 in the recorded compiler graphs. These historical counts include stale-record limitations. The remaining minimum and exact ownership changes are unknown.
- Options considered: Immediate broad splitting was rejected because it would risk public and wire contracts without evidence. Repeating the existing umbrella issue alone was rejected because the user requested a dedicated research handoff.
- Chosen option and rationale: Create a linked research issue with a detailed trace, measurement and design prompt. This gives the next agent a reproducible path to a ranked plan before any source changes.
- Falsifiable check: The issue contains the full prompt, original user report and prior issue link. The next research pass must produce exact symbol and include paths, predicted TU sets and explicit uncertainty.
- Decision location: issue-25f5d7eea1d8 and docs/architecture/headers/header-hygiene.md, R-HEADER-USAGE-01.

# Evidence

- New issue: docs/issues/tech-debt/20261225-investigate-minimum-achievable-c-header-fanout-a-issue-25f5d7eea1d8.md
- Related issue: issue-196c3045b4cb
- No C++ changes, build requests or runtime changes were made in this session.
