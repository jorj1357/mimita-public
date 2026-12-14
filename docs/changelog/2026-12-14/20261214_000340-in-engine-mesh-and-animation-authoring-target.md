// 2026-12-14
/* purpose
* record the complete in-engine mesh and animation authoring target
* preserve the user's no-phasing requirement and falsifiable event contract
* this file DOES NOT claim the target is implemented
* this file DOES NOT claim runtime or human acceptance
*/

# In-engine mesh and animation authoring target

## Task

- Task ID: session-20261214-000334
- Session ID: session-20261214-000334
- Owner: Codex
- Focus: model, animation, and monster authoring specifications
- Status: complete target documented; implementation and runtime proof pending

## Requested behavior

The user wants the whole desired editor described from the start: create from primitives or a default actor; edit arbitrary vertices, edges, and faces; create arbitrary rig parts and animate them together in MiMITA; use Blender-compatible animation interchange; author monsters, weapons, sounds, and attacks in that project. Implementation ordering must not narrow the target described by the specs.

## Decision record

- Problem and observed evidence: the model spec had legacy text excluding mesh editing and treating some authoring as a later phase; the animation spec called the command backend the first milestone; the monster spec described skinned rigs as unsupported and had version-based restrictions. The user clarified that the spec must describe the full intended result at the outset. Reference: `issue-f671d8d149fd`.
- Options considered:
  1. Keep the time-based scope language — rejected because it makes the desired editor smaller and treats implementation scheduling as product behavior.
  2. Describe the complete editor as the target and keep delivery order/gaps in the issue — chosen.
- Why this option: it follows `docs/specs/README.md`'s rule that target behavior never carries a deferral and keeps specs as the full creator contract.
- Falsifiable check: the model spec names primitive/default-actor creation, point/edge/face operations, arbitrary rig hierarchy and skin weights, save/reopen and portable export/import; the animation spec names arbitrary bone keyframes and Blender/glTF interchange; the monster spec no longer rejects skinned inputs or defers the editor's mesh/texture abilities. A live implementation must later emit the specified bounded events and pass save/reload/round-trip assertions.
- Rollback: revert the three spec edits if the user changes the product target; append a correction to the RPG issue rather than deleting its discussion history.

## Specification alignment

- `docs/specs/README.md`: complete desired behavior belongs in the spec; implementation gaps and order belong in the issue.
- `docs/specs/creators/model-and-texture-editor.md`: point/edge/face mesh operations, arbitrary rigs and skin weights, bounded topology/rig events, stable topology checks, complete project target.
- `docs/specs/animations/animation-editor.md`: arbitrary rig bone channels, tick-accurate save/reload and Blender/glTF round-trip.
- `docs/specs/creators/monster-authoring.md`: complete monster/model/animation target and no time-based restriction on authoring.
- `docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md`: implementation sequence, current gaps, and proofs.

## Exact changes

| File | Change |
|---|---|
| `docs/specs/creators/model-and-texture-editor.md` | Added primitive/default-actor starts, arbitrary point/edge/face topology edits, rig bones/weights, proof events, and complete target wording. |
| `docs/specs/animations/animation-editor.md` | Added arbitrary bone animation target and removed first-milestone framing. |
| `docs/specs/creators/monster-authoring.md` | Removed first-version limits on rig/texture authoring and described complete project portability. |
| `docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md` | Recorded the user target and implementation/proof proposal. |

## Validation and limits

- Focused `git diff --check` was run for the three changed specs.
- Runtime/build tests were not run because this change updates specifications only.
- The full authoring flow remains unimplemented/unproven until a pinned game run demonstrates it; visual quality still requires the user's review.
