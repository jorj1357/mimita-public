# issue-1510df0047db: Animation pose jitters between client and server ticks

## Human report (verbatim, immutable)

> client anim pos and server anim pos jittering between them like every tick making jittering and not smooth to look at


## Agent suggestion

### 2026-11-30T15:37:36.679Z — anim-attack-editor

INVESTIGATION NOTE (2026-11-30, no fix yet). Disproved the initial suspicion: the live fixed-tick loop does set setAnimationRenderAlpha(simClock.alpha()) in src/engine/engine-tick-replay.cpp, and runtime samples show fractional alpha. Confirmed the >8 m previous-pose guard in playerRenderPartTransform fires in samples (step_m 8.09 and 253 with used_previous false), returning the raw pose for one frame; that is a boundary/stale-previous symptom. Remote root interpolation is separate from limb pose sampling; local reconciliation was clean (0 corrections). Candidate order: stale previous pose; root vs pose tick mismatch; local reconciliation under latency; catch-up-tick alpha bookkeeping. Spec contract (good/bad events, accuracy) in docs/specs/animations/animations.md section 'No unintended pose jitter (2026-11-30)'; regression at docs/regressions/animations/pose-jitter-REG-2026-11-30.md; continuation handoff at docs/handoffs/2026-11-30-animation-editor-continuation-handoff.md. Next: add the anim.pose.* events, pin a walking run above 60 render FPS, then fix and measure before/after. Tracker issue-f671d8d149fd.

## Agent suggestion

### 2026-12-01T16:00:56.442Z — codex-playtest-spec-20261201

2026-12-01 user playtest addendum (report, not independently verified): local procedural arms jitter vertically while walking and worsen when aiming down. Root-motion diagnostics are drafted separately at docs/specs/debug-logging/actor-motion-diagnostics.md (issue-b2244e2c5ff3); this symptom remains in the existing anim.pose.* owner and should correlate root and limb/arm pose stages. No matching run/build/journals were supplied; do not assume the prior pose-jitter investigation proves this reproduction.
