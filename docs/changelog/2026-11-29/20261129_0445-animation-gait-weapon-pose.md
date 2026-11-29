# Animation M4 / RPG follow-up — gait owner, foot IK rewrite, weapon pose

- **Date:** 2026-11-29 (UTC)
- **Agent:** `animation-m4-rpg`
- **Issue:** `issue-2d4032ac8044`
- **Handoff:** `docs/handoffs/2026-11-29-animation-m4-rpg-handoff.md`
- **Generations:** 873, 874, 880 published (877 failed at compile, fixed; 878 superseded)
- **Proof run:** `20261129_043513` (gen 880, mode 61 Bloodtest – Slaughterhouse 1 no NPC)

## Shipped

### New owner: `src/entities/animation-gait.{h,cpp}`
Distance-phased gait (phase from distance travelled, not wall time), one stance
foot at a time, world-fixed plant with a plant-sweep-derived lead, swing
interpolation with lift, a rigid-leg reach clamp, and a two-axis analytic hip
Jacobian (lateral pitch + forward roll, two Newton steps). It also owns the
per-actor render-root ground offset.

### Foot IK rewrite
`animation-procedural-solver.cpp` no longer guesses a single-axis sign. It
ground-samples the gait target, calibrates the rigid leg length once in the
neutral pose, clamps the target onto the leg sphere, and returns a world-space
correction. `player-animation.cpp` conjugates it into the leg rest frame and
applies it before the 0.01 m tether. The gen-849 non-finite guard is kept.

Body height now follows the planted foot (`hip = ground + sqrt(L² − d²)`), which
is the only way a rigid one-bone leg can keep a foot on the floor while the
stride sweeps. That bob is applied to the render root only; the movement
capsule is untouched.

`anim.ik.foot` gained planted/target/slip/reach fields; new `anim.gait` event
(phase, stride, stance, reach, rig gap, root offset); new `anim.ik.skip` reason
diagnostic.

Config: `strideLengthM 0.8`, `swingFraction 0.5`, `liftM 0.12`; `cycleSeconds`
deleted (distance phasing replaced it); editor sliders updated.

### New owner: `src/combat/weapon-pose.{h,cpp}` (`WeaponPoseCatalog`)
`config/weapons/pose/<weapon>.json` owns socket, hand, base offset/rotation/scale,
fire/reload/ADS tracks, and the support-hand target. Atomic save, mtime hot
reload, editor preview. `weapon-viewmodel.cpp` applies it to the single world
weapon transform that also produces the muzzle, the collision capsule and
`weaponLocalToArm`, so one edit moves the preview, muzzle, projectile origin and
hit origin together. Seeded revolver, shotgun and swordsword files from their
weapon configs.

Editor: weapon-pose sliders plus Save/Reload in the procedural panel.
Terminal: `weapon_pose_select/set/save/reload/inspect` emitting
`editor.weapon.select/pose/save/reload` and `weapon.pose.preview`.

## Proven (gen 880, run 20261129_043513)

- `weapon.pose.loaded` revolver + shotgun, `editor.weapon.select` `had_file=true`,
  `editor.weapon.pose` offset `0.2,0,0` moved the same transform
  (muzzle `188.4996,-302.6620,735.5965` → `188.5351,-302.6505,735.6312`),
  `editor.weapon.save` wrote the file, `editor.weapon.reload` reloaded it.
- Tether at rest: `anim.tether.verdict matches=true`, `max_out_len 0.0099999`.
- Aim weights: 0.9/0.9/0.5/0.5 (`anim.pose.aim`, gen 867 run 20261129_030327).

## Not proven — isolated failing stage

The gait asks for a hip rotation and the rendered foot does not follow it. At
rest the solve requests `left_delta_deg` 6.1–7.3 while `left_behind_m` stays
+0.15..+0.17; walking (`t=82.3–92.8`) `left_behind_m` spans −0.426..+0.582,
`foot_z−ground_z` −0.172..+0.178, slip up to 1.24 m. The gait policy, plant
targets, reach clamp and body-height controller are live; the world correction
is discarded between the solver and the rendered local transform. Next owner
should verify the rest conjugation or route the correction through the arm aim
path, which is proven to move arms.

## Measurement

- `logs/2026-11-29/20261129_043513/measure-gait.json`
- `logs/2026-11-29/20261129_030327/measure-anim-ik-foot.json` (gen 867 baseline)
- Proof record on `issue-2d4032ac8044` for the M4 events.

## Build and resource notes

Builds 877–880 went through `agent-coord build request --auto` and the root
dev-loop only. Two admissions were refused by the host-memory gate while a
payload run held ~940 MB (available 382–1249 MB against reserve 1024 + 384 per
job); recorded on `issue-a1d83ebf2d8e`. Build 877 failed to compile on a
`WeaponPoseConfig` name collision with `player.h`; renamed to
`WeaponPoseCatalog`. No cache quarantine and no second builder.

## Deferred

Item 4 hitbox mode, Item 5 per-world NPC animation, Item 6 M5 rig/mesh.
Known limit: a rigid leg at the mode's 9 m/s walk needs a ~5–11 cm gait bob at
high cadence; M5 knees are the real fix. Human visual acceptance of the walk,
bob and weapon pose is still required.
