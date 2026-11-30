// 2026-11-28
/* purpose
* define one in-game editor for animation, procedural/IK, weapon pose, and hit volumes
* fold those modes into the existing map editor shell and its timeline
* make every edit live, replayable, and saved as a per-avatar/clip override
* this file DOES NOT define the base clip library or the final mesh format
* this file DOES NOT create a second editor shell or a second pose path
* this file DOES NOT own NPC behavior or TDM perception
*/

# Animation, IK, weapon pose, and hit volume editor

**Status:** Desired behavior contract.

## Evidence contract

Bounded events (edge/1 Hz), common envelope. Clip/transport/save events live in
[`animation-editor.md`](animation-editor.md); this table covers the shell, IK,
pose, and hit-volume modes.

### Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `anim.editor.mode` | mode switch | `mode` (`animation`/`ik`/`weapon`/`hitbox`), `actor`, `part` | one editor, explicit modes |
| `anim.editor.ik.target.set` | IK target placed/edited | `actor`, `part`, `target`, `pole`, `tick` | IK target is authored data |
| `anim.editor.ik.solved` | solve applied at a tick | `actor`, `chain`, `error_m`, `tick` | solve result is measurable |
| `anim.editor.pose.applied` | weapon/hand pose applied | `weapon`, `state`, `offset`, `rotation`, `scale` | pose uses one owner |
| `anim.editor.hitbox.edited` | hit volume added/moved/resized | `attack`, `track_id`, `tick`, `center`, `radius`, `enabled` | attack volume is authored |
| `anim.editor.preview.restored` | preview exits cleanly | `actor`, `mode` | gameplay state restored |

### Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `anim.editor.ik.unreachable` | target beyond chain reach | `actor`, `chain`, `error_m` | the pose is not silently clamped as authored |
| `anim.editor.ik.jitter` | solve oscillation over budget | `actor`, `chain`, `peak_m`, `window` | smoothness failed |
| `anim.editor.tether.over_budget` | torso tether over 0.01 m | `actor`, `offset_m` | pose broke the locked rule |
| `anim.editor.hitbox.outside_active` | volume active outside the active phase | `attack`, `track_id`, `phase` | **must never fire** |
| `anim.editor.hitbox.unsaved` | preview used an unsaved volume | `attack`, `track_id` | preview/apply mismatch |
| `anim.editor.gameplay_state_changed` | any authority delta while previewing | `field`, `before`, `after` | **must never fire** |

### Accuracy indicators

- IK target error reported in metres; a reachable target solves under the stated
  tolerance at every previewed tick.
- Torso tether offset stays ≤ 0.01 m throughout the clip.
- Weapon pose sight/muzzle/hand-grip distances reported before and after; the
  saved value reproduces them.
- Hit volume center/radius evaluated per active tick matches the saved track;
  no active volume outside the active phase.
- Zero gameplay authority deltas while previewing.

## Decisions locked for the first release

- Gizmo keys are **1 select/drag, 2 move, 3 scale, 4 rotate**. G/R/S remain
  optional text aliases, not the primary keys.
- Current actors keep the **six-part body**: torso, head, left/right arm,
  left/right leg.
- **One-bone IK now.** Segmented limbs and chains are specified, not
  implemented.
- **M5 is spec only**: segmented rig, skinned Source/CS-style mesh, UV editing,
  Blender round-trip.
- The **torso is the anchor**; the tether budget stays **0.01 m maximum**.
- NPC behavior and TDM perception are out of scope in this document.
- Procedural/IK is part of this spec, not a separate editor.

## The rule

> One editor, one selection model, one gizmo, one pose function.

The map editor owns selection, camera, gizmos, undo, and panels. Animation,
procedural/IK, weapon pose, and hit volumes are modes of that editor.

The first/third-person viewmodel, cosmetics, the visible hit volume, the muzzle,
and the projectile origin all read the same pose function. There is no separate
"editor pose" or "first-person pose".

## Runtime pose stack

The final pose is evaluated once per fixed tick, then interpolated for render.

```text
1. Base clip                  full or partial body from the clip
2. Clip mask                  which parts the clip owns
3. Aim layer                  arms + head + partial torso toward the aim target
4. Weapon pose                held weapon, hands, ADS, fire/reload tracks
5. Leg IK                     foot bottom point -> ground, forward bias
6. Tether                     torso-anchored translation clamp, 0.01 m max
7. Secondary motion           breathing/sway, added last and clamped
8. Final pose                 render, cosmetics, hit volume, muzzle, projectile
```

Rules:

- `poseActor(actor, tick, clip, overrides, aim, ik)` is the only pose entry.
- Render, cosmetics, hit volume, muzzle, projectile origin, and editor preview
  call it.
- The aim layer applies during normal movement, not only ADS.
- The tether runs after IK and weapon pose; it cannot be undone by a later layer.
- Secondary sway is clamped so it never overpowers aim.
- No per-frame randomness in the pose.

## Reusing existing clips

A clip can be full-body, upper-body, lower-body, or additive. `partMask` already
supports this. Add per-clip override fields:

```json
{
  "aimWeight": 1.0,
  "weaponWeight": 1.0,
  "ikWeight": 1.0,
  "swayWeight": 0.15,
  "mask": ["leftLeg", "rightLeg", "torso"]
}
```

The editor exposes these as sliders. A clip may keep some arm sway while the aim
layer still points the arms forward.

## Jitter and smoothness

Common causes:

- aim smoothing on the render frame instead of the fixed tick;
- applying a layer twice;
- tether clamping after the pose is composed;
- camera and body using different look directions;
- server correction written directly into the render transform;
- random idle motion.

Rules:

- evaluate pose once per fixed tick;
- interpolate root and part transforms for render;
- one smoothing owner per value;
- no hard server snap in normal play;
- deterministic secondary motion;
- emit a jitter verdict with per-part delta and acceleration.

Target for the local player body: **zero visible snaps**, no per-frame part
oscillation, p99 limb delta below the configured threshold.

## Editor shell and modes

```text
Map          existing object/block/chunk editing
Actor        select an actor and inspect its rig
Animation    clips, tick timeline, keyframes, overrides
Procedural   aim, foot IK, head/torso, tether, weapon clearance
Weapon       held weapon, hands, per-tick equip/fire/reload/holster
Hitbox       part volumes, per-part multipliers, per-weapon mode
Rig          read-only rig/socket inspector
```

Switching modes preserves the selected actor and camera. Undo is shared.

## Keys

| Key | Map mode | Animation / Procedural / Weapon / Hitbox |
|---|---|---|
| 1 | select / drag block across blocks | select part, keyframe, socket, or volume |
| 2 | move gizmo | move gizmo |
| 3 | scale gizmo | scale gizmo |
| 4 | rotate gizmo | rotate gizmo |
| G/R/S | optional aliases | optional aliases |

Number keys change meaning only in editor mode. Play mode keeps its normal
binds. A hint bar shows the active mapping.

## Actor selection

- The local player is the default target.
- `Tab` cycles parts; `Shift+Tab` cycles actors once actor picking lands.
- Clicking a visible part selects it using the same geometry as damage.
- The selected actor/part/socket is shown in the inspector.
- NPC selection is out of scope until the NPC owner exposes it.

## Animation mode

Layout:

```text
left:   numbered clip list (anim_list)
center: viewport with the selected actor
right:  inspector (clip, tick, keyframe, socket, blend weights)
bottom: transport + tick timeline
```

Transport:

```text
play / pause
loop on/off
stop
previous/next keyframe
scrub to tick
speed (0.25x, 0.5x, 1x)
```

Timeline:

- the horizontal axis is ticks, not seconds;
- keyframes are markers;
- the playhead is the current tick;
- selecting a marker selects its keyframe;
- the timeline shows duration and loop point.

## Procedural / IK mode

This is where the body is corrected without a new authored clip.

### Legs and feet

- Foot target is the bottom point or a small sphere at the bottom of the foot.
- Find the nearest reasonable ground point under/ahead of the hip.
- One-bone solve: rotate the leg at the hip so the foot bottom touches ground.
- Forward bias: the target is slightly ahead of the hip, never behind.
- Constraint: foot local forward >= hip forward - epsilon.
- If a clip puts the leg behind, IK overrides it.
- Tether translation stays <= 0.01 m; the step comes mostly from hip rotation.
- Align the foot to the ground normal within a limit.
- Foot lock/release for steps; no permanent skating.

### Arms and aim

- Aim target is camera forward or a world point.
- Project the target to the shoulder and rotate the arm toward it.
- One-bone now: the whole arm points; no elbow.
- Blend with the clip and weapon pose; `aimWeight` controls the mix.
- Head pitches toward the target with a clamp.
- Torso yaws/pitches a fraction; head counter-rotates to stay up.

### Tether

- Torso is the anchor.
- Head/arms/legs tether to torso sockets at 0.01 m translation max.
- IK and weapon pose run first; tether is the final compactness constraint.
- Tether diagnostics report per-part max distance and over-budget count.
- If a step needs more reach, rotate the leg; do not raise the tether.

### Weapon clearance

This fixes “the gun goes into the ground” and “the rocket hits the ground”.

- Compute the muzzle position and aim ray from the final pose.
- If the ray hits ground/geometry within `min_clearance`, raise the arm or clamp
  pitch.
- If still blocked, block fire and emit a warning event.
- Preview the clearance capsule in the editor.
- The projectile spawn is the muzzle, so fixing the pose fixes the rocket.

### Live tuning

- weights, limits, response seconds, ground offset, aim offset, pole direction;
- debug draw: foot target, ground normal, aim ray, muzzle clearance, tether line,
  joint limits;
- save to `config/animations/procedural/<avatar>.json`;
- hot reload.

## Weapon mode

- select weapon, attachment socket, hand;
- offset/rotation/scale with 2/3/4;
- per-tick tracks: equip, idle, fire, reload, holster;
- **per-phase attachment** for authored actions: windup, active, recovery, and
  the presentation-only return-to-idle, in addition to the state tracks above.
  The phase attachment is applied on top of the part pose and is shared by the
  rendered weapon, contact shape, and hit volume;
- edit the action markers and per-tick part keys in the action phase editor
  (`animation-editor.md`); this mode owns the attachment transform only;
- ADS, left-hand support, recoil;
- muzzle, projectile origin, and hit origin preview;
- weapon clearance preview;
- shared first/third-person pose;
- target: local player or the avatar-editor preview player; monster/NPC targets
  use the same mode through the monster workflow.

## Hitbox mode

- show part boxes/capsules for the selected actor;
- select and edit min/max, offset, rotation, radius;
- per-part damage multiplier;
- per-weapon mode: `precise` (Bloodtest) or `arcade` (thicker beam/capsule);
- preview a ray/projectile and show the part it hits;
- active-frame overlays for melee/weapon windows;
- save `config/hitboxes/<avatar>.json` and `config/weapons/hit/<weapon>.json`;
- live reload;
- debug overlay: what you see = what you hit.

## IK cost and networking

The client evaluates the pose/IK for rendering. The server does not simulate IK
every tick.

Replicated per actor, not per bone:

```text
root position, rotation, velocity
clip id, clip tick/time, playback rate
movement state: grounded, crouch, sprint, dash
aim yaw/pitch
weapon id and action state
```

- Local player: client predicts root and pose; server correction is an error
  signal, not the render transform.
- Remote actors: client gets root + clip + aim state and evaluates the pose and
  leg IK locally. Legs are not replicated per bone.
- Server hit validation:
  - **Arcade:** capsule or thicker beam; no exact limb pose.
  - **Bloodtest:** server evaluates the same deterministic pose at the claimed
    tick from a ring buffer of root/clip/aim state, only on hit queries.
- Do not replicate every bone.
- Ground height comes from a cached heightfield, not a full mesh raycast per
  foot per frame.
- LOD: offscreen/far actors update less often; idle actors sleep.
- No per-query allocations.
- Budget events: `anim.pose_ms`, `anim.ik_ms`.

## Data files

```text
config/animations/overrides/<avatar>/<clip>.json
config/animations/procedural/<avatar>.json
config/weapons/pose/<weapon>.json
config/hitboxes/<avatar>.json
config/weapons/hit/<weapon>.json
```

Rules:

- base clips and rigs are read-only;
- overrides record the base clip hash they were authored against;
- merge base + override deterministically;
- atomic save, hot reload;
- a base change that invalidates an override emits a warning event.

## Commands and events

```text
editor.mode
editor.select
editor.gizmo 1|2|3|4
editor.anim.open/list/select/play/stop/scrub/speed
editor.anim.key/copy-pose/paste-pose/mirror
editor.proc.foot/aim/tether/clearance/weight
editor.weapon.select/pose/track
editor.hitbox.select/edit/mode
editor.save
editor.reload
```

Events name actor, clip, tick, part/field, before/after, and override path.

## Milestones

### M1 — Animation mode shell

- Animation button/panel in the map editor.
- Local player as the default actor.
- Numbered clip list.
- Play/loop/stop.
- Scrub slider.
- Gizmo key state 1/2/3/4 (state only; editing is M2).
- Preview the clip on the actor.

**Proof:** `anim_list`, `anim_play N`, `anim_stop`, `anim_scrub` in a pinned
run; panel opens and closes; no simulation authority change.

### M2 — Editable clips

- 2/3/4 gizmos on the selected part.
- Add/delete/move keyframes.
- Interpolation step/linear/bezier.
- Undo/redo per gesture.
- Copy/paste/mirror/reset.
- Save/reload per-avatar/clip override.

**Proof:** move a limb at tick 10, save, restart, override persists; base clip
unchanged.

### M3 — Procedural / IK

- Foot ground solve with forward bias and no-behind constraint.
- Arm aim solve in normal movement.
- Head up, torso lean.
- Tether <= 0.01 m.
- Weapon clearance.
- Live tuning and debug draw.
- Save/reload procedural profile.

**Proof:** feet on flat/slope; arms aim at camera; head up; no leg behind;
tether verdict within budget; weapon does not clip ground.

### M4 — Weapon pose

- per-tick tracks, ADS, left-hand support, recoil;
- muzzle/projectile/hit origin;
- clearance preview.

**Proof:** pose edit moves preview, muzzle, and hit origin together; no ground
clip.

### M5 — Segmented rig and skinned mesh (spec only)

- upper arm / lower arm / hand, upper leg / lower leg / foot;
- joints, chains, IK targets, pole vectors, limits;
- Source/CS-style skinned mesh: skeleton, weights, materials, UV sets;
- GLB/GLTF import and Blender round-trip;
- map editor UV editing with the texture visible — now owned by
  [`../creators/model-and-texture-editor.md`](../creators/model-and-texture-editor.md);
- LODs, collision mesh vs render mesh;
- hitboxes authored on the mesh or generated from parts.

No implementation until M1–M4 are proven. The UV/texture half of M5 is owned by
the model and texture editor spec; this spec owns the rig, pose, IK, and hitbox
half and consumes that editor's part mapping.

## Non-goals

- NPC behavior, TDM perception, or NPC scheduling.
- A second editor window.
- A second first-person pose path.
- Replicating per-bone transforms.
- A big-bang rig rewrite before one-bone M3 is proven.

## Acceptance

- 1/2/3/4 select/move/scale/rotate in editor modes.
- Clip list, play/loop/stop, scrub, and preview work in a pinned run.
- Feet touch the ground and never sit behind the actor.
- Arms/head aim at the camera; torso leans; tether <= 0.01 m.
- The gun/rocket does not clip into the ground.
- The local player body shows zero hard snaps in normal play.
- Hit volumes are editable and preview the actual hit part.
- M5 is specified but not implemented.

## Related issues

- `issue-bddc51d31e8b` — visible=hit parity probe for ordinary players; decides
  whether full `ActorHitVolume` extraction is needed.
- `issue-f9d02184d3dd` — local player body/pose snapping; predicted render
  transform and zero hard snaps in normal play.
- `issue-2d4032ac8044` — socket lock, crouch, tick-advanced animation, and the
  editor scaffold umbrella.
