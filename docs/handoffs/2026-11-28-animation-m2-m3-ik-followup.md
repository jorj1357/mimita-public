# Animation editor M2/M3 follow-up — foot IK calibration

- **From:** `animation-m2m3` / `20261128_animation-m2-m3-partial`
- **Date:** 2026-11-28
- **Checkout:** `C:\mimita-v9`, branch `checkpoint/one-checkout-condensation-20261111`
- **Issue:** `issue-2d4032ac8044`
- **Last published generation:** 850
- **DLL SHA-256:** `B4DEFA668F7C1A346B42FCA223845E0A41184A60F0CB06F244E59378E765F867`
- **Last proof run:** `20261128_234613` (Bloodtest – Slaughterhouse 1 no NPC, gen 850)
- **Do not use generation 849:** its server crashed with an ACCESS_VIOLATION
  from a non-finite foot-IK pose. Gen 850 guards that path and stayed alive.
- **Handoff reason:** M2 is proven and M3 aim/tether/clearance run, but the
  one-bone foot IK still leaves the foot below ground and behind the hip. The
  next step needs measured calibration, not another analytic sign guess.

Read `AGENTS.md`, `docs/ROUTER.md`,
`docs/specs/animations/animation-and-weapon-pose-editor.md`, the M2/M3 handoff
`docs/handoffs/2026-11-28-animation-editor-m2-m3-handoff.md`, and the changelog
`docs/changelog/2026-11-28/20261128_animation-m2-m3-partial.md`.

---

## 1. What is done and runtime-proven

### Item 0

- Unique `map-editor-anim-gizmo-1..4` IDs in `renderAnimationPanel`.
- Terminal `anim_play` / `anim_stop` / `anim_scrub` route through
  `MapEditor::animationPlay/Stop/Scrub` and emit `editor.anim.*`.
- `editor.anim.scrub` is `Important`.

Proof: run `20261128_225332` / `20261128_230742`, events
`editor.anim.open/play/scrub/stop`.

### M2

- New `animation-clip-sampling` owner (tick mapping, easing, per-part sample).
- New `animation-overrides` registry (canonical base hash, atomic save, hot
  reload, preview).
- Override applied at the clip-sample step in `player-animation.cpp`.
- Editor state: part/tick/key, key add/delete, channel nudges, interpolation,
  undo/redo, save/reload, part-local gizmo.
- Terminal command surface: `anim_part`, `anim_key`, `anim_nudge`,
  `anim_save`, `anim_reload`, `anim_undo`, `anim_redo`.

Proof:

- Run `20261128_230742` (gen 844): `anim_part leftArm`, `anim_key` tick 10,
  `anim_nudge rotation y 5`, `anim_save`, `anim_reload`, undo/redo.
- Override file:
  `config/animations/overrides/monsternormal/mimita_sizing_6_crouched.json`.
- Base clip SHA-256 before/after:
  `E68CC48E3FD8FFE383DEF13D5DDC5DE16C75E8E0C08C013F2C0D09644AEA743E`
  (unchanged).
- Run `20261128_230948` (fresh process): `anim.override.loaded` for the same
  base hash, no mismatch — restart persistence.

### M3 (running, except feet)

- `animation-procedural` config owner + hot reload + preview.
- `AnimationProc` solver: foot IK, muzzle clearance.
- Normal-movement aim: arms/head yaw, torso yaw/pitch fraction, head pitch
  clamp, gated on valid camera aim data.
- Foot IK applied before the tether clamp.
- `shoot` is the single clearance choke point; a blocked muzzle suppresses the
  shot and emits `anim.pose.weapon_blocked`.
- Procedural/IK panel section with live sliders and save/reload.

Proof:

- Run `20261128_234613` (gen 850): `anim.pose.aim` (camera yaw -90°, pitch
  10°, weights 1.0/0.8/0.35/0.25, limit 55°), `anim.tether.verdict`
  matches=true with max 0.00999999 m, `anim.pose.clearance` checked,
  `editor.anim.save` and `anim.override.loaded` for M2.
- Run `20261128_230742` (gen 844): same aim/tether/clearance events.

## 2. The open defect (do this next)

**Foot IK is not accepted.** On gen 850:

```text
left_foot_z=731.200  left_ground_z=731.306  left_behind_m=+0.2409
right_foot_z=731.176 right_ground_z=731.306 right_behind_m=+0.1871
left_delta_deg=7.75 right_delta_deg=5.97  axis=2 sign=+1
```

Positive `behind_m` means the foot is behind the hip; the spec requires
`foot forward >= hip forward - maxBehindM` (default 0). The foot is also
10–13 cm below ground. Generation 849 was worse and crashed the server; the
current crash guard returns no correction for a degenerate/non-finite rest
frame. Earlier attempts: gen 844 was 12 cm below, gen 845 over-rotated the leg
horizontal, gen 846 over-lifted to 13 cm above and saturated at 35°, gen 848 was
3.5 cm below but 0.59 m behind, gen 849 crashed, gen 850 is 10–13 cm low and
0.24/0.19 m behind.

The current code path:

- `AnimationProc::solveLeg` chooses `targetForward =
  max(forwardComponent, -maxBehindM)`, builds a desired world offset, chooses
  the lateral axis sign by descent toward the target, computes a signed angle
  with `atan2(cross, dot)`, smooths it, and returns a rest-local correction
  quaternion.
- `player-animation.cpp` pre-multiplies it:
  `eulerFromQuat(correction * eulerToQuat(target.rotationEuler))`.
- The tether stays last.

What is still ambiguous: whether the **conjugation/pre-multiplication sign**
matches the probe, and whether the rest frame is exact when the pose has
translation and the skeleton applies `restM * poseM`. Do not guess again.

### Recommended next step: measured 2×2 Jacobian

1. Add a bounded diagnostic at one fixed tick for the local player:
   - Measure the world foot point (lowest collider corner) from
     `agent.snapshot`.
   - Apply `+2°` to the pose around local axis A, read the foot delta;
     apply `+2°` around local axis B, read the foot delta.
   - Solve the 2×2 (forward, up) system for the target
     `(max(forward, 0), groundZ + offset)`.
2. Use the measured signs/axes directly; store the two-axis gains per avatar in
   the procedural profile so it is not a per-tick probe.
3. Keep the response smoothing and the 0.01 m tether.
4. Only then claim M3 feet.

The terminal proof path is:

```text
anim_tether_probe
agent.snapshot <label>
```

and read `anim.ik.foot` / `avatar.pose.sample` in the client journal.

## 2b. Follow-up source slice (gait / absolute aim / rocket guard)

Implemented in the working tree after gen 850, not yet proven:

- `animation-procedural`: `gait` profile (weight, stride, lead, swing fraction,
  cycle), `absoluteArms`; aim defaults 0.9 arms/head, 0.5 torso.
- `animation-procedural-solver`: phase-locked gait target blended by weight;
  both feet target a lead point ahead of the hip, half-cycle offset.
- `player-animation`: absolute arm aim from the hand→camera target direction,
  rest-frame conjugated, blended by `armWeight`; head/torso keep the additive
  weighted aim.
- `weapon-rocket-launcher`: spawn pushed clear of the owner and `prevPosition`
  starts at the spawn; emits `rocket.fire.origin`.
- `map-editor`: gait sliders and an **Unfreeze preview** button.

Build attempt `game-dll-20261129T001258503932Z-d3aa4f` (gen 854) was still
running at 263/651 TUs. After it publishes, run mode 61 and check:

```text
anim_tether_probe
agent.snapshot <label>
```

- `anim.ik.foot`: `behind_m` should be <= 0 and `foot_z ≈ ground_z`.
- muzzle vs camera: `weapon.ads.pose` / `anim.pose.aim`.
- rocket: `rocket.fire.origin.owner_distance_m >= 1.5` and no self-damage in
  the first 1.5 m.

## 3. Other not-proven items
- Blocked muzzle shot: stage the player within `minMuzzleClearanceM` of a wall
  or ceiling, `agent.aim` at it, `agent.shoot`; expect
  `anim.pose.weapon_blocked` and no projectile/damage. The clear path is
  proven; the blocked path is not.
- GUI clicks on the M2/M3 panel buttons inside the scroll area: the scanned
  design rects hit the clip row above because the panel is scrolled. Use the
  terminal commands for proof. The buttons exist and are scanned; the
  `agent.gui_button` play button works.
- Unique gizmo IDs are source-verified; the gizmo buttons are below the visible
  scroll area and were not clicked in the pinned run.
- Human visual acceptance of the panel, gizmo, and pose.
- Local prediction (`issue-f9d02184d3dd`) and visible=hit
  (`issue-bddc51d31e8b`) are separate; this work does not claim either.

## 4. Build/run state

- Builds 843, 844, 845, 846, 848, 849, 850 were published in this session. The
  latest source includes the quaternion/two-constraint foot IK, the degenerate
  frame/Nan guard, and the terminal edit commands.
- Generation 849 is unsafe (server ACCESS_VIOLATION); generation 850 is the
  first safe build after the guard and is the one to test.
- A test artifact remains at
  `config/animations/overrides/monsternormal/mimita_sizing_6_crouched.json`
  (leftArm +5° at tick 10). Keep it as M2 evidence or delete it to return the
  local crouch clip to base.
- `packet_registry_codegen.py` was regenerated from another agent's packet
  header change; `--check` is clean at handoff.
- The `animation-m2m3` edit leases expired; no leases are held by this agent.
  `payload-pipes-ultra` held leases on `map-editor.cpp` and
  `weapon-commands.cpp` and was asked to preserve the animation regions.
- A stale `rocket-rl-smooth-collision` build request was released with evidence;
  no process or source was touched.

## 5. Acceptance for this handoff

- Foot bottom on flat ground and no foot behind the hip in `anim.ik.foot`.
- Slope case (same map, a ramp) with the foot aligned within the limit.
- Blocked muzzle suppresses fire and emits the warning.
- Human visual check of the panel/gizmo and the standing pose.
- Keep the tether verdict at or below 0.01 m and the aim weights as configured.
