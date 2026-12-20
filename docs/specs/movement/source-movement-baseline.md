# Source movement comparison baseline

Status 2026-12-19. Source analysis and a limited pinned runtime sample are available. Exact transition and reference-game parity remain unproven.

## Contract

The existing Source movement owner is `src/physics/movement/movement-step.cpp`, particularly `applySourceGround` and `applySourceAir`. The behavior authority remains [movement.md](movement.md), section Source mode baseline. Compare grounded friction and acceleration separately from airborne projection acceleration. Preserve vertical movement and external impulses as specified there. No gameplay rules change in this baseline.

Reference is Valve's [Source SDK 2013 shared movement](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/shared/gamemovement.cpp) and [TF2 movement overrides](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/shared/tf/tf_gamemovement.cpp). This is a public Source reference, not a claim of exact CS:GO parity. The comparison below isolates the common flat-ground and air equations. TF2 class mechanics, CS:GO-specific behavior, collision and networking require separate validation.

## Reproduction

Run `python devscripts/source-movement-baseline.py` from the repository root. It prints a deterministic mathematical comparison using the numeric settings in `config/movement/movement-source.json`, with a 60 Hz timestep, flat ground, unit surface friction and no abilities, collisions or external impulses. It is a model of the inspected formulas, not a running-game test. The reference column uses the same parameters with the additional MiMITA air gain multiplier removed. This isolates the multiplier and does not establish authentic CS:GO settings.

Ground step reduces horizontal speed by `max(speed, stopSpeed) * friction * surfaceFriction * dt`, then adds acceleration along the wish direction, limited by the speed already projected onto that direction. Air step limits the desired-direction projection and adds velocity along that direction. Perpendicular velocity survives the air step. MiMITA also has optional input blending, impulse shaping and speed limits that can change the result.

For the current file, at 60 Hz and initial forward speed 20, the model gives `(18.917, 6.667)` after one ground turn tick, `(14.319, 20.000)` after six, and `(10.252, 20.000)` after twelve. Releasing input gives speed 3.762 after 30 ticks and 0.664 after 60. In air, perpendicular input gives `(20, 3)` on the first tick for both formulas because the projection cap binds. At an oblique input with forward component -0.2, the matched Valve formula gives `(19.2, 3.919)` and the MiMITA formula gives `(18.6, 6.859)`. These are calculated values in world units/s.

## Runtime sample

Run `20261219_145314`, TDM on grasslands, pinned game generation 1390. Client journal `logs/2026-12-19/20261219_145314/client-01/events.jsonl` and adjacent `run.json` contain identities and `agent.move.applied` events. EXE SHA-256 `f6f5e1f9d7f69d1917fe7fa200e67431abfd52b392f2b4d6648ad5d0f9fbe06f`, DLL SHA-256 `2cd8b4f9d6dbedce697619d04f35e1c1fb1b5ae7eb20c5ced2b6414c5978a4a9`.

The 90-tick forward command ended at velocity `(0.034, -20.000, 0)` and the separate 90-tick side command ended at `(-20.000, -0.605, 0)` in world units/s. A 30-tick zero-input command sampled `(6.623, 1.140, 0)` at its start and `(1.317, 0.227, 0)` at its end. The commands were separated by control delivery delays, so these do not measure an immediate W-to-A transition. They also lack explicit grounded status and do not establish air parity. `movement_print` completed but its text was not captured in the journal. The checkout selector is `source`; runtime preset identity remains unconfirmed. The DLL was explicitly pinned because the current shared source generation was stale. The run stop reported a process-control credential error, and the recorded PIDs were no longer present on inspection.

## Next proof

Use one flat, unobstructed map and pin the executable, DLL, loaded preset and input sequence. Record W held, then W released and A held on the next tick, plus separate no-input stopping and airborne W-to-A trials. Sample desired direction, velocity before and after movement, ground state, friction, acceleration, external impulse and collision correction each tick. Compare client and server on matching input ticks. Repeat with and without camera rotation. Log the first divergence from the reference equations and retain the journal and run manifest. No gameplay change should be accepted from the mathematical model alone.

## Decision log

2026-12-19 — Establish a matched-parameter reference and preserve current gameplay. The user requested a baseline before tuning. Changing friction or forcing instant velocity would obscure the cause. Falsifiable check is the per-tick comparison with the published equations under controlled conditions. The existing preset has duplicate `cs16` names in two files, so selection by that name is ambiguous; use the filename fallback `source` for this model and verify the actual loaded path in runtime.
