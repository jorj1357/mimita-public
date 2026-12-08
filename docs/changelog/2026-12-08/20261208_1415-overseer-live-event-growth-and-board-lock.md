# Overseer: live journal growth and board read recovery

## Task

- Owner: agent-mimita-overseer
- Session ID: work-b9d58af381ef
- Date: 2026-12-08
- Focus: quantify event-journal volume and record a repeated coordinator board-read failure
- Status: evidence appended; follow-up unowned

## Decision record

### Append evidence to the existing issues

- Observed: run `20261208_075749` had 2,684.1 MB of journals at about 14:12Z. The root log tree was 16.05 GB against an 8 GB cap, with 18.25 GB free. Top event families included `vehicle.bounce`, `vehicle.attitude`, `vehicle.state`, and `performance.resource-window.scopes`. The first coordinator board read failed with `database is locked` (exit 4); a later read succeeded.
- Options: (1) create new journal-size and coordinator-lock issues, rejected because `issue-879697346dab` and `issue-91e3384b219b` already track these classes; (2) append the distinct measurements to those existing threads, chosen.
- Why this option: preserves one history per recurring problem and avoids splitting evidence across duplicate issues.
- Falsifiable check: matched event-budget A/B captures preserve the required good/bad proof events while lowering bytes per minute; board reliability reports failed reads and successful recoveries in the same denominator over a measured sample.
- No source, config, spec, build-authority, build, or runtime behavior changes were made.

## Evidence and changed records

- `issue-879697346dab`: appended the run-wide journal sizes, event-query totals, top event byte leaders, run identity gaps, storage-cap/free-space distinction, and a proposal to extend the event budget to vehicle/arena/performance families.
- `issue-91e3384b219b`: appended one board-read failure plus successful retry; lock owner and duration remain unknown.
- `issue-91e3384b219b`: routed the user's verbatim Git-inspired issue/conflict-tracking proposal as `ctx-522107882d79` and appended a measurable proposal to compare duplicate issues, same-file conflicts, stale/reopened issues, and report-to-proof time before piloting changes. No coordination authority was changed.
- `issue-f671d8d149fd`: routed the user's handoff request `ctx-85f3a299ec15` to the RPG tracker; the plan file exists at `C:\Users\guita\.opencode\plan\2026-12-08-rpg-playable-loop-handoff.md`. Sent the issue-linked owner message `msg-f654f39e9d73` to `rpg-plan` asking them to review the request and state the next issue step; no response has been observed yet.
- `issue-78c8b724ed0e`: routed the user's verbatim Lua/world-physics request `ctx-020341d35d40` and appended a proposal to reconcile it with the DRAFT `docs/specs/mods/luau-scripting.md` before splitting implementation dependencies. The requested runtime capabilities remain unproven.
- Runtime identity: `run.json` lists server PID 24328, EXE build `2026-12-06T19:03:00.569282Z:932e6f5d...`, Vehicle Arena - Rocket League Free Play. Its map field is blank; dev-loop status says `rl_arena`. No client instance is listed. This is journal evidence, not proof of current gameplay behavior.

## Limits and next step

- Unknown: runtime DLL generation and exact map from the run manifest; whether all large event families are required by open behavior proofs; coordinator lock holder and duration; the user's requested Lua/physics behavior's exact numeric limits, authoring UX, and networking authority.
- The journal-size, awareness/conflict-tracking, and RPG creator follow-ups remain unowned. Next: identify required diagnostic events and compare matched event-volume captures; measure duplicate/conflict rates before changing coordination behavior; continue recording board read failures and recoveries without inferring the lock owner.
