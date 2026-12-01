# Animation handoff and no-jitter spec investigation

- Timestamp: `2026-11-30T15:40:00Z`
- Agent: `anim-attack-editor`
- Issue: tracker `issue-f671d8d149fd`; jitter bug `issue-1510df0047db`
- Generation 945 remains current; no code, build, or runtime proof this pass.

## Handoff

`docs/handoffs/2026-11-30-animation-editor-continuation-handoff.md`:

- proven slices table (1a, 1b, return phase, active-only damage, in-world
  preview, attack timeline) with generation/run and evidence IDs;
- the jitter task as the immediate next item, with code facts and candidate
  stages;
- remaining work: server consumption of attack definitions, per-phase pose
  inside attack files, override-aware marker retiming, human visual pass;
- build/runtime traps: test runs blocked by `issue-32c0f38eb701` (EXE link
  failure); use `--request start-runtime` and the
  `logs/<run>/dev-loop/agent-command-client-01.jsonl` queue;
- ownership map for the files touched by this sequence.

## Spec: no unintended pose jitter

Added to `docs/specs/animations/animations.md`:

- invariant: animation may only step at declared boundaries; between two fixed
  ticks the pose is a blend of exactly those two ticks;
- good events: `anim.pose.interpolation.sampled`, `anim.pose.step.check`,
  `anim.pose.tick_pair`;
- bad events: `anim.pose.interpolation.disabled`, `anim.pose.snap`,
  `anim.pose.tick_pair_mismatch`, `anim.pose.previous_stale`;
- accuracy indicators: monotonic alpha, same `(previous_tick,last_tick,alpha)`
  pair for root and limbs, per-frame step within the movement budget, zero
  snaps in a 10-minute run;
- design rules: live alpha from the fixed-tick clock, two-pose interpolation
  only, reset previous pose at respawn/teleport, one tick pair for root and
  limbs, animation events stay on fixed ticks;
- history entry with the verbatim user report and the investigation.

## Investigation outcome (no fix yet)

- Disproved the first suspicion: the live fixed-tick loop does set
  `setAnimationRenderAlpha(simClock.alpha())`; fractional alpha appears in
  runtime samples.
- Confirmed the >8 m previous-pose guard fires in samples (`step_m` 8.09 and
  253 m, `used_previous:false`), which returns the raw pose and snaps for one
  frame. This is a boundary/stale-previous symptom, not necessarily the
  every-tick jitter.
- Remote root interpolation is separate from limb pose sampling; local
  reconciliation was clean (0 corrections) in the sampled run.
- Candidate stages, in order: stale previous pose; root vs pose tick mismatch;
  local reconciliation under real latency; catch-up-tick alpha bookkeeping.
- Regression record: `docs/regressions/animations/pose-jitter-REG-2026-11-30.md`.

No source file was changed for the jitter; the next pass adds the events and
pins the stage before fixing.
