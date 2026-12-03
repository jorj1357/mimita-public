# Animation lead-foot invariant and authored/sim tick constants

- **Date:** 2026-12-03 (UTC)
- **Agent:** `animation-lead-leg`
- **Issue:** `issue-c752fd0da291`
- **User contexts:** `ctx-486257f1c16b`, `ctx-888e96f872bd`
- **Build:** pending (host pressure; request `build-request-09c73c98e869`)
- **Runtime proof:** pending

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

- Source-only; no build or runtime proof yet.
- Baseline server evidence from run `20261203_172446`: `server.tick.rate`
  12.2-28.9 Hz with 97-99 NPCs; `npc.phase-window` animation 1.55 ms of
  515.9 ms total, collision 159.8 ms, physics 192.2 ms, sense 57.3 ms,
  decision 91.7 ms. The animation slowdown is a symptom of the server/NPC
  workload, not an animation-clock defect.
- Coverage checks: `check-control-coverage.py` and
  `check-reference-coverage.py --domain vehicle-controls --verbose` both
  report 28 items, 27 consumed, 1 known gap, 0 missing, 0 no proof.

## Risks / open items

- Rigid one-bone legs need more hip bob or a shorter stride to hold a lead.
  The default keeps the old stride but lowers the hip; visual acceptance is
  required.
- The idle-to-walk first step may briefly reduce the forward-most lead while
  the swing foot catches up. The new event will quantify it.
- The build is blocked by shared host pressure (CPU 100%, free RAM below the
  1024 MB build reserve) and active peer work. No compile or run was started.

## Next

1. Approve and run `build-request-09c73c98e869` through the root dev-loop.
2. Pin a client, run `anim_lead_probe`, exercise idle/walk/run/crouch-walk, and
   persist `anim.gait.lead`/`anim.ik.foot` with `measure-events.py`.
3. Human visual pass on the planted lead foot and the idle split stance.
