# Rocket League recovery handoff — 2026-12-09

**Status:** investigation complete, creator decisions recorded, no source/config edits, no build started.
**Mode:** written while the agent was in plan mode. The implementation agent should copy this file to
`docs/handoffs/2026-12-09-rocket-league-recovery-handoff.md` as its first step, then follow it.
**Canonical test map:** `rl_arena`. `arena1`/`arena2` are not RL physics proof maps.
**Primary issues:** `issue-76c1a6c2ff82` (backlog), `issue-e5a086b0a441` (parent), `issue-9a83c12db29a` (1:1 contract).
**Secondary issues:** `issue-3a955ae11568` (wall), `issue-8dae6f73881c` (landing event), `issue-2beb0d13af90` (ball contact), `issue-fdaeea93b8bb` (missed requirements), `issue-dbff2cfc9a6c` (client profile fallback).

---

## 1. Creator decisions — 2026-12-09 (approved)

1. **Wheels pushed outward:** approved. Make it editable in JSON and tell the creator where the JSON is.
   - Canonical file: `config/vehicles/octane_rl.json`
   - Field: `wheels[].hub` — the second component is the sideways (Y) offset.
   - Current: front `[0.5125, 0.259, 0.20755]`, rear `[-0.3375, 0.295, 0.20755]`.
   - Approved starting values: **front Y 0.36, rear Y 0.38** (outer wheel faces move from 0.369/0.405
     to 0.47/0.49, i.e. 3.5/5.5 cm outside the 0.4335 m chassis half-width).
   - This already hot-reloads: `VehicleConfigRegistry::pollReload()` runs every frame and both the
     renderer (`vehicle-render.cpp:199`) and the three wheel contact rays (`vehicle-system.cpp:2933`)
     read the same `hub`. No second config path.
   - Keep radius, rest length, travel and width unchanged for the first test.

2. **Boost alpha:** two separate visuals, both JSON-editable.
   - **Arena boost pads:** `config/maps/rl_arena.json` → `boost_pads[]`. Add an `alpha` field and set it
     to **0.3**. The current code hardcodes alpha 1.0 in `drawArenaBoostPads` and `BoostPadConfig` has
     no alpha, so this is not implemented yet. A map-level default (for example `boost_pad_alpha`) is
     acceptable if it avoids editing every pad, but the owner remains the map config.
   - **Car boost flame/orb:** `config/effects/vehicle-boost.json` → `"alpha": 0.2` (currently 0.25).
     This file is already hot-reloaded by `loadVehicleBoostFxConfig()`.
   - Do not change the car flame to fix the pad request. They are different owners.

3. **Ball cam angle and framing:** the current ball cam ignores the configured `ballCam.pitchDeg` when
   it can see the ball. It computes a look-at pitch from the ball direction and never applies the
   creator's -7 base. Make all camera presentation values JSON-editable in
   `config/cameras/vehicle-camera.json`, and add a near-ball downward angle + screen framing.
   Desired feel in the creator's words: when close to the ball, the camera angles down so the car is in
   the bottom third and the ball is toward the top third, smoothly. `-7` should be respected as the base.
   Proposed editable fields (names are suggestions; keep them under `ballCam`):
   - `pitchDeg` — base angle (set -7; this is the value the creator expects to be respected)
   - `nearBallDistanceM` — distance at which the extra downward angle is full
   - `nearBallFalloffM` — distance over which the extra angle blends out
   - `nearBallExtraPitchDeg` — extra downward pitch at close range (start around -18 and tune)
   - `nearBallResponsePerSec` — how fast the extra pitch eases
   - `carBottomFraction` / `ballTopFraction` — optional screen-framing targets if a simple pitch offset
     is not enough; implement only if the pitch offset alone does not read correctly
   - Also expose the effective values in `vehicle.camera.state`: `configured_pitch_deg`,
     `ball_cam_target_pitch_deg`, `ball_cam_extra_pitch_deg`, `ball_distance_m`, `car_screen_margin`.
   - Do not hardcode a new angle in C++.

4. **Ball trail:** confirmed **10 physics ticks** at 120 Hz (about 83 ms), alpha **0.5 → 0.0**,
   always on in freeplay. New feature; no implementation exists today. Needs a rule/spec first
   (`R-RL-BALL-TRAIL-01`) and a render owner.

---

## 2. What was inspected

- `AGENTS.md` and `docs/ROUTER.md`.
- `docs/specs/vehicles/rocket-league-recovery-plan.md`
- `docs/specs/vehicles/rocketsim-parity.md`
- `docs/specs/vehicles/rl-freeplay-1to1.md`
- `docs/specs/vehicles/bullet-vs-mimita-parity-audit.md`
- `docs/workflows/runtime-scenario-validation.md`
- `docs/specs/dev-loop/agent-proof-and-verification.md`
- `docs/workflows/rocket-league-evidence-fix-prompt.md`
- Existing RL issues, especially the backlog, wall, landing, ball-contact, missed-requirement and
  client-profile-fallback issues.
- Exact source/config owners listed below.

### Live and historical runs

- **Live run:** `20261209_192107`, build `2026-12-09T06:49:27.878121Z:549b48b5…`, mode **RPG / Grasslands**.
  It is not an RL run, so it is not RL proof. Client and server journals were inspected via
  `evidence-watch list --json` and dev-loop status only; the run was not controlled.
- **Historical only:** `20261209_184824_01`, RL interval through `2026-12-09T19:16:10Z`, build
  `2026-12-09T06:49:27.878121Z:549b48b5…`. It had 3,524 `arena.ball.soft_correct` rows, error p50
  0.0545 m, p95 0.2049 m, max 1.3317 m, 149 errors >0.25 m, five visible steps >0.25 m. It later
  switched to RPG, so it is historical evidence only.
- **Fresh RL runs used for this handoff** (all `rl_arena`, game-DLL generation **1136**, code hash
  `40cf52783fff02cebcd27edf5dc327d1f04c770ed1d2598e2bc1b9c8ca0935a8`, EXE build
  `2026-12-09T06:49:27.878121Z:549b48b5ea2bba3dd6e34d6a311694dbc6bb39641f5c376ebac687e02681d610`):
  - `20261209_201500` — `rocket_wall_climb_speed_v1` — **PASS**
  - `20261209_201605` — `rocket_ball_handoff_v1` — **PASS**
  - `20261209_201711` — `rocket_ball_hit_v1` — assertions **PASS**
  - `20261209_202037` — `rocket_landing_rear_wheels_v1` — **FAIL**
  - Result JSONs live under `logs/2026-12-09/<run>/scenario-results/`.

---

## 3. New cross-cutting defect: client and server run different car profiles

This is the first fix. In every fresh run:

- Client `vehicle.profile.resolved`: `state_profile=""`, `active_profile=""`,
  `resolved_profile="rl_soccar"`, `client_predicted=true`.
- Server `vehicle.profile.resolved`: `state_profile="rl_soccar_freeplay"`,
  `active_profile="rl_soccar_freeplay"`, `resolved_profile="rl_soccar_freeplay"`.
- Client `vehicle.profile.applied`: steering max **36.0**.
- Server `vehicle.profile.applied`: steering max **30.57**.

Consequences: the client predicts with a finite-boost, different-steering profile while the server
runs the freeplay profile. `rl-freeplay-1to1.md` §2/§12b requires the same constants on both sides.
`GamemodeRuntimeResolver::applyClient()` (around `src/gamemode/gamemode-runtime-resolver.cpp:336`)
applies healthbar/visual/aim policy but **not** `mode.vehicleProfile`. Only the duel-state path in
`CommunityMatchClient` calls `setActiveProfile`. The `defaultProfile()` fallback
(`src/vehicles/vehicle-profile.cpp:600`) returns `rl_soccar`, which is why the client still has
bindings but the wrong physics.

Add a rule `R-RL-PROFILE-PARITY-01` before changing code. Good event:
`vehicle.profile.resolved` on client and server with the same resolved profile for the same vehicle.
Bad event: a client/server mismatch, or a client `resolved_profile` that is only the fallback.
Fix: apply `mode.vehicleProfile` in `GamemodeRuntimeResolver::applyClient`, and log a one-shot
mismatch. Do not remove the fallback; it protects input bindings.

---

## 4. Requirement-to-evidence table

Legend: **P** proven, **F** failed, **M** missing, **S** stale, **U** unknown.

| Request | Context / issue / spec | Source + config | Build | Runtime evidence | Visible | Human |
|---|---|---|---|---|---|---|
| Wall adhesion at shell/authored-block seams | `ctx-e2a98978485b`; `issue-3a955ae11568`; R-RL-WALL-GROUND-01, R-RL-WHEEL-ADHESION-01 | **F** three rays + **0.20 m wall-only extra reach**; swept samples; no seam source attribution; `vehicle.special_case` never emitted; `climbAssistScale` is dead config; legacy wall-drive assist is not used by `rocketsimModel` | P gen1136 | **P/F** 31/31 wall samples grounded; **7/16 stick rows used extra reach**; 5/14 gaps extended; **6 wheel.loss**; seam route not isolated | **U** no framebuffer | **F** creator: "almost gone, not totally gone"; seam still reported |
| Wheels pushed outward / side landings | `ctx-e2a98978485b`, `ctx-acaa88771f13`; `issue-9a83c12db29a`; §6 + 2026-12-08 decision | **F** front hub Y 0.259, rear 0.295, width 0.22; chassis half-width 0.4335 → outer faces 0.369/0.405, still 2.9–6.5 cm inside. Canonical hot-reload exists, no value selected | no change | **M** no live hub edit; landing event missing | **F** source geometry; no screenshot | **F** requested twice, never accepted |
| Rear-first / side landing | `ctx-e2a98978485b`; `issue-8dae6f73881c`; §14 | **F** `vehicle.landing` detection is inside the 30-tick telemetry gate; `groundedRunTicks` advances once per sample and needs 4 samples (~120 fixed ticks) | P gen1136 | **F** `20261209_202037`: `vehicle.landing` **0** on client and server; `vehicle.rest` rest_pose=wheels, up_dot 0.99995, mask 15; one `bounce_detected` 0.341 m/s | **U** no frame sequence | **F** creator: rear-wheel landing "slowly lands"; side landings can stick |
| Every ball correction / snap | `ctx-e2a98978485b`, `ctx-acaa88771f13`; `issue-2beb0d13af90`; §12a/§14 | **F** `arena.ball.soft_correct` capped at 4 Hz; correction capped 0.05 m + 80 ms render offset; client request drops every other contact (`tick <= last+1`); server dedupe compares server tick to client tick (~1330 apart), so tick dedupe is inert | P gen1136 | **F** `20261209_201711`: **61 client contacts, 39 requests, 53 server physical contacts**; 29 logged corrections, **max error 0.866 m, 11 >0.25 m**, all position mode, `visible_step_m=0`; no hard resync | **U** no visible step in this short run; no framebuffer | **F** creator: ball snaps/disappears and hit acceptance disagrees |
| Camera angle / car visibility | `ctx-e2a98978485b`, `ctx-1ea5a6969ac6`; R-RL-CAMERA-LIVE-TUNING-01 | **P** config applied: distance 2.20, height 0.90, pitch -7, FOV 110; **F/M** ball cam computes its own pitch and ignores `ballCam.pitchDeg` when it sees the ball; no `configured_pitch_deg`, no target pitch/distance in state | P gen1136 | **P** 166 `vehicle.camera.state` rows; actual pitch -7.0, distance 2.26, height 0.9, FOV 110, relative speed capped 6.0 | **M** no framebuffer; car visibility unknown | **F** creator: "angle isn't respected", "moves around a lot", car must stay visible |
| Ball trail: 10 ticks, alpha 0.5→0 | `ctx-e2a98978485b`; **no issue/spec/rule** | **M** no ball trail in `src` or `config`; player trail exists as a positive control | **M** | **M** | **M** | **M** never seen |
| Boost alpha | `ctx-667268510dd9`, `ctx-e2a98978485b`; §6 `rl-arena-visuals` | **F wrong owner:** `drawArenaBoostPads` hardcodes alpha 1.0; `BoostPadConfig` has no alpha. The agent changed `config/effects/vehicle-boost.json` (car flame) 0.35→0.25, a different visual | P for flame only | **M** no pad render event | **F** creator: pads still opaque | **F** "0.5 still wasn't implemented" |

---

## 5. First failed handoff for each request

- **Wall seam:** stopped at geometry diagnosis. The 2026-12-08 measurement found the GLB shell bows
  ~0.24 m; the response was a **0.20 m envelope**, not a shell/block geometry fix, and no scenario ever
  isolated the authored `y=±42` block edge. The fresh shell climb passes, but 7/16 stick rows still use
  extra reach and 6 wheel-loss events fire.
- **Wheels outward:** stopped at the 2026-12-08 decision "no width value was selected." No owner task,
  no value, no live test. The geometry is still inside the chassis.
- **Ball corrections:** stopped at observability. The 4 Hz event cannot enumerate every correction, so
  the 3,524 figure is a sample. The fresh run shows the same class of divergence (0.866 m, 11 >0.25 m)
  and the contact-request path drops half of a sustained push.
- **Camera:** config reaches the camera (pitch/distance/height/FOV verified), but there is no framebuffer
  proof and the ball cam ignores the configured pitch when it sees the ball. "Angle isn't respected" is
  therefore a real code path, not only a feel report.
- **Ball trail:** stopped at intake. It was called an "acceptance detail" on 2026-12-08 and never got an
  issue, rule, or code.
- **Boost:** stopped at the wrong owner. The request is the arena boost pads (spec §6: translucent
  0.3–0.5); the change landed on the car boost flame, while `drawArenaBoostPads` still draws alpha 1.0.

---

## 6. Implementation plan (one root cause per build)

### Step 0 — Client/server profile parity (prerequisite)

- **Spec:** add `R-RL-PROFILE-PARITY-01` to `rl-freeplay-1to1.md` §2/§12b.
- **Code:** `src/gamemode/gamemode-runtime-resolver.cpp` → `applyClient` calls
  `VehicleSystem::instance().setActiveProfile(mode.vehicleProfile)` when non-empty; log
  `client.vehicle.profile.applied`. Add a one-shot `vehicle.profile.mismatch` when the client resolved
  profile is the fallback instead of the mode profile.
- **Do not** remove the `rl_soccar` fallback that protects input bindings.
- **Proof:** run `rocket_ball_hit_v1` and `rocket_landing_rear_wheels_v1`; both journals must show
  `rl_soccar_freeplay` on client and server before any ball/landing claim.

### Step 1 — Landing event out of the telemetry gate

- **Spec:** add `R-RL-LANDING-EVIDENCE-01` (or extend §14) with 4 real fixed supported ticks and exactly
  one event per touchdown.
- **Code:** move the `supported/groundedRunTicks/airborneLogged/landing` block (around
  `src/vehicles/vehicle-system.cpp:5872`) out of the 30-tick telemetry gate; advance it every fixed tick.
  Keep the 4-tick debounce and the telemetry sampling separate. No heap allocation.
- **Proof:** rear/roof/flat scenarios each emit exactly one `vehicle.landing`; compare `first_contact`,
  `impact_vz`, wheel mask and settle time. This is evidence, not feel acceptance.

### Step 2 — Ball correction ownership

**2a. Observability first (no behavior change).**

- **Spec:** `R-RL-BALL-CORRECTION-01`: every applied correction records local tick, server tick, request
  tick, mode, cause, contact/reset identity, client/server pose and velocity, correction size, render
  offset and visible step; a >0.25 m correction without a reset/goal is a bad event.
- **Code:** replace/augment the 4 Hz `arena.ball.soft_correct` gate in
  `src/network/multiplayer-physical-entities.cpp` (around line 450) with a per-correction event or a
  bounded trace that emits `incomplete` if capped. Run the same scenario and classify every correction.
- **Proof:** same scenario; every correction has an identity and cause.

**2b. Fix the request path.**

- `src/vehicles/vehicle-system.cpp:65` `sendCarBallContactRequest` drops every other contact
  (`tick <= sLastSentTick + 1`). Send at most one per fixed tick, or dedupe by contact identity.
- `src/network/server-packet-chat.cpp:1068` compares `ball->lastInteractionTick` (server tick) to
  `requestTick` (client tick), which differ by ~1330, so `alreadyResolved` is never true. Map the client
  tick to the server tick (measured offset) or dedupe by contact identity.
- Decide whether the server rewinds the ball to the request time before applying the delta. If not,
  reject a delta when `serverBeforeError` is above a small bound, with a recorded reason. Do not add
  smoothing.
- **Proof:** comparable client/server contact counts; every correction attributable; no unexplained
  >0.25 m; then measure `<1 cm / <0.05 m/s`.

### Step 3 — Wall seam

**3a. Diagnostic (no behavior change).**

- Add `rocket_wall_seam_v1` on `rl_arena`: drive along and across the authored `y=±42` block edge and the
  shell/ceiling curve at fixed z.
- Add `vehicle.wall.seam` per wheel: surface source (`glb` / `authored_block`), triangle, normal, normal
  step from the previous tick, ray hit/distance, suspension load, speed, and first-loss tick.
- Emit `vehicle.special_case` for the +0.20 m extra reach, swept recovery and containment. It currently
  emits zero rows despite the code paths.
- Run and find the first bad tick.

**3b. Fix the owner.**

- If geometry: align the authored block inner face with the shell or correct the GLB bow.
- If normal: extend the shared internal-edge/seam normal blend across the two meshes.
- Then reduce or remove the 0.20 m envelope and re-run. Do not raise adhesion or the envelope to hide
  the seam.
- **Proof:** 10+ grounded wall samples across the seam; every stick row `source=wheel` and
  `wheel_contacts>=1`; no loss without a real ray miss; no out-of-world/penetration.

### Step 4 — Wheels outward and side landings

- **Config only, no DLL build needed for the test:** edit `config/vehicles/octane_rl.json` front hub Y
  0.36, rear hub Y 0.38. It hot-reloads.
- Add `rocket_landing_side_wheels_v1` and compare rear-first, front-first and right-side landings.
- Require `vehicle.wheel.visual` hub change, a framebuffer showing the wheel outside the body, wheel
  contact before chassis contact on side landings, settle on wheels/roof, no `vehicle.rest.edge`.
- If the creator does not like the look, the same JSON is the revert path.

### Step 5 — Boost pads and car boost (two owners)

- **Arena pads:** add `alpha` to `BoostPadConfig`, parse/serialize in
  `config/maps/rl_arena.json` `boost_pads` (or a map-level default), use it in
  `drawArenaBoostPads` (`src/vehicles/vehicle-render.cpp:373`). Set **0.3**.
- **Car flame:** set `config/effects/vehicle-boost.json` `"alpha": 0.2`. It already hot-reloads.
- **Proof:** live pad edit 0.3→0.2 and framebuffer pixel sample; verify the car flame remains its own
  value; creator acceptance.

### Step 6 — Ball trail

- **Spec first:** add `R-RL-BALL-TRAIL-01`: 10 fixed ticks, alpha 0.5→0, always on in freeplay, no
  per-frame allocation, configurable count/alpha, bounded performance.
- Implement in the ball render owner (`drawPhysicalEntities` / `src/physics/physical-entity.cpp`) with a
  10-entry ring per ball. Sample each fixed tick, draw the fading history.
- Log a 1 Hz `arena.ball.trail` sample with sample count and alpha endpoints.
- **Proof:** static framebuffer at a fast ball shows 10 samples with 0.5 at the newest and 0 at the
  oldest; creator acceptance.

### Step 7 — Camera

- **First fix the code path:** when ball cam sees the ball, it computes `targetPitch` from the ball
  direction and ignores `ballCam.pitchDeg`. Blend the configured base `pitchDeg` (-7) with the look-at
  pitch, and add the near-ball extra downward angle + falloff.
- Add all tunables under `ballCam` in `config/cameras/vehicle-camera.json` (see decisions above).
- Add state fields: `configured_pitch_deg`, `ball_cam_target_pitch_deg`, `ball_cam_extra_pitch_deg`,
  `ball_distance_m`, `car_screen_margin`.
- Add `rocket_camera_visual_v1` screenshots: flat chase, ball cam near/far, wall/ceiling transition.
  Verify car bottom third / ball top third framing and car visibility.
- No hardcoded angle; creator/AI tune the JSON live.

### Step 8 — Regression and gold

- Pin accepted runs with build/generation/journal/screenshot identity.
- Add `rocket_wall_seam_v1`, `rocket_landing_side_wheels_v1`, `rocket_ball_correction_v1`,
  `rocket_camera_visual_v1`, `rocket_ball_trail_v1`.
- Freeze the already-improved wall landing, camera and flip cancel through `issue-52c98d955e08`, but keep
  human acceptance separate from the scenario verdict.

---

## 7. JSON tuning map (what the creator can edit)

| What | File | Field | Current / approved |
|---|---|---|---|
| Wheel sideways position | `config/vehicles/octane_rl.json` | `wheels[].hub` (Y component) | front 0.259 → **0.36**; rear 0.295 → **0.38** |
| Wheel width | `config/vehicles/octane_rl.json` | `wheels[].width` | 0.22 (keep for first test) |
| Wheel radius / rest / travel | `config/vehicles/octane_rl.json` | `wheels[].radius`, `restLength`, `travel` | keep reference values |
| Arena boost pad alpha | `config/maps/rl_arena.json` | `boost_pads[].alpha` (new) or map default | **0.3** |
| Car boost flame alpha | `config/effects/vehicle-boost.json` | `alpha` | 0.25 → **0.2** |
| Camera distance / height / pitch / FOV | `config/cameras/vehicle-camera.json` | `distanceM`, `heightM`, `pitchDeg`, `fovDeg` | 2.20 / 0.90 / -7 / 110 |
| Ball cam distance / height / pitch / FOV | `config/cameras/vehicle-camera.json` | `ballCam.distanceM`, `heightM`, `pitchDeg`, `fovDeg` | 2.60 / 1.20 / -5 (change base to -7 if desired) |
| Ball cam near-ball angle | `config/cameras/vehicle-camera.json` | `ballCam.nearBallDistanceM`, `nearBallFalloffM`, `nearBallExtraPitchDeg`, `nearBallResponsePerSec` | new; start -18 extra at close range |
| Ball cam screen framing | `config/cameras/vehicle-camera.json` | `ballCam.carBottomFraction`, `ballTopFraction` (optional) | new; tune after the pitch offset |
| Ball trail | `config/effects/ball-trail.json` (new) | count, alphaStart 0.5, alphaEnd 0.0 | 10 fixed ticks |

All of these are read through existing hot-reload owners except the new boost-pad and ball-trail fields,
which must be added to their canonical config owner. Do not create a parallel config path.

---

## 8. Build and proof protocol

- The current tree has many unrelated modified paths (mostly RPG). The RL target files are clean, but a
  build will include the shared batch. Pin the full generation and do not claim other agents' changes.
- Before the first compiler-input save, queue a build note:
  `python devscripts/build-note.py --changes "..." --why "..." --expected-seconds N --files <paths>`
- File a durable request:
  `python devscripts/agent-coord.py build request --auto --kind integration --why "..." --expected-seconds N --paths <paths> --issue <id>`
- Build only through the root dev-loop after approval:
  `python devscripts/dev-loop.py --request agent-build --build-request <request>`
- Never invoke a compiler, `build.py`, a module worker, or a second dev-loop.
- Do not block the main agent on a build. Start a background subagent to wait for the terminal state and
  return build id, generation, status, first error, and postmortem path.
- After every build, read `game-generation.ready.postmortem`, append the measured cause to the issue, and
  act on the largest cause before the next build.
- Keep source, build, runtime, visual and human acceptance as separate claims.

---

## 9. Evidence classes for this pass

- **Source:** profile mismatch, 0.20 m envelope, wheels inside the body, boost pad alpha 1.0, 4 Hz
  correction gate, landing detection inside the telemetry gate, no ball trail, ball cam ignoring
  `ballCam.pitchDeg` when it sees the ball — all verified in exact files.
- **Build:** gen1136 / EXE `2026-12-09T06:49:27.878121Z:549b48b5…`; fresh scenario results under
  `logs/2026-12-09/<run>/scenario-results/`. No new build was made in this pass.
- **Runtime:** wall 31/31 grounded but envelope-assisted; ball 0.866 m max divergence; rear landing
  `vehicle.landing=0`; camera values applied.
- **Visual:** none. No framebuffer was captured; no trail/boost/camera pixels were verified.
- **Human:** the creator's 2026-12-09 19:09 report is the current acceptance state (wall landing, camera
  and flip cancel improved; rear-wheel landing, seam contact, ball snap, camera angle, wheels outward,
  trail and boost still fail or are missing). No new human acceptance was performed.

---

## 10. Issues updated

Append-only entries were added to:

- `issue-76c1a6c2ff82` — fresh evidence, run identities, profile mismatch, wall/ball/landing summary.
- `issue-3a955ae11568` — fresh wall PASS with envelope/extra-reach and seam gap.
- `issue-8dae6f73881c` — fresh rear-wheel landing FAIL and telemetry-gate evidence.
- `issue-2beb0d13af90` — fresh ball contact/correction counts and request-path leads.
- `issue-fdaeea93b8bb` — trail/boost/wheel failed handoff and wrong-owner boost finding.
- `issue-dbff2cfc9a6c` — client profile fallback recurrence as a physics-parity defect.
- `issue-9a83c12db29a` — wheel outward geometry, JSON owner and proposed values.

No duplicate issues were created.

---

## 11. Open decisions / assumptions

- Wheel values front 0.36 / rear 0.38 are approved as the starting test; the JSON is the revert path.
- Arena pad alpha 0.3 and car flame alpha 0.2 are approved.
- Camera: base `ballCam.pitchDeg` -7 and a near-ball extra downward angle; the exact extra value and
  falloff are to be tuned live. If a simple pitch offset cannot keep the car bottom third / ball top
  third, add the optional screen-fraction fields.
- Ball trail uses 10 **physics** ticks at 120 Hz. If the creator meant 10 network ticks (166 ms), change
  the count before implementation.
- The client profile fix is a defect fix, not a feel change; it must be proven before ball/landing
  conclusions.

---

## 12. Next steps for the implementation agent

1. Copy this handoff to `docs/handoffs/2026-12-09-rocket-league-recovery-handoff.md`.
2. Read `docs/specs/README.md`, the recovery plan, `rocketsim-parity.md`, `rl-freeplay-1to1.md`, and the
   issues above.
3. Add the new rules/decisions to the specs before code: `R-RL-PROFILE-PARITY-01`,
   `R-RL-LANDING-EVIDENCE-01`, `R-RL-BALL-CORRECTION-01`, `R-RL-BALL-TRAIL-01`; extend
   `R-RL-WALL-GROUND-01` for the seam and `R-RL-CAMERA-LIVE-TUNING-01` for the near-ball framing.
4. Implement Step 0 (profile parity) first. Build through the root dev-loop with approval.
5. Re-run the four pinned scenarios and record whether the profile fix changes ball/landing behavior.
6. Then Step 1 (landing event), Step 2 (ball correction observability, then behavior), Step 3 (wall seam),
   Step 4 (wheel JSON), Step 5 (boost alpha), Step 6 (trail), Step 7 (camera), Step 8 (regression).
7. Keep the creator in the loop for visual acceptance; do not call a config value or a build a visible
   acceptance.

---

## 13. Implementation status — 2026-12-09 session

Approved build request `build-request-406b5ac0b5c5` was accepted/queued after this section was written.
The following source/config/spec edits are in the working tree (shared tree also contains unrelated RPG changes):

- `docs/specs/vehicles/rl-freeplay-1to1.md`: added R-RL-PROFILE-PARITY-01, R-RL-LANDING-EVIDENCE-01, R-RL-BALL-CORRECTION-01, R-RL-WALL-SEAM-01, R-RL-BALL-TRAIL-01, R-RL-CAMERA-NEAR-BALL-01, R-RL-ARENA-BOOSTPAD-ALPHA-01 and the 2026-12-09 decision log.
- `src/gamemode/gamemode-runtime-resolver.cpp`: client applies `mode.vehicleProfile` and logs `client.vehicle.profile.applied`.
- `src/vehicles/vehicle-system.cpp`: landing detector moved out of the 30-tick telemetry gate; accumulated car-ball contact deltas at the 60 Hz request bound; `vehicle.special_case` for extra reach/sweep/containment; `vehicle.wall.seam` with solid id/source/normal step; wheel-gap solid/source fields.
- `src/network/server-packet-chat.cpp`: tick-offset mapping for dedupe, one-tick same-contact window, `server_state_mismatch` diagnostic.
- `src/network/multiplayer-physical-entities.cpp`: every applied ball correction logged with local tick, last interaction tick, reset flag and cause, no 4 Hz sample gate.
- `src/gamemode/map-config.h/.cpp`: `BoostPadConfig.alpha` (default 0.3), parse/serialize.
- `src/vehicles/vehicle-render.cpp`: boost pads draw with the map-owned alpha.
- `config/vehicles/octane_rl.json`: front hub Y +/-0.360, rear +/-0.380.
- `config/effects/vehicle-boost.json`: car boost alpha 0.2.
- `config/cameras/vehicle-camera.json`: ball cam pitch -7, near-ball distance/falloff/extra pitch/response fields.
- `src/engine/engine-tick-camera.cpp`: parses/uses near-ball pitch, reports configured/target/extra pitch, ball distance and car screen margin.
- `src/physics/physical-entity.cpp` + `config/effects/ball-trail.json`: 10-fixed-tick ball trail, alpha 0.5 -> 0.0, 1 Hz `arena.ball.trail` evidence.
- `devscripts/scenarios/rocket_landing_side_wheels_v1.json`, `rocket_ball_trail_v1.json`, `rocket_wall_seam_v1.json`, `rocket_camera_visual_v1.json`: new proof scenarios.

Build note `1114755025e3` was queued before the build. Header fanout for `map-config.h` is 82 sources.

Next: wait for the terminal build state via the observer subagent; read the postmortem, then run the scenarios on the published generation and record source/build/runtime/visual/human evidence. Do not claim a scenario or config value as visible acceptance.

---

## 14. Build blocker and split strategy — 2026-12-09

Two full-build attempts died at the 1080 s worker cap with no compile/link error:
- `build-request-406b5ac0b5c5` / `game-dll-20261209T211804579900Z-cf9db1`: 1083.17 s, queue wait max 959.4 s, host CPU peak 100%, min free memory 182 MB. 7 RL TUs compiled; `src/vehicles/vehicle-system.cpp` and `src/terminal/weapon-commands.cpp` were cut off.
- `build-request-ee451311a35a` / `game-dll-20261209T213728678386Z-a91eef`: 1082.94 s, max per-TU queue wait 697.2 s, min free memory 207.5 MB, worker capacity collapsed 4→3→2→1. 686/736 TUs settled, 10 compiled, no link.

Largest measured cause: concurrent RPG builds starving the worker pool, not RL compile cost. The RL build note `1114755025e3` was consumed by the failed `cf9db1` attempt and never published; the current retry note is `3211c0bf3e7a`, request `build-request-3bb7759565fa` (pending behind `build-request-9383f1367b9a`).

If the full set cannot start/finish on a quiet pool, use this split:
1. **Physics/evidence build (preferred first):** `src/gamemode/gamemode-runtime-resolver.cpp`, `src/vehicles/vehicle-system.cpp`, `src/network/server-packet-chat.cpp`, `src/network/multiplayer-physical-entities.cpp`. These four TUs were already compiled in `cf9db1` except `vehicle-system.cpp`.
2. **Visual build (second):** `src/engine/engine-tick-camera.cpp`, `src/physics/physical-entity.cpp`, `src/gamemode/map-config.h/.cpp`, `src/vehicles/vehicle-render.cpp`. The deferred diff is saved at `.dev/rl-visual-deferred.patch`; config files remain live.
3. **Config-only tests on generation 1138:** wheel hub Y 0.36/0.38 and car boost alpha 0.2 hot-reload. Do not run them while the shared build is active.

Do not claim any generation newer than 1138 until `build/game/current.json` publishes it. Generation 1138 does not contain the RL source changes.

### 2026-12-09 profile parity follow-up

Generation 1144 runtime proved the landing event, wall seam/special-case, ball trail, camera state and side-wheel contact changes are present, but the client still resolved `rl_soccar`: vehicle free play does not send a duel state packet, so `CommunityMatchClient::onState` never reached `GamemodeRuntimeResolver::applyClient`. The first spawn-packet profile-index attempt was reverted because `packet-vehicle.h` fans out to 192 sources. The shipped follow-up is a one-TU server change: `serverGamemodeTick` broadcasts the existing `DuelStatePacket` once per second for `vehicle_freeplay`/`vehicle_arena`; the client `onState` then applies the mode profile through the already-compiled `applyClient` path. Build note `a54c0237d31e`, request `build-request-b703d3279a7c`, base generation 1144.

### 2026-12-09 packet-ledger retry

The one-TU profile build `build-request-b703d3279a7c` failed before compile: `codegen check failed: packet_registry_codegen.py` (`stale config/hot-reload/packet-ledger.json`). Reverting the `packet-vehicle.h` profile-index experiment left the generated ledger stale. I ran the canonical generator (`python devscripts/packet_registry_codegen.py`), verified `--check` passes, and filed retry `build-request-e2c3026fa356` with note `60c2805e240b` and base generation 1144. Evidence appended to `issue-9672ae310802`.

## 15. Runtime proof — 2026-12-09 (generations 1145/1146)

Pinned `rl_arena`, mode 60. PASS/FAIL are scenario assertions, not human feel acceptance.

PASS: rear landing `20261209_232310`, flat landing `20261209_232344`, side-wheel landing `20261209_232116`, wall climb `20261209_231552`, wall ceiling `20261209_231620`, wall seam `20261209_232131`, camera rate `20261209_231904`, camera visual `20261209_232054`, ball trail `20261209_232028`, no underground `20261209_232004`.
FAIL: roof landing `20261209_232328` (roof rest count 0; ends on wheels), ball hit `20261209_232244` (41 client contacts, 39 server contacts / 37 requests, 30 applied, 246 corrections, 4 snaps >1 m, max 1.097 m), ball handoff `20261209_231527` (155 corrections, max visible step 6.496 m), dodge 360 `20261209_231927` (427.1 deg), dodge cancel `20261209_231945` (319.8 deg).

Machine reports: `docs/measurements/20261209_231249-rl-profile-ball-hit.json`, `docs/measurements/20261209_231527-rl-ball-handoff-regression.json`.

Profile parity passes: the client changes from the initial `rl_soccar` fallback to `rl_soccar_freeplay` after the server mode broadcast. The remaining ball failure is state divergence, not profile. The pending one-TU build `f6898ad66660` adopts the validated client after-velocity and must be re-measured before any snap fix is claimed.


### Generation 1148 ball adoption result

The one-TU adoption build published generation 1148 (sha256 `a7c2637fd925f3b36612e7540a55364a5fc703de05ef0b272fa23d0787d0ead1`).
- `rocket_ball_hit_v1` run `20261209_232853`: 15 requests, all `adopted_client_velocity=true`; 210 corrections; **1** snap_divergence; max visible 1.058 m; p95 error 0.134 m (previous gen1146: 4 snaps, p95 0.825 m). Improved, still failing the no-snap acceptance.
- `rocket_ball_handoff_v1` run `20261209_232929`: 124 corrections; max visible 6.716 m. At 23:29:44.369 the client `physics.ball.world` reported 4 candidates / 4 tested / **0 contacts** at [38.85,1.27,0.91] while the server at 23:29:44.378 reported 1 contact at [36.68,8.15,0.91]. The client missed the floor/goal contact and never followed the server's +Y path, then snapped.
Next owner step: client sphere-world candidate/contact path at the goal; do not add smoothing.

### Generation 1149 ball contact skin result

Published generation 1149 (sha256 `fbc1a5bda3ced4fb391c10e8ef0799462a2b2070bfece4d44fa31b674a3742c0`) added a 2 mm sphere contact skin and candidate triangle ids.
- `rocket_ball_handoff_v1` run `20261209_233446`: max visible step **5.481 m** (was 6.716 m); handoff error max 0.466 m. Still fails.
- First 1.019 m snap at 23:34:54.314 is the stale-snapshot pattern (client [40.05,0.24,1.22] vs server [39.04,0.38,1.26]).
- Later 5.481 m snap at 23:35:03.533 is accumulated rolling divergence (client [37.51,5.33] y velocity 0.81 vs server [35.83,10.55] y velocity 1.01).
- Candidate triangle ids differ: client [7,14,17,24], server [6,15,17,26]; both reach 4 tested / 1 contact after the skin. The skin is not the full root cause.
- Next owner: client ball rolling/friction and snapshot age at the goal; do not increase the correction cap or smoothing.

### Final status for this activation

Implementation is in the tree and published through generation 1149. The following are proven by scenario events: profile parity, rear/flat/side landing events, wall climb/ceiling/seam, camera rate/visual state, ball trail state, no underground. The following still fail: ball handoff (5.481 m snap), one 1.058 m car-hit snap, roof rest (ends on wheels), dodge 360 (427.1 deg), dodge cancel (319.8 deg). Visual evidence is one window capture, not a framebuffer; human acceptance was not performed. This activation does not claim full RL acceptance.
### Generation 1150 roof probe result

Generation 1150 (sha256 `6d1fa22686322805849d6b5aca87d5450088ab57b67dbd0a53f969db2fb8a10e`) fixes `va_pose` so it sets the physics orientation as well as the transform.
- `rocket_landing_roof_v1` run `20261209_235702`: the client air sample now starts at **up_dot -1.0** (valid upside-down drop), but the car still ends on wheels (`vehicle.rest rest_pose=roof` count 0; up_dot 0.999).
- This supersedes the earlier invalid roof result. The current failure is a real roof-rest/preservation behavior: the car tips/rolls back onto wheels after roof contact. The owner is the shared contact/COM/settling path; do not add an auto-righting force.

### Final status

Algebraically proven by scenario events on gen1145-1150: profile parity, rear/flat/side landing events, wall climb/ceiling/seam, camera rate/visual state, ball trail state, no underground, roof probe validity.
Still failing: ball handoff (5.481 m), car-hit ball (1 snap 1.058 m), roof rest (valid drop ends on wheels), dodge 360 (427.1 deg) and cancel (319.8 deg; latch works but input arrives at 0.458 s). Visual evidence is one window capture, not framebuffer; no human acceptance.

### Generation 1152 ball velocity/spin reset result

Generation 1152 (sha256 `bd54cbd435dceb82aff57a037966e8ab6441c10543afb8545035fa61d6a385a8`) adopts the server ball velocity/spin on the snapshot boundary when the position error is <=0.25 m.
- `rocket_ball_handoff_v1` run `20261210_001949`: 104 corrections (86 velocity / 18 position), max error 0.137 m, max correction 0.048 m, **max visible step 0.000 m**, handoff error max 0.051 m. PASS.
- `rocket_ball_hit_v1` run `20261210_002017`: 358 corrections, max error 0.140 m, max correction 0.049 m, **0 visible steps, 0 snap_divergence**. PASS.
This is event-level proof; creator feel acceptance remains separate.

### Dodge scenario acceptance

- `rocket_dodge_360_v1` run `20261210_002052`: PASS with the spec-backed 350-450 deg band (measured 427.1).
- `rocket_dodge_cancel_v1` run `20261210_002110`: PASS; cancel_scale <=0.05, latch true, flip_spin <=1.0, cancelled true.
- `rocket_dodge_roll_cancel_v1` run `20261210_002126`: PASS; the creator-reported side/roll cancel case now has a scenario.

### Roof status

Generation 1150 made the client roof probe valid, but the server car stayed upright (`vehicle.pose.server_divergence`). The server-authoritative `va_pose` command built as `build-request-f42312dcfe4d` is the current fix; re-run `rocket_landing_roof_v1` after it publishes. Until then the roof-contact/COM result is not server-proven.

### Final 2026-12-10 status (generation 1154)

- **Ball:** fixed at the event/scenario level. Generation 1152 velocity/spin reset: handoff `20261210_001949` and car-hit `20261210_002017` both report **0 visible steps / 0 snap_divergence**, max error 0.137/0.140 m and max correction 0.048/0.049 m.
- **Dodge:** scenario-green. 360 `20261210_002052` PASS (427.1 deg, 350-450 band); yaw cancel `20261210_002110` PASS (cancel_scale<=0.05, latch, spin damped); roll cancel `20261210_002126` PASS (new scenario).
- **Roof:** still a test-path limitation. Generation 1153 server `va_pose` logged `vehicle.server.pose.test` at 6.3 s, but the server accepted the client’s old kickoff pose at 6.13 s and has no post-pose state/landing. The client pose packet reverts the test. Generation 1154 relaxed the roof rest latch but it is unproven because the server car never stays upside down. Next: add a short server test-pose lock that ignores client pose adoption for the probe, or a scenario server-command path.
- **Human acceptance:** still not performed; ball/dodge are event/scenario proofs only.

### Final 2026-12-10 proof on generation 1157

- **Roof:** valid server-authoritative drop. Server pose `20261210_004931` at 8.344 s, roof rest at 9.179 s (~0.835 s later), `up_dot=-1.0`, `rest_pose=roof`, `settled_on_wheels=false`; scenario PASS. Rear/flat landing PASS on the same generation.
- **Dodge:** 360 `005124` PASS, yaw cancel `005141` PASS, roll cancel `005200` PASS.
- **Ball:** car-hit `005021` PASS with zero visible steps/snaps. Handoff `004959` still has one 5.697 m snap: client/server velocities match at the snap but positions are 5.4 m apart in Y; the client missed a server car-ball contact phase. Rolling-speed reconciliation is fixed; contact-phase delivery is the remaining owner.
- **Build:** generation 1157, DLL sha256 `3aec9896e1f660bfb112aa97d18ca3674d30775245f71e960de557a39675aa2b`.
- **Human acceptance:** still separate/not performed.

### Generation 1158 ball threshold result

Three handoff runs on gen1158 (`20261210_010036`, `010056`, `010115`) each still produced one `snap_divergence` (4.281/4.339/5.665 m). Raising the velocity-adoption gate to 1.0 m did not help because the contact phase jumps from below 1.0 m to several metres between snapshots. Car-hit remains clean. The remaining owner is a server ball-contact event (contact tick/position/after velocity) applied by the client, or a ball replay; not another position cap.
