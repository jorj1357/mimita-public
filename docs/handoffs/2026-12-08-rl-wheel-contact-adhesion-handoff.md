# Handoff — Rocket League wheel-contact adhesion, wall envelope, and prompt

## State

- Task: `rl-car-contact-first` (P0), owner `rl-contact-plan`, issue
  `issue-76c1a6c2ff82`, bug `issue-3a955ae11568`.
- Rule: `R-RL-WHEEL-ADHESION-01` in `docs/specs/vehicles/rl-freeplay-1to1.md`.
- **Published and proven on generation 1124**: zero-contact wall/ceiling
  adhesion removed; every `vehicle.stick` row is now `source=wheel` with real
  wheel contacts; F prompt hidden by default with F entry/exit working.
- **Implemented but NOT yet published/proven**: bounded wall/ceiling contact
  envelope (`kWallContactExtraReachM = 0.20f`) in `rlParityWheels`, and the
  test-only `va_pose` command. Request `build-request-eef4b8b31996` is approved
  and waiting behind another agent's approved request
  `build-request-1a09a13b2dbc` (`existing-server-join`).

## Evidence

- Gen1124 build: `build-request-5627dc74ff7d`, attempt
  `game-dll-20261208T170307832871Z-707c34`, success, 115.9 s,
  `changed_sources` exactly `src/vehicles/vehicle-system.cpp`.
- Visible runs, gen1124:
  - `rocket_wall_ceiling_v1` `20261208_170554`: PASS 12/12.
  - `rocket_seat_policy_v1` `20261208_171247`: PASS 7/7. Zero prompt rows with
    `enabled=true`/`visible=true`; `vehicle.seat.key` enter_begin/enter_requested;
    `vehicle.seat.policy` `exit_prompt=0`, `manual_seat_enter=1`.
  - `rocket_wall_climb_speed_v1` `20261208_170627`: FAIL on 7/10 grounded wall
    samples; all 6 stick rows real contact.
- Before (gen1122, run `20261208_164210`): 40/45 stick rows with
  `wheel_contacts=0`; 4/51 grounded wall samples; 100 prompt rows all enabled,
  4 visible.
- Root cause of the wall shortfall: the `rl_arena.glb` collision shell bows
  away. Exact rays from the logged hubs: surface 0.337 m (z=4.5), 0.501 m
  (z=8.0), 0.579 m (z=11.6), 0.526 m (z=15.4), 0.347 m (z=18.8) vs the
  0.4625 m reference wheel ray. Up to ~0.24 m out of reach between z~6 and z~15.
- 2.0 g wall adhesion was tried (run `20261208_172035`) and did not help because
  adhesion needs contact; reverted to the reference 1.5 g.

## Build attempts after 1124

- `build-request-3f27c7d4d284`: failed at `manifest_snapshot` (another agent
  saved `src/network/server-players.cpp` mid-walk). New build-friction issue
  filed.
- `build-request-07a5486cb4df`: failed at `codegen:packet_registry_codegen.py`
  (another agent's stale packet registry). The owner regenerated it; `--check`
  now reports `ok packets=86`.
- `build-request-eef4b8b31996`: approved, proposed, waiting for the build lane.
- Build notes are re-queued for it (`1cd53c5dbbc8`, `0e68e35ee553`). The second
  batch's notes were queued after the source saves (gate miss, recorded in
  `issue-531c4ea6bf3b`).

## Next steps

1. Wait for `build-request-1a09a13b2dbc` to reach a terminal state; then submit
   `build-request-eef4b8b31996` with
   `dev-loop.py --request agent-build --build-request build-request-eef4b8b31996`.
2. On publish, run visible:
   `python devscripts/rl-regression.py --run --only rocket_wall_climb_speed_v1,rocket_landing_rear_wheels_v1,rocket_landing_roof_v1`
   and record journals. Wall climb must reach >=10 `wall_grounded` samples with
   every stick row real contact; rear-wheel must settle on wheels; roof must
   rest on the roof with no edge rest.
3. If `va_pose` is corrected by the server (client-local pose), move the pose
   command to the server-authoritative handler in
   `src/network/server-packet-chat.cpp` (currently owned by `rpg-rewards-shop`).
4. Proper follow-up: fix the `rl_arena` wall collision shell so the wall is
   vertical over the driving band; remove the envelope once the shell is fixed.
5. Boost effect alpha 0.25 needs the creator's visible review.
6. Update the gold baseline after the wall and landing scenarios pass.

## Ownership / leases

- Released: `src/vehicles/vehicle-system.cpp`, `docs/specs/vehicles/rl-freeplay-1to1.md`,
  both RL profile JSONs, the changelog.
- Unleased but edited by this task: `src/vehicles/vehicle-commands.cpp`, the
  scenario JSONs and suite manifest.
- A new agent should re-claim `rl-car-contact-first` before editing.
