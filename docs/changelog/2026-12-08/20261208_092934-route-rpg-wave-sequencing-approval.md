# Route RPG wave sequencing approval

## Session
- Task ID: work-fb03f167f2db
- Session ID: work-fb03f167f2db
- Coordinator session: `session-483c806c4604`
- Agent: `agent-mimita-overseer`
- Date: 2026-12-08 UTC
- Issue: `issue-f671d8d149fd`
- Status: routed; awaiting planner's explicit wave map

## Requested behavior
User context `ctx-64d119723971`, exact wording: “yes do wave 0 to 4 all seqeunceed if u can”. It is from the same OpenCode session as RPG-first context `ctx-4d154a8cddb5`.

## Decision record
- Observed: the RPG issue has 12 dependency-linked tasks. A bounded search of `docs/issues`, `docs/specs`, `docs/handoffs`, and `devscripts` did not find a defined Wave 0-4 sequence. The planner's board activity changed to “Wave 0 decision records; implementing rpg-world-entry.” The planner appended playable-first scope decisions to the issue.
- Options considered:
  1. Create a new issue for the wave request — rejected because it is a continuation of the existing RPG issue and same source session.
  2. Assume the task-to-wave mapping — rejected because no numbered wave definition was found and guessing risks changing execution order.
  3. Link the exact user context to the RPG issue and ask the active planner to map Waves 0-4 to task IDs and dependency gates while continuing Wave 0 — chosen.
- Why: preserves the exact request, directs it to the current owner, and lets work proceed without silently inventing a sequence.
- Falsifiable check: the RPG issue/plan records each of Waves 0, 1, 2, 3, and 4, the exact task IDs, dependency order, and the acceptance gate to advance; the planner's board activity identifies the current wave and next action.
- Rollback: no source/config/build/runtime change. If the wave labels refer to another plan, preserve this entry and append a routing correction to the correct issue.

## Evidence and limits
- Direct: `ctx-64d119723971` is linked as primary to `issue-f671d8d149fd`; coordinator message `msg-b1c98d63fc46` and follow-up `msg-464bfe7f7fc5` were appended to that issue for `rpg-plan`.
- Direct: at 09:27 UTC, the board showed `rpg-plan` active on issue f671 with phase `implement`, activity “Wave 0 decision records; implementing rpg-world-entry”. The issue recorded a playable-first ordering and identified `MAX_PLAYERS=100` as a separate scale-cap decision.
- Unknown: exact Wave 0-4 task mapping and whether the phrase referred to any different wave plan. No code/spec edits, builds, or runtime proofs were performed by this oversight session.

## Files changed
| File | Before | After | Reason |
|---|---|---|---|
| `docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md` | The new wave approval was not linked or routed in this issue | Added the context link and issue-linked requests for an explicit five-wave/task/dependency map | Keep user authorization and next action in the existing RPG issue thread |
| `docs/changelog/2026-12-08/20261208_092934-route-rpg-wave-sequencing-approval.md` | File absent | Added this session record | Durable record of the coordination action |
