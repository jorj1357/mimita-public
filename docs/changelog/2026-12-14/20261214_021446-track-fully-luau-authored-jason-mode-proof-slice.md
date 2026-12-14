// 2026-12-14
/* purpose
* record Jason Lua-authored mode issue intake
* connect user intent to the existing Lua-first architecture tracker
* distinguish planning from implementation and runtime proof
*/

# Track fully Luau-authored Jason mode proof slice

## Task

- Task ID: session-270247e91f09
- Session ID: session-270247e91f09
- Owner: Codex
- Focus: Lua-first mode authoring and proof
- Status: Issue tracker updated; implementation and runtime proof pending
- Date, time, timezone: 2026-12-14T02:14:45Z
- Branch: codex/creative-studio
- Base commit: caef840d6b9c70b57b8604aa94a3a3041cd97498
- Final commit: caef840d6b9c70b57b8604aa94a3a3041cd97498

## Requested behavior

Track a total Luau-authored Jason-versus-fighters mode. Either side can use humans or NPCs. The in-game map and entity editors author the map and Jason model/weapon/content. Prove a 1-versus-50 configuration, dark fog, one-time song behavior, and live Lua edits.

## Decision record

- Problem and evidence: the existing Lua-first architecture issue already covers live Luau mode discovery and editor workflow; the existing `vs_jason` JSON mode is not proof of full Luau ownership. A separate issue would split overlapping work.
- Options considered:
  1. Create a new standalone issue - rejected because issue-495b31431059 already owns Lua-first game architecture and live mode registration.
  2. Add a Jason mode vertical slice and proof sequence to issue-495b31431059 - chosen to preserve one tracker and connect the goal to existing runtime/editor owners.
- Why this option: it records this concrete goal without creating a duplicate mode-registration architecture.
- Falsifiable check: the canonical issue contains the verbatim user request, roster/editor/live-update requirements, capability recon, phased spec and proof plan, and explicit unknowns. Confirmed in `docs/issues/capability/20261210-lua-first-game-architecture-rocket-league-creato-issue-495b31431059.md`.
- Rollback: remove only the appended Agent suggestion from issue-495b31431059 and regenerate the issue index if the user changes direction.

## Exact changes

- `docs/issues/capability/20261210-lua-first-game-architecture-rocket-league-creato-issue-495b31431059.md`: appended the Jason-versus-fighters vertical-slice proposal, preserving the exact latest user quote. It specifies one Jason against 50 fighters, flexible human/NPC composition on either side, editor-authored project content, live Luau edits, runtime evidence, and Gate 1/Gate 2 acceptance.
- `docs/issues/README.md`: refreshed by the issue tracking workflow.

## Validation and limits

- Read the existing Lua-first architecture issue before choosing its scope; confirmed it already tracks live mode catalog discovery and proof gaps.
- Read the appended issue entry after creation and verified the requested behavior and acceptance plan are present.
- No source/config changes, build, or runtime test. This records a plan; it does not claim that the mode or its Lua APIs are implemented.
- Open decisions recorded in the issue: exact song asset; whether first-time playback is scoped per project, server session, or player; and whether 50 fighters means 50 actors or 50 simultaneous human clients under current connection limits.
- Other dirty checkout paths were present in the shared workspace and were not part of this change.
