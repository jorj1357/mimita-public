# Animation and weapon-pose editor

**Status:** desired behavior contract for the in-engine animation editor.

## Purpose

Let a creator select an actor, play any animation clip in a loop, scrub its tick
timeline, and edit a limb's socket transform with in-world move/rotate/scale
gizmos. The same editor owns live weapon pose tuning (offset, rotation, scale,
and per-tick action poses) so fixing a down-pointing rocket launcher or iron
sights does not require a Blender round-trip.

## Evidence contract

Bounded events (edge/1 Hz), common envelope.

### Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `anim.editor.preview.started` | a clip preview begins | `actor`, `avatar`, `clip`, `loop`, `tick`, `move`, `hit_volume_overlay_visible` | preview uses the real pose path and shows the authored attack volume |
| `anim.editor.preview.stopped` | preview ends/restores | `actor`, `clip`, `reason` | normal animation resumes |
| `anim.editor.scrubbed` | playhead moves (sampled) | `actor`, `clip`, `tick`, `part`, `move`, `phase`, `hit_volume_transform` | tick-accurate pose and hit-volume sampling |
| `anim.editor.key.added` / `.deleted` | keyframe edit | `actor`, `clip`, `part`, `tick`, `channel` | keyframes are real authored data |
| `anim.editor.override.saved` | save succeeds | `avatar`, `clip`, `path`, `part_count`, `content_hash`, `revision` | durable per-avatar override |
| `anim.editor.phase.saved` | a phase/pose/attachment/hit-volume edit is saved | `action`, `phase`, `tick`, `part`, `hit_volume_transform`, `content_hash`, `revision` | per-phase pose and hit-volume authoring is durable |
| `anim.editor.target` | target actor selected | `target` (`local_player`/`avatar_preview`) | the preview actor is explicit |
| `anim.editor.weapon.saved` | weapon pose save | `weapon`, `state`, `path`, `content_hash` | weapon pose uses the same owner |
| `anim.editor.reloaded` | saved set reloaded | `avatar`, `clips`, `revision` | hot reload applied |

### Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `anim.editor.preview_rejected` | selected actor/clip/hit volume cannot preview | `actor`, `clip`, `reason` | no partial/locked gameplay state |
| `anim.editor.reload_rejected` | malformed override file | `path`, `reason`, `revision` | last valid override stays |
| `anim.editor.save.rejected` | validation/conflict | `avatar`, `clip`, `reason`, `revision` | no half-written override |
| `anim.editor.gameplay_state_changed` | collision/damage/movement/action delta while previewing | `field`, `before`, `after` | **must never fire** |
| `anim.editor.clip_missing` | requested clip absent | `avatar`, `clip` | explicit fallback, not a silent hold |
| `anim.editor.part_missing` | requested part absent | `avatar`, `part` | part mapping is invalid |
| `anim.editor.phase.rejected` | empty/overlap/invalid phase or hit-volume edit | `action`, `phase`, `reason` | phase structure and attached volume are valid |

### Accuracy indicators

- Preview tick == authored tick (zero off-by-one) across scrub/step/loop wrap.
- Save → reload round-trip preserves keyframe count, values, and interpolation;
  `content_hash` identical.
- A previewed limb is visibly at the edited value in the same tick (human check).
- No gameplay authority delta while previewing (zero forbidden events).
- Save/reload p95 within the editor budget; no fixed-tick stall.

## Entry and selection

1. Enter the map editor with `mapeditor 1`.
2. Select the local actor or any editor-selectable NPC/actor.
3. Open the animation panel with `anim_editor 1` or the map-editor Animation tab.
4. Leaving the map editor, moving the player, or pressing `anim_stop` ends the
   preview and restores the normal state machine.

## Clip list and playback

`anim_list` lists the selected actor's clips sorted alphabetically and numbered:

```text
[ANIM] 1  advance
[ANIM] 2  bounce
[ANIM] 3  walk
```

- `anim_play <number|clip>` starts the clip. Default loop is on.
- `anim_play <number|clip> 0` plays once and holds the last pose until stopped.
- `anim_stop` clears the preview and returns to normal animation.
- `anim_pause` / `anim_resume` pause the preview clock.
- `anim_scrub <tick>` samples the current clip at that fixed tick.
- `anim_step <ticks>` advances or rewinds a bounded number of ticks.
- Clip ids remain accepted as aliases; numbers are the primary editor surface.

Preview must not alter gameplay state, collision, damage, or weapon fire. It is a
locked presentation clip using the existing one-shot/locked-clip path.

## Tick timeline and gizmos

- The panel shows a tick ruler, current tick, keyframe markers, and the selected
  part.
- `anim_part <torso|head|leftArm|rightArm|leftLeg|rightLeg>` selects a part.
- `anim_key add [tick]`, `anim_key delete [tick]`, and `anim_key set` write a
  keyframe for the selected part at the current tick.
- `anim_mode move|rotate|scale` selects the gizmo; G/R/S are the hotkeys. Move and
  rotate are the primary modes. Scale is supported but not required for the first
  milestone.
- Gizmos use the map-editor handle style and screen-space picking. Dragging edits
  the selected part at the current tick only.
- Edits preview immediately. `anim_save` persists an override; `anim_reload`
  discards live edits and reloads the saved set.

## Phase, per-tick, and attachment authoring

The editor is the authoring surface for the action phase pose contract in
[`animations.md`](animations.md#action-phase-pose-contract-2026-11-29):

- The timeline shows `windup`, `active`, `recovery`, `action.end`, and the
  presentation-only `return` segment. Dragging a marker edits its runtime
  `tick`; `sourceTick` is preserved so retiming never rewrites authored poses.
  Empty or overlapping phases are rejected with `anim.editor.phase.rejected`.
- Keys may be sparse or one per simulated tick. A per-phase "copy pose to
  phase" and a left/right mirror action are editor commands, not a second
  animation path.
- The weapon layer authors an attachment transform **per phase**, in addition
  to the existing idle/fire/reload/equip/aim states, so the visible weapon,
  contact shape, and hit volume stay aligned through the swing.
- Return-to-idle is authored explicitly (`return` ticks + target pose), or by
  the existing `tickBasedReturnToIdle` clip rule; the preview must settle
  without a snap.
- The target actor is the local player or the avatar-editor live preview player
  (`anim_target local|preview`); map NPC/monster targets follow in the monster
  workflow. The panel states the target and the active pose source
  (clip vs procedural).
- Editing a phase/pose emits `anim.editor.phase.saved` with action, phase,
  tick, part, and the new revision/hash. A preview never changes collision,
  damage, hit eligibility, or movement (`anim.editor.gameplay_state_changed`
  must never fire).

### 3D sword-fighter move authoring

The in-game editor is a complete authoring path for Swordsword and other
SSBM-style attack clips; authors are not required to leave MiMITA for Blender.
For each move, the editor can create/edit the 3D body and sword poses, phase
markers, per-tick attached hit-volume position/size, movement impulse data,
weapon attachment, and the return pose, then preview the result on a visible
actor and save/reload it through the shared animation/action format. Blender
import/export remains a compatible alternate authoring path and must round-trip
to that same format and content revision.

During authoring and preview, draw the sword/blade, active hit volume, target
body volume, and their overlap in distinct high-contrast colors. Scrubbing the
timeline updates these overlays at the exact authored tick. The overlay is a
debug/authoring visualization and never changes contact, damage, or collision.
The finished Mode 3 presentation must also keep the sword fighter and active
attack readable against the stage; exact palette and gameplay effect remain
creator-tunable within the shared rendering owner.

Extend existing evidence rather than adding a second animation event path:
`anim.editor.preview.started` identifies the selected move and whether its
volume overlay is visible; `anim.editor.scrubbed` records the move, tick,
attached hit-volume transform, and phase; `anim.editor.phase.saved` includes
the action revision/hash and hit-volume edit. A missing/invalid hit volume
rejects the preview/save and preserves the last valid asset. Human-visible
acceptance confirms the blade, active volume, target volume, and intersection
are easy to distinguish while scrubbing and in the Mode 3 match.

## Save contract

- Save into `config/animations/overrides/<avatar-or-set>.json` by default. The
  base library under `config/animations/library/` is not modified by the editor.
- Overrides are merged over the base clip at load time and are hot-reloaded by
  the existing animation-set watcher.
- Saving never restarts the current action, hit windows, sound markers, or
  movement authority. A later valid save replaces the override atomically.
- A malformed save keeps the last valid override and emits one bounded
  `anim.editor.reload_rejected` event.

## Weapon pose layer

The same panel provides a weapon layer:

- Select a weapon id and an action state (`idle`, `fire`, `reload`, `equip`,
  `aim`) and, for authored actions, a phase (`windup`, `active`, `recovery`,
  `return`). The phase attachment is applied on top of the part pose.
- Edit the viewmodel/hand attachment transform: position offset, rotation, and
  scale. First-person and third-person use one pose owner; there is no separate
  viewmodel-only animation path. The visible arms, weapon, and hand attachment
  use the same render-pose function as the body.
- `anim_weapon_save` writes an override under `config/weapons/<id>/pose-override.json`
  or the existing weapon pose JSON owner.
- The editor reports sight alignment, muzzle alignment, and hand-to-grip distance
  so iron sights can be tuned without guessing.

## Complete editor capabilities

The editor supports two-bone foot/hand IK layered after the clip pose and
Blender/glTF animation import/export. Per-face texture, UV, and vertex editing
are owned by
[`../creators/model-and-texture-editor.md`](../creators/model-and-texture-editor.md);
this editor previews their result. Monster/RPG attack authoring uses this same
animation editor; monster tabs, attachment references, and active hit shapes
are owned by
[`../creators/monster-authoring.md`](../creators/monster-authoring.md). The RPG
tracker owns implementation order and evidence.

## Diagnostics and acceptance

- `anim.editor` records opened/closed, preview started/stopped, scrub, mode,
  key added/deleted, target, and save/reload with actor, clip, tick, part, and
  content hash.
- `anim.editor.override.saved` records override path, avatar/clip key, part
  count, and `content_hash`.
- Acceptance: `anim_list`/`anim_play`/`anim_stop`/`anim_scrub` work live in a
  pinned run; a moved limb is visible at the edited tick; save/reload survives a
  restart with an identical content hash; no gameplay authority changes while
  previewing.
- Phase acceptance: edit windup/active/recovery/return markers plus a per-tick
  key and a per-phase attachment, play each phase, and confirm the pose, the
  active window, and the attachment come from the authored phase; return
  settles to idle without a snap.

## Fold-in scope

The command backend in this document is the first milestone. The finished
editor is one mode of the map editor, including the weapon/hand pose editor and
per-tick tracks. That combined target is
[`animation-and-weapon-pose-editor.md`](animation-and-weapon-pose-editor.md).

This document remains authoritative for the animation clip list, transport,
scrub, and override-save semantics. The combined spec adds the editor shell,
selection, gizmos, timeline, and weapon pose.

## Decision log

- 2026-12-13 — The in-game animation editor must author the complete SSBM-style
  sword-move loop, including phase timing, per-tick hit-volume attachment, and
  high-contrast overlap preview; Blender remains an interchangeable import and
  export path to the same clip format. Context: `issue-b3d7a9a0efb8`.

- 2026-11-29 — Clips, transport, scrub, and override save stay in this document;
  the shell/IK/pose/hitbox GUI is the companion spec. Model/texture/UV authoring
  moves to `creators/model-and-texture-editor.md`, and monster attack timelines
  stay in `creators/monster-authoring.md`. Rationale: one owner per concern.
  Context `ctx-ca79fa5a6f79`, issue `issue-f671d8d149fd`.
- 2026-11-29 — The action phase pose contract (phases, per-tick tracks, per-phase
  attachment, return-to-idle) is owned by `animations/animations.md` and authored
  by this editor; weapons, NPC melee, and monster attacks consume it instead of
  adding parallel phase systems. Rationale: one evaluator means the visible pose,
  contact shape, hit volume, and preview cannot drift. Context
  `ctx-ca79fa5a6f79`, issue `issue-f671d8d149fd`.
- 2026-11-29 — The editor target is selectable between the local player and the
  avatar-editor preview player (`anim_target`); a spawned in-world monster
  preview target follows in the monster slice. Rationale: the map editor already
  shows the local actor, and the avatar preview is the only other visible actor
  today.
- 2026-11-29 — Overrides save per avatar/clip under
  `config/animations/overrides/<avatar>/<clip>.json`; a world may layer its own
  override on top (`world-projects/world-overrides.md`), but the save format is
  unchanged. Rationale: the same authoring result works locally and in a world.
- 2026-12-08 — The RPG Animation Editor authors each monster's idle, walk,
  attack, hurt, and death clips with per-tick poses; an attached weapon follows
  the authored limb pose, and its active-phase hitbox, sound, and effect
  references use the same project revision. Context `ctx-1e88c5f7b76c`,
  issue `issue-f671d8d149fd`.
