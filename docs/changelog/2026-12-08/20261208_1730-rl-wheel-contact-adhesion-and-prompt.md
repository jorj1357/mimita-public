# Rocket League wheel-contact adhesion and F prompt default

## Task

- Session ID: session-58df0278527f
- Date: 2026-12-08
- Issue: `issue-76c1a6c2ff82` (Rocket League backlog); bug `issue-3a955ae11568`; process `issue-fdaeea93b8bb`; build note `issue-531c4ea6bf3b`
- Task: `rl-car-contact-first` (P0 car physics), plus the recorded prompt clarification
- Rule: `R-RL-WHEEL-ADHESION-01`

## Work performed

- Aligned `docs/specs/vehicles/rl-freeplay-1to1.md` with the updated contract in
  `docs/specs/vehicles/rocketsim-parity.md`: adhesion may exist only while a
  wheel reports a current real ray contact; zero current contacts means zero
  adhesion; no grace, remembered normal, wall-support memory, chassis-only
  contact, or nearby pull. Updated the §9/§10 rule, the `vehicle.stick`
  good/bad events, §15 item 6, the phase-4 text, the differential table, and
  the decision log. The 16-tick grace and chassis fallback are explicitly
  superseded.
- Deleted the zero-contact adhesion in `src/vehicles/vehicle-system.cpp`: the
  `wheel_grace` / `wheel_wall_grace` / `chassis_contact` branch, the 2x grace
  scale, the speed-extended grace limit, and the contact-loss climb assist.
  Adhesion is now applied only inside the `wheelContacts > 0` path from the
  current averaged wheel contact normal. `vehicle.stick` tags `source=wheel`.
  File diff: 16 insertions, 135 deletions.
- Fixed the F prompt default: the vehicle interaction target is now updated
  every tick with `mExitPrompt` instead of only being updated when it is true,
  so `exitPrompt:false` disables the target instead of leaving it enabled. The
  F seat key path is unchanged.
- Rewrote `devscripts/scenarios/rocket_wall_climb_speed_v1.json` onto the
  working `va_wall_test` route with the wheel-contact contract assertions, and
  corrected stale assertions in `rocket_wall_ceiling_v1.json`
  (`vehicle.wallrun`, `boost_charge`). Extended `rocket_seat_policy_v1.json`
  with prompt target state assertions and made it visible/map-pinned.
- Added a bounded wall/ceiling-only contact envelope in `rlParityWheels`
  (`kWallContactExtraReachM = 0.20f`). It is used only when the car's up is not
  upright (`up.z < 0.7`), requires a real ray hit, applies no force beyond the
  free suspension length, and logs `extended_reach` in `vehicle.wall.gap`.
  Upright cars therefore cannot report grounded from it.
- Added the test-only `va_pose <x y z> <yaw> <pitch> <roll>` console command.
  It places the seated car, zeroes linear/angular velocity, clears the input
  override, and logs `vehicle.pose.test`. No gameplay path calls it.
- Added `rocket_landing_rear_wheels_v1` and `rocket_landing_roof_v1` and put
  both in the gold suite.
- Tried the creator-chosen 2.0 g wall adhesion, measured no change, and
  reverted it to the reference 1.5 g total.
- Queued build notes before saving the compiler input, requested and recorded
  the build, and read the postmortem.
- Deleted duplicate/dead behavior rather than adding a new force: no new
  adhesion, timers, or profile values were introduced.

## Decision record

- Problem: the car is held to walls and ceilings with **zero current wheel
  contacts**. Gen1122 run `20261208_164210`: 45 `vehicle.stick` rows, 40 with
  `wheel_contacts=0` (39 `wheel_grace`, 1 `wheel_wall_grace`), and only 4 of 51
  wall samples were `wall_grounded`. The creator reported being stuck to a wall
  the wheels were not touching, and a prior pinned run showed the car held
  ~0.5 m off the wall with `ray_hit=false`. The detailed spec still allowed a
  16-tick grace and a chassis fallback, which conflicted with the updated
  contract. Separately, the RL profile sets `exitPrompt:false` but the target
  was created enabled and only updated when the prompt was on, so the prompt
  stayed enabled (gen1122: 100 prompt rows, all `enabled=true`, 4 visible).
- Options considered:
  1. Keep a bounded fallback until real contact is proven. Rejected by the
     creator on 2026-12-08: it keeps the reported defect and hides missing
     contact.
  2. Strengthen the pull so the car stays on the wall. Rejected: it is the same
     defect with more force and contradicts `R-RL-WHEEL-ADHESION-01`.
  3. Delete all wall/ceiling adhesion. Rejected: it exceeds the request; real
     wheel-contact adhesion is still wanted and is the reference behavior.
  4. Make current wheel contact the sole adhesion source and delete the
     grace/chassis/climb-assist path. Chosen.
  5. Raise wall adhesion to 2.0-2.5 g (creator's first pick). Tried at 2.0 g;
     the car still separated because the wall is beyond the ray reach, so the
     extra contact-gated force never applied. Reverted to the reference 1.5 g.
  6. For the measured shell bow: fix the arena wall collision geometry, or add
     a bounded wall/ceiling-only contact envelope that still requires a real
     ray hit. Creator chose the bounded envelope; the geometry fix remains the
     physically clean follow-up.
- Chosen: strict wheel-contact adhesion; adhesion from the current contact
  normal only; a bounded wall/ceiling-only contact envelope for the measured
  shell bow; the prompt target follows the profile's `exitPrompt` every tick
  while F remains a separate input path.
- Why: it removes the force that made a missing contact feel normal, keeps the
  deletion reversible (the profile values remain), and turns the wall problem
  into honest, measurable evidence instead of a masked symptom.
- Falsifiable check: every `vehicle.stick` row must report `source=wheel` and
  `wheel_contacts >= 1`; zero-wheel-contact adhesion rows must not exist; a
  boosted wall climb must keep real wheel-grounded wall samples; the RL prompt
  must render hidden by default while `vehicle.seat.key` still records entry
  and exit.

## Evidence and limits

- Final published generation for this work: **1127** (attempt requested as
  `build-request-f9bb2af6762e`). The published DLL contains `va_pose`,
  `extended_reach` and `vehicle.pose.test` literals, so the vehicle changes are
  in the artifact even though `changed_sources` reports only
  `src/terminal/rpg-profile-commands.cpp` (the object cache had already
  compiled the vehicle files in the prior failed attempt; that is a
  build-evidence under-report, not a missing change).
- Runtime on generation 1127, visible `rl_arena`:
  - `rocket_wall_climb_speed_v1` run `20261209_011322`: **PASS**. With the
    bounded wall/ceiling contact envelope the boosted climb holds real
    wheel-grounded wall samples across the shell bow, and every adhesion row is
    real contact (`source=wheel`). This closes the wall acceptance that failed
    at 7/10 on gen1124.
  - `rocket_landing_rear_wheels_v1` run `20261209_011347`: FAIL only on
    `vehicle.landing` count 0; the car dropped, was airborne, then settled
    upright on wheels.
  - `rocket_landing_roof_v1` run `20261209_011358`: FAIL on `vehicle.landing`
    count 0 and no roof rest; the pose event fired but the car's up vector
    stayed world-up while airborne, so the client-local pose did not survive
    the server state (the roof test needs a server-authoritative pose).
- Landing-event bug: the landing block sits inside the 30-tick telemetry gate,
  so `groundedRunTicks` advances once per sample and a quick settle misses the
  event. That is the cause of the two landing failures and of the intermittent
  `rocket_landing_flat_v1` INCONCLUSIVE seen on gen1122/1123/1124 before this
  change. Filed as `issue-8dae6f73881c`; no fix applied yet.
- Build repairs made to restore the shared build:
  - regenerated the committed-stale `config/hot-reload/packet-ledger.json`
    (94 `*_line` fields, +18 drift) so the codegen gate passes
    (`ok packets=86`); recorded in `issue-209f91471708`.
  - moved `publishProfileSnapshot` out of the anonymous namespace in
    `src/terminal/rpg-profile-commands.cpp` (minimum self-repair after
    `efe18126` duplicated the declaration); signalled the owner and queued a
    repair note (`6a5f5691cce9`).
- Limits: rear-wheel-first and roof-contact runtime proof are still open
  because of the landing-event bug and the non-authoritative pose command. The
  proper `rl_arena` wall shell geometry is still the clean follow-up (the
  envelope is the accepted bounded workaround). Boost effect alpha 0.25 needs
  the creator's visible review. No human feel acceptance is claimed.

- Source: `src/vehicles/vehicle-system.cpp`, the two specs, and the three
  scenarios. `src/vehicles/*` was clean vs HEAD before the edit; no header was
  changed.
- Build: request `build-request-5627dc74ff7d`, attempt
  `game-dll-20261208T170307832871Z-707c34`, published generation 1124,
  success, 115.9 s total, `vehicle-system.cpp` 96.0 s, no compile/link error,
  `changed_sources` exactly `src/vehicles/vehicle-system.cpp`. Postmortem
  `.dev/build-timings/game-dll-20261208T170307832871Z-707c34.json`.
- Builds after the shipping generation 1124:
  - `build-request-3f27c7d4d284` (wall envelope + `va_pose`) failed pre-compile
    at `manifest_snapshot`: `RuntimeError: source tree changed repeatedly while
    building the manifest`, because `src/network/server-players.cpp` was saved
    by another agent at 17:37:43Z mid-walk. No compile ran; notes were
    consumed. Filed as a new build-friction issue.
  - `build-request-07a5486cb4df` failed at
    `codegen:packet_registry_codegen.py` because another agent's packet schema
    left `src/host/generated/packet-registry-v1.h` and
    `config/hot-reload/packet-ledger.json` stale. That was regenerated by its
    owner at 17:48Z and `packet_registry_codegen.py --check` reports
    `ok packets=86`.
  - `build-request-eef4b8b31996` and later retries eventually published
    generation 1127 after regenerating the stale committed packet ledger and
    repairing the ambiguous `publishProfileSnapshot` in the RPG commands file;
    see the gen1127 evidence above.
- Build-note chronology, first batch: the first two notes (`eb6a90dc0317`,
  `e5415409575f`) were queued before the source save but were consumed by peer
  attempt `game-dll-20261208T164554824346Z-4f41a6`, which did not compile the
  file (source saved 16:47:27Z, after its snapshot). They were re-queued
  (`dda8b462686f`, `151119670f59`) for the build that shipped gen1124, and the
  occurrence is recorded in `issue-531c4ea6bf3b`.
- Build-note chronology, second batch: the notes were queued after the
  compiler inputs were saved (gate miss, recorded in `issue-531c4ea6bf3b`);
  the failed attempts consumed them and they were re-queued each time
  (`0190c8672287`/`dd5b9229f202`, then `1cd53c5dbbc8`/`0e68e35ee553`).
- Runtime, generation 1124, visible `rl_arena`:
  - `rocket_wall_ceiling_v1` run `20261208_170554`: **PASS**, 12/12. Real
    contact on every adhesion row; the car climbed to the ceiling.
  - `rocket_seat_policy_v1` run `20261208_171247`: **PASS**, 7/7. Policy
    `exit_prompt=0`, `manual_seat_enter=1`, `blocked=0`; a real seat entry
    after exit; zero `vehicle.prompt.state` rows with `enabled=true` or
    `visible=true`; client `vehicle.seat.key` records `enter_begin` and
    `enter_requested`. The prompt is hidden and F still enters/exits.
  - `rocket_wall_climb_speed_v1` run `20261208_170627`: **FAIL** on one
    assertion, 7 `wall_grounded` samples vs the required 10. All 6
    `vehicle.stick` rows have real contact (`source=wheel`, 1-4 contacts). The
    car climbs with 4 grounded wheels at 14.1-14.8 m/s, separates for about
    0.5 s at 15.1-17.2 m/s while parallel to the wall (up_z ~0.0, angular speed
    0, no chassis contact), regains one wheel at 17.5 m/s and reaches the
    ceiling with 4 grounded wheels.
- Root cause of that separation, measured from the collision shell: the
  `rl_arena.glb` wall bows away from the car between z~6 and z~15. Exact wheel
  rays cast from the logged hubs find the surface at 0.337 m (z=4.5), 0.501 m
  (z=8.0), 0.579 m (z=11.6), 0.526 m (z=15.4) and 0.347 m (z=18.8) along the
  same y. The reference wheel ray length is 0.4625 m, so the car is physically
  parallel to a surface that is out of reach by up to ~0.24 m until the top
  curve returns. This is a collision-shell geometry gap, not a force or
  broadphase defect.
- A wall-adhesion increase to 2.0 g (`stickyWallGravityScale` 1.0 -> 1.5 in
  both RL profiles, run `20261208_172035`) did not help because adhesion
  requires contact; the config change was reverted to the reference 1.5 g total.
- Limits (superseded by the gen1127 result above): the gen1124 wall-climb
  shortfall was 7/10 grounded wall samples because the arena shell bows out of
  the reference reach; the bounded envelope fixed it on gen1127. Rear-wheel and
  roof proofs remain open for the reasons in the current Limits bullet above.

## Files and records

- `src/vehicles/vehicle-system.cpp`
- `src/vehicles/vehicle-commands.cpp`
- `docs/specs/vehicles/rl-freeplay-1to1.md`
- `devscripts/scenarios/rocket_wall_climb_speed_v1.json`
- `devscripts/scenarios/rocket_wall_ceiling_v1.json`
- `devscripts/scenarios/rocket_seat_policy_v1.json`
- `devscripts/scenarios/rocket_landing_rear_wheels_v1.json`
- `devscripts/scenarios/rocket_landing_roof_v1.json`
- `devscripts/scenarios/suites/rl_gold_baseline_v1.json`
- `docs/issues/capability/20261207-rocket-league-end-to-end-implementation-backlog-issue-76c1a6c2ff82.md`
- `docs/issues/bug/**` for `issue-3a955ae11568`
- `docs/issues/improvement/20261208-investigate-repeated-spoken-requirements-missing-issue-fdaeea93b8bb.md`
- Build note attribution occurrence in `issue-531c4ea6bf3b`
