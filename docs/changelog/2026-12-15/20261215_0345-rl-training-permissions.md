# Rocket League training permissions and authoritative training actions

# Task

- Task ID: rl-gameplay-impl
- Owner: rl-gameplay-impl
- Summary: Host-controlled training permissions with once/session allow and deny, training disabled switch, D-pad mappings for pass/air-dribble/possession/defend, authoritative RocketGPU body mutation, and jump-only input transport fix.
- Status: Build published on generation 1273; runtime human verification remains open.
- Date, time, timezone: 2026-12-15T03:45:00Z
- Branch: codex/creative-studio

# Requested behavior

Training is enabled by default; hosts execute immediately; non-host requests need host allow/deny once or for the session; host can disable training; permissions never grant admin access. Every approved action mutates authoritative RocketGPU state at the next tick. Jump-only presses from standstill must be transmitted.

# Decision record

- Problem and observed evidence: jump-only standstill presses were excluded from the network `hasInput` test, so no packet was sent while stationary. Pass and wall setup wrote MiMITA entities or triggered full arena reconstruction from `resetBallState`, and wall setup's car transform was overwritten by the next solver tick.
- Options considered: keep entity writes and hope solver adopts them (rejected, overwritten); rebuild the arena per action (rejected, resets unrelated bodies and hidden state); add targeted backend state replacement and a server permission gate (chosen).
- Why this option: targeted mutation preserves other bodies and solver baseline, while the permission gate keeps authority on the server without granting admin access.
- Falsifiable check: stationary jump sends a packet; non-host training action is queued, not applied, until host approval; host/session-approved action produces an authoritative pose that survives the next tick; zero solver physics changes.
- Rollback: revert the changed files listed below; no RocketGPU solver source or physics constants changed.

# Exact implementation changes

- `src/rl_physics/rl_simulation.h`: added optional authoritative `setBallState` and `setCarState` virtuals with unsupported defaults.
- `src/rl_physics/rl_rocketgpu_simulation.cpp`: implemented targeted ball and car state replacement through RocketGPU `SetState`, optional jump/contact reset.
- `src/vehicles/rocketsim-backend.h/.cpp`: added `setBallTrainingState` and `setCarTrainingState`, mirroring the authoritative result to MiMITA entities without arena recreation.
- `src/network/server-packet-chat.cpp`: added host `training` commands (`on|off`, `status`, `allow|deny <playerId> [once|session]`, `revoke`), server-lifetime session permissions, queued non-host requests, and authoritative pass/reset/ball_set/air-dribble/possession/defend execution.
- `src/vehicles/vehicle-system.cpp/.h`, `src/input/gamepad-input.h`, `config/input/gamepad.json`: D-pad right wall setup, down possession, up defend, left pass; one edge per press.
- `src/network/vehicle-networking.cpp`: jump held counts as input so stationary jump packets are sent.
- `src/terminal/debug-commands.cpp`: host `training` console command sender.
- `config/rl/training.json`: server-owned default permissions and training parameters.

# Evidence

- Build generation 1273 published at `.dev/build-timings/game-dll-20261215T033201497754Z-13d233.jsonl`.
- Runtime/permission and human-controller acceptance are not yet recorded.

# Changed files and reverse steps

Revert the files above and delete `config/rl/training.json`; no solver or vehicle physics profile was modified.
