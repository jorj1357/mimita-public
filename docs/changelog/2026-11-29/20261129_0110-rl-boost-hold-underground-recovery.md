# Rocket League spawn/unstick commands, infinite-boost smoothness scenario, underground recovery

- Timestamp: `2026-11-29T01:10:00Z`
- Agent: `rocket-rl-boost-smooth-proof`
- Issues: `issue-e5a086b0a441`, `issue-2a5c5da53565`, `issue-34c115c3070f`, `issue-c89d18d3b52b`
- Result: added operator recovery commands and a repeatable
  infinite-boost smoothness scenario; found and started fixing the rounded
  corner that let the car sit below the arena floor and flip in place.

## User request

- "im stuck under the ground" / "jittering under the ground"; a command is
  needed to spawn a car because the player sometimes joins with no vehicle.
- Make a test that holds boost with infinite boost the whole time so the whole
  run must stay smooth and bugs can be found.
- Run until there is zero jitter, the car only settles on wheels or roof, boost
  is held throughout, and the car never leaves or enters the map.

## Commands added

- `va_spawn [template]` (`src/vehicles/vehicle-commands.cpp`): resets the
  seated car to the nearest enabled kickoff, or spawns and seats `octane_rl`
  there when the player has no car. Sends `va_spawn` to the server in
  multiplayer.
- `va_unstick` (`src/vehicles/vehicle-commands.cpp`,
  `src/network/server-packet-chat.cpp`): resets the seated car to its kickoff,
  or moves an unseated player to the nearest authored kickoff; the server
  applies the same recovery authoritatively.
- `va_boost_hold <on|off> [steer]` (`src/vehicles/vehicle-commands.cpp`):
  sets infinite boost and holds full throttle + boost through the existing
  `inputOverride` path until released. The server receives `va_infboost 1`, and
  `sampleLocalInput` forwards the held input in multiplayer.

## Scenario

`devscripts/scenarios/rocket_boost_smooth_v1.json` runs a fresh arena2 mode-60
client, starts `jitter_probe`, holds boost through a straight run, a right
curve and a left curve, resets while no probe is active, then repeats from the
orange kickoff into the rounded corner. Assertions cover every
`jitter.verdict`/`jitter.window` vehicle acceleration and raw-lag sample,
`vehicle.jitter`, `vehicle.penetration`, `vehicle.out_of_world`,
`vehicle.rest.tilted`, and sustained `boost_input == 1` with full
`boost_charge`.

## Root cause found by the first run

Run `20261129_003906` on generation 855: the first 23 s of infinite boost
(straight, right, left) produced zero penetration and zero vehicle jitter. The
only large probe spike at t=23 s was the `va_car_reset` teleport inside the
probe window (vehicle second difference 18.30 m, camera 3.03 deg), not physics.

The second run from the orange kickoff drove diagonally to
`x=46.4, y=-29.5` at 17.0 m/s and hit the rounded corner at t=96.4. It then
sank to `z=-1.6` while `up_dot` went `1.00 -> 0.85 -> 0.53 -> 0.26 -> -0.13 ->
-1.00`, producing **43** `vehicle.penetration` samples (0.44-0.50 m) and **5**
`vehicle.jitter` samples (21.8-158.8 deg). `vehicle.out_of_world` stayed 0
because `containArenaVehicle` accepted `z >= -3.0` as in-field.

Contributing causes:

- authored kickoffs reset the chassis centre at `z=0.2-0.25`, inside the floor;
- the wheel-supported chassis filter removed upward chassis contacts whenever
  any wheel reported support, even at a wall/corner seam;
- authoured `profile` collision emits the extruded surface strip but no end
  caps (`src/map/map-authored-geometry.cpp:252`), so a car can enter the open
  end of the corner ramp. This is recorded for the map-geometry owner and is
  not changed in this session.

## Fix in this session

- `src/vehicles/vehicle-system.cpp`:
  - `containArenaVehicle` treats `z < 0` as out of field (field and goal
    mouth) and projects the car to `z = 0.35` with non-downward velocity. The
    void kill plane remains a separate lower authority.
  - the wheel-supported filter is enabled only while the car is upright
    (`up.z > 0.7`) and a wheel is grounded, so a wall/corner/inverted seam
    keeps the chassis contacts.
- `src/network/vehicle-networking.cpp`: `resetVehicleToKickoff` uses a
  `0.35 m` chassis-centre clearance for every kickoff and goal reset.
- `src/vehicles/vehicle-commands.cpp`: `va_car_reset` uses the same clearance.

## Build and resource evidence

The first cold build after the object-cache recreation invalidated 649/649
objects. With 8 jobs, 91-98% host CPU, 95% memory used and 124-831 MB free,
Recast translation units took 255-301 s instead of 1-2 s and the attempt timed
out at 1080 s with 19/650 objects. After the user authorized closing Roblox and
three idle wake-reviewer sessions, available RAM rose to ~4 GB and the same
build completed at ~65 translation units/min. A resumed attempt reused 473
warm objects and published generation 855 in 274 s; generation 856 compiled
four changed translation units and published in 323 s. Details are recorded in
`issue-2a5c5da53565` and `.dev/build-timings/`.

## Generation 856 follow-up

The first confirming run (`20261129_005714`, gen 856, fresh arena2 mode 60)
drove the car under a scripted infinite-boost sequence. Client-side counts were
zero for penetration, out_of_world, jitter and tilted rest, but the server
logged one recovery and two penetration samples at the **back-wall seam**:

- `vehicle.out_of_world` at `x=-48.2, y=14, z=-0.2 -> z=0.3`;
- two `vehicle.penetration` samples (0.16-0.17 m, speed ~1 m/s);
- one `vehicle.jitter` raw-normal step of 89.66 degrees.

The vehicle probe also showed the wall-seam/containment pop as a second
difference of 0.54-0.58 m, above the 0.05 m threshold. The car was upright
while its wheels reported support on the wall/ramp seam, so the `up.z > 0.7`
gate alone still yielded the chassis-floor contact to the suspension. The next
build adds an explicit wheel-support normal: the chassis only yields upward
support when the averaged grounded-wheel normal is floor-like
(`support_normal.z > 0.7`). A penetration guard (keep the box contact whenever
the upward penetration is already above ~3 cm) remains the next fallback if
the seam still sinks.

## Generation 857 follow-up

Gen 857 (wheel-support normal) removed all server penetration and jitter
samples in run `20261129_011148`, but the server still logged **eight**
`vehicle.out_of_world` events:

- six were 0.02 m wall-plane clamps at `x=50.8` during a normal wall run
  (`x` limit was 50.78), not an escape;
- one was the same back-wall seam sink at `x=-48.2, y=14.7, z=-0.2`.

The next build keeps the chassis floor contact when the upward penetration is
already above 3 cm, allows 5 cm of wall contact slop before treating a car as
out of field, and only logs `vehicle.out_of_world` for a correction larger than
15 cm.

## Generation 858 follow-up

Gen 858 (penetration guard + wall contact slop) removed all penetration and
jitter samples and all six false wall clamps. Two `vehicle.out_of_world`
events remained, both at the **corner ramp end**:
`(48.2, -24, -0.0)` and `(47.5, -27.7, -0.0)`. `corner_se_ramp` spans
`y=-43.3..-27.1`, so the car was entering the open end face of the ramp solid.
The vehicle probe still showed the lift as a 0.74 m second difference.

Gen 859 closes both ends of every profile extrusion in
`src/map/map-authored-geometry.cpp` with an outward-facing cap fan. This is
the root fix for the corner-ramp entry, not another recovery.

Gen 859 removed the corner-ramp-end entries, but two server containment
events remained at other wall seams: `(19.7, -37.8, -0.2)` and
`(-48.2, 11.9, -0.2)`. Client counts stayed at zero. A steering follow-up on
the same run showed a 0.71 m vehicle spike and a 7.55 deg camera spike, which
is the next smoothness target.

The probe itself was corrected to report **per-window** maxima and keep the
whole-probe maxima only in `jitter.verdict`. Previously every window inherited
the largest earlier spike, so a single wall/goal impact made all later seconds
look equally bad. The scenario now turns after 3 s instead of driving straight
into the goal for 8 s.

## Measurement correction: the test window was hidden

The isolated test-run client starts with its GLFW window hidden
(`IsWindowVisible=false`, `MainWindowHandle=0`). In that state the render loop
ran at roughly 15 fps: the gentle-turn probe collected 148 samples in 10 s, so
its 0.8 m second difference was frame pacing, not car motion. Showing the same
window with `ShowWindow(hwnd, SW_SHOW)` + `SetForegroundWindow` raised the probe
to ~250 samples/s; the same gentle turn then showed 0.06-0.07 m in the first
two seconds (near the 0.05 threshold) and 0.4-1.1 m once the car reached the
centre ball/wall.

Conclusion: only verdicts with at least ~30 vehicle samples per second are
valid smoothness evidence. The hidden-window launch is recorded in
`issue-82719c273086`; the RL issue carries the same measurement caveat.

## Wall-transition guard (gen 861)

The full-rate side-wall run pinned the car at `(33.7, 37.6)` with **55**
client penetration samples, **8** client `out_of_world` samples and 6
`vehicle.jitter` samples; the camera stayed smooth (0.28 deg), so the remaining
motion is the chassis at the wall seam. The authored wall ramps start ~2.6 m
inside the wall plane and their lower seam has a downward normal, so handing
that seam entirely to the suspension lets the box sink.

Gen 861 disables the wheel-supported chassis filter inside the 4 m
wall-transition band (`|x| > 47.0` or `|y| > 36.8`). On the open floor the
suspension still owns support; at the wall the box keeps its contacts so the
floor/ramp seam cannot push it under.

The near-wall guard did not remove the pin: gen 861 run `20261129_013305`
still logged 6 client / 6 server `out_of_world`, 11/9 penetration and 1 client
jitter, with the car at `(33.7, 37.6)` on the side-wall seam. The first
full-rate window was smooth (`accel 0.06`, camera `0.02`), so open driving is
fine; the defect is the hollow profile shell.

Gen 862 adds the missing **back face** along the profile extrusion (the chord
from the floor-skirt point to the wall-top point), so a profile wall/ramp is a
closed solid rather than a hollow shell. This is the root map fix for the
wall-seam entry.

## Gen 862 result and open wall/floor wedge

Gen 862 (profile back face) did not remove the wall pin. Full-rate run
`20261129_013508` at `x=-30, y=-37.7` still logged 7 client / 6 server
`out_of_world` and 7/7 penetration; raw-normal jitter is now **0**. The
`vehicle.attitude` samples show the upright car at a floor-like support normal
(`surface_z=1.0`) with `max_penetration_m` 0.34-0.49 m, alternating contact
normal `+1/-1`. That is a **wedge** between the floor slab and the authored
wall ramp's sub-floor skirt (the profile starts at `v=-1` below the floor),
not a missing filter: the box has the contact, but the solver alternates
between the floor and the ramp face and cannot clear the overlap.

The next fix belongs to the map collision owner: trim or bevel the profile
skirt at `z=0` and ensure the floor extends under the wall junction, then
re-run the same side-wall test. The vehicle-side containment recovers the car
but causes the 0.5 m pop, so it is not the final fix.

## Gen 863: zero penetration / containment / raw-normal jitter

Gen 863 (ramp skirts start at the floor top `-0.01`, diagonal back face removed,
contact dump added) full-rate side-wall run `20261129_023128`:

- client **0** `vehicle.out_of_world`, **0** `vehicle.penetration`, **0**
  `vehicle.jitter`;
- server **0 / 0 / 0**;
- no `vehicle.contact.dump` (the chassis never reached 0.1 m penetration);
- `raw_lag_max 0.086 m`, camera `ang_accel_max 0.00085 deg`;
- per-window vehicle accel: `0.07, 0.02, 0.03, 0.05, 0.05, 0.03, 0.02`
  (the 0.07 is the first steering/transition window; the rest are at or below
  the provisional 0.05 threshold);
- 283-370 vehicle samples per second, so the window was visible and rendering
  at full rate.

This is the first run with no underground entry and no containment recovery.
The remaining acceptance question is only whether the first transition window
must also be <=0.05; a longer pre-roll run is recorded next.

## Wall/ceiling proof driver and curved goal

Added `va_wall_run` (DLL-only module `src/vehicles/vehicle-test-driver.{h,cpp}`):
full throttle + infinite boost, 3 s damped heading alignment to the +Y long
wall, 5 s straight approach so the wheels climb, then a ~10 degree heading
burst every 300-900 ticks (5-15 s). `vehicle.state.surface_kind` reports
`floor`/`wall`/`ceiling`/`transition`; `rocket_wall_ceiling_v1.json` asserts
wall >= 5, ceiling >= 1, airborne >= 10, and zero penetration/out_of_world/
raw-normal jitter/tilted rest.

An earlier attempt added `setWallRun` to `vehicle-system.h`. That header is
also used by the pinned host EXE; after the change every vehicle command
resolved but saw no local car (`vehicle.reset`/`boost_hold`/`wallrun` all
silent). Reverting the header and moving the driver to the new DLL-only module
restored commands (gen 867: `vehicle.boost_hold=1`, throttle 1, speed 14 m/s).

The two goal backs in `arena2.json` were flat boxes. They are now `profile`
surfaces (axis Y) that start at the floor, bulge inward at mid-height and meet
the ceiling, so the goal can be driven up and down as a curve instead of
hitting a box corner.

## Full-rate wall/ceiling proof

Run `20261129_030333` on gen 869 (window shown, ~250 probe samples/s) drove a
spawned car from `(-40, 0, 0.35)` head-on into the +Y wall:

- **21 wall samples** by 6 s, max z `8.64 m`;
- after the longer run-up, max z `15.66 m`;
- **4 ceiling samples** (`up_dot_world_up < -0.7`);
- **163 airborne samples** after the ceiling, i.e. it left the surface and fell;
- floor/transition remained the majority, so this was a climb, not a circle.

The earlier failed climbs were the floor-level ramp segments being oriented
downward; gen 869 forces near-horizontal floor-level profile segments up.

`va_wall_test` / `va_goal_test` were added in gen 870/871 as one-shot
spawn+seat+boost commands so a scenario does not race separate spawn/enter
commands. The goal backs in `arena2.json` are curved profiles in gen 865+.

## Low-FPS caveat

Near the end of the session the host was loaded by other applications and the
client dropped to ~11.5 probe samples/s; a wall run in that state only reached
z 2.02 m. Only runs with at least ~30 samples/s are valid smoothness/climb
evidence. The full-rate run above is the proof; the curved-goal up/down drive
still needs a clean full-rate run.

## Real stadium collision map (`rl_arena`)

Added `assets/maps/rl_arena.glb`, a node-rotated copy of
`assets/maps/rl/arena.glb` (120 deg about (1,1,1), so GLB Y-up/length-Z becomes
engine Z-up/length-X). The original file is untouched.

`config/maps/rl_arena.json` uses the GLB as the only wall/curve collision and
adds two authored boxes:

- floor: top at `z=0`,
- ceiling: bottom at `z=20.75`.

The loaded bounds are `x ±60`, `y ±41.07`, `z -0.13..20.75`; the playfield is
`x ±51.2`, `y ±40.96`, matching the arena2 conventions. Two spawnpoint
entities at `x=±40` let the server authoritative-spawn the player; the server
then spawns the two authored cars and auto-seats the client.

First load: `map.server-load-success` 6,428 GLB collision triangles after the
static union, plus 24 authored floor/ceiling triangles (6,452 total), 2 spawn
points, `vehicle.server.spawned=2`, `vehicle.auto_seat=1`,
`vehicle.entered=1`.

## Wall-drive speed floor (gen 875)

The real-stadium wall run reached z 18.53 m but its tangent speed was only
0.56-5.93 m/s: gravity cancels the normal engine force on a vertical wall, so
the car climbed on entry momentum and stalled.

Gen 875 changes the vehicle model:

- the chassis attitude lock follows the wheel support normal on **every**
  surface (floor, wall, ceiling), not only when `up.z > 0.7`;
- while a wheel is on a wall/ceiling and the driver is still on throttle or
  boost, a tangent assist holds at least **10 m/s** along the surface;
- the sticky force is speed-gated: below ~10 m/s it fades, below 5 m/s it is
  zero, so a slow car peels off the ceiling instead of sticking.

The first attempt failed to compile (`contactNormal` scoped inside the inner
grounded block); it was hoisted and rebuilt.

## Real-arena wall test (gen 878)

`rl_arena` run `20261129_042332`, full-rate car 3:

- max z **20.09 m** (ceiling 20.75),
- **61 ceiling samples**, 34 wall, 87 transition, 26 floor,
- **102 airborne** samples after the ceiling (it released and fell),
- wall-state speed held at **8.2 m/s**, below the 10 m/s target.

The assist was still applied as an impulse and the wall contact/friction
solve absorbed part of it. Gen 879 applies the wall target as a direct tangent
velocity correction instead, so the 10 m/s floor is real rather than a request
to the contact solver.

## Real-arena wall drive (gen 880)

Gen 880 run `20261129_043225`, full-rate car 3 on `rl_arena`:

- max z **20.10 m**, **63 ceiling samples**, 36 wall, 37 floor, 85 transition,
- **154 airborne** samples after the ceiling,
- wall-state speed **0.2-23.0 m/s**, with only 8/40 wall samples >=10;
- the wall climb itself reached 23 m/s, but the assist was still adding force
  above the 10 m/s target, so it ran to max speed;
- the low wall samples are the contact/exit transitions, not the steady climb.

Gen 881 makes 10 m/s a **floor**, not a target to exceed: the assist only adds
when the tangent speed is below 10, and stops immediately at 10.

## Landing bounce and rest latch

User report: the car bounces when the wheels hit the ground and will not come
to rest.

Drop test on `rl_arena` (spawn at `(10,10,3)`, no input), old config:

- lands at `z 0.28`, then bounces to `z 0.97` (`vz +1.73`) and oscillates
  `0.97 -> 0.79 -> 0.25 -> 0.70 -> 0.36` over ~2.5 s;
- settles at `z 0.30` but a permanent `vz 0.06` keeps `asleep=false` forever.

Fixes:

- `config/vehicles/octane_rl.json`: wheel `damperRate` 1900 -> 5000,
  `stabilityVerticalDamping` 2.0 -> 8.0, `idleSettleVertical` 0.05 -> 0.12.
  The re-drop lands at `z 0.37`, nudges to `0.30`, and no longer oscillates.
- `src/vehicles/vehicle-system.cpp`: a settle-on-wheels rest latch. When all
  wheels are down, upright and nearly still for 0.5 s, zero the residual
  velocity/angular velocity and sleep the chassis, so `vehicle.rest` fires and
  the car cannot be kept awake by suspension creep.

## Gen 881 combined drop + wall test

Drop at `(10,10,3)` on `rl_arena` after the damping change:

- lands at `z 0.30`, sleeps (`asleep=true`) without the 0.7 m oscillation;
- the client-only spawned car is later woken by server reconciliation and does
  one 0.4 m nudge — that car has no server mirror, so it is not the seated-car
  case;
- 54 `vehicle.rest` events accumulated.

Real-arena wall run:

- max z **20.29 m**, **47 ceiling samples**, 64 wall, 39 floor, 57 transition,
  119 airborne;
- climbing wall speed **7.77-10.02 m/s**, only 1 / 21 climbing samples >=10.
  The 10 m/s floor is close but not yet guaranteed; the contact solve still
  eats part of the direct correction.

## Wall speed and the parked-car pogo (gen 882 -> 883)

Gen 882 run `20261129_045240`, real `rl_arena`, full-rate car:

- wall climb **9.64-12.24 m/s**, 13/20 climbing samples >=10, all >=9.5;
  max z 20.0, 79 ceiling samples, 165 airborne after the ceiling;
- `va_goal_test` enters the goal mouth, drives up the goal back to z 5.66
  (the top of the goal cavity) and drops back, 69 wall samples.

The user's "it keeps bouncing me and I cannot come to rest" was reproduced on
the *server* car: parked at `z 0.30` and asleep, it woke every ~1 s with
`vz 2.3-4.0` and hopped to `z 0.76`. Cause: the physics step skips a sleeping
body, but the wheel suspension still injected impulses every vehicle tick, and
`applyImpulseAtPoint` wakes on impulse. The body was therefore kicked by its
own spring, repeatedly.

Gen 883-885:

- a sleeping chassis with no driver input skips drivetrain, suspension,
  anti-roll, differential and aero impulses entirely, so it stays asleep;
- the latch decision is re-asserted at the end of the tick, because anti-roll
  and aero ran after it and woke the body again;
- `engineOn` no longer gates sleep. The arcade profile auto-starts the engine,
  so the old wake rule (`engineOn || throttle || ...`) woke every car every
  tick; only throttle, brake, steer, boost, jump or real speed wake it now;
- the rest latch also accepts a flat roof rest (up.z < -0.90, no wheels),
  which is one of the two RL-accepted rest poses;
- "settled on wheels" now means all wheels down and still, at any tilt, so a
  car parked on a ramp or transition fillet is not hopped every 0.25 s.

Mode 60 (`devscripts/dev-launch-modes.json`) now defaults to `rl_arena`; the
authored `arena2` map remains available as a fallback.

## Gen 884 verification (real `rl_arena`, mode 60 now maps to it)

Idle parked car, **no input at all**, server journal `20261129_050624`:

- z stable at **0.31 m**, `vz 0.00`, `speed 0.00`, `asleep=true` for the whole
  window;
- **0 `vehicle.out_of_world`**, **0 `vehicle.contact.dump`**,
  **0 `vehicle.autoroll`**, **0 `vehicle.side.recovery`** over the run.
  Gen 882 in the same state produced 25 out-of-world projections and 328
  deep-penetration chassis contacts, with 2.3-4.0 m/s vertical kicks.

Seated 3 m drop (`vehicle_teleport local 10 10 3`): lands and stays at
`z 0.33`, residual `+-0.08 m/s`, no bounce above 0.1 m; the server car is
`z 0.35, asleep=true, 0` penetration.

Real-stadium wall run (car 3): max z 20.0, 91 ceiling samples, 117 transition,
170 airborne; climbing wall speed **8.84-12.19 m/s, 14/20 samples >=10**.
The one camera spike (2.67 deg) is the car hitting the floor upside down at
23 m/s after peeling off the ceiling corner, not a seam.

Scripted `va_wall_run` (seed 7): reaches the ceiling and drives it for 20 s,
weaving yaw **86.9-102.0 deg** in the 5-15 s bursts, then falls when the run is
turned off.

Goal (`va_goal_test`, x 48.3-59.3): drives the goal back to the cavity top
`z 5.66`, 87 wall samples, max 9.29 m/s, 0 server penetration/out-of-world.
The goal cavity top is the RL goal box roof; it does not lead to the arena
ceiling from inside the goal.

## Evidence state

- Generation 855 run `20261129_003906`: baseline failure above, journals at
  `logs/2026-11-29/20261129_003906/{client-01,server-01}/events.jsonl`.
- Generation 856 run `20261129_005714`: wall-seam recovery above; journals at
  `logs/2026-11-29/20261129_005714/{client-01,server-01}/events.jsonl`.
- Generation 857 run `20261129_011148`: no penetration/jitter, but eight
  out_of_world events (six false wall clamps, one seam sink); journals at
  `logs/2026-11-29/20261129_011148/{client-01,server-01}/events.jsonl`.
- Generation 858 run `20261129_011419`: zero penetration/jitter, two
  corner-ramp-end out_of_world events; journals at
  `logs/2026-11-29/20261129_011419/{client-01,server-01}/events.jsonl`.
- Generation 859 (profile end caps): built and under test. The map-geometry
  issue is `issue-6ef0214ec7c1`.
