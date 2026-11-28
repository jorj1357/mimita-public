# Animation editor M1, spec milestones, prediction and visible-hit issues

- Task/agent: `anim-editor-impl`
- Date, time, timezone: 2026-11-28T20:35Z, ISO 8601
- Status: M1 code written; build queued behind an approved peer request; runtime proof pending
- Related issues: `issue-bddc51d31e8b` (visible=hit probe),
  `issue-f9d02184d3dd` (local prediction regression),
  `issue-2d4032ac8044` (socket/crouch/animation umbrella)

## Requested behavior

- Start the animation editor in the map editor, not a second window.
- Use 1/2/3/4 for select/drag, move, scale, rotate instead of G/R/S.
- Keep the six-part body and one-bone IK for now; segmented limbs and skinned
  meshes are spec-only.
- Keep the torso-anchored tether at 0.01 m.
- Add a procedural/IK mode for feet, aim, head/torso, tether, and weapon
  clearance.
- Add a weapon pose mode and a hitbox mode, editable live.
- Leave visible=hit as an investigation issue.
- File the local-player snapping regression.

## Specification changes

`docs/specs/animations/animation-and-weapon-pose-editor.md` now defines:

- the runtime pose stack (clip, mask, aim, weapon, leg IK, tether, secondary);
- clip reuse and blend weights;
- jitter/smoothness rules;
- the editor modes, including Procedural/IK and Hitbox;
- 1/2/3/4 gizmo keys;
- one-bone IK now, chain data model later;
- foot ground solve with forward bias and no-behind constraint;
- arm/head/torso aim;
- weapon clearance so the gun/rocket does not clip the ground;
- client pose/IK evaluation and server lazy hit validation;
- M1–M4 here-and-now milestones and M5 spec-only segmented mesh/UV work.

## Code changes

### `src/mapeditor/map-editor.h`

- Added `setAnimationOpen`, `animationOpen`, `setEditorGizmoMode`, and
  `editorGizmoMode`.
- Added the animation panel state and helper declarations.

### `src/mapeditor/map-editor.cpp`

- Added the animation panel: actor/avatar label, numbered clip list,
  play/loop/stop, tick step, scrub slider, 1/2/3/4 gizmo buttons.
- Clip list reads the local player's `AvatarAnimationSet`.
- Play/stop/scrub call the existing `Player::playOneShot`,
  `clearOneShot`, and `playOneShotAtTick`.
- Added an Animation toggle button to the map editor UI.
- Added key handling: 1–4 set the gizmo mode, Space toggles play/stop, Escape
  closes the panel while preserving normal editor behavior otherwise.
- Emits `editor.anim.open`, `editor.anim.play`, `editor.anim.stop`,
  `editor.anim.scrub`, and `editor.gizmo` events.

### `src/entities/aim-commands.cpp`

- `anim_editor` now opens/closes the map editor animation panel instead of a
  separate static flag.
- `anim_mode` now drives the map editor gizmo mode.

## Issues filed

- `issue-bddc51d31e8b` — investigate visible=hit parity for ordinary players;
  probe arm/leg/head, standing/crouched, hitscan/projectile before deciding
  whether full `ActorHitVolume` extraction is needed.
- `issue-f9d02184d3dd` — local player body/pose snaps instead of staying
  predicted; zero hard snaps in normal play, bounded error decay, walk/roll/
  vehicle proof.

## Build

- First M1 request `build-request-da2a25369f16` failed in `compile` on another
  agent's `src/engine/whole-game-entry.cpp` (private
  `DuelQueue::endPolling()`).
- The shared repair build `game-dll-20261128T204054281833Z-f985d2` then failed
  at **link**: `shutdownAnimationFileWatch()` and
  `WeaponData::shutdownWeaponFileWatch()` were undefined even though the
  definitions exist in `player-avatar-animations.cpp` and
  `weapon-json-config.cpp`. No object in cache `b10e3a31b3ae8637` defines them.
  This is the documented stale-object-cache link failure.
- Minimal repair applied: content comments in both `.cpp` files force a fresh
  source hash and object rebuild; no behavior change.
- Retry request: `build-request-b7d828b14f6d`, status `proposed`.
- Admission currently blocked: host CPU ~99.8%, so auto-approval waits for
  resource pressure to clear. No build is active.
- The M1 files have not been published or runtime-proven.

## Validation

- `git diff --check` completed without whitespace errors (CRLF warnings only).
- No compiler was invoked directly.
- `nm` on the failed link object confirmed the undefined references.
- No successful build or runtime proof yet; this changelog must be updated with
  the generation, DLL SHA, run ID, and journal after the retry build and pinned
  run.

## Next

1. Build the M1 change through the root dev-loop when the slot clears.
2. Start a pinned run and drive `anim_editor 1`, `anim_list`, `anim_play 3`,
   `anim_stop`, `anim_scrub 10`, `anim_mode move`.
3. Verify `editor.anim.*` and `editor.gizmo` events, panel open/close, and no
   simulation authority change.
4. Then implement M2 (gizmos/keyframes) and M3 (procedural/IK).
5. Do not start item 8; the probe issue owns it.
6. Keep NPC/TDM out of this work.
