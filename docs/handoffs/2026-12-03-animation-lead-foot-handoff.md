# Handoff — grounded lead-foot animation (2026-12-03)

- **Issue:** `issue-c752fd0da291`
- **Agent:** `animation-lead-leg`
- **User contexts:** `ctx-486257f1c16b`, `ctx-888e96f872bd`
- **Build note:** `cffebc059c2a` (rest-frame + stale-plant fix)
- **Build request:** `build-request-196258ff4015` (proposed; behind active gen-988)
- **Published generation:** 987 (policy compiled and linked; correction fix NOT in 987)
- **Runtime evidence:** `logs/2026-12-03/20261203_190213` (client pid 2488)

## State

### Done and compiled in gen 987

- `src/entities/animation-tick-rate.h`: named `kAuthoredHz` (60) and
  `GAMEPLAY_SIMULATION_HZ` conversions.
- Animation/action timing now uses `AnimTick` instead of hardcoded 60:
  clip sampling, action holds, landing/return durations, `clip_tick` logs,
  override `tick_rate`.
- `animation-gait` lead policy:
  - moving band `[lead, lead + stride*plantFraction]`;
  - idle split stance with equal total horizontal foot distance;
  - `leadM`, `leadFraction`, `idleLeadFraction`, `maxReachFraction`;
  - `footIk.maxBehindM` now consumed while moving;
  - `footIk.maxHipAngleDeg` default 35 -> 45.
- Diagnostics: `anim.gait` lead fields; post-pose `anim.gait.lead` /
  `anim.gait.lead_violation`; `anim_lead_probe [actor]`.
- Editor sliders for the new gait fractions.
- Spec: `docs/specs/animations/animations.md` lead invariant and tick-rate
  decision; changelog
  `docs/changelog/2026-12-03/20261203_1835-animation-lead-foot-and-tick-rate.md`.

### Live proof so far (gen 987, run 20261203_190213)

Idle `anim.gait` target was correct:

- left target `+0.3236 m`, right target `-0.3236 m`, required `0.3236 m`,
  `lead_satisfied true`.

Rendered result was wrong:

- `anim.ik.foot`: `left_behind_m` `+0.038..+0.145 m`,
  `left_delta_deg` `12-27`, `left_blocked_m` `0..0.06`.
- `anim.gait.lead`: actual left lead `-0.97..+0.12 m`,
  actual right lead `-0.44..-0.13 m`, `contact_ok false`.
- Moving samples also showed stale target leads of `130 m` / `267 m` after a
  teleport-scale hip jump.

### Fix applied after that proof (not built/proven yet)

1. `src/entities/player-animation.cpp`: the hip-correction rest frame now uses
   the spring-smoothed `part.pose.rotationEuler` that actually produced
   `part.worldTransform`, not `part.perfectPose.rotationEuler`. The previous
   code conjugated against the wrong frame whenever the spring lagged.
2. `src/entities/animation-gait.cpp`: reset `distanceM`, `phase`, and both
   leg plants when the hip jumps more than `max(2 m, 2*reach)` in one tick.

## Blockers

- The active gen-988 build is compiling from a snapshot whose
  `src/network/server.cpp` had a transient missing brace
  (`expected '}' at end of input`). The current tree file is clean
  (`git status` no diff for it), but the build slot must clear before the
  animation fix can build.
- Gen-987 TDM and horde test-run readiness failed with
  `client did not observe active mode`; the server logged
  `network.mode.start phase=waiting waiting_for=required_clients` while a
  client was connected. That is a separate shared-mode/spawn defect. The live
  probe was taken from a run that did reach gameplay; use that pattern or fix
  the mode-start gate before pinning a fresh run.
- Host is frequently at 100% CPU with several agent runs. Use the root
  dev-loop only; do not start a second loop.

## Next steps

1. When the build slot is clear, approve/run
   `build-request-196258ff4015` with note `cffebc059c2a`.
2. Pin a client to the new generation, inject:
   `anim_lead_probe`, then `walkforward_ticks 180`.
3. Require these in the same journal:
   - `anim.gait.lead` (not `lead_violation`) at idle and walking;
   - `left_actual_lead_m`/`right_actual_lead_m` track the target and
     `forward_most_m >= required_m - 0.02`;
   - `contact_ok true`;
   - no target lead above the reach bound (no 130 m/267 m stale plants).
4. Persist with `measure-events.py` and get human visual acceptance of the
   idle split stance and the planted lead foot.
5. Keep attack/hurt/death poses on authoritative action ticks; do not add a
   wall-clock animation clock.

## File ownership

- `src/entities/animation-gait.{h,cpp}`
- `src/entities/animation-procedural.{h,cpp}`
- `src/entities/animation-procedural-solver.{h,cpp}`
- `src/entities/player-animation.cpp` (gait/event block only)
- `src/entities/animation-clip-sampling.cpp`
- `src/entities/animation-tick-rate.h`
- `src/entities/animation-overrides.cpp`
- `src/entities/aim-commands.cpp` (`anim_lead_probe`)
- `src/mapeditor/map-editor.cpp` (procedural sliders)
- `docs/specs/animations/animations.md`
- `docs/changelog/2026-12-03/20261203_1835-animation-lead-foot-and-tick-rate.md`
