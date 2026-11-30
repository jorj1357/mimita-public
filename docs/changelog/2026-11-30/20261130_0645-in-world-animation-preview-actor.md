# In-world animation preview actor

- Timestamp: `2026-11-30T06:45:00Z`
- Agent: `anim-preview-actor`
- Issue: `issue-f671d8d149fd`
- Generation 935 (map-editor change compiled in attempt
  `game-dll-20261130T062824239169Z-a61df0`; the attempt later failed on another
  agent's `world-shader.cpp`, and the cached object was linked into 934/935)
- Pinned runtime `20261130_063451`
- Proof: `evidence-bc111241c5f2` (`anim.editor.preview.actor`)

## Change

`MapEditor::renderWorld` now renders the avatar-editor preview player **in the
world** when the animation editor is open and the target is `avatar_preview`:

- it updates the menu preview player, applies the current avatar if it differs,
  places it 4 m in front of the map-editor camera at floor height, and renders it
  through the shared `renderNetworkPlayer` actor path;
- it emits `anim.editor.preview.actor` at 1 Hz (actor, avatar, position, clip,
  target) so the path is visible in the journal;
- it is presentation-only: no collision, damage, movement, packets, or profile
  writes. The preview player is not added to the map or a network session.

## Runtime evidence (gen 935, runtime 20261130_063451)

Commands: `mapeditor 1 → anim_editor 1 → anim_target preview`.

```
anim.editor.target target=avatar_preview
anim.editor.preview.actor actor=Guest7506 avatar=jasonheadless
  clip=mimita_sizing_6_crouched position=[-38.185, -0.003, -0.037]
  target=avatar_preview
```

The 1 Hz events repeat at the same placement, proving the in-world render path
runs while the editor is open. A **human visual check** is still required to
confirm the actor is visible and reads clearly in front of the camera.

## Not done in this slice

- **Attack-timeline editor** (phases + active-sphere tracks authored on the
  preview monster): the preview stage now exists, but the editor panel and the
  save path are not implemented. Spec: `monster-authoring.md` and
  `animations.md` (action phase pose contract).
- **Override-aware marker retiming**: still needs the actor-aware/override-aware
  timeline source.
- **Test-run blocker**: the root dev-loop still has a pending EXE build whose
  link fails (`issue-32c0f38eb701`); the proof used `--request start-runtime`.

No gameplay authority changed.
