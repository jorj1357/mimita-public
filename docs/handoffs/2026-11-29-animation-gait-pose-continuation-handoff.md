# Animation gait / weapon pose — continuation handoff

- **From:** `animation-m4-rpg`, 2026-11-29
- **Issue:** `issue-2d4032ac8044`
- **Changelog:** `docs/changelog/2026-11-29/20261129_0445-animation-gait-weapon-pose.md`
- **Published generation:** 880 (`build/game/generation-880/game-g880.dll`)
- **Proof run:** `20261129_043513` (gen 880, mode 61)
- **Tree state:** buildable (gen 880 published from this tree); no cache
  quarantine; no stale objects at the last preflight.

## What is done

1. Item 1 measured on gen 867 (run `20261129_030327`): aim weights pass, tether
   passes, gait failed (feet above ground, up to 0.70 m behind the hip).
2. Item 2 implemented: `src/entities/animation-gait.{h,cpp}` (distance phase,
   plant/swing, reach clamp, 2-axis analytic hip solve, render-root ground
   offset), solver rewrite, `anim.gait`/`anim.ik.skip` events, editor sliders.
3. Item 3 (M4) implemented and runtime-proven: `config/weapons/pose/<weapon>.json`
   owner, viewmodel application, hot reload/save, editor section, terminal
   commands. Revolver and shotgun pose files loaded and a pose edit moved the
   muzzle/grip transform; save and reload round-tripped.

## The one open defect (start here)

**The gait correction is computed but the rendered foot does not follow it.**

- At rest: `anim.ik.foot` reports `left_delta_deg` 6.1–7.3 (a 6.8° hip rotation
  on a 1.66 m leg is ~0.2 m of foot travel) while `left_behind_m` stays
  +0.15..+0.17 and `left_blocked_m` is 0.03. The error never shrinks frame to
  frame.
- Walking: `left_behind_m` −0.426..+0.582, `right_behind_m` −0.164..+0.831,
  `foot_z−ground_z` −0.172..+0.178, slip up to 1.24 m.

The correction is written to `target.rotationEuler` in `player-animation.cpp`
(the leg block just above `part.perfectPose = target`) and nothing later
overwrites legs. Two candidate causes, in order:

1. The rest-frame conjugation is wrong for legs:
   `rest = worldRot * inverse(poseRot)` uses `part.worldTransform` but
   `part.perfectPose.rotationEuler`, and `part.pose` (spring-smoothed) is what
   `poseMatrix()` renders. Confirm `worldRot` corresponds to `perfectPose`; if
   not, use `part.pose.rotationEuler` for the rest derivation.
2. Apply the correction the way the arm aim layer does (`poseM` is premultiplied
   at the skeleton-assignment block, not through the Euler target). Arms are
   proven to move; legs are not.

A cheap probe: temporarily apply a fixed 20° pitch in the leg block and read the
`agent.snapshot` leg matrix before/after. If the foot does not move, the block is
not reaching the render path at all.

## Numbers to beat (Item 2 acceptance)

- planted foot: `behind_m <= 0`, `|foot_z − ground_z| <= 0.02`, `slip <= 0.05`.
- tether `<= 0.01 m` (already passing).
- flat and a ramp; no sign flips (the two-axis solve has no axis choice).
- Measure with `devscripts/measure-events.py <run> --event anim.ik.foot --field ...`.

## Constraints that still hold

- Rigid one-bone legs: the body-height controller must keep `hip =
  ground + sqrt(L² − d²)` for the planted foot, or the foot either floats or
  sinks. Do not add leg translation beyond the 0.01 m tether.
- The render-root offset moves the visual body, the camera and the hit capsules,
  never the movement capsule.
- Keep the gen-849 non-finite guard.
- `cycleSeconds` no longer exists; phase is distance-driven.
- Weapon pose: `WeaponPoseCatalog` (renamed to avoid the `WeaponPoseConfig` in
  `player.h`). The world muzzle is still 5.65 m from the owner — that is the
  existing attachment/viewmodel offset and the next pose-tuning task, not a code
  defect.

## Build and run

```
python devscripts/build-note.py --agent <name> --changes "..." --why "..." \
  --expected-seconds <n> --files <path> [--files <path> ...]
python devscripts/agent-coord.py build request --auto --agent <name> \
  --kind integration --why "..." --expected-seconds <n> --paths <csv> \
  --issue issue-2d4032ac8044
# if the policy returns ask/build_in_progress:
python devscripts/agent-coord.py --agent <name> build auto-approve <request> --no-ask-peers
python devscripts/dev-loop.py --request agent-build --build-request <request>
python devscripts/dev-loop.py --start-test-run --test-launch-mode 61 \
  --test-game-generation <gen>
```

Run commands: `anim_tether_probe`, then `agent.input key W down` /
`agent.snapshot <label>` / `agent.input key W up` (the `agent.input action
move_forward` path only pulses one frame). M4: `weapon_pose_select revolver`,
`weapon_pose_set offset 0.2 0 0`, `weapon_pose_inspect`, `weapon_pose_save`,
`weapon_pose_reload`.

The host-memory gate refused several admissions while a payload run held
~940 MB; retry rather than bypass, and record waits on `issue-a1d83ebf2d8e`.

## Next work in order

1. Fix the leg correction application (above), then prove Item 2 on flat + ramp.
2. Human visual acceptance of the walk, the bob and the weapon pose.
3. Item 4 hitbox mode (links `issue-bddc51d31e8b`).
4. Item 5 per-world NPC animation (needs the world-scoped override decision).
5. Item 6 M5 segmented rig stays deferred.
