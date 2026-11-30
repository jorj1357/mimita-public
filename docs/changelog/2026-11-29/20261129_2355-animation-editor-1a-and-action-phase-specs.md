# Animation editor 1a and the action phase pose contract

- Timestamp: `2026-11-29T23:55:00Z`
- Agent: `anim-editor-1a`
- Issue: `issue-f671d8d149fd`
- User context: `ctx-ca79fa5a6f79`
- Build: generation 916 (map-editor.cpp compiled, 25.4 s); pinned run
  `20261129_234413` (mode 41, status online)
- Proof: `evidence-889ec30c875f`, task proof `task-proof-fcfba738a436`
  (`anim.editor.override.saved`)

## Specs written/amended

- `docs/specs/animations/animations.md` — new **Action phase pose contract**:
  windup/active/recovery/return phases, sparse or dense per-tick tracks for any
  part, per-phase attachment transform, explicit return-to-idle, one evaluator
  shared by player weapons/NPC melee/monster attacks, damage only inside
  `active`, validation and good/bad events.
- `docs/specs/animations/animation-editor.md` — phase editor section, per-tick
  keys, per-phase attachment, return-to-idle, target selection, new evidence
  events (`phase.saved`, `target`, `phase.rejected`), phase acceptance, decision
  log entries.
- `docs/specs/animations/animation-and-weapon-pose-editor.md` — weapon mode now
  authors per-phase attachments and states the target.
- `docs/specs/creator-tools/weapon-authoring.md` — per-phase attachment, return
  segment, shared action data for players/NPCs/monsters, acceptance.
- `docs/specs/creators/monster-authoring.md` — attack timelines carry body pose
  tracks + attachment using the same contract.
- `docs/specs/creators/materials-and-surface-sounds.md` — authored phase tint
  (e.g. red active arm) resolved by the render owner, never damage.
- `docs/specs/world-projects/world-overrides.md` — `animation` keys extended to
  phases/poses/attachment; new `attack` domain.
- `docs/specs/creators/model-and-texture-editor.md` — stable attachment socket
  names (`hand_right`, `muzzle`, `attack_origin`).
- `docs/specs/gui/inventory.md` — grid and placeholder icons recorded as
  resolved decisions.
- `docs/specs/mods/luau-scripting.md` — optional `play_action` and phase-tint API
  rows (still DRAFT/gated).
- `docs/ROUTER.md` — animation row names the action phase contract owner.

## Implementation 1a

`src/mapeditor/map-editor.{h,cpp}` and `src/entities/aim-commands.cpp`:

- One animation target accessor (`animationTargetPlayer`) used by the whole
  editor: local player by default, or the avatar-editor live preview player.
  `anim_target [local|preview]` and a panel target button switch it; the switch
  emits `anim.editor.target`.
- The panel/terminal shell now targets that actor for clips, duration, parts,
  play/stop/scrub, keys, undo/redo, save/reload, and gizmos.
- Spec-named bounded events: `anim.editor.opened/closed`,
  `preview.started/stopped`, `scrubbed`, `key.added/deleted`, `part.selected`,
  `mode`, `undo`, `redo`, `save.rejected`, `target`, `override.saved` (with
  `content_hash`), `reloaded`.
- Save hashes the written override via `MimitaWorldProject::sha256File`.

## Runtime evidence (pinned run 20261129_234413, gen 916)

```
mapeditor 1 -> anim_editor 1 -> anim_list -> anim_play 1 -> anim_scrub 10
-> anim_key -> anim_save -> anim_reload -> anim_target preview -> anim_list
```

- `anim.editor.opened` target=local_player actor=NPC Dev avatar=jasonheadless
- `anim.editor.preview.started` clip=mimita_sizing_6_crouched duration_ticks=60
- `anim.editor.scrubbed` tick=10
- `anim.editor.key.added` part=head tick=10
- `anim.editor.override.saved` path
  `config/animations/overrides/jasonheadless/mimita_sizing_6_crouched.json`
  `content_hash=4b6ac42ea17fdd9a3e5a571961f4e361aa98dd3a0de91ad4679dd880594a6596`
- on-disk SHA-256 of that file equals the event hash; `anim.editor.reloaded`
  found=true
- `anim.editor.target` avatar_preview after `anim_target preview`
- zero `anim.editor.save.rejected`; no gameplay-state event exists to fire

The test override file was removed after the proof; only the journals and the
proof records persist.

## Not done in this slice

- **1b** (next): phase marker editing with `sourceTick` retiming, per-tick
  dense keys, per-phase attachment authoring, explicit return-to-idle save, and
  `anim.editor.phase.saved`.
- **1c**: spawn an in-world monster preview actor (the avatar preview player is
  rendered only by the avatar-creator screen, not the map editor), plus monster
  attack timelines.
- Human visual check of the edited pose; the run proved the event contract and
  save round-trip, not the look.
- No collision, damage, movement, or packet changes. `SnapshotPacket` is
  untouched.
