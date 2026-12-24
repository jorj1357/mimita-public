# Animation Proof Lab project

**Status:** desired behavior contract for the reusable creator template.

## Purpose

Provide one normal world project that creators can open and use to prove the
actual in-game animation and GUI authoring path in ordered, reviewable steps.
The project has a Luau goal board with previous/next navigation and explicit
creator-confirmed completion saved in the project. It does not fake editor
operations or mark a goal complete because a script ran.

## Reuse map

- Creator template and project identity: `docs/specs/world-projects/world-projects.md`.
- Animation transport, tick timeline, keyframes, target selection and save:
  `docs/specs/animations/animation-editor.md` and `animations.md`.
- Weapon pose and hit-volume authoring:
  `docs/specs/animations/animation-and-weapon-pose-editor.md`.
- Actor and custom rig/model ownership:
  `docs/specs/avatar/avatar-editor.md`, `docs/specs/creators/monster-authoring.md`.
- World Luau and project file access:
  `docs/specs/mods/luau-scripting.md` and `world-projects/world-projects.md`.
- Existing template APIs in use: `ui.announce`, `interaction.add`,
  `interaction.on_activate`, `project.file_read`, `project.file_write`, and
  `log.warn`.

## Scope

The lab is a data-only world template plus one world Luau script. It offers a
small floor, spawn, and interaction pads for reviewing the current goal,
changing goals, and confirming or clearing the current goal. Confirmed state is
project-local. The goal board reports target steps and evidence instructions;
it never authors editor data itself.

The project does not add a second animation editor, rig format, pose evaluator,
hitbox/combat owner, sound owner, movement owner, or GUI framework. The goals
are a proof plan for existing and requested capabilities. If a stage cannot be
performed with current in-game tools, the creator records the exact missing
step and leaves it unconfirmed.

## Ordered goals

| # | Goal | Required evidence before confirmation |
|---|---|---|
| 1 | Make a sign in the world using the in-game GUI tools. | Create it through the editor UI, save, reopen, and see the same sign. |
| 2 | Place a rig. | Select the rig in the viewport/Explorer and inspect its parts. |
| 3 | Place a rig with a custom body model. | Map the model to the rig, select it, and confirm its parts remain editable. |
| 4 | Make a convincing 60-tick walk with keys at 0, 15, 30, 45, and 60. | Scrub every listed tick, play it, save, reopen, and compare the poses. |
| 5 | Attach a weapon to a limb and author a sword animation. | Scrub, save, reopen, and verify the weapon follows the intended limb. |
| 6 | Animate the weapon attachment transform. | Verify position, rotation/orientation, and scale at multiple ticks. |
| 7 | Change weapon model and color during an animation. | Save/reopen and verify model and color changes at their authored times. |
| 8 | Bind the animation to an actor. | Run the actor and verify the selected clip plays for its intended state. |
| 9 | Give the weapon a hitbox separate from its visible model. | Scrub the hitbox overlay and verify saved shape/transform is independent. |
| 10 | Author a Captain Falcon-inspired moveset for a Luau sword-fighter mode. | Show each move's pose, active window, movement effect and hit-volume evidence. |
| 11 | Add timed sounds and a custom actor movement mode. | Verify sound timing/location; then author an arbitrary-part actor and a distinct Luau movement mode without relying on the existing movement JSON. |

Goal 10 is an original moveset inspired by the named archetype. It must not
reuse another game's animation, sound, model, or move recordings. This project
does not include third-party assets.

## Progress behavior and evidence

- A fresh project starts at goal 1, all goals unconfirmed.
- Previous/next navigation wraps at the ends and displays the goal number,
  title, and concise evidence check in the in-game announcement surface.
- Confirm/clear affects only the selected goal and writes project-local state.
- Startup reloads saved state. A failed read/write is logged and never silently
  turns a goal into a pass.
- `log.warn` diagnostics carry stable message tags
  `anim.proof.goal.viewed`, `.navigation`, `.confirmed`, and `.cleared`,
  plus `goal`, `goal_count`, and the resulting state. File-operation failures
  carry `anim.proof.progress.write_failed`. These messages prove board
  operation, not that the animation capability itself passed.
- Goal confirmation is an explicit human attestation. A reviewer still inspects
  the resulting map/model/clip JSON and runtime behavior separately.

## Acceptance

1. `creator_template <project-id> animation-proof-lab` creates a normal,
   reopenable project with its Luau source.
2. Script load announces goal 1 and all eleven goals are reachable in order.
3. Previous, next, confirm, clear, and reopen preserve their stated behavior.
4. Confirmed progress never implies animation success without creator action.
5. Saved animation files remain inspectable on disk and can be reopened in the
   editor; file paths and actual support are recorded per goal.
6. A pinned runtime journal proves project creation, script startup, each board
   interaction, and progress reload. Human review confirms the board is legible
   and the editor-based steps feel usable.

## Decision log

- **2026-12-23:** Use a reusable world-project template with a Luau-driven,
  explicit goal board. Keep each proof as creator-attested project data and
  require separate editor/runtime evidence. Rationale: one reopenable project
  makes a multi-feature animation workflow concrete while avoiding a parallel
  animation implementation or false-positive passes. Context: `ctx-52fdfe664712`,
  issue `issue-9f9ee451928f`.

## Current evidence and open gaps

- **Observed:** animation specs define editor commands, tick-keyed clips, weapon
  attachment transforms, phase markers and hit-volume evidence. Creator template
  examples use the API surface listed in the reuse map.
- **Unknown:** whether current editor UI supports every stage end-to-end,
  especially custom GUI sign authoring, time-varying weapon model/color,
  independent hit volumes, timed world-positioned sounds, arbitrary actor parts,
  and replacing movement with a Luau-authored controller.
- **Current proof:** none. Template runtime and human visual review are pending.
- **Regression links:** none identified for this project scaffold.
