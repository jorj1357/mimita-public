# Queue principles and Lua-authored RPG content

# Task

- Task ID: session-8bb22a4d17a5
- Session ID: session-8bb22a4d17a5
- Owner: codex-rpg-authoring
- Focus: queue ordering principles and RPG content authoring specification
- Summary: Added the queue v1 roots/trunk/branches/leaves leverage rubric and
  reframed the RPG Luau plan as a cross-cutting composition layer. Corrected
  stale runtime status from current source/spec evidence. No code, config,
  build, or runtime behavior changed.
- Status: desired contracts recorded; ranked issue fill-in and runtime proof pending
- Date, time, timezone: 2026-12-07T20:49:00Z
- Issue/context: `issue-4392f56334ef`, `issue-f671d8d149fd`,
  `ctx-6f811417a3b6`

## Decision record

**Problem and evidence.** The current roadmap described a strict sequential gate,
while the user's root/trunk/branch/leaf reasoning ranks foundational leverage
but still allows fun lower-ranked work. The RPG vertical plan called Luau “last”
even though the user wants reusable Lua-authored monsters, weapons, animation
references, and encounters. Existing `monster-authoring.md` already specifies a
primitive/GLB actor workflow, clips, per-tick attacks, sounds, spawn previews,
and project validation. `src/luau/luau-runtime.cpp` compiles Luau source, so the
old plan's “no interpreter” prerequisite is stale; gameplay capability bindings
and the authored RPG lifecycle remain unproven.

**Options considered.** Keep strict roadmap gates (rejected because they block
lower-ranked exploratory work); make all content Lua-owned including physics,
damage, and profile authority (rejected because it duplicates core owners and
breaks server authority); make Luau a cross-cutting composition layer over
registered C++ owners and project data (chosen).

**Chosen behavior.** Queue v1 ranks roots before trunks, branches, and leaves by
prerequisites/reach, iteration multiplier, cross-mode leverage, quality floor,
evidence/cost/risk, and user pull/learning value. Rank is the default work order,
not a prohibition. Hot reload and performance remain active high-priority work,
not gates on all content. Luau composes authored RPG assets and bounded policy;
C++ owns fixed-tick physics, collision, damage, spawning, and accepted rewards.
Missing generic capabilities are added once to their existing owner. RPG
content packages validate as a whole before preview or sharing.

**Falsifiable check.** Queue review can rank issues with rationale, blockers,
unlocks, evidence, and next proof while allowing a documented lower-rank slice.
A future RPG content run can load a project-defined goblin and validate its
rig/clips/sounds/weapon/effects/spawn references; an invalid dependency must
reject the whole candidate; accepted damage and rewards must still be evidenced
by authoritative owners. These runtime checks are not claimed by this doc-only
change.

## Files changed

- `ROADMAP.md` — replaces the strict feature gate with broad outcomes and a
  single issue-level queue; defines queue states and v1 ordering principles.
- `docs/specs/gamemodes/rpg-vertical-plan.md` — makes Luau cross-cutting,
  records the reusable RPG actor direction, adjusts the first playable proof,
  and corrects stale runtime status from current source/spec evidence.
- `docs/specs/mods/luau-scripting.md` — defines RPG content composition and
  whole-package compatibility over existing owners and shared project data.
- `docs/issues/` — appended proposals to the existing queue-review and RPG
  vertical issues; no duplicate issues created.

## Validation

- `python devscripts/spec-lint.py --changed --json`: no errors; expected
  missing-event warnings remain for specified-but-unimplemented runtime
  capabilities.
- `git diff --check` on the edited specification files: passed.
- No game build, isolated test, or runtime trial was run; no source code changed.
