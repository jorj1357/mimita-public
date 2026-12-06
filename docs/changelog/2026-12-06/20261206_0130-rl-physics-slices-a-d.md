# RL physics slices A-D — ball contact request, wheel envelope, corner evidence, journal status

**Date:** 2026-12-06
**Issue:** `issue-9a83c12db29a`
**Spec:** `docs/specs/vehicles/rl-freeplay-1to1.md`
**Build request:** `build-request-2220792aaa31` (retry after a superseded
`build-request-aa274312c475`)
**Status:** implemented; generation 1059 published; core contact/visual proof
complete, creator feel still pending.

## Files changed

| Path | Change |
|---|---|
| `src/physics/physical-entity.cpp` | Car-ball contact request hook; `vehicle.contact.manifold`; removed `wheel_floor_support_yield` |
| `src/physics/physical-entity.h` | Contact request callback and internal-edge normal declaration |
| `src/vehicles/vehicle-system.cpp` | Three-ray wheel envelope, profile scales, 2-wheel wall/ceiling support; contact request sender |
| `src/vehicles/vehicle-types.h` | Three-ray wheel sample fields and contact envelope |
| `src/vehicles/vehicle-profile.h` | `wheelContact` profile scales |
| `src/vehicles/vehicle-profile.cpp` | Parse `wheelContact` |
| `src/vehicles/vehicle-render.cpp` | Draw three rays, scaled wheel envelope, exact collision AABB |
| `src/network/server-packet-chat.cpp` | `va_ball_contact` request apply/ack and dedupe |
| `src/gamemode/arena-ball.cpp` | Existing pass plan/roll evidence used by the slices |
| `src/gamemode/arena-ball.h` | Existing pass plan owner |
| `config/vehicle-profiles/rl_soccar_freeplay.json` | `wheelContact` defaults 1.0 |
| `config/vehicle-profiles/rl_soccar.json` | `wheelContact` defaults 1.0 |
| `devscripts/journal-status.py` | Read-only journal size/rotation/retention/top-event report |

# Decision record

**Problem and observed evidence:** Live run `20261206_002739` (gen 1053,
22 min) had 68 client `arena.ball.contact` rows but only 13 server rows; all 87
`arena.ball.soft_correct` rows exceeded 0.25 m, median 4.52 m, max 15.88 m. The
beach-ball feel is the server missing hits and pulling the predicted ball back.
The same run had 14 `vehicle.landing.edge` events, 9 partial-wheel landings, and
102 `wheel_floor_support_yield` events while the creator still saw corner/roof
settles. The run directory was 846 MB in 22 min; 523 MB was one trace event,
`vehicle.physics.tick`.

**Options considered:**
- Ball — client contact request + server apply was chosen; client-authoritative
  ball rejected because multiplayer-authority would break; server-only ball
  rejected because localhost-latency would return.
- Wheel — three lateral rays + profile scales was chosen; changing the
  RocketSim radius/rest rejected because reference-numbers would change; a
  sphere proxy rejected because the reference collider is a ray.
- Corner — add manifold evidence and remove `wheel_floor_support_yield` together
  was chosen; immediate removal rejected because regression would be
  unexplained; keeping the yield rejected because the creator still sees the
  settle.
- Journal — add a read-only status tool and leave trace on was chosen; turning
  trace off rejected because creator-choice keeps the detail; lowering the cap
  rejected because evidence-loss would rise.

**Chosen option:** Implement the client contact request with server validation,
apply, dedupe, and ack; three lateral wheel rays with `widthScale`,
`radiusScale`, `reachScale`; two-wheel wall/ceiling support; manifold evidence
and removal of the yield; exact collision AABB overlay; journal status tool.

**Why this option:** Each choice uses the existing owner and reference numbers,
keeps server authority, and makes the visual collider match the drawn wheel.
It also gives measurable events for the next run instead of another guessed
special case.

**Falsifiable check:** A pinned single-client `rl_arena` run shows comparable
client/server `arena.ball.contact` counts and no `arena.ball.soft_correct`
above 0.25 m outside a reset; 2-3 wheel wall/ceiling landings count; the local
`vehicle.wheel.visual` clearance is within 2 cm; a car dropped on a corner tips
under COM with `vehicle.rest.edge` zero; the overlay matches the collision AABB;
`journal-status.py` reports the run bytes and top events without changing the
journal.

## Evidence

- Baseline live run: `logs/2026-12-06/20261206_002739`.
- First request `build-request-aa274312c475` was approved but superseded as
  stale before an `agent-build` trigger. A later whole-tree build published
  generation 1057, but its linked `vehicle-render` object was stale (no
  `contact_ray_count`) and the `va_ball_contact` command was rejected as
  malformed because the format string emitted 19 floats instead of 21.
- A minimal disjoint compile fix from another owner renamed the legacy `near`
  macro to `nearBall` in `server-packet-chat.cpp`; this session adopted the
  current content and did not revert it.
- Coherent rebuild `build-request-2220792aaa31` published **generation 1058**
  (attempt `game-dll-20261206T014906058193Z-2aafa7`, 52.7 s, DLL sha
  `0e9a27da…03aea`); `changed_sources` contains `vehicle-system.cpp` and
  `vehicle-render.cpp`.
- Pinned test run `20261206_015207` (gen 1058) shows the three-ray overlay is
  live (`contact_ray_count=3`, all three hits) and the client contact row has a
  real car velocity. The first contact request was rejected as `stale_request`
  because the client/server simulation tick origins differ by ~467 ticks at the
  same wall time; validation now uses ball position, speed, and same-contact
  tick, and logs `tick_delta`.
- The first gen-1058 test client crashed once at `mimita.exe+0xf5d24` after
  ~18 s (crash report `crash-2026-12-05_20-51-23-3284.txt`); a second run on
  the same generation was stable for 20 s idle and while driving/hitting the
  ball. Treat the crash as a possible transient/hot-module issue until it
  repeats; it is not claimed fixed.
- Pinned run `20261206_020127` on **generation 1059** proves the core:
  - server `arena.ball.contact` `source=client_request`, `reason=applied`,
    `tick_delta=300`, ball position error 0.17 m, and
    `arena.ball.contact.ack reason=applied`;
  - client and server contact rows have real car velocities and nearly the same
    ball velocity after;
  - `vehicle.wheel.visual` `contact_ray_count=3`, all three sample hits,
    `visual_clearance_m=0.000128` m;
  - `vehicle.contact.manifold` proven on gen 1058 run `20261206_014715`;
  - no `vehicle.special_case` rows; the wheel-floor yield is gone.
  - Proof ledger: `rl-client-contact-request`, `rl-wheel-three-ray`,
    `rl-contact-manifold`, and `rl-flip-use` are `runtime_proven`.
- The test also showed the separate pass path can still create large soft
  corrections after a deliberate `va_ball_pass` (14 rows, median 2.4 m); this
  is the pass prediction/smoothing follow-up, not the normal car-ball contact
  path. It is not claimed fixed here.

## Remaining

- Creator visible drive for wall/roof feel, corner fall, hitbox overlay, and
  ball mass feel after the contact sync.
- Compare client/server contact counts and soft-correction errors in the
  creator run.
- Journal volume stays high by creator choice; status evidence only.
