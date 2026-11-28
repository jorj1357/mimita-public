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
- `config/debuglogger.json` enables the `animation` structured category at
  `important` so `editor.anim.*` and `editor.gizmo` appear in the journal.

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
  `weapon-json-config.cpp`. No object in cache `b10e3a31b3ae8637` defined them.
- Minimal repair: content comments in both `.cpp` files forced a fresh source
  hash and object rebuild; no behavior change.
- Generation 835 was a no-op for M1 because the source revision matched.
- A comment-only revision bump in the three M1 files forced attempt
  `game-dll-20261128T215317795141Z-eb3629`, which published **generation 836**.
- Generation 836:
  - DLL: `build/game/generation-836/game-g836.dll`
  - SHA-256: `ab0801facf9c8f6e4d7ac112476e8236c95f1e23d0ddb5ac95a4e970c1f0b022`
  - `changed_sources`: `src/entities/aim-commands.cpp`,
    `src/mapeditor/map-editor.cpp`
  - `changed_headers`: `src/mapeditor/map-editor.h`
  - compile 549.1 s, link 8.7 s, total 569.0 s
- The resource policy worker ran generation 835 at 1 job and below-normal
  priority under pressure; the M1 build 836 was started before the aggressive
  job edit, so it used the prior one-job calculation.

## Runtime proof

Run `20261128_221052` (Bloodtest – Slaughterhouse 1 no NPC, generation 836):

- `editor.anim.open` — actor `NPC Dev`, avatar `monsternormal`, clip
  `mimita_sizing_6_crouched`, open=true.
- `editor.anim.play` — same avatar/clip, loop=true, duration 60 ticks.
- `editor.anim.stop` — same actor/clip.
- `editor.gizmo` — keys 2 move, 3 scale, 4 rotate.
- `anim.editor` — toggle, play, scrub tick 10, stop, move, scale, rotate.
- `agent.gui.scan` — 37 widgets including clip rows 0–8, play/stop/close,
  step buttons, and four gizmo buttons; this proves the panel rendered.
- `agent.gui.button` — panel Play, Step forward, and Stop clicks were injected.
- Evidence records: `evidence-e5dc4b193c00`, `evidence-6fb1c9969cd5`,
  `evidence-bbb6f7e8db21`, `evidence-3af08a7e5416`,
  `evidence-f74f2036850b`, `evidence-f6558cc982e6`.
- `editor.anim.scrub` is emitted at Verbose and was filtered by the
  Important animation category; the command-level `anim.editor` scrub event
  and the panel Step button click are recorded instead.
- Human visual acceptance of the panel layout is still pending.

## Validation

- `git diff --check` completed without whitespace errors (CRLF warnings only).
- No compiler was invoked directly.
- `nm` on the failed link object confirmed the undefined references.
- Generation 836 contains the M1 files; the pinned client journal contains the
  editor events above.
- The panel opens, plays, stops, steps, and switches 2/3/4 gizmo modes.

## Next

1. Implement M2: actual part gizmos, keyframes, undo, override save/reload.
2. Make the gizmo button IDs unique (`map-editor-anim-gizmo-1..4`).
3. Route `anim_play`/`anim_stop`/`anim_scrub` terminal commands through
   `MapEditor` so `editor.anim.play/stop/scrub` fire from both GUI and command.
4. Raise `editor.anim.scrub` to Important or document the Verbose requirement.
5. Then M3 procedural/IK.
6. Do not start item 8; the probe issue owns it.
7. Keep NPC/TDM out of this work.
