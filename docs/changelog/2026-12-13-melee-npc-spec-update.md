// 2026-12-13 12:29 EST
/* purpose
* record this activation's durable melee, NPC, Lua, and animation spec updates
* distinguish design decisions from implementation and runtime evidence
* preserve the related issue and handoff for the next work phase
*/

# Melee and Luau NPC specification update

# Task

- Task ID: issue-b3d7a9a0efb8
- Session ID: current Work Mode activation
- Owner: melee-lua-spec-update
- Focus: Align melee, NPC behavior, attack routing, and animation authoring specs
- Summary: Updated the target contracts from the user's clarified decisions and refreshed the planning packet. No source/config changes, builds, or runtime runs.
- Status: Specification updated; implementation and gameplay proof remain pending.
- Date, time, timezone: 2026-12-13T17:29:13Z (UTC)
- Branch: `codex/creative-studio`
- Base commit: `93b972e721c248efcc3f9b45388acd380947eb82`
- Final commit: not committed

# Pre-existing changes

- The checkout already contained many dirty source, config, documentation, and untracked files before this activation. Changes outside the files listed below were preserved. In particular, the NPC behavior spec had an active agent's Random Weapon TDM edits; that agent confirmed its lease was released and authorized merging the wider Luau ownership clarification. No source or config files were changed here.

# User intent

The user wants NPC policy authored in Lua over a shared C++ capability/execution base, consistent attack request routing for all weapons, three SwordSword modes, stronger in-game animation authoring, Mace as the current melee feel baseline, and a focused Chainsaw rethink.

# Specification changes

- `docs/specs/npc-behavior/npc-behavior.md`: made Luau the target owner of NPC decision policy across modes; C++ remains the shared capability, validation, and authoritative execution base. Reframed existing host policy as a migration gap.
- `docs/specs/mods/luau-scripting.md`: recorded the Luau/C++ boundary and one generic attack-request contract for player and NPC actions.
- `docs/specs/weapons/weapons.md`, `docs/specs/networking/networking.md`, and `docs/specs/weapons/melee/melee-weapons.md`: specified one generic weapon attack-request protocol, with shared Mode 1 physical contact evidence where applicable.
- `docs/specs/weapons/melee/swordsword.md`: retained Mode 1 behavior, added Mode 2 swing and second-click-within-30-client-action-ticks lunge, and Mode 3 SSBM-style sword fighter; clarified the mode-specific contact, damage, and acceptance rules.
- `docs/specs/gamemodes/supersmashbrosmelee.md`: aligned NPC policy and Blender/editor authoring direction with the selected Luau and in-game authoring contracts.
- `docs/specs/animations/animation-editor.md` and `docs/specs/animations/blender-animation-authoring.md`: specified in-game authoring for poses, phases, hit-volume attachment, and high-contrast overlap previews; Blender remains compatible import/export.
- `docs/handoffs/2026-12-13-melee-npc-luau-plan.md`: added a dated decision update, replaced resolved open questions, and listed remaining choices and proof work.

# Design decision record

This activation changed specifications and a planning packet only; no source or configuration behavior was changed.

- Problem and evidence: the NPC behavior spec assigned policy to C++, while the Luau spec and the user's stated goal required routine NPC decisions to be editable in Lua. The melee specs described physical contact and click-triggered attacks without a clear three-mode SwordSword contract or explicit common request route.
- Options considered:
  1. Keep NPC decisions in C++ and only tune JSON values; rejected because it preserves the iteration bottleneck the user asked to remove.
  2. Move physics, damage, contact, networking, and weapon authority into scripts; rejected because those are shared authoritative engine mechanisms.
  3. Put NPC selection/sequencing in Luau, keep generic capabilities and execution in C++, and route weapon actions through one shared request; chosen because scripts can change character behavior without duplicating engine authority.
- Mode alternatives: replacing Mode 1 was rejected because the user explicitly wants it preserved. Mode 2 adds the double-click lunge, and Mode 3 adds the SSBM-style sword-fighter direction.
- Animation alternatives: Blender-only authoring was rejected as the sole path; the in-game editor must support the complete authored move loop, while Blender remains compatible.
- Falsifiable check: a future pinned runtime run must show a Luau-selected NPC action causing the corresponding accepted C++ execution, all weapon activations using the common request path, the 30-tick second-click selecting Mode 2 lunge, and editor preview/save/reload showing the authored blade volume and target overlap. Runtime and human review are still pending.

# Validation and limits

- Reviewed diffs and searched target specs for contradictory C++ policy ownership and Blender-only authoring statements.
- Updated the issue discussion and plan packet with the decision and remaining proof items.
- No build or runtime test was run. This is not implementation or human acceptance evidence.
- Changelog validation: `python devscripts/changelog.py --validate docs/changelog/2026-12-13-melee-npc-spec-update.md` passed.

# Reversal

Revert only the spec and packet edits listed above, preserving pre-existing and concurrent edits in those files. Remove this changelog only if the activation itself is reverted.
