# Rocket League presentation playtest repair (partial)

# Task

- Task ID: work-6b525d7a91ae
- Owner: presentation
- Summary: Fixed the root causes for live native Skyline edits being ignored, rear-wheel suspension rendering sinking into the ground, missing visible presentation bursts/flip indicators, and wall-driven camera push; added debug preset/wheel/change-highlight labels.
- Status: Source changes built into generation 1277; live runtime verification after the fixes is NOT complete because the root dev-loop client exited during generation swap and the subsequent relaunch queued another build.
- Date, time, timezone: 2026-12-15T06:19:00+00:00
- Branch: codex/creative-studio
- Session ID: work-6b525d7a91ae

# Requested behavior

Human playtest found nativeOverride Skyline edits had no effect, rear wheels were buried/missing, effects were absent, and walls moved the camera. Fix these through real runtime behavior, not event-only evidence, while protecting RocketGPU reference physics.

# Decision record

- Problem and observed evidence: `ensureRocketGpuCar` returned on existing car IDs without checking changed native config; rendering read live template values while physics kept initial config. RocketGPU sync set `suspensionLength=restLength`, but renderer treats it as hub-to-centre offset; native rest includes wheel radius, so rear 0.15 m wheels sank deeper than front 0.125 m wheels. Presentation reducer played audio only and spawned no visible effects. Camera collision still pushed the chase camera inward.
- Options considered: tune solver constants (rejected); rewrite effects outside existing EffectPartSystem (rejected); add presentation-only native fingerprint/recreation and correct wheel-centre conversion, reuse EffectPartSystem and existing proximity-fade shader (chosen).
- Why: preserves solver behavior while making opt-in experimental Skyline config live and visible.
- Falsifiable check: change Skyline hitbox/wheel geometry and observe native simulation recreation with current pose preserved; wheels sit at correct radius-adjusted centres; jump/boost cues spawn non-text sphere effects; camera no longer pushed by wall collision when fade is active.
- Rollback: revert this session's changes to rocketsim-backend, vehicle-system, vehicle-render, vehicle-types, engine-tick-camera and Skyline JSON.

# Exact implementation changes

- Native config fingerprint + automatic state-preserving RocketGPU recreation when native Skyline config changes; current car/ball snapshot seeds recreated simulation.
- All four Skyline wheels have explicit visualHub/visualRadius/visualWidth; RocketGPU wheel-centre offset subtracts radius; contact/ray reach uses rest length.
- Debug labels show preset/profile/override/config revision/hitbox and per-wheel FL/FR/RL/RR physical+visual values with temporary old/new change text and yellow highlight.
- Presentation reducer now spawns visible sphere bursts via EffectPartSystem with billboardText disabled, plus a persistent dark-green/bright-green flip indicator cadence.
- Vehicle camera skips collision push when `occlusionFade` is true (default), relying on existing proximity fade shader.

# Validation

- Build `game-dll-20261215T054600099068Z-412b8d` published generation 1277 in 233.4 s.
- Runtime relaunch onto 1277 failed: client PID 31736 exited code 1 during generation swap; root loop did not reach running. No screenshots/framebuffer or audio-voice verification was obtained for this repair.
- Remaining: exact native effective geometry inspector (current labels show template/applied config, not queried native state), full occlusion ray-based world fade (currently reuse distance-based proximity fade + push bypass), full field regression harness, audio voice introspection, and human visual acceptance.
