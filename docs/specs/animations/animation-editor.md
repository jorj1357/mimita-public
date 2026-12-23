# Animation and weapon-pose editor

**Status:** desired behavior contract for the in-engine animation editor.

## Purpose

Let a creator select an actor or arbitrary skeletal rig, pose and keyframe any
bone, supported part, or stable mesh vertex, play any animation clip, scrub its
fixed-tick timeline, and edit transforms with in-world move/rotate/scale
gizmos. The same editor
owns live weapon pose tuning and per-tick action poses. Blender/glTF and the
in-game editor operate on compatible rig and clip data so a creator can move
between them without losing the authored motion.

## Evidence contract

Bounded events (edge/1 Hz), common envelope.

### Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `anim.editor.preview.started` | a clip preview begins | `actor`, `avatar`, `clip`, `loop`, `tick`, `move`, `hit_volume_overlay_visible` | preview uses the real pose path and shows the authored attack volume |
| `anim.editor.preview.stopped` | preview ends/restores | `actor`, `clip`, `reason` | normal animation resumes |
| `anim.editor.scrubbed` | playhead moves (sampled) | `actor`, `clip`, `tick`, `part`, `move`, `phase`, `hit_volume_transform` | tick-accurate pose and hit-volume sampling |
| `anim.editor.key.added` / `.deleted` | keyframe edit | `actor`, `clip`, `rig_id`, `mesh_id`, `mesh_revision`, `target_kind`, `target_id`, `tick`, `channel`, `value`, `interpolation`, `revision` | arbitrary bone/part/vertex keyframes reference the intended rig or mesh revision |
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
| `anim.editor.vertex_target_missing` | a vertex track references a removed or unknown stable vertex id | `clip`, `mesh_id`, `mesh_revision`, `vertex_id`, `revision` | invalid vertex tracks are rejected, never rebound by array index |
| `anim.editor.phase.rejected` | empty/overlap/invalid phase or hit-volume edit | `action`, `phase`, `reason` | phase structure and attached volume are valid |

### Accuracy indicators

- Preview tick == authored tick (zero off-by-one) across scrub/step/loop wrap.
- Save → reload round-trip preserves keyframe count, values, and interpolation;
  `content_hash` identical.
- Arbitrary rig bone transforms sampled at authored ticks match the preview and
  runtime after parent transforms are composed; GLB import/export preserves
  hierarchy, skin weights, clip names, durations, and sampled poses within the
  declared numeric tolerance.
- Vertex-deformation tracks resolve stable vertex ids against the clip's exact
  mesh revision; save/reload and supported import/export preserve the same
  deformed positions at keyed and interpolated ticks within the declared
  numeric tolerance.
- A topology revision that removes or changes a referenced vertex produces an
  explicit rejection and leaves the last valid clip intact; no index-based
  fallback silently deforms another vertex.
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
  target from the model's arbitrary rig/mesh hierarchy.
- The creator can select any bone or stable vertex id through the in-game
  hierarchy/viewport, or use `anim_target <stable-target-id>`. The six semantic
  avatar parts are convenient named targets, not a limit on what can be keyed.
- `anim_key add [tick]`, `anim_key delete [tick]`, and `anim_key set` write a
  keyframe for the selected target at the current tick.
- `anim_mode move|rotate|scale` selects the gizmo; G/R/S are the hotkeys. Move and
  rotate are the primary modes; scale is also fully available in the target
  editor.
- Gizmos use the map-editor handle style and screen-space picking. Dragging edits
  the selected target at the current tick only. Vertex selection and dragging
  use the model editor's stable topology identities and selection rules.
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

## Animation curve strip and weighted rig deformation (2026-12-23)

The in-game animation editor timeline includes a sampled channel curve strip
under the ruler. `anim_curve <rotation|translation|scale> <x|y|z>` (or the
ROT/POS/SCL and X/Y/Z buttons) selects the displayed channel and axis and emits
`anim.editor.curve.channel` (`clip`, `channel`, `axis`, indices). The strip
samples the same draft/base override evaluator used by live preview at 48
points across the clip duration, draws the curve polyline, keyframe markers,
selection/playhead line, and min/max range, so interpolation changes
(`anim_key_interp linear|smooth|ease_in|ease_out|ease_in_out|step`) and key
edits are visible in the editor. Playhead/key drag, `anim_key_move`,
`anim_key_interp`, and `anim_key_delete` continue to operate on the same draft.

Weighted custom rig meshes authored in `avatar-editor.md` render through the
same pose skeleton and live tick-preview path as the body; scrubbing/keying the
bound joints deforms the mesh visibly in the viewport (presentation-only, no
gameplay/collision delta). Good events: `anim.editor.curve.channel`,
`anim.editor.scrubbed`/`anim.editor.key.*`, `rig.pose.sample` with
`skinning="linear_blend_multi_joint"` and changing skinned bounds, and a
framebuffer screenshot showing the curve strip and deformed mesh. Bad events:
curve samples disagree with the preview value at the playhead, a weighted mesh
stays rigid or disappears, or previewing changes collision/damage/movement.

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

The editor supports arbitrary skeletal hierarchies and per-bone transform
channels, two-bone foot/hand IK layered after the clip pose, and Blender/glTF
animation import/export. Per-face texture, UV, and vertex editing
are owned by
[`../creators/model-and-texture-editor.md`](../creators/model-and-texture-editor.md);
this editor previews their result. Monster/RPG attack authoring uses this same
animation editor; monster tabs, attachment references, and active hit shapes
are owned by
[`../creators/monster-authoring.md`](../creators/monster-authoring.md). The RPG
tracker owns implementation order and evidence.

In addition to skeletal animation, creators can key direct mesh-vertex
deformation. Each sparse deformation key identifies the model asset revision,
stable vertex ids, the clip tick, position-offset channel, values, and
interpolation. This is distinct from bone skinning: bone tracks move rigged
vertices through weights, while direct vertex tracks sculpt selected points
over time. Topology edits never reinterpret a track by vertex array position.
Import/export preserves direct deformation through interoperable morph-target
animation where the format can represent it, and through a versioned MiMITA
extension otherwise; reimport in Blender-compatible workflows must preserve
the sampled vertex positions and source mesh identity.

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
- Vertex-animation acceptance: select a stable vertex id, key two deformation
  values at different ticks, scrub and play the clip, and observe the expected
  mesh deformation; save/reopen and supported export/import preserve the same
  samples. Mutating the mesh revision or removing the target vertex must trigger
  `anim.editor.vertex_target_missing` or a save rejection and preserve the last
  valid clip.
- Phase acceptance: edit windup/active/recovery/return markers plus a per-tick
  key and a per-phase attachment, play each phase, and confirm the pose, the
  active window, and the attachment come from the authored phase; return
  settles to idle without a snap.

## Complete editor ownership

The complete animation editor is one mode of the map editor and includes the
clip list, transport, scrub, keyframe timeline, arbitrary rig selection,
vertex selection/deformation tracks, in-world gizmos, weapon/hand pose editing,
and per-tick tracks. This document owns clip, transport, scrub, and
override-save semantics. The combined
[`animation-and-weapon-pose-editor.md`](animation-and-weapon-pose-editor.md)
spec owns the shared editor shell, selection, gizmos, and weapon pose. Both
specifications describe the full target; implementation order and progress
belong in the linked issue.

## Decision log

- 2026-12-13 — the in-game animation editor targets arbitrary imported or
  in-engine-created rig bones, not only the six semantic avatar parts. Mesh
  topology and rig authoring belong to the model editor; this editor keys the
  rig's bone transforms and evaluates named clips against that same hierarchy.
  Rationale: creators must be able to model and animate complete characters in
  MiMITA while retaining Blender/glTF interchange. Evidence/context:
  `issue-f671d8d149fd`.
- 2026-12-14 — this specification describes the complete in-game animation
  editor from the start; implementation milestones must not narrow the target.
  Rationale: the finished editor must support the creator outcome regardless
  of which implementation task lands first. Evidence/context:
  `issue-f671d8d149fd`.
- 2026-12-14 — the full animation target includes direct per-vertex deformation
  keyframes in addition to skeletal bone animation. Vertex tracks bind to stable
  vertex identities and an exact mesh revision; they are never interpreted by
  array index after topology changes. Rationale: creators requested Blender-like
  vertex animation inside MiMITA, and skinning alone cannot represent arbitrary
  point animation. Evidence/context: `issue-f671d8d149fd`.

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

## Map editor integration cross-reference — 2026-12-18

Shared numerical property widgets, gizmo conventions, selection/pivot rules and
layout tokens introduced for the Map Editor (`docs/specs/entity-editor/entity-editor.md`,
ledger 2026-12-18) are intended for reuse here. The Animation Editor retains its
focus-scoped tool controls and does not change the main Map Editor tool.

## Blender workflow reference — 2026-12-20

The notes at the top of [animations.md](animations.md) describe a proposed
creator workflow. This document owns the editor behavior. The following is a
desired workflow, with implementation and visual verification still pending.

1. Open a 3D creation, select an actor or rig, and open Animation.
2. Choose a clip from the project. Show its source path and provide a
   platform-supported way to reveal it when available.
3. Use the timeline to scrub, step, toggle playback, reverse, change speed,
   and loop. Scrubbing immediately samples the selected pose.
4. Select a rig part in the viewport or hierarchy. Move, rotate, or scale
   it with the shared gizmos. Insert a key for the selected channels at the
   current tick. The command, button, and remappable input invoke the same
   operation.
5. Show Auto Key clearly as ON or OFF. When enabled, a confirmed transform
   writes keys for changed channels at the current tick. With it off, edits
   remain preview changes until explicitly keyed. Scrubbing alone never keys.
   During playback, key only ticks actually edited. Group a drag into one
   undo action.
6. Add and rename timeline markers such as windup, active, and recovery.
   Markers label time. Gameplay phase boundaries require explicit validation
   under the action phase contract.
7. Save the clip through the existing save owner. Keep tracks addressed to
   rig targets and channels. Reuse on another rig requires an explicit target
   mapping and compatible rest transforms. Reject missing targets rather
   than silently assigning by array index.

The timeline is the first editing surface. A Dope Sheet can expose individual
channels and a Graph Editor can expose interpolation curves later. Reuse the
same clip data and sampling path in every view. Keep Luau responsible for
authored composition policy under `R-ANIM-LUA-01`.

### Source study and licensing

Blender's editor code is publicly available in the
[official mirror](https://github.com/blender/blender). Useful starting points
are [keyframing operators](https://github.com/blender/blender/blob/main/source/blender/editors/animation/keyframing.cc),
[curve insertion](https://github.com/blender/blender/blob/main/source/blender/animrig/intern/fcurve.cc),
and [graph drawing](https://github.com/blender/blender/blob/main/source/blender/editors/space_graph/graph_draw.cc).
The [code layout](https://developer.blender.org/docs/features/code_layout/)
explains the editor areas. The [timeline manual](https://docs.blender.org/manual/en/4.5/editors/timeline.html)
and [marker manual](https://docs.blender.org/manual/en/5.0/animation/markers.html)
describe the user workflow.

Blender is GPLv3 as a whole and individual files may have compatible licenses.
The keyframing file carries GPL-2.0-or-later. Check each file's header and
dependencies before reuse. Copying or adapting GPL code into distributed
MiMITA can impose GPL obligations on the combined work. For a proprietary
distribution, independently implement the observed interaction and algorithms
using MiMITA's own owners. Keep source links and attribution in the study
record. Review licensing before incorporating any actual Blender code.

### Verification

In a pinned editor run, scrub to tick 15, key one part, then scrub to tick 30.
Verify the selected pose and keyed channels, undo and redo, and save/reload.
With Auto Key off, transform and scrub without creating keys. With it on,
transform and verify one key update at the current tick. Check the existing
key-added and scrubbed events and save hash. Verify markers do not change
gameplay authority. A visible editor review remains required.

### 2026-12-22 continuation — markers, per-key selection, arbitrary rig nodes

- `AnimationClipOverride` persists `markers: [{name,tick}]`. Timeline markers
  are labels only; `anim_marker <add|delete|rename|move>` and the
  Marker +/− buttons edit them with undo, and clicking a marker scrubs to its
  tick (`anim.editor.marker.added|deleted|renamed|moved`).
- Timeline keys support sparse or dense per-key selection:
  `anim_key_select <tick>` and clicking a key marker select one key;
  `anim_key_move <from> <to>` or marker drag retimes it; `Delete key` deletes
  the selected key else the playhead key; `anim_key_interp <linear|smooth|
  ease_in|ease_out|ease_in_out|step> [tick]` sets easing on the selected/current
  key and for new keys. Events: `anim.editor.key.selected`,
  `anim.editor.key.moved`, `anim.editor.key.interp`, `anim.editor.key.deleted`.
- `anim_part <name>` and the part cycle include every named avatar skeleton
  node (`Player::nodes` base names), not only physical/render parts. Authored
  overlay tracks on non-part rig nodes are applied to the shared
  `perfectPoseSkeleton` each tick when an overlay entry exists; untouched nodes
  keep their rest transform. `anim_new` seeds only physical/render parts so new
  clips stay compact.
- To date the framebuffer-backed visual capture is proven separately; human
  visual review of the editor timeline remains open.

### Decision log addition (2026-12-22)

- Persist timeline markers inside the same override file as tracks, keyed by
  name and tick, rather than creating a second clip-metadata store. Markers
  never enter gameplay phase timing; attack phases remain the existing
  `attack_phase` owner. Context `issue-848a5ba01470`.

### 2026-12-23 continuation — phase preview and custom rig joints

### R-ANIM-EDITOR-KEY-DELETE-01 / R-RIG-JOINT-HIERARCHY-01 (2026-12-23)

- `anim_key_delete [tick]` selects the requested/current key tick and deletes
  that key across the current part's rotation/translation/scale channels
  through the same undo-backed editor owner, emitting
  `anim.editor.key.deleted`.
- `rig_editor_parent <joint> <parent>` reparents an existing custom joint
  under another skeleton node, rejecting cycles/self/unknown parents,
  rewriting both `Player::nodes` and `perfectPoseSkeleton`, updating
  `config/rig-sockets.json` and emitting `rig.joint.reparented`.
- `rig_editor_bind <joint> box <sx> <sy> <sz> [ox oy oz]` binds a rigid
  single-joint (weight 1) render mesh to a custom joint through
  `physicalBody.extraParts`/`extraPartMeshes`; the binding persists under the
  joint's `mesh` block in `config/rig-sockets.json`, is restored on model load,
  and emits `rig.joint.mesh_bound`. `rig_editor_bind_clear <joint>` removes it
  (`rig.joint.mesh_cleared`).
- `rig_editor_probe <joint>` emits `rig.pose.sample` with node index, parent,
  local offset, world position, bound-mesh name/vertex count and bound-mesh
  world center so keyed hierarchy motion and mesh binding can be compared
  numerically and visually in framebuffer captures.
- Bad evidence: reparenting creates a cycle or drops children, a bound mesh
  detaches from its joint during pose motion, or a deleted key remains in the
  saved override.

- `anim_phase_preview <windup|active|recovery|return>` requires an active
  `attack_edit <id>` attack draft and an active animation clip. It scrubs the
  timeline to the midpoint of the selected phase's authored tick range and
  emits `anim.editor.phase.preview` with clip, attack, phase, tick, phase
  start/length, total ticks, sphere count, and `damage_authority=false`; the
  existing non-damaging attack sphere overlay draws at the scrubbed tick.
- Custom rig joints created with `rig_editor_add <name> <parent> <dx> <dy>
  <dz> [rx ry rz]` are appended to the shared `Player::nodes` /
  `perfectPoseSkeleton` hierarchy, selectable by `rig_editor_select` and
  `anim_part`, and persisted under `config/rig-sockets.json`
  `avatars.<key>.custom_joints` (or `models` when no avatar key exists).
  `rig.joint.created` records name/parent/offset/rotation/node index. Custom
  joints have no mesh/skin weights yet.

Good evidence: phase preview event and visible active sphere overlay at the
preview tick; custom joint appears in `rig_editor_print`, can be keyed via
`anim_part <joint>`, survives reload/save, and appears in `rig.hierarchy`
loading. Bad evidence: preview mutates damage/authority, custom joint missing
after reopen, or duplicate nodes.

### Decision log addition

- 2026-12-23 — Store custom joints as named no-mesh skeleton nodes in the
  existing rig-sockets config instead of adding a second rig store or editing
  the broad `player.h`; phase preview reuses the existing attack timeline and
  scrub/overlay owners. Context `issue-848a5ba01470`.

- 2026-12-20 — Use Blender's timeline, keying and marker workflow as the
  interaction reference. Independently implement it with MiMITA's existing
  pose, command and save owners. This supports the requested workflow while
  avoiding unreviewed GPL code incorporation. Context `ctx-7f38bda92d9b`.

### Placed rig workflow

- 2026-12-23 — R-ANIM-EDITOR-TARGET-01: Add Object > Rig opens a body
  picker. Add creates an authored actor in the map and selects it in the
  Object Explorer. Animate Rig targets that placed actor's avatar and pose.
  Limb selection in the viewport and the editor's part list share the existing
  animation draft and timeline. Saved clips belong to the avatar.
- Reuse authored actors and the shared avatar preview. Keep authored placement
  separate from animated pose. Wait for the selected avatar to load before
  editing, and reject edits while the target is unavailable. Switching targets
  must not save a draft under the wrong avatar.
- Evidence: `map-editor.rig.picker.opened`, `map-editor.rig.added` with actor
  and avatar IDs, `anim.editor.rig.target.ready` with matching IDs and
  `anim.editor.rig.part.selected` with the selected part. Save/reopen must
  retain the actor avatar and a keyed limb. Wrong avatar, lost placement or
  an edit against an unavailable target are failures.
- Context: issue-848a5ba01470, user request for an in-game body picker and
  clickable limbs in the timeline editor.
