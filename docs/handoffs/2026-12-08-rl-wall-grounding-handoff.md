# RL wall grounding handoff — 2026-12-08

**Status:** read-only handoff; no code, build, or run was performed by the author.
Latest published generation is **1118** (RPG, 2026-12-08T13:51:40Z); the latest
**wall-relevant** generation is **1117** (2026-12-08T13:44:14Z, swept wheel ray +
first-loss trace). `rocket_wall_climb_speed_v1` is intentionally red.

**Primary issue:** `issue-3a955ae11568` — RL car loses wheel contact at the
floor-to-wall transition at speed.
**Rule:** `R-RL-WALL-GROUND-01` in `docs/specs/vehicles/rl-freeplay-1to1.md`
§10; containment is §12d.
**Backlog:** `issue-76c1a6c2ff82`; journal quota: `issue-3f776ce60511`; AI
geometry: `issue-5f1baa6376cf`.

## User request (verbatim)

Canonical issue quote (`ctx-e4f6a4542c40`):

> cn figure out howto not get un grounded frmo the wall when driving up it fasrt cuz cant do air dribbles etc bc driving up the wall im not gronuded

Live spoken report 2026-12-08T09:37Z (`ctx-acaa88771f13`):

> Also boosting super quick up, up the wall, like on the curve up the wall, then I won't, I won't completely keep contact with the wall. Like that's not good, can't have that at all. I need to be able to keep complete contact with the wall.

**Acceptance:** boosted floor-to-wall driving stays grounded through the curve
(at least 10 `vehicle.state` wall samples with `wall_grounded=1` and
`airborne=false`), no `vehicle.out_of_world`/`vehicle.penetration`, no
regressions, and mutation-tested tests. Human feel acceptance remains with the
creator.

## Status at handoff

| Gen | Change | Wall test | Evidence |
|---|---|---|---|
| 1109 | pre-fix negative control | **FAIL**; 14/15 wall samples `grounded_wheels=0` | run `20261208_094701` |
| 1110 | exact triangle-AABB broadphase | **FAIL**; 13/15 wall samples grounded 0; curve ray hit 0.325 m | run `20261208_095834` |
| 1113 | retain wall support normal | **FAIL**; grace used floor normal (`up_z=1.0` after 17 ticks) | run `20261208_101011` |
| 1114 | speed-scaled grace + doubled pull | **FAIL**; 14 wall samples, 1 grounded, 13 airborne; 0.5 m hub gap | run `20261208_101247` |
| 1115 | continuous chassis box contact | **FAIL**; 14 wall, 1 grounded, 13 airborne; **0** `physics.chassis.sweep` events | run `20261208_132951` |
| 1116 | RPG shared build | no wall evidence | concurrent RPG build |
| 1117 | swept wheel ray + first-loss trace | **FAIL**; **15/15 wall samples grounded 0, 15/15 airborne** | run `20261208_134523` |
| 1118 | current RPG build; no wall source change | **not re-run**; expected same wall behavior as 1117 | `build/game/current.json` |

At handoff the live run **`20261208_075749`** is still online (server pid 24328,
~1.7 GB journal and growing). It is the creator's run; do not adopt, stop,
restart, or trace it. `dev-loop.py --status` reports generation 1118, no active
build, run RUNNING.

## Exact first-loss evidence

Run `20261208_134523`, generation 1117, `server-01/events.jsonl`.

| Tick | Event | Observation |
|---|---|---|
| 1002 | `vehicle.wall.gap` | `ray_hit=true`, `ray_distance_m=0.3206`, `sample_hits=3/3`, `chassis_contact=true`, `car_up_z=0.674`, speed 14.8 m/s. Real contact on the curve. |
| 1008 | `vehicle.state` | `surface_kind=transition`, `grounded_wheels=2`, `airborne=false`, speed 12.86. |
| 1012 | `vehicle.surface.transition` | `from=transition`, `to=wall`, contact part `wheels`, point y=40.590, speed 12.235. |
| 1015 | `vehicle.wheel.loss` | `speed_mps=12.1014`, `hub=[-14.7749, 40.5067, 3.0566]`, `previous_hub=[-14.7571, 40.5270, 3.0631]`, `ray_length_m=0.46255`, `swept_hit=false`, `chassis_contact=false`, `car_up=[0.0519,-0.9723,0.2280]`. |
| 1020 | `vehicle.state` | `surface_kind=wall`, `grounded_wheels=0`, `airborne=true`, speed 12.15. |

Same-tick `vehicle.stick` wheel 0 record at tick 1015 is the decisive geometry:

| Measurement | Value | Meaning |
|---|---|---|
| wall face y at the contact point | **41.0270** | `contact_point`; ball contact also implies ~41.0 |
| car origin y | **40.5900** | exactly `containArenaVehicle` boundY = `40.96 - 0.42 + 0.05` |
| wheel hub / ray origin y | **40.5067** | `ray_origin` |
| wheel center y | **40.9005** | `world_center` |
| wheel surface y | **41.0255** | center + radius `0.125` |
| **wheel-to-wall gap** | **0.0014 m** | the wheel envelope is **1.4 mm** from the wall |
| suspension length / compression / force | **0.38755 / 0 / 0** | full rest; the wheel is touching but unloaded |
| ray max y along direction | 40.9564 | `0.46255 × dir_y 0.9723`; **0.0706 m short** of the face |
| rest + radius | 0.51255 | ray is **0.05 m short** by `kSuspensionSubtractionM` |
| chassis collision-box face y | ~40.635 | computed from the tick-1020 pose; **~0.39 m** from the wall |

The prompt's "hub 0.493 m from the wall, 3 cm beyond the 0.4625 m ray" is true
for the **hub** (0.520 m against the measured 41.027 face). It is not the wheel:
the wheel center is 0.394 m from the hub toward the wall in y at this pose and
has a 0.125 m radius, so the wheel envelope is at the wall. The "0.5 m gap" is
the hub/origin measurement, not the physical wheel.

The decisive extra fact is the suspension state: at tick 1015
`suspension_length_m=0.38755` (full rest), `compression_m=0.0`,
`suspension_force_n=0.0`. The wheel is at the wall only because the suspension
is fully extended. The chassis is at the clamp bound (`origin y=40.590`); the
clamp is stopping the chassis before the suspension can compress. The ray is
`rest + travel + radius - 0.05`; it stops **5 cm short of the wheel surface**
(`kSuspensionSubtractionM`, `rl-constants.h:152`) by design. The remaining
~7 cm is the chassis travel the clamp denies: the suspension has 12 cm travel,
and if the chassis moved ~7 cm closer the suspension would compress ~7 cm, the
hub would move into ray reach, and the load would build while the wheel stayed
on the wall.

Why the clamp, not the ray, is the first owner:

- The wheel is at the wall at full rest (1.4 mm gap) but the suspension load is
  zero; the car has no normal force to follow the wall. The ray misses because
  the hub is still at the full-rest distance, not because the wheel is 0.5 m
  away.
- The chassis collision box is offset inboard by `collisionCenter`
  (`octane_rl.json`: `[0.138757, 0, 0.20755]`); on the wall its wall-facing face
  is ~0.39 m away, so it never backs up the wheel. Gen 1115's continuous chassis
  sweep correctly emitted zero events.
- The optional `collisionRadius` sphere would be built **at the hub**, not the
  wheel center (`applyVehicleEntitySpec` and `wheelContactRecords`); it is not a
  substitute for the suspension travel.
- The swept ray samples previous/current **hub** positions, both still held by
  the same clamp; it cannot recover the chassis travel the clamp denies. That is
  why gen 1117 did not close the gap.
- The grace/assist at tick 1015 reports `climb_assist_mps2=26.0`,
  `wheel_contacts=0`, `source=wheel_grace`; a force cannot create suspension
  compression when the position clamp holds the chassis.

The clamp constants are inherited from Arena2 (`40.96` at
`vehicle-system.cpp:6193-6194`) and are 6.7 cm inside the measured `rl_arena`
shell face `41.027` at this height; the wall also curves (face ~40.82 at
z≈1.76, `41.027` at z≈2.85). The clamp is a safety net that has become the
contact surface. Align it with the local wall face (or otherwise allow the
suspension to compress) while keeping it a safety net; do not simply lengthen
the ray.

**Leading root cause (high confidence, confirm with a per-tick trace):** the
containment clamp holds the chassis at the suspension's full-rest distance, so
the suspension cannot compress or preload; the ray stays 7 cm short and the
wheel load stays zero even though the wheel envelope is at the wall. The car
then separates. The first fix is a clamp alignment that lets the suspension
compress; a wheel-radius-aware contact at the wheel center is the fallback if
clamp alignment alone does not close it. Do not lengthen the ray or add a wall
magnet.

## What is proven vs open

**Proven**

- The wall defect is real and reproducible: gen 1117 run `20261208_134523` has
  15/15 wall samples grounded 0 and 15/15 airborne; gen 1109 is the pre-fix
  negative control (14/15 grounded 0).
- On the curve the car has real contact: tick 1002 ray hit 0.3206 m, 3/3
  samples, `chassis_contact=true`, `car_up_z=0.674`.
- At the first-loss tick the wheel envelope is ~1.4 mm from the wall, but the
  suspension is at full rest (`compression_m=0`, `suspension_force_n=0`); the
  ray is ~7 cm short and the chassis box is ~0.39 m away. The clamp holds the
  chassis at `y=40.590` (0.437 m from the 41.027 face).
- The chassis never contacts the wall at speed; gen 1115 emitted zero
  `physics.chassis.sweep` events. The wheel/suspension is the only contact
  owner.
- The swept ray samples both hubs at the clamp; it cannot recover the missing
  chassis travel.
- Gen 1114 regression `rl_gold_gen1114_after_wall.json` vs
  `rl_gold_gen1103_pre.json`: no pre-existing PASS became FAIL/UNSTABLE; the
  same 7 FAIL / 10 UNSTABLE remain (wall climb intentionally excluded/MISSING).
- Gen 1115 focused 12 scenarios: 10 PASS; `rocket_wall_ceiling_v1` and
  `rocket_landing_tilted_v1` are pre-existing gen-1092 failures; no new failure.

**Already working — do not regress**

| Behavior | Run | Evidence |
|---|---|---|
| Camera air pitch / world-up roll | `20261208_071438` | `air_pitch_abs_deg` max 28.6; surface-up 0.0 |
| Seat policy | `20261208_071456` | `exit_prompt=0`, `manual_seat_enter=1`, `blocked=0` |
| Air-dribble D-pad reset | `20261208_071505` | two identical setups |
| Goal early / full | `20261208_071522` / `20261208_071539` | full sphere only; near-black past plane |
| Ball handoff smoothing | `20261208_071417` | every `visible_step_m=0` |
| Ball containment | `20261208_073409` | in-field 40 m/s shots, zero resets |

**Open**

- Test visibility policy is **headless by default** (creator, 2026-12-08): a
  scenario with no `launch.visibility` runs headless; `"visibility": "visible"`
  is an inspection opt-in. A visible run titles the window `RL TEST: <id>`,
  suppresses focus theft, ignores host look while unfocused, and releases the
  cursor clip on blur/close. Use the full suite headless for speed; opt in to
  visible only when a human or agent must watch a route.
- Confirm the first-loss tick with a per-tick trace (the current data is a
  per-loss event plus 30-tick `vehicle.state` samples).
- Implement the clamp alignment (fallback: wheel-radius-aware contact) and make
  `rocket_wall_climb_speed_v1` PASS with `airborne=false` and ≥10 grounded wall
  samples, plus a throttle acceleration assertion.
- Mutation controls: gen-1109 FAIL (done); `wheelContact.reachScale=0.05` FAIL
  (must be run); a clamp-bound mutation (restore the old `40.96` bound or use a
  profile override) FAIL; restore PASS. If the fix is the clamp, add the clamp
  mutation to the spec's `R-RL-WALL-GROUND-01` mutation check.
- Full gold suite before/after vs `rl_gold_gen1103_pre.json`; preserve every
  PASS. Gen 1117 has no full-suite baseline.
- Headless full suite on gen 1122 is recorded at
  `devscripts/scenarios/baselines/rl_gold_gen1122_headless.json`. Ignore
  `rocket_landing_flat_v1` INCONCLUSIVE in that record: run `20261208_170107`
  shows `vehicle.stick source=wheel_grace` during the jump (no
  `vehicle.airborne`), which is the wall grace being removed; it is not a
  headless artifact. This is the exact regression the pending adhesion removal
  must fix, so landing_flat should return to PASS after that build.
- Creator-visible feel acceptance; no runtime/human claim from a build alone.

## Files and owners

| Path | Owner / role | Note |
|---|---|---|
| `src/vehicles/vehicle-system.cpp` | `containArenaVehicle` (clamp), `rlParityWheels` (ray/suspension), wall grace/assist | **Primary fix owner.** Align the clamp with the local wall face first; keep the ray/suspension path. |
| `src/vehicles/vehicle-types.h` | wheel state, `lastWallSupportNormal/Tick` | Keep the state names; add a wheel-center contact only if needed. |
| `config/vehicles/octane_rl.json` | RL wheel geometry | Hub `[0.5125, ±0.259, 0.20755]` front, `[-0.3375, ±0.295, 0.20755]` rear; radius 0.125/0.15; rest 0.38755/0.37055; `collisionRadius=0`. |
| `src/physics/physical-entity.cpp` | `advanceKinematics` box/sphere contact, continuous chassis sweep, exact candidates | Chassis sweep is inert for this defect; do not make it the wheel owner. |
| `src/physics/movement/physics-collision.h/.cpp` | `appendExactTriangleCandidatesForAABB` | Correct; keep. Use the exact candidates for any new wheel query. |
| `config/vehicle-profiles/rl_soccar_freeplay.json` | `wheelContact.reachScale/radiusScale/widthScale` (1.0) | Mutation control; do not bake the fix into these knobs. |
| `devscripts/scenarios/rocket_wall_climb_speed_v1.json` | current red test | Add throttle acceleration; keep the ≥10 grounded/airborne assertions. |
| `docs/specs/vehicles/rl-freeplay-1to1.md` | `R-RL-WALL-GROUND-01`, §6, §12d | Add the clamp/wheel-radius decision and the corrected mutation to the Decision log. |
| `src/network/server-packet-chat.cpp` | `va_air_dribble` wall setup (`kWallY=40.54`) | Same wall/field constant family; do not change without re-running `rocket_air_dribble_v1`. |

## Ordered next steps

1. **Activate and claim.** `agent-coord.py begin --agent rl-wall-grounding
   --task "Fix RL wall-curve wheel grounding" --issue issue-3a955ae11568`,
   then `sync`. Read `docs/ROUTER.md`, the rule, §6/§10/§12d of
   `rl-freeplay-1to1.md`, and the issue discussion. Claim the issue with the
   normal owner path; no duplicate issue.
2. **Pin the first-loss trace.** Add a bounded per-tick
   `vehicle.wall.trace` (or extend the existing wall diagnostics) for ticks
   ~1005-1025. Log at least: origin, hub, `world_center`, wheel radius,
   wheel-surface gap, local wall face at the car z, ray length/direction/
   distance, chassis box face, `containArenaVehicle` applied/hold and
   `velocity.y`, `grounded`, `suspension_length_m`, `suspension_force_n`.
   Keep it `important`, rate-limited to the wall state; do **not** turn on
   `vehicle_physics` trace. Confirm the wheel surface is at the wall and the
   ray is short; if the trace contradicts this, re-open the clamp/hub branches
   before editing.
3. **Fix the actual owner.** First align `containArenaVehicle` with the local
   wall face so the chassis can move ~7 cm closer and the suspension can
   compress (the wheel stays at the wall). The measured `rl_arena` face is
   41.027 at z≈2.85; the current bound uses 40.96. Keep the clamp a safety net,
   not the contact surface; prove the wheel does not penetrate. If clamp
   alignment alone does not make the ray hit, add a wheel-radius-aware contact
   at `wheel.worldCenter` (sphere overlap/shape cast with front 0.125/rear
   0.15) as the fallback. Do **not** globally lengthen the ray, add a wall
   magnet, or enable the hub `collisionRadius` as if it were the wheel.
4. **Make the test PASS.** `rocket_wall_climb_speed_v1` must show ≥10
   `surface_kind=wall` samples with `wall_grounded=1` and `airborne=false`, no
   `out_of_world`/`penetration`, and a throttle acceleration assertion. Add an
   assertion that speed rises while throttle is held on the wall (for example
   last grounded wall sample `speed_mps` > first + 0.5 m/s, or a bounded
   `climb_accel_mps2` field with a >0.5 threshold). Record the run and the
   exact generation/DLL hash.
5. **Mutation controls.** Re-run gen 1109 (FAIL), `reachScale=0.05` (FAIL),
   and a clamp-bound (or new-owner-disabled) mutation (FAIL); restore and prove
   PASS. Record the exact commands, run IDs, config diff, and journals. A test
   that passes with the new contact owner disabled is not mutation-tested.
6. **Full gold suite.** Run the suite against `rl_gold_gen1103_pre.json` and
   record a new baseline (for example `rl_gold_gen<gen>_after_wall_fix.json`).
   Preserve every pre-existing PASS; classify every remaining FAIL/UNSTABLE as
   pre-existing with the old run ID.
7. **Close the loop.** Append the per-tick evidence, root cause, and mutation
   results to `issue-3a955ae11568`; write one changelog with the Decision
   record; update the spec Decision log; create/verify the proof task; then
   `agent-coord.py end`.

## Commands

```powershell
# activation / inspection (read-only)
python devscripts/agent-coord.py begin --agent rl-wall-grounding --task "Fix RL wall-curve wheel grounding" --issue issue-3a955ae11568
python devscripts/agent-coord.py sync
python devscripts/agent-coord.py board
python devscripts/evidence-watch.py list --json
python devscripts/dev-loop.py --status

# reproduce the red test
python devscripts/rl-regression.py --suite devscripts/scenarios/suites/rl_gold_baseline_v1.json --only rocket_wall_climb_speed_v1 --run

# before the first compiler-input save: note, then durable request
python devscripts/build-note.py --changes "Align RL wall containment clamp with the measured wall face so the suspension can compress" --why "RL wall curve loses contact because the clamp holds the chassis at full suspension rest; the ray is 7 cm short" --files src/vehicles/vehicle-system.cpp --expected-seconds 180 --risk "Containment safety net; check no wall penetration and preserve landing/settling" --proof "rocket_wall_climb_speed_v1 PASS with >=10 grounded wall samples"
python devscripts/agent-coord.py build request --auto --kind integration --why "Align RL wall containment clamp with the wall face" --expected-seconds 180 --paths src/vehicles/vehicle-system.cpp --issue issue-3a955ae11568

# only after the request is approved
python devscripts/dev-loop.py --request agent-build --build-request <request-id>

# peer asks (event-driven; do not sleep/poll)
python devscripts/agent-coord.py build approve <request-id>
python devscripts/agent-coord.py build reject <request-id> --reason "..."

# full suite / record
python devscripts/rl-regression.py --suite devscripts/scenarios/suites/rl_gold_baseline_v1.json --run --record devscripts/scenarios/baselines/rl_gold_gen<gen>_after_wall_fix.json

# issue evidence / proof
python devscripts/agent-coord.py issue suggest issue-3a955ae11568 "First-loss tick 1015: wheel surface 1.4 mm from wall but suspension at full rest (compression 0, load 0); clamp holds origin y=40.590, 0.437 from the 41.027 face; ray 7 cm short."
python devscripts/agent-coord.py proof task-add <task-id> --run-id <run> --journal <journal> --event vehicle.state
python devscripts/agent-coord.py proof task-verify <proof-id>
python devscripts/agent-coord.py end
```

## Warnings / traps

- **Do not touch the creator's live run `20261208_075749`** (server pid 24328,
  ~1.7 GB journal, still online). No adopt/stop/restart/trace. `evidence-watch`
  is read-only discovery.
- **One build at a time, root dev-loop only.** No `build.py`,
  `build_agent.py`, `buildv2.py`, compiler, `ccache`, second dev-loop,
  worktree, or extra branch. Queue the build note **before** the first
  compiler-input save; use `--request agent-build --build-request <approved>`.
  Auto-approve only through the documented policy (`auto:no_peers`,
  `auto:peers_idle`, or two asks + `auto:no_response`). Never wait for a build
  in the main agent; delegate the wait to a subagent and continue.
- **The wall test is intentionally red.** Do not weaken the ≥10 grounded /
  `airborne=false` assertions to get green. The test is the defect record.
- **The 0.5 m numbers are hub/origin measurements, not the wheel.** The wheel
  surface is ~1.4 mm from the wall at the first-loss tick, but the suspension
  is at full rest (`compression_m=0`, load 0); the clamp holds the chassis too
  far out for the suspension to compress. Align the clamp with the local wall
  face and verify the wheel does not penetrate. Do not globally lengthen the
  ray.
- **The existing `collisionRadius` sphere is at the hub**, not the wheel
  center. Enabling it as-is does not represent the wheel. A real wheel collider
  or query must be at `worldCenter` with the wheel radius.
- **`vehicle.state` is 30-tick sampled.** Use the per-loss event and a bounded
  per-tick trace, not 30-tick samples, to pin the first loss.
- **Journal quota:** `vehicle_physics` is `important` with throttle 1.0; daily
  tree cap is 8 GB. Do not turn on trace for this investigation. A 1.7 GB live
  journal is already growing.
- **Dirty tree:** many unrelated modified files. Take edit leases, preserve
  unrelated edits, and do not claim them. The wall files are uncommitted from
  1117.
- **Generation identity:** 1118 is current but carries the 1117 wall source
  unchanged. Pin the generation and DLL SHA in every run; do not compare a run
  from generation X with a fix from generation Y.
- **40.54 / 40.96 constants are shared.** `server-packet-chat.cpp` uses
  `kWallY=40.54` for the air-dribble setup; the settle fuzz uses `41.2`.
  Re-run `rocket_air_dribble_v1` and the gold suite before changing them.
- **Do not claim human acceptance.** Build success, scenario PASS, and the
  creator's feel are separate claims.

## References

- First-loss journal:
  `logs/2026-12-08/20261208_134523/server-01/events.jsonl` (ticks 1002-1020;
  `vehicle.wall.gap`, `vehicle.wheel.loss`, `vehicle.stick`,
  `vehicle.state`).
- Negative control: run `20261208_094701` (gen 1109); gen 1114 run
  `20261208_101247`; gen 1115 run `20261208_132951`.
- Baselines: `devscripts/scenarios/baselines/rl_gold_gen1103_pre.json`,
  `rl_gold_gen1114_after_wall.json`.
- Specs: `docs/specs/vehicles/rl-freeplay-1to1.md` §6 (wheel model), §10
  (`R-RL-WALL-GROUND-01`), §12d (containment); `docs/specs/dev-loop/agent-coordination.md`;
  `docs/specs/dev-loop/agent-lanes-build-authority.md`;
  `docs/specs/dev-loop/agent-proof-and-verification.md`.
- Issue: `docs/issues/bug/20261208-rl-car-loses-wheel-contact-at-the-floor-to-wall--issue-3a955ae11568.md`.
- Regressions: `docs/regressions/dev-loop/game-dll-link-loses-translation-units-REG-2026-11-27.md`.
