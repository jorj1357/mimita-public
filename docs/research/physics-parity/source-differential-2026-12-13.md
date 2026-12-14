# Native vehicle physics parity: pinned scalar comparison

Date: 2026-12-13. Scope: read-only source research and offline scalar experiments. No gameplay C++, config, game build, or live physics engine was changed or run.

## Revision pins

| Source | Immutable revision | Source access |
|---|---|---|
| MiMITA | `3ebf8a1745a7c9bdfd9872d571c3329c98fe92d8` | Local checkout `C:/mimita-v9`; dirty unrelated worktree present and preserved. |
| RocketSim | `c2baacb8f4b441dd8505e63c2aeb5a1679b60b02` | `C:/mimita-reference/rocketsim`; Bullet fork is vendored at `libsrc/bullet3-3.24`. |
| CatSim | `9496c6f23892ead69f1cb78013b99ec187ee703b` (`v0.1.3`) | Source read through immutable GitHub source pages. Local `C:/mimita-reference/catsim-public` is absent and shell DNS prevented cloning. Source permalinks below pin the content used; no mutable branch URL is relied on. |
| Bullet | RocketSim-pinned vendored Bullet 3.24, as included at RocketSim SHA above | No separate upstream Bullet commit metadata is present in this vendored directory. This is a parent-SHA plus vendored-tree pin, not a claim about upstream `master`. |

CatSim source permalinks:

- [`engine/core/src/bt/vehicle.rs` at CatSim SHA](https://github.com/adventure-gpt/catsim-public/blob/9496c6f23892ead69f1cb78013b99ec187ee703b/engine/core/src/bt/vehicle.rs)
- [`engine/reference/src/game/car.rs` at CatSim SHA](https://github.com/adventure-gpt/catsim-public/blob/9496c6f23892ead69f1cb78013b99ec187ee703b/engine/reference/src/game/car.rs)
- [`engine/reference/src/game/drive.rs` at CatSim SHA](https://github.com/adventure-gpt/catsim-public/blob/9496c6f23892ead69f1cb78013b99ec187ee703b/engine/reference/src/game/drive.rs)

## Source-level results

### 1. Ray support and contact classification

| Implementation | Operation and source |
|---|---|
| MiMITA | `src/vehicles/vehicle-system.cpp:3057-3120, 3236-3265, 3405-3422`: three laterally offset current rays per wheel; if previously grounded, two prior-pose sweep samples can find evidence; wall/ceiling gets extra reach. Only a `PrimaryInReach` current-pose sample sets `anyPrimaryInReach`, wheel load contact `c.contact`, and increments load-bearing `contactCount`. Swept and extended hits alone do **not** load the spring. |
| RocketSim / Bullet RL vehicle | `src/Sim/btVehicleRL/btVehicleRL.cpp:137-205`: one ray from each wheel hardpoint; a hit sets contact, clamps suspension length, computes normal projection and optional static-object pushback. |
| CatSim | `engine/core/src/bt/vehicle.rs:81-154`: one ray per wheel from hardpoint along wheel direction, with length `rest + radius + travel`; candidate hits select the nearest. `:155-183` has a conditional cached-contact retention path (`keep_contacts`), which is not modeled as a fresh geometric hit in this experiment. |

The corrected sweep executes **4,096 unique** `8^4` triples of left/center/right ray-hit bits on four wheels. It separately executes the eight previous-grounded/wall/extended flag combinations for each pattern, so the expanded product is 32,768 cases. There are 3,471 unique ray patterns where accepting an outer-only primary ray changes MiMITA's load-bearing wheel count; repeating those over flags gives 27,768 differing expanded combinations. Swept and extended-only hits are excluded from load, consistent with the current source gate. These are **source-geometry differences**, not proof the extra rays cause a gameplay defect.

### 1a. Wall support and adhesion

RocketSim `src/Sim/Car/Car.cpp:485-495` applies sticky force only when at least one wheel contacts the world. It averages wheel normals, starts at `0.5g`, and adds `1-|up.z|` under full throttle/forward speed. MiMITA `src/vehicles/vehicle-system.cpp:4608-4660` also derives an average from currently grounded wheels, points force into the surface, and uses `stickyForceGravityScale=0.5`, `stickyWallGravityScale=1.0` in `config/vehicle-profiles/rl_soccar.json:217-218`. RL mode explicitly sets the speed gate to one (`:4639-4640`). Thus the force scale agrees for the same wheel normal and full-stick state: at a vertical wall (`|up.z|=0`) both are `1.5g`; at rest both are `0.5g`. With the RL gravity value `6.5 m/s²`, those are `9.75` and `3.25 m/s²` respectively into the wall. The documented MiMITA speed fade is bypassed for RL, so it is not a RocketSim parity difference in this profile.

The remaining wall-drive divergence is support geometry/classification: one center ray per reference wheel versus MiMITA's three current rays (and non-load-bearing seam/extended evidence). The scalar contact sweep demonstrates the outer-ray cases but cannot establish that the actual arena wall is missed. MiMITA's two-wheel wall grounded threshold is also more permissive than RocketSim's general three-wheel `isOnGround`; this may preserve drive/adhesion on two-wheel wall contact, but can affect jump/reset availability. CatSim's wheel sticky flags and exact selected game-data values were not matched to MiMITA's RL profile, so this report makes no CatSim wall-force parity claim.

### 2. Suspension threshold, damping, and front/rear loading

Sources:

- MiMITA `src/vehicles/vehicle-system.cpp:3542-3590`; constants `src/vehicles/rl-constants.h:148-154`.
- RocketSim `src/Sim/btVehicleRL/btVehicleRL.cpp:164-179,270-302`; force/damping constants `src/RLConst.h:158-165`.
- CatSim `engine/core/src/bt/vehicle.rs:227-293,295-331` (`wheel_result`, then `suspension`).

With normalized surface coordinates `d = dot(contactNormal, carUp)` and `vn = dot(pointVelocity, normal)`, the RocketSim/Bullet branch is:

```text
if d > 0.1: clip = 1/d; relVel = vn*clip
else:       clip = 10;  relVel = 0
force = max(0, ((rest-length)*500*clip - damping*relVel)*forceScale)
impulse = force*dt + extraPushback
```

CatSim's scalar `wheel_result` uses the equivalent signed-normal rule: when its `d < -0.1` branch is not satisfied, it uses reciprocal 10 and sets relative suspension velocity to zero. Its spring/damper is clamped to nonnegative force and applied at contact. CatSim's physical force-scale selection and game-asset geometry are not assumed equal to MiMITA's Octane mapping.

MiMITA uses the same `clipInv = denom > 0.1 ? 1/denom : 10`, but computes `relVel = dot(vAt, normal) * clipInv` **unconditionally**. Thus for `denom <= 0.1` it retains up to 10x projected normal speed where RocketSim/Bullet and CatSim set it to zero. This is a confirmed source/math difference.

MiMITA then differs further: it creates a spring force, uses compression damping as an impulse capped at `wheelMass * -relVel` (so damping cannot reverse that wheel's approach speed), reduces spring on relaxation without pulling, multiplies force by force scale, applies `state.springScale`, and caps the impulse to `12000*dt`. RocketSim/Bullet instead subtracts the selected 25/40 damping term from the spring force, multiplies the result by front/rear force scale, clamps force at zero, and adds stored `extraPushback`. The no-reversal and hard impulse caps are deliberate safety operations in MiMITA source; whether they are too restrictive remains a runtime question.

**Numerical example.** `dot=0.05`, `vn=-4 m/s`, compression `0.04 m`, damping `25`, front force scale `35.75`, `dt=1/120 s`, and MiMITA wheel mass `45 kg`:

| Output | RocketSim | CatSim scalar | MiMITA |
|---|---:|---:|---:|
| `clipInv` | 10 | 10 | 10 |
| `relVel` (m/s) | 0 | 0 | -40 |
| load force (N) | 7,150 | 7,150 | 12,000 after impulse cap |
| impulse (N·s) | 59.5833 | 59.5833 | 100 |

First divergent operation: **relative-velocity threshold branch**. In the corrected 3,456-case grid, 1,984 cases differ in final MiMITA baseline suspension impulse; other cases also diverge at MiMITA's damping/cap stage above the threshold. The exact per-case values and first-divergence tags are in `results/scalar-sweep.json`.

The corrected suspension sweep covers **3,456 executed cases**: 864 unique dot/velocity/compression/front-or-rear-scale inputs crossed with actual contact counts 1, 2, 3 and 4. Per-wheel mass is `180/contactCount` (180, 90, 60, 45 kg). CatSim's scalar equations are independently implemented; the maximum observed CatSim-vs-RocketSim impulse difference on this matched corpus is `7.11e-15 N·s` (floating-point roundoff). MiMITA damping/cap differences are retained case-by-case. At matched compression `0.04 m` per contact, before damping/caps, front force is 715 N/wheel and rear is 1,085.3 N/wheel; 2 front contacts give 1,430 N, 2 rear contacts 2,170.6 N. This force-scale asymmetry is not a proven landing defect.

### 3. Friction and powersliding

Sources:

- MiMITA `vehicle-system.cpp:3634-3666` (slip curve and handbrake modifiers), `:3668-3700` (effective mass and tangent impulse).
- RocketSim `src/Sim/Car/Car.cpp:420-479` (velocity sample, curves and sticky scaling), `src/Sim/btVehicleRL/btVehicleRL.cpp:306-381` (bilateral impulse and combined wheel impulse), `:383-395` (application at COM-height projected offset); vendored Bullet `libsrc/bullet3-3.24/BulletDynamics/ConstraintSolver/btContactConstraint.cpp:108-154` (bilateral Jacobian evaluated from the supplied contact positions).
- CatSim `engine/core/src/bt/vehicle.rs:333-390` (side and longitudinal impulses); game drive curves in `engine/reference/src/game/drive.rs` (exact curve/config mapping depends on selected car data).
- Curve values: RocketSim `src/RLConst.h:438-489`; MiMITA `src/vehicles/rl-constants.h:184-210`.

The RocketSim/Bullet and MiMITA scalar lateral impulse formulas are equivalent when supplied the same effective-mass denominator and curve value: Bullet `(-0.2*v/diag) * latFriction * (mass/3) * dt`; MiMITA `(-v*effectiveMass) * latFriction * (mass/3) * 0.2 * dt`. A 2,000-state sweep gives no difference beyond floating-point roundoff (`7.11e-15 N·s` maximum). CatSim's core also uses a bilateral 0.2/diagonal side impulse (`vehicle.rs:333-357`), but its game-data friction multipliers were not mapped, so the sweep does not claim CatSim end-to-end parity. This is a verified formula equivalence under matched intermediate inputs, not full solver parity.

There are two confirmed upstream-input differences relevant to powersliding:

1. RocketSim samples `cross(angularVelocity, hardpoint - COM) + linearVelocity` at the wheel hardpoint before building the friction-curve input. MiMITA samples point velocity at the suspension contact. Using actual front-left Octane hardpoint/contact separation `.39255 m`, contact lateral speed `1 m/s`, forward speed `8 m/s`, angular rate about forward `-2 rad/s`, and handbrake `1`, the reference side sample is `1.7851 m/s`; MiMITA is `1.0`. Curve inputs are `.1824285656` and `.1111098766`; lateral factors are `.0854057148` and `.0911112099` (absolute difference `.0057054951`). This is a local curve result, not a full turn.
2. RocketSim calls `resolveSingleBilateral` at the actual contact point, then applies its friction impulse at the contact offset projected to COM height. MiMITA computes effective mass from the projected point and applies there. Source-derived current MiMITA inertia is `(13.51696796,75.17679459,84.21018451) kg·m²`, because `refreshMassProperties` uses `halfExtents` dimensions `(2.20507,.866994,.386591)m`; the actual chassis collision box is `(1.20507,.866994,.386591)m` centered at `(.138757,0,.20755)m`. With that current inertia, flat-ground contact geometry, side speed 2 m/s, matched lateral factor .8 and dt=1/120, front reference impulse is `-14.2772831 N·s` vs baseline `-18.4446307`; rear is `-16.5564296` vs `-23.1608888`. Using the actual contact point only in MiMITA's denominator gives the corresponding reference values while retaining projected application point. These exact rows are stored in JSON; they are analytical, not a measured runtime outcome.

No independent Coulomb-circle cap appears in either shown `btVehicleRL::calcFrictionImpulses` path: lateral bilateral impulse and longitudinal engine/brake impulse are combined as components and multiplied by their own friction scales. MiMITA's shown RL wheel path likewise applies separate side impulse and drive delta. This differs from generic Bullet `btRaycastVehicle` friction clamping and should not be misattributed to RocketSim's RL vehicle fork. Do not add a friction circle merely because standard Bullet has one.

### 4. Contact count, landing availability, and ordering

MiMITA's current RL grounded rule in `vehicle-system.cpp:3855-3890` requires three wheel contacts for floor-like support and two for a wall/ceiling normal; this is a deliberate wall-support exception. RocketSim `Car.cpp:112-122` uses three of four wheel contacts for `isOnGround`. CatSim's generic core contact state and its game layer's `num_wheels_for_grounded` configuration are separate; an exact matched game configuration was not established here. MiMITA's two-wheel wall classification is a confirmed difference from RocketSim's simple three-wheel flag, but may be intentional. Jump and reset consumers need a rule-by-rule trace before changing it.

Order: RocketSim `Car.cpp:102-143` computes wheel traces/friction, updates controls/jump/flip, then updates suspension and applies friction; Bullet RL implementation exposes `updateVehicleFirst` and `updateVehicleSecond`. MiMITA `rlParityWheels` stages each wheel's ray/suspension/friction arrays from the pre-force body state and applies them inside the function at `vehicle-system.cpp:2989-3034,3533-3700`; the call precedes `updateArcadeControls` at `:7661,7744`. This is a source-level staging difference. The isolated test adds a fixed suspension `Δv=(0,0,12)` and jump `Δv=(0,0,4)` in both orders and returns `(0,0,16)` for both. Thus the order of already-measured central impulses alone is commutative; to prove a gameplay difference, capture whether an intervening control changes a value that the second wheel pass recomputes. MiMITA's staging arrays also prevent wheel 0's force from changing wheel 1's pre-force measurement.

### 5. Other requested categories retained from the accumulated audit

The earlier `README.md` remains the owner map for world manifolds, collision impulses, angular inertia, dodge/jump semantics, and ball drag/collision. In particular, the prior audit found source differences in MiMITA's one-contact-point custom pair response and the drag integration expression, but those are not re-swept here. No live gameplay run was present during this research; no current runtime defect or fix is claimed.

## Reproduction and limitations

Run from repo root:

```powershell
python docs/research/physics-parity/experiments/physics_differential.py
```

The script uses only Python standard library. It produces `results/scalar-sweep.json` and `results/scalar-sweep.md`. Executed counters report 3,456 suspension cases (864 unique bases × 4 actual contact counts), 4,096 unique ray patterns × 8 flag combinations = 32,768 expanded cases, 2,000 matched-input friction states, and 1,200 powerslide curve states (300 per actual wheel). Source-derived inertia and actual profile wheel coordinates feed the friction-point experiment. Geometry casts, compound-shape/reference inertia differences, persistent solver iteration, and visual gameplay remain outside the scalar model.

Classification rules: source expression differences are confirmed; a numerical counterexample establishes the formula-level consequence only; runtime defect requires a pinned MiMITA run and observed behavior. The current evidence is enough to propose targeted implementation experiments, not to claim the user's wall-drive, landing, or powerslide symptoms are caused by any one formula.

## Missing and additional operations inventory

| Operation | Reference vs MiMITA | Assessment |
|---|---|---|
| Low-dot suspension relative velocity | Reference explicitly zeros it when the dot denominator is at/below `0.1`; MiMITA lacks the zero branch and multiplies by fallback 10. | Extra MiMITA operation can amplify normal speed before damping; high-confidence parity candidate. |
| Wheel probe geometry | Reference one center ray per wheel; MiMITA three rays, plus previous-pose sweep and wall/ceiling extra reach. The latter two are excluded from load. | Extra primary rays can add support; sweep/reach adds query/diagnostic work without spring load. Runtime utility is unresolved. |
| Compression damping safety | Reference raw damping force then nonnegative force clamp; MiMITA also caps per-wheel reversal and total impulse. | Extra safeguards are intentional special cases. Test whether they suppress required landing support; do not remove without run evidence. |
| Curve velocity | Reference includes angular velocity at wheel hardpoint; MiMITA samples contact point. | MiMITA is missing the reference hardpoint sample used to select slip friction. |
| Bilateral friction mass | Reference solves effective mass at contact but applies at projected COM-height lever; MiMITA uses projected lever to calculate mass and apply. | Different lever arm is confirmed; which target yields desired RL response needs measured inertia and replay. |
| Sticky force | Both MiMITA RL profile and RocketSim gate on live wheel support, average wheel normals, and produce `0.5g` baseline plus the wall-angle term under full stick. | No extra MiMITA adhesion special case remains in this RL profile: its speed fade is explicitly bypassed. Non-RL profile behavior is outside this parity claim. |

## Prioritized implementation-ready plan

| Priority | Candidate implementation experiment | Expected numerical result | Required proof / acceptance |
|---|---|---|---|
| P0 | Align MiMITA's low-dot suspension velocity branch to the reference (`relVel=0` when `denom<=0.1`) behind its existing RL owner; do not change the `clipInv=10` fallback. | For the worked case, `relVel` becomes `0`, force `7,150 N`, impulse `59.5833 N·s` before any MiMITA-only scale/cap. Across every denominator ≤0.1 and nonzero `vn`, reference and candidate branch outputs must agree at the first operation. | Unit-level scalar assertions around `.099999`, `.1`, `.100001`; four-wall/floor normal sweep in a live pinned `rl_arena` run; record ray normal, `vn`, branch, load and pre/post velocity. Review observed landing/adhesion separately. |
| P1 | Measure and then align friction-curve velocity sampling point. Prototype RocketSim hardpoint sample and compare with contact sample; select based on matched outputs and feel. | Actual front-left sample: reference curve input `.1824285656`, MiMITA `.1111098766`; lateral factors `.0854057148` and `.0911112099`. | Fixed 120 Hz matched states varying pitch/roll and forward/side slip, including stationary and 180-degree powered turn. Capture sample point, point velocity, curve input/output, handbrake and wheel impulses. |
| P1 | Compare bilateral effective mass at actual contact vs projected COM height using MiMITA's source-derived Octane inertia; retain projected impulse application. | Actual flat ground source reduction: front `-14.2772831` vs baseline `-18.4446307 N·s`; rear `-16.5564296` vs `-23.1608888 N·s`. Contact-denominator treatment matches source formula with same inertia and curves. | Cross-check against Bullet `resolveSingleBilateral`; repeat front/rear, each side and rotated car; verify Δω/lateral Δv in a pinned runtime. |
| P2 | Run center-only vs three-ray ablation for outer-only primary hits. Keep sweeps/extended reach evidence-only, as current load gate already does. | A wheel whose center ray misses but outer ray hits changes MiMITA wheel load/contact count by +1; reference remains unchanged. No proposed change until visual wheel geometry and seam cases are measured. | Same RL map and geometry, log all ray origins/hits/normals, wheel count, suspension impulse; compare stable flat/front/rear/wall-seam routes. |
| P2 | Audit damping and `12000*dt` cap against landing data after P0 branch alignment. Do not remove anti-reversal/cap based on scalar mismatch alone. | For each state, record reference raw force, MiMITA uncapped impulse, damping-velocity cap, global cap; proposed output must be stated per selected case. | Front-only, rear-only, diagonal, four-wheel drops at 120 Hz; rebound and settle velocity; verify no added separation speed and no chassis penetration. |
| P3 | Keep friction magnitude formula and current friction-curve source values pending matched-run evidence; do not add generic Bullet friction-circle behavior. | With identical effective mass and curves, impulses match to `<1e-10 N·s` in the scalar sweep. | Full per-wheel drive/brake/powerslide trace and steady-state velocity/heading; prove input routing, handbrake ramp and curve inputs independently. |
| P3 | Preserve current staged operation ordering unless a full state trace identifies a noncommuting dependency. | Fixed impulse order yields exactly `Δv=(0,0,16)m/s` either way. | Tick-stage capture showing which values are recomputed after jump/flip; compare identical pre-tick states. |

Do not import Bullet or RocketSim as a consequence of these results. The near-term gaps are localized formulas and input staging, while the native engine owns shared car, ball, and world contact. Reconsider engine reuse only after the prioritized native experiments identify a measured capability that the existing shared owner cannot provide.
