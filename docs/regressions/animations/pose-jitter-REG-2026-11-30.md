# Animation pose jitter between client and server ticks — 2026-11-30

## Symptom

Reported by the user (verbatim): "client anim pos and server anim pos jittering
between them like every tick making jittering and not smooth to look at".

Actors appear to alternate between two positions/poses every simulation tick
instead of moving smoothly, especially when the render rate is above the 60 Hz
simulation rate. It looks like the client's interpolated root and the server's
per-tick animation pose disagree.

## Investigation (code facts; the responsible stage is not yet pinned)

1. The live fixed-tick loop **does** set the presentation alpha from the live
   clock: `setAnimationRenderAlpha((float)simClock.alpha())` after the catch-up
   loop in `src/engine/engine-tick-replay.cpp`. Fractional alpha values do appear
   in runtime samples, so an earlier suspicion that alpha is stuck at `1.0` in
   live play is **disproven**.
2. `playerRenderPartTransform` (`src/entities/player-render.cpp`) interpolates
   only when `renderPoseInterpolation` is on, `alpha < 0.999`, and
   `hasPreviousWorldTransform` is true. A previous-to-current part step above
   8 m is rejected and the raw current pose is returned.
3. Runtime samples show the 8 m rejection firing (`actor.pose.interpolation`
   with `step_m` 8.09 m and 253 m, `used_previous:false`). Those are
   boundary/stale-previous poses and produce a visible one-frame snap.
4. Remote actor root motion is interpolated in
   `src/network/multiplayer-interpolation.cpp` with a delayed, monotonic render
   tick, a capped lead, snap-gap modes, and extrapolation handling. The limb
   pose is sampled from the fixed animation tick; the two can disagree even
   when each is locally smooth.
5. Local prediction reconciliation in the sampled run was clean
   (`local.reconcile` corrections 0, hard 0, smooth 0), so the local
   reconciliation path is not the first suspect.

## Candidate stages (to isolate on the next pinned run)

1. Stale previous pose across respawn/teleport/avatar swap (the >8 m guard is a
   symptom, not a fix).
2. Root interpolation tick vs pose sampling tick mismatch for remote actors
   (foot slide / body jitter).
3. Local prediction reconciliation under real latency (not the sampled idle
   run).
4. Per-part pose sampling/alpha bookkeeping across catch-up ticks (multiple
   simulation ticks in one render frame).

## What would prove it

- A pinned walking run with the new events from
  `docs/specs/animations/animations.md` § "No unintended pose jitter
  (2026-11-30)": `anim.pose.interpolation.sampled`, `anim.pose.step.check`,
  `anim.pose.tick_pair`.
- Before/after per-frame pose step distribution for local and remote actors,
  and zero `anim.pose.snap` outside declared boundaries.
- Correlated evidence naming the exact stage that produces the alternating
  step.

## Status

Open. Issue `issue-1510df0047db`; contract and event names added in
`docs/specs/animations/animations.md`; no fix applied or proven. Handoff:
`docs/handoffs/2026-11-30-animation-editor-continuation-handoff.md`.
