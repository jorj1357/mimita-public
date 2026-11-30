# RocketSim parity: server pose ownership, driver fix, and a measured 3-cycle loop

- Timestamp: `2026-11-30T00:20:00Z`
- Agent: `rocketsim-parity`
- Task: continue `docs/handoffs/2026-11-29-rocketsim-parity-handoff.md`
- Issue: `issue-e5a086b0a441`
- Spec: `docs/specs/vehicles/rocketsim-parity.md` (§3 step 2a, §7, §9.1, §10b)
- Handoff written: `docs/handoffs/2026-11-30-rocketsim-parity-loop-handoff.md`

## Source

- `src/vehicles/vehicle-test-driver.{h,cpp}` — new
  `isVehicleTestDriverActive()`; heading sign corrected (measured: `steer -1`
  yaws +Y); steering gated to `up_dot_world_up > 0.5`; boost-only after a 3 s
  wheel-drive alignment; long shallow approach (`+pi/2 - 0.5`, ~47 m run-up,
  ~29° incidence).
- `src/network/vehicle-networking.cpp` — both client-pose adoption paths refuse
  the pose while a scripted driver owns the car; `vehicle.pose.rejected`
  reason `scripted_test` (rate-limited), so a server test car cannot be
  teleported back to the client's pose.

## Build

Builds 913, 915, 917, 918 published; gen 918 is the current tree (the only
change after it is this documentation). Build note `a00cab7dc3e6` (ownership),
`80bc9cd359c9` (steering), `4ed58dafe480` (shallow angle), `744dfa0097bf`
(long run-up). Request `build-request-28c51d702c7f` was marked `failed` by a
shared `packet_registry_codegen.py` check owned by another agent's packet
change, but the dev-loop's batch build still compiled the driver TU and
published gen 918 — confirmed from the postmortem `slowest_compiles`, not the
request status.

## Runtime (proof)

Run `20261130_000234`, `game_generation 918`, `va_wall_drive 7` on `rl_arena`,
server journal only, armed t=21.70, 83.6 s analysis window:

- root cause of the gen 910/911 "~1 s reset" proven: `vehicle.pose.accepted`
  with 8.5-9.8 m displacement, pinned to the idle client's kickoff pose;
- three consecutive wall → ceiling → fall → roof → floor cycles (30
  `surface_kind` transitions, wall→ceiling at 38.5 s and 51.5 s);
- 80 ceiling samples, 11 ceiling-on-wheels, 13 inverted non-airborne, 52
  wall-on-wheels, peak 23.00 m/s, zmax 20.45 m;
- no `out_of_world`, no `jitter`, no `rest.tilted`, no pose adoption after
  arming.

First failing step is now `vehicle.penetration` (`source=chassis_contact`):
0.15-0.24 m on 23 m/s impacts and 0.44-0.45 m while wedged in the rounded top
corner at `(48,33,16)` from t=65 s. Correction recorded after checking the
code: the entity island **already** steps at a fixed 120 Hz
(`physical-entity.cpp:666`), so 0.15-0.24 m is the discrete bound of a 120 Hz
step (23/120 = 0.19 m), and the 0.44 m corner overlap happens at 0.3 m/s, so it
is a resolver failure. Next mechanism is a swept chassis check plus
corner-overlap projection (spec §3a, user consulted 2026-11-30).

## Claims kept separate

- Source: yes (above files).
- Build: yes (generation 918 published, postmortem read).
- Runtime: yes for the loop legs and the ownership fix, from the server
  journal.
- Visual/human acceptance: **not** claimed (no human observed the run; no
  screenshots).
- Full loop acceptance: **not** claimed — penetration and the terminal wedge
  fail §9.4, and `vehicle.surface.transition` / `vehicle.loop.phase` are still
  not emitted.
