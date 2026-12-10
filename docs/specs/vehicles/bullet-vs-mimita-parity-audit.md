# Bullet vs MiMITA RL physics audit

Status: DRAFT audit. Does not authorize a solver replacement by itself.
Behavior authority: `rocketsim-parity.md` §1a and its human acceptance table.
Issue: `issue-e5a086b0a441`.

## Purpose

Answer one question from live play: **what does Bullet/RocketSim do that our
physics does not, and which difference explains the observed wheel bounce,
edge velocity loss, wall/floor snag, and dodge-cancel behavior?**

This is a comparison and test plan. It is not a claim that MiMITA must embed
Bullet. If the shared custom contact path cannot match the behavior after the
listed checks, a Bullet island for car/ball/world is the documented fallback.

## What Bullet/RocketSim owns

- A rigid chassis (`btRigidBody`) with a box/convex collision shape.
- A broadphase, dispatcher, shape-pair narrowphase, and persistent contact
  manifolds.
- A sequential-impulse solver with contact/friction rows, restitution, warm
  starting, and positional correction.
- Internal-edge handling for mesh triangles.
- A raycast vehicle layer (`btVehicleRL`) that applies suspension forces at the
  wheel contact points into the same chassis body.
- One contact response owner for car/world, car/ball, and car/car.

## What MiMITA currently owns

- `PhysicalEntitySystem` gathers candidates and runs a custom contact pass.
- `VehicleSystem::rlParityWheels` raycasts four wheels and applies spring,
  damper, drive, and lateral-friction impulses directly to the chassis.
- `updateArcadeControls` owns jump, dodge, air control, boost, sticky force, and
  the rest/sleep latch.
- `physical-entity.cpp` owns the shared box/triangle and sphere/pair contact
  response, including the car/ball pair and `arena.ball.contact`.
- Contact normals on nearby wheel triangles are low-passed in the wheel path;
  there is no persistent manifold/warm-start history visible in that path.

## Likely divergence points to measure

1. **Contact persistence.** A per-tick contact gather can change the normal or
   effective mass between ticks on a curved wall/floor fillet. Bullet keeps a
   manifold and warm-starts the same contact.
2. **Internal edges.** A wheel ray hit on adjacent triangles can return
   different normals; our smoothing is local, not adjacency/feature-aware.
   This is a candidate for the wall/floor fillet spin and invisible snag.
3. **Suspension force direction.** We apply the spring along the car's
   suspension axis and use the wheel normal for friction/drive. Bullet's
   raycast vehicle applies suspension along the contact normal. On a fillet,
   the two produce different torque.
4. **Positional correction.** Our solver adds slop and a correction step; a
   large correction can look like a velocity kill on an edge or a bounce.
5. **Restitution.** Car-world restitution is now configured to 0.0 for RL.
   Verify the wheel path never adds an upward impulse from chassis contact and
   that the ball path still uses its own restitution.
6. **Sleep/support.** Our custom rest latch requires four-wheel common-plane
   support or roof. Verify this does not mask a still-moving chassis or keep a
   car awake on a fillet.
7. **Wheel geometry.** Wheel radius/rest length and chassis collision center
   must produce a contact point outside the chassis. A chassis-first contact
   on a landing is a geometry/order defect, not a tuning problem.

## First parity test set

| Case | Measure | Expected |
|---|---|---|
| Flat drop, wheels first | `vehicle.landing`, `vehicle.physics.bounce_detected`, per-wheel contact | 4 wheels, zero rebound, zero penetration |
| Chassis/side drop | `vehicle.landing.edge`, `vehicle.rest.edge`, wheel mask | edge event, no rest, no velocity zeroing |
| Wall/floor fillet turn | per-wheel normals, support normal, angular velocity, speed | stable turn, no 3.5-5.5 rad/s spin, no snag |
| Wall drive at moderate speed | contact mask, sticky scale, speed | stays on wall under throttle, falls when support ends |
| Dodge cancel | `vehicle.flip.cancel` spin before/after, linear velocity | spin slows, no reverse, momentum retained |
| Ball hit | server `arena.ball.contact`, car id, tick, impulse | one authoritative contact, no client-only hit |
| Two cars | server contact, client reconciliation | same contact tick/outcome, no ghost hit |

## Decision rule

- If the failure traces to a **contact normal/manifold** difference, fix the
  shared contact path first.
- If the failure traces to **suspension force direction**, align the wheel force
  with the contact normal before adding any new force.
- If the failure traces to **warm starting/iteration count**, add the missing
  solver behavior to the shared path.
- Only if the custom path still cannot match after those checks should a Bullet
  island own car/ball/world contact.

## Open questions

- Is the custom contact path already warm-starting or persistent in a form not
  obvious from `vehicle-system.cpp`?
- Does the wall/floor fillet use welded adjacency data or one normal per
  triangle?
- Should the suspension spring use the wheel normal instead of the car down
  axis for RL profiles?
- Does the chassis collision center keep the box bottom above the wheel contact
  plane at maximum compression?

## Acceptance

- Each case above has a pinned visible run and journal.
- The first incorrect state names the owner (contact, suspension, geometry,
  solver, or input).
- No new vehicle-only adhesion or righting force is added to hide the defect.
- The creator drives the same route and accepts the feel separately from the
  journal result.

## Verified special-case inventory (2026-12-09, wake-sidebar-test-2)

Context `ctx-d8ed21e965d6`; backlog `issue-76c1a6c2ff82`. RocketSim source
was read directly at `C:\mimita-reference\rocketsim` (`src/Sim/Car/Car.cpp`,
`src/Sim/Ball/Ball.cpp`, vendored Bullet 3.24), closing the earlier
"unverified" caveat. Three classes — do not treat them alike:

### A. RL-faithful specials (RocketSim does the same; keep, tune only with evidence)

| Behavior | RocketSim | MiMITA owner |
|---|---|---|
| Wheel-contact sticky force `0.5g + (1-|up.z|)` on full stick | `Car.cpp:485-495` | `vehicle-system.cpp:4324-4375` (speed fade bypassed for RL at `:4366-4367`) |
| Auto-roll: throttle + (0<wheels<4 or world contact) | `Car.cpp:135-136,834+` | `vehicle-system.cpp:4411-4469` |
| Auto-flip timer after landing inverted | `Car.cpp:131,816-831` | `vehicle-system.cpp:3867+,4303-4322` |
| Grounded = ≥3 wheel contacts | `Car.cpp:118` | same rule in RL wheel path |
| Extra car-ball impulse, >1 tick spacing, restitution override | `Ball.cpp:249,261-284` | `physical-entity.cpp:3229` + profile `ballHit.extraImpulse*` (`vehicle-system.cpp:3576-3587`) |
| Warm-started sequential impulses | Bullet `btSequentialImpulseConstraintSolver` | already present: quantized impulse cache, ≤2 tick prune (`physical-entity.cpp`) |

### B. MiMITA-only specials active on the RL profile (Bullet/RocketSim do not do these)

| Special | Site | Risk / why it can make bugs |
|---|---|---|
| 3 rays across wheel width (RocketSim: 1 ray/wheel) | `vehicle-system.cpp:2930-2958` | Wider `grounded` than reference; changes ≥3-wheel ground, jump reset, sticky counts |
| Swept previous-pose samples when previously grounded | `:2968-2991` | Reports contact from a pose up to 1 tick old — a remembered-contact path §1a forbids for adhesion |
| +0.20 m wall/ceiling reach when `up.z<0.7` | `:2994-3013` (`kWallContactExtraReachM:2905`) | `grounded=true` with zero compression still feeds sticky/auto-roll/jump; contact without load |
| Post-jump sticky pull (3 ticks, 3.25 m/s²) | `:4290-4296`, profile `jump.stickyTicks/stickyAccelMps2` | Directly conflicts with §1a "jumping away releases the surface pull immediately" |
| Flip reset by proximity: all 4 wheel centers within `ballRadius+0.30m` | `:3728-3749` | Proximity, not contact; can arm flip without touching the ball |
| `containArenaVehicle` projection + velocity clip | `:6086-6205`, called `:6312` | Teleports/clips escaped cars; masks solver escapes (logs `vehicle.out_of_world` only >0.10 m) |
| Hard 23 m/s velocity rescale | `:5096-5102` | Scales velocity from any source (ball hit, dodge) instead of engine-force limiting |
| Client `arena.ball.soft_correct` pose easing/snap | `multiplayer-physical-entities.cpp:420-479` | No Bullet/RocketSim equivalent (single-sim reference); prime suspect for perceived ball snaps |

### C. Legacy-only specials (inactive for `rocketsimModel`; do not chase as RL bugs)

- Wall-drive ≥10 m/s assist (`:5035-5075`) sits inside the `!rocketsimModel`
  drive branch — the RL path uses `rlParityWheels` instead.
- Scripted settle-roll righting (`:4477-4522`) is gated `!profile.rocketsimModel`.
- Sticky speed fade (`:4356-4368`) is forced to 1 for RL profiles.
- Ground attitude lock + direct yaw write (`:5104-5222`) requires
  `attitudeLock`, which is `false` in `rl_soccar*.json`.

### Journal evidence (recount, run `20261209_184824_01`, both processes)

`vehicle.landing` 341 · `vehicle.physics.bounce_detected` 94 ·
`vehicle.stick` 800 · `vehicle.landing.edge` 128 · `vehicle.autoroll` 1768 ·
`vehicle.autoflip` 13 · `vehicle.flip.reset` 4 · `arena.ball.contact` 410 ·
`arena.ball.soft_correct` 3962 total (peer interval-filtered count was 3524;
interval difference unknown) · `vehicle.penetration`/`vehicle.jitter`/
`vehicle.reconcile`/`vehicle.special_case` 0. Landing/bounce/stick totals
match the peer audit's per-process sums exactly (171+170, 48+46, 401+399).
Current live run `20261209_192107` is RPG on `grasslands`, not RL — no live
RL journal exists right now, so this is historical journal evidence, not
live proof or human acceptance.

### Decision (2026-12-09)

Focus Rocket League first; a GMod-style gravity gun is future scope
(`docs/specs/moving-physical-objects/gravity-gun-and-materials.md`, recurrence
noted on `issue-fdaeea93b8bb`) and stays blocked on a strong shared
`PhysicalEntity`/contact owner. Next proof step: emit `vehicle.special_case`
at each class-B site, then A/B the swept + extended-reach pair in one pinned
`rl_arena` freeplay slice (rear-wheel landing + wall seam) before removing
anything. Class-A RocketSim specials are not removed. No behavior change is
claimed by this inventory.

### Sole remaining mismatch

- Resolving the `soft_correct` interval difference (3962 total vs 3524
  interval-filtered) needs the peer audit's exact time window; until then the
  larger total is the safer planning number.

---

## Addendum (2026-12-09, payload-cart-contact-probe, ctx-d8ed21e965d6)

Deeper source audit of `vehicle-system.cpp` (7,611 lines), `physical-entity.cpp`,
ball/network owners, and RocketSim/Bullet at `C:\mimita-reference\rocketsim`
(`c2baacb8`, Bullet 3.24 vendored). Top claims below were re-verified in source
by this agent; the rest are cited by file:line. This addendum extends, and does
not replace, the inventory above.

### What Bullet/RocketSim does plainly (no special case needed)

1. Persistent 4-point manifolds + warm-started sequential impulses (10
   iterations, warm factor 0.85, restitution threshold 0.2 BT/s, `erp2=0.8`).
2. Coulomb friction clamped per iteration by accumulated normal impulse.
3. Suspension measured along chassis-up, converted by `1/(n·up)`, impulse
   applied **along the contact normal at the contact point**; tyre side-force
   is a bilateral damped impulse (`-0.2·relVel·jacDiagInv`) applied at
   COM-projected height.
4. Internal-edge normal clamping on BVH meshes (shared-edge dihedral wedge).
5. Material combine rules (static: μ=min, e=max; dynamic: product) overwritten
   per pair in a contact-added callback — the whole RL matrix is data.
6. Fork specials that DO exist and must be chosen consciously: ball–world
   contacts collapsed to one averaged constraint per tick; car–ball extra
   impulse (curve, z×0.35, forward×(1−0.65)).
7. Absent in RocketSim (deliberate non-features): containment clamp, attitude
   lock, CCD in practice, car sleep (cars forced ACTIVE), client prediction /
   reconciliation, joints. Our equivalents are networking/safety layers, not
   physics parity items.

### MiMITA-only specials beyond the B-list above (verified)

| # | Special | Site | Why it can make bugs |
|---|---|---|---|
| 1 | **Dodge accel units ×10.4**: JSON ships raw RocketSim torque 224/260 as rad/s²; its own comment (`rl_soccar.json:72-73`) states converted 21.50/24.96; loader applies no `0.0959931` scale (`vehicle-profile.cpp:250`). Auto-flip `50` vs header default 4.8 is the same error | `rl_soccar.json:74-75`; `vehicle-system.cpp:4795` | ω hits the 9.5 cap in ~0.04 s (RocketSim: 5.5 cap in ~0.26 s, then coast); whole torque window cap-saturated, wrong pitch/roll mix. Explains dodge inaccuracy |
| 2 | `clipInv=10` branch when `dot(normal,up)≤0.1` multiplies spring **and** approach velocity ×10; suspension length from up-projection, not ray distance | `vehicle-system.cpp:3272,3152` | Edge/tilted landings get a ×10 impulse profile; rear axle (54.265) vs front (35.75) amplifies asymmetry → slow/odd rear-wheel settle |
| 3 | Damping reversal cap + 12000·dt impulse cap per wheel (Bullet clamps force ≥0 only) | `vehicle-system.cpp:3289-3311` | Landing energy removal is tick-shaped, not solver-shaped |
| 4 | Ball pair contact point replaced by COM midpoint projected on plane; positional push applied **before** separating check, slop 0.005, no correction cap | `physical-entity.cpp:3054,3013` | Wrong torque lever on roof/corner hits (spin kick) + shove on separating contacts |
| 5 | Extra impulse sampled from **post**-impulse velocities; client Δv replay (`source=client_request`) can double-apply with server's own contact | `physical-entity.cpp:3181`; `server-packet-chat.cpp:1068` | Ball snap / double-hit launches |
| 6 | Jump-hold Δv ramp keys on elapsed ticks (`holdTicks>0`), so release does not stop accrual after tick 1 | `vehicle-system.cpp:4236-4270` | Tap vs hold mostly indistinguishable; stale `jumpStartedTick` after flip reset |
| 7 | Dodge deadzone 0.1 in RL JSONs vs `rl-constants.h:73` citing RocketSim 0.5; dodge impulse forced world-flat (not car/surface plane) | `vehicle-system.cpp:3938,4025` | Over-sensitive dodges; wall/ceiling dodges fire world-horizontal |
| 8 | Flip-cancel **latch** (`cancelScale=0`) + 20/s spin-kill continuing until landing | `vehicle-system.cpp:4725-4849` | No latch in RocketSim (proportional only); post-window recovery rolls killed |
| 9 | Grounded rule flips 3-wheel (floor) ↔ 2-wheel (wall, avg normal z≤0.7) | `vehicle-system.cpp:3608` | Jump-reset/air-control toggling at seams |
| 10 | Drive = summed central Δv per contact wheel (≈16 m/s² ×4, ≈8 ×2), extra ×0.25 when <3 wheels | `vehicle-system.cpp:3417,3252` | Contact-count-dependent acceleration; no contact torque (RocketSim applies at wheels) |
| 11 | Car inherits global linear damping 0.08/s (`config/destructible-world.json:77`); `octane_rl.json` says 0 but no override is set in the vehicle path | `physical-entity.cpp:1601` | Constant velocity bleed on the RL car; RocketSim car damping is 0 (verify override path in the fix slice) |
| 12 | Solver caps: >4 contact clusters dropped; positional correction capped 0.5 m/axis; chassis lift along single deepest normal; ball has CCD but no deep-penetration recovery | `physical-entity.cpp:304,2269,3481`; `physics-collision-core.cpp:308` | Wall-ground loss and ball escape at seams/corners |
| 13 | Sleep/rest incoherence: rest latch (30 ticks, pose-gated) vs sleep veto at `up.z>0.95` vs `allowSleep` at 0.985; edge recovery off by default, settle-roll off for RL, auto-roll throttle-only | `vehicle-system.cpp:5643,7283`; `physical-entity.cpp:1586` | No-input side rest relies purely on box geometry; latch can freeze a creeping pose |
| 14 | Dead config that misleads tuning: `powerslide.gripScale`/lat-long fields (RL path uses hardcoded curves), `ballContact.*`, `wall.adhesionForce/climbAssist*`, `supersonic*` | `rl_soccar.json`; `vehicle-system.cpp:3245` | Editable-looking JSON that does nothing on the RL path |

Confirmed true-parity items already in place (do not re-fix): warm-started
cache + 8 iterations, COM-height friction, front/rear force scales, sticky
0.5 + wall term with RL speed-fade bypass, time-based (not 360°) dodge torque
window, auto-roll gate, ball analytic sphere.

### Journal evidence (this agent, pinned runs)

| Run | Identity | Findings |
|---|---|---|
| `20261209_202037` | gen 1136, `rl_arena`, `rocket_landing_rear_wheels_v1` | Scenario **FAIL**: `vehicle.pose.test` ✓, `vehicle.landing` **0** (missed despite settle to wheels, 3× `vehicle.rest` wheels, no penetration/edge) — the known 30-tick-cadence landing gap (`issue-8dae6f73881c`). 1× client `bounce_detected` rebound 0.34 m/s, vz −4.09→+0.34. Ball: 139 server vs 276 client `arena.ball.contact` (all server rows `source=client_request`); `soft_correct` small/position-only (error 0.05–0.08 m) |
| `20261209_065040_01` | gen 1136-era server, long RL freeplay | Server: `vehicle.wall.gap` ×224 (ray hits at 0.57–0.60 m vs 0.4625 m ray length via extended reach, and outright misses at 15–19 m/s in tumbles), `bounce_detected` ×10 (rebound up to **1.98 m/s**, spec bad-event bound 0.05), `vehicle.landing.edge` ×8 (chassis-first), penetration/jitter/out_of_world/reconcile/hard_resync 0, `arena.ball.contact` 273, `soft_correct` 1233 (all procs) |

Live run at audit time (`20261209_192107`) is grasslands RPG — no live RL
journal; above is pinned historical evidence, not human acceptance.
`apex_height_m` in `bounce_detected` is rise since takeoff
(`vehicle-system.cpp:7887`), not rebound apex — diagnostic naming only.

### Fix order (one slice at a time, creator drives each)

1. **F1 Dodge units** — ship converted 21.50/24.96 (or apply `kCarTorqueScale`
   in loader), decide cap 9.5 vs RocketSim 5.5+coast with creator. Falsifier:
   `vehicle.flip` shows time-to-cap ≈0.26 s at 5.5 or uncapped-ramp at 9.5;
   actual rotation ≥350° uncancelled. Scenario: existing dodge scenarios.
2. **F2 Suspension edge branch** — replace `clipInv=10` fallback with
   RocketSim form (relVel=0, clipInv=10 only as conversion cap, never ×10
   spring on approach) and measure rear-wheel settle ticks. Falsifier:
   `rocket_landing_rear_wheels_v1` emits `vehicle.landing` (after cadence fix
   in `issue-8dae6f73881c`) with rebound ≤0.05.
3. **F3 Ball pair** — use manifold contact point (not midpoint); move
   positional correction inside solver; sample extra impulse pre-solve like
   RocketSim. Falsifier: single authoritative contact per visible hit
   (client/server counts converge), no `car_velocity_before=[0,0,0]` rows.
4. **F4 Wall-ground chain** — decide swept/extended-reach fate with `vehicle.wall.gap`
   evidence; unify grounded rule. Falsifier: `rocket_wall_climb_speed_v1`
   ≥10 grounded wall samples, zero adhesion rows with 0 wheel contacts.
5. **F5 Sleep/rest coherence** — one sleep owner (Bullet-style linear+angular
   thresholds), latch only as diagnostic. Falsifier: settle fuzz ends
   wheels/roof only, no frozen edge poses (`issue-a4958b2df5e5`).
6. **F6 Shared solver strength** — cluster-drop parity, correction cap,
   deepest-normal lift folded into manifold solve; ball deep recovery.
   Falsifier: `rocket_rigidbody_settle_v1` face-supported sleep.
Dead config (row 14) is deleted or wired in F1–F6 slices, never silently.

### Gravity-gun prerequisites (future scope, RL first)

A GMod-style gravity gun needs, from the shared `PhysicalEntity` owner only:
stable dynamic-vs-world/dynamic-vs-dynamic contact (F3/F6), sleep that
respects angular motion (F5), a generic grab constraint/central-force channel
applicable to any physical entity (not vehicle paths), and authoritative
contact events. Tracked on `issue-bd35df734e99` (repeat mention
`ctx-d8ed21e965d6` appended 2026-12-09); do not start before F1–F6 evidence.

### Decision log

- 2026-12-09 — RL first, gravity gun later; fix shared solver before vehicle
  specials. Rationale: specials above explain observed landing/wall/ball/dodge
  bugs better than tuning; Bullet plain layer (manifolds, warm start, in-loop
  friction, internal edges) is the durable foundation both RL and a future
  gravity gun need. Context: `ctx-d8ed21e965d6`; issues `issue-76c1a6c2ff82`,
  `issue-bd35df734e99`. No behavior change claimed by this audit.
