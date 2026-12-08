# Luau and code-editor creator contract from the 20-question review

# Task

- Task ID: issue-5534074d9309 / `rpg-luau-live-authoring`
- Session ID: rpg-plan work session
- Owner: rpg-plan
- Focus: record the user's code-editor and Luau answers as normative spec
  behavior
- Status: specs updated and lint-clean; implementation phases remain open
- Date: 2026-12-08

## Decision record

**Problem.** The Luau and code-editor specs had open questions about script
scope, scheduling, raw numeric values, physics authoring, C++ editability,
library ownership, feedback, and collaboration. The user answered 20 questions
and then clarified six decisions.

**Options considered.** Leave the answers in chat (rejected: chat is not the
record); create a new standalone creator-contract spec (rejected: duplicates
two existing owners); update the two existing specs and keep the separate
programs separate (chosen).

**Chosen action.**
- Scripts bind many-to-many to kinds and instances; scripts live in their own
  project folder and declare targets, events, cadence, and capabilities; no
  per-instance copies.
- Scripts may run every fixed tick, every N ticks, or on events. A creator loop
  such as `while true do wait(0.1) end` is a coroutine yielding N ticks; ticks
  are the internal unit and seconds are shown to the creator. A non-yielding
  script is interrupted and disabled loudly.
- Authored numbers are unrestricted and unclamped, including 1e99 and negative
  values. Invalid results are contained at the entity (disabled, one loud
  event, baseline restore) while the session continues. The host schedules and
  balances work so creators do not feel a fixed limit.
- `world.spawn_part` supports box, sphere, cylinder, cone, wedge (triangle), and
  profile shapes with raw density, friction, restitution, damping, and gravity.
  Deformation is off by default and opt-in. Physics is server-authoritative with
  client prediction/reconcile.
- The public library is the world-project dependency surface (scripts, models,
  sounds, assets) with provenance, not a separate package format.
- The editor exposes an in-game feedback/issue action to the repo and the
  configured Discord/site channel.
- Sub-second C++ source editing is a separate later hot-module program, not part
  of Luau v1.
- Collaboration voting/merging/offline sync is a separate specification/issue.
- The code editor is a reusable component embedded by the map, animation,
  audio, video, and NPC editors; in-game, external, and AI writes share one
  document and revision path. A valid save auto-activates, with an optional
  Apply/stop flow.

**Falsifiable check.** `python devscripts/spec-lint.py --changed` reports zero
errors and zero warnings. The specs contain the decisions above with the user
contexts and issue reference. No build or runtime claim is made.

## Files and records changed

- `docs/specs/mods/luau-scripting.md` — binding, scheduling, containment,
  physics-part, library, feedback, C++ boundary, collaboration boundary,
  acceptance, and decision-log updates.
- `docs/specs/creator-tools/code-editor.md` — reusable-editor contract,
  many-to-many binding view, auto-activate/optional Apply, repeated error
  reporting, feedback action, library ownership, collaboration boundary, and
  decision-log update.
- `issue-5534074d9309` — user decisions and the gap list used for this update.

## Validation

- `python devscripts/spec-lint.py --changed` — 0 errors, 0 warnings, 0 pending,
  0 rules.
- `git diff --check` on both specs — passed.
- No compiler, game build, or runtime test was run; this is spec work only.

## Notes

- The shared tree was committed by a concurrent agent while this session was
  editing. The current commit is `95190b08`; the two spec files contain the
  edits above. This record does not claim the unrelated changes in that commit.
- Implementation status, phase order, capability registry schema, sandbox
  evidence, measured envelopes, and reload latency remain owned by
  `issue-5534074d9309` and the Lua engine work.

## Human acceptance

Not claimed. The editor feel, live-edit latency, physics feel, and feedback
routing still need direct human review.

## Rollback

Revert the two spec files to the prior revision and remove this changelog. The
decision context remains in `issue-5534074d9309`.
