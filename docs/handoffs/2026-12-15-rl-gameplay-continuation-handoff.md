# RL gameplay continuation handoff — 2026-12-15

Agent: rl-gameplay-impl. Shared checkout, branch codex/creative-studio.

## Done in this session (compiled; runtime proof still needed)
- Host training permissions and queue in `src/network/server-packet-chat.cpp`.
- Host `training` console sender in `src/terminal/debug-commands.cpp`.
- Server training parameters in `config/rl/training.json`.
- Targeted authoritative RocketGPU ball/car state mutation in `rl_simulation.h`, `rl_rocketgpu_simulation.cpp`, `rocketsim-backend.*`.
- D-pad pass/right wall/down possession/up defend wiring in `vehicle-system.*`, `gamepad-input.h`, `config/input/gamepad.json`.
- Stationary jump input send and release-to-zero send fix in `src/network/vehicle-networking.cpp`.
- Changelog: `docs/changelog/2026-12-15/20261215_0345-rl-training-permissions.md`.

## Not done / must continue
- Input timing trace and RocketGPU reference trajectory comparison.
- Shared live controller curves, deadzone/sensitivity, analog air roll config, per-player overrides.
- Runtime verification of release/jump/training actions; no human acceptance yet.
- Goal region editor entity integration.
- Presentation work is owned by the `presentation` agent (camera, Skyline, wheels, debug visuals, audio/FX); do not edit those files without coordinating leases.

## Next steps
1. Verify latest published generation actually contains the vehicle-networking release fix.
2. Add tick-indexed send/receive/apply/release trace and run the requested tick-duration matrices against a reference RocketGPU instance.
3. Implement the shared curve evaluator and one input-shaping owner; preserve binary Square/Circle roll and current throttle response defaults.
4. Run training permission and D-pad actions in normal dev-loop freeplay with two clients and record host approvals.
5. Add editable goal region handling backed by `MapConfig.arena.goals` and live scorer updates.
