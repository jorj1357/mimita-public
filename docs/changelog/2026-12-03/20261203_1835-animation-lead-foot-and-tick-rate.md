# Animation lead-foot invariant and authored/sim tick constants

- **Date:** 2026-12-03 (UTC)
- **Agent:** `animation-lead-leg`
- **Issue:** `issue-c752fd0da291`
- **User contexts:** `ctx-486257f1c16b`, `ctx-888e96f872bd`
- **Build:** generation 987 published (policy); correction fix build pending
- **Runtime proof:** policy target proven in run `20261203_190213`; rendered
  correction fix not yet re-proven

## What changed

### Grounded lead-foot policy (`animation-gait`)

- The moving stance band is now `[leadM, leadM + stride*plantFraction]`. A
  planted foot starts a full sweep ahead and ends on the lead line, so it
  never sweeps behind the hip plane.
- Idle uses a split stance. Both feet are placed at the same total horizontal
  distance from the hip, so a rigid one-bone leg can keep both on the floor.
  The lead foot is forward and the trail foot is behind.
- `leadM` is an absolute floor; `leadFraction * measuredLegReach` is the
  per-avatar lead. `maxReachFraction` bounds the useful forward reach.
  `maxBehindM` is now consumed for moving feet (it was dead config).
- A safety clamp pushes the forward-most foot to the lead line if weight
  blending or a degenerate constraint would violate it.
- Airborne, ragdoll, dead, and far-LOD actors are excluded.

### Diagnostics

- `anim.gait` adds `required_lead_m`, `left_lead_m`, `right_lead_m`,
  `lead_satisfied`, `lead_clamped`.
- New post-pose `anim.gait.lead` (or `anim.gait.lead_violation`) samples the
  actual rendered/hit foot after `updateModelWorldTransforms`, including
  `forward_most_m`, actual per-foot lead, contact error, and `contact_ok`.
- New terminal command `anim_lead_probe [actor]` starts the per-second sample
  for the local player or a named NPC.

### Tick-rate constants

- New owner `src/entities/animation-tick-rate.h`:
  - `AnimTick::kAuthoredHz` = 60 (authored clip/keyframe data).
  - `MimitaNet::GAMEPLAY_SIMULATION_HZ` = simulation rate.
  - `kAuthoredTicksPerSimTick`, `authoredTicksToSeconds`, `simTicksToSeconds`.
- Animation/action timing no longer hardcodes 60 for tick conversion:
  clip sampling, action holds, landing/return durations, diagnostic clip ticks,
  and override `tick_rate` defaults use the named rates.
- Attack/hurt/death one-shots remain on authoritative action ticks. No
  wall-clock animation clock was added.

## Config

Per-avatar `ProceduralGaitConfig`:
- `leadM` default `0.05`
- `leadFraction` default `0.20`
- `idleLeadFraction` default `0.20`
- `maxReachFraction` default `0.55`
- `footIk.maxHipAngleDeg` default raised `35 -> 45` for the forward stance band.
- Editor sliders added for `leadFraction`, `idleLeadFraction`,
  `maxReachFraction`.

## Evidence so far

- Generation 987 compiled the animation TUs and linked successfully:
  `animation-gait.cpp` 11.1 s, `animation-procedural.cpp` 12.7 s,
  `animation-procedural-solver.cpp` 10.0 s, `animation-overrides.cpp` 17.1 s;
  the other animation TUs were warm from the timed-out attempt.
- Live gen-987 run `20261203_190213` (client pid 2488, avatar `abusiveboy`)
  proved the policy but exposed the pre-existing correction fault:
  - idle `anim.gait`: left target `+0.3236 m`, right target `-0.3236 m`,
    `required_lead_m 0.3236`, `lead_satisfied true`.
  - `anim.ik.foot`: `left_behind_m` +0.038..+0.145 m, `left_delta_deg`
    12-27 deg, `left_blocked_m` 0..0.06 m.
  - post-pose `anim.gait.lead`: `left_actual_lead_m` -0.97..+0.12 m,
    `right_actual_lead_m` -0.44..-0.13 m, `contact_ok false`. The rendered
    foot did not follow the requested hip rotation.
  - Some moving samples also showed target leads of 130 m / 267 m after a
    teleport-scale hip jump: stale world plants were not reset.
- Fix applied after the sample: the correction rest frame now uses the
  spring-smoothed `part.pose` that actually produced `part.worldTransform`,
  not `part.perfectPose`; and the gait resets plants when the hip jumps more
  than `max(2 m, 2*reach)` in one tick. This fix is not yet built or re-proven.
- Baseline server evidence from run `20261203_172446`: `server.tick.rate`
  12.2-28.9 Hz with 97-99 NPCs; `npc.phase-window` animation 1.55 ms of
  515.9 ms total, collision 159.8 ms, physics 192.2 ms, sense 57.3 ms,
  decision 91.7 ms. The animation slowdown is a symptom of the server/NPC
  workload, not an animation-clock defect.
- Coverage checks: `check-control-coverage.py` and
  `check-reference-coverage.py --domain vehicle-controls --verbose` both
  report 28 items, 27 consumed, 1 known gap, 0 missing, 0 no proof.
- TDM/TDM-horde test-run readiness failed in gen 987 with
  `client did not observe active mode`; the server logged
  `network.mode.start phase=waiting waiting_for=required_clients` while a
  client was connected. That is a separate shared-mode/spawn defect, not the
  animation path.

## Risks / open items

- Rigid one-bone legs need more hip bob or a shorter stride to hold a lead.
  The default keeps the old stride but lowers the hip; visual acceptance is
  required.
- The idle-to-walk first step may briefly reduce the forward-most lead while
  the swing foot catches up. The new event will quantify it.
- The build is blocked by shared host pressure (CPU 100%, free RAM below the
  1024 MB build reserve) and active peer work. No compile or run was started.

## Next

1. Build the rest-frame/stale-plant fix through the root dev-loop and pin a
   client to that generation.
2. Run `anim_lead_probe`, exercise idle/walk/run/crouch-walk, and persist
   `anim.gait.lead`/`anim.ik.foot` with `measure-events.py`. Required change:
   actual foot lead tracks the target and `contact_ok` is true.
3. Human visual pass on the planted lead foot and the idle split stance.
4. Resolve the separate gen-987 mode-start/spawn readiness failure with its
   owner (`network.mode.start` waits for required clients while a client is
   connected).
