# Animation editor 1b: dense per-tick keys and per-phase attachment

- Timestamp: `2026-11-30T05:50:00Z`
- Agent: `anim-editor-1b`
- Issue: `issue-f671d8d149fd`
- Generation 926 (compiled `map-editor.cpp`, `weapon-commands.cpp`, the pose
  model and viewmodel); pinned run `20261130_053640` (mode 41, online)
- Proof: `evidence-af9179ced71d`, task proof `task-proof-5913a7203eef`
  (`anim.editor.phase.saved`)

## Delivered

1. **Dense per-tick keys** — `MapEditor::animationDenseKeys()` bakes one override
   key per simulated tick for the selected part from the base clip, with one
   undo snapshot. Commands: `anim_dense`, panel button "Dense keys (one per
   tick)". Event: `anim.editor.keys.dense` (actor, avatar, clip, part, ticks).
2. **Per-phase attachment tracks** — `WeaponPoseTrack` gained `scale`;
   `WeaponPoseDef` gained `windup`, `active`, `recovery`, `return` tracks.
   Parsed and saved in `config/weapons/pose/<weapon>.json` alongside the
   existing base/fire/reload/ads tracks.
3. **Runtime application** — the viewmodel applies the matching phase track on
   top of the base pose while `player.weaponPoseActionState` ends in
   `_windup`/`_active`/`_recovery`/`_return`; visual only, never damage.
4. **Authoring surface** — `weapon_pose_phase <base|windup|active|recovery|return>`
   routes `weapon_pose_set` into the selected phase; the animation panel gained
   a four-phase selector and phase offset/rotation/scale sliders.
   Event: `anim.editor.phase.saved` (weapon, phase, path, offset, rotation,
   scale) per enabled phase on save; `editor.weapon.phase` on selection.

## Runtime evidence (gen 926, run 20261130_053640)

```
mapeditor 1 -> anim_editor 1 -> anim_play 1 -> anim_dense -> anim_save
weapon_pose_select monster_goblin_claws -> weapon_pose_phase active
-> weapon_pose_set offset 0.02 0.03 0.04 -> weapon_pose_set rot 1 2 3
-> weapon_pose_save
```

- `anim.editor.keys.dense` part=head ticks=60
- `anim.editor.override.saved` content_hash `21be04ee…` (dense override)
- `editor.weapon.phase` phase=active
- `editor.weapon.pose` field=offset/rot phase=active
- `anim.editor.phase.saved` phase=active offset `[0.02,0.03,0.04]`
  rotation `[1,2,3]` path `config/weapons/pose/monster_goblin_claws.json`
- the pose JSON on disk contains the `active` track with those values

Test override and pose files were removed after the proof; the journals and
proof records persist.

## Not delivered in this slice

- **Marker editing with `sourceTick` retiming.** Clip markers are consumed from
  the animation library by the melee clip-timeline index
  (`src/combat/weapon-melee-config.cpp`, `buildClipTimelineIndex`). Letting the
  editor retime them requires an override-aware timeline source (a loader/index
  change owned by the animation config path), not an editor-only write. Spec is
  written; implementation needs its own slice.
- **Return segment runtime semantics.** The `return` track is authored, saved
  and applied when a replicated pose state ends `_return`, but no action emits a
  `_return` phase yet; the action timeline still ends at recovery. This is the
  next action-runtime slice.
- **1c in-world monster preview actor and attack timeline authoring.** Not
  started. The avatar preview player is rendered only by the avatar-creator
  screen, so a visible preview needs an in-world render/spawn path; the attack
  timeline needs its editor surface. Both specs exist
  (`animation-editor.md`, `monster-authoring.md`, `animations.md`).

## Build note

A concurrent whole-DLL build (generation 926) picked up these changes from the
snapshot and compiled them successfully; the agent's own build request was
rejected while that build was in progress and was then rejected explicitly. The
queued note was consumed by generation 926. No packet, collision, damage, or
movement data changed.
