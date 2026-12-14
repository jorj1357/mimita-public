// 2026-12-14
/* purpose
* verify and complete issue coverage for the six creator-to-RPG deliverables
* connect generic Creator Studio authoring to the RPG proof loop
* record the stale parent acceptance count so it cannot silently block closure
* this file DOES NOT claim implementation or runtime proof
*/

# Creator-to-RPG six-step tracker coverage

## Task

- Task ID: session-f8b1b0141701
- Session ID: session-f8b1b0141701
- Owner: Codex
- Focus: Creator Studio and RPG issue/task coverage
- Status: six steps mapped; implementation proofs pending

## Decision record

- Problem and evidence: the requested six outcomes were split across existing Creator Studio and RPG issues, but in-game world/material/audio authoring and the exact permanent-key/shared-door test were not independent tracked tasks. The RPG parent acceptance still referred to 12 unowned tasks although the live task list contained 17 before this update.
- Options considered: (1) create a new umbrella issue, rejected because both parent issues already exist and own this work; (2) add only discussion text, rejected because two concrete deliverables would remain without task acceptance; (3) add focused tasks to the two existing issues and connect dependencies, chosen.
- Chosen structure: Creator Studio issue `issue-5534074d9309` covers integrated specification, 3D authoring, and world/material/audio authoring. RPG issue `issue-f671d8d149fd` covers Lua capability, authored monster/model/weapons, key-door integration, and end-to-end proof.
- Falsifiable check: the live issue briefs list `creator-studio-3d-authoring`, `creator-studio-world-material-audio`, and `rpg-monster-key-door-integration`; dependencies connect them to the integrated Creator Studio contract and RPG end-to-end proof. The RPG brief lists 18 tasks, 8 with proof marked proven and 10 without. The issue discussion records that its fixed “12 tasks” closing condition must become dynamic. No code, build, or gameplay behavior is claimed.

## Exact changes

| Record | Change |
|---|---|
| Creator Studio issue `issue-5534074d9309` | Added `creator-studio-world-material-audio` for in-game fog/environment, RGBA/material overlays, surfaces, and varied sound authoring; appended the six-step map. |
| RPG issue `issue-f671d8d149fd` | Added `rpg-monster-key-door-integration` with permanent key, shared timed door, cross-client and mutation acceptance; made `rpg-end-to-end-proof` depend on it and related feature tasks; appended six-step mapping and stale-count correction. |
| Task graph | Connected the new authoring and integration tasks to existing spec, model, monster, Lua, inventory, and end-to-end tasks. |

## Six-step coverage

1. `creator-studio-integration-spec` — integrated Creator Studio target and owner contract.
2. `creator-studio-3d-authoring` — mesh, rig, bone/vertex animation, editor GUI, save/reopen, and GLB evidence.
3. `creator-studio-world-material-audio` — environment/fog, exact RGBA, overlays, surface sounds, and event variations.
4. `rpg-luau-live-authoring` — safe reviewed APIs and live script changes.
5. `rpg-monster-library`, `rpg-model-library-export`, `rpg-map-weapon-authoring`, `rpg-monster-key-door-integration` — authored creature and reusable assets integrated with the permanent key and shared timed door.
6. `rpg-end-to-end-proof` — pinned causal runtime evidence across editor save, game load, combat, rewards, inventory, and door state.

## Validation and limits

- Read-only issue briefs confirmed both parent issues and the task/proof states listed above.
- The RPG parent acceptance field still contains the old fixed count; an append-only issue suggestion records the correction request. It needs a durable acceptance-field update before the parent can be safely closed.
- All newly tracked tasks remain open/unproven. No build, runtime test, visual review, or sound review was performed.
- Sound placeholder assets require source/provenance and redistribution-rights review before being packaged.
