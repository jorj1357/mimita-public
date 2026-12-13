# Native physics parity research: accumulated findings

Status: ACTIVE RESEARCH; read-only investigation. No source, config, build, or runtime changes were made.
Date: 2026-12-13 (UTC)
Scope: compare MiMITA's native vehicle/ball physics with pinned RocketSim and Bullet, and identify how CatSim can serve as a reference. This document is an evidence-backed handoff, not a claim of behavioral parity or runtime defects unless explicitly labeled.

## Revision pins and access

| Project | Revision / identity | Access and confidence |
|---|---|---|
| MiMITA | `3ebf8a1745a7c9bdfd9872d571c3329c98fe92d8` | Local checkout HEAD; dirty unrelated files present. Research citations below use current tracked file contents. |
| RocketSim | `c2baacb8f4b441dd8505e63c2aeb5a1679b60b02` | Local checkout `C:/mimita-reference/rocketsim`; clean except untracked `PARITY-PLAN.md` and `README.mimita.md`; do not delete them. |
| Bullet | Bullet 3.24 vendored at `C:/mimita-reference/rocketsim/libsrc/bullet3-3.24` | The directory is vendored in the pinned RocketSim commit; upstream Bullet master is not substituted. No separate upstream SHA is represented, so the reproducible pin is the parent RocketSim SHA plus vendored source directory. |
| CatSim | `9496c6f23892ead69f1cb78013b99ec187ee703b` (`v0.1.3`) | Readable source inspected through immutable GitHub source pages. Local path `C:/mimita-reference/catsim-public` is absent and shell DNS blocked clone access. Formula findings and exact source permalinks are in `source-differential-2026-12-13.md`. |

MiMITA live processes: `python devscripts/evidence-watch.py list --json` returned an empty process list. Therefore all runtime reports cited below are historical evidence only, not current runtime proof.

## How to read the comparison

- **Confirmed source difference** means code or formula differs at the cited revisions.
- **Historical runtime defect** means an event/journal from a pinned earlier run recorded the failure; it does not prove the current HEAD still fails.
- **Hypothesis** means a causal gameplay effect that needs a controlled run.
- **Not established** means neither source comparison nor runtime proof is sufficient.

The task is read-only. The implementation proposals below are handoff recommendations only.

## Incremental conclusions

1. MiMITA does not need a wholesale Bullet/RocketSim import as the first move. It already has a custom rigid-body contact solver with accumulated impulses, warm start, 8 iterations, friction bounds, and a two-pass four-wheel vehicle path. The productive path is first fix high-confidence formula/ordering mismatches and establish differential fixtures; consider engine integration only if a measured case cannot be reproduced by the generic native owner.
2. The `clipInv=10` value is source-equivalent at denominator ≤0.1. A follow-up source comparison resolved the remaining branch: RocketSim/Bullet and CatSim set relative suspension velocity to zero in that fallback, while MiMITA currently still multiplies projected velocity by 10. See the threshold sweep and exact outputs in `source-differential-2026-12-13.md` and `results/scalar-sweep.json`.
3. The existing local audit records historical runtime symptoms: rear-wheel landing did not emit the expected landing event in run `20261209_202037`; wheel bounce to +1.98 m/s and wall ray gaps appeared in `20261209_065040_01`. These are useful reproduction seeds, but the current live run is absent and revision/generation pairing must be rechecked before implementation.
4. CatSim should be used as a differential *data oracle* only after its exact revision and permissible input/data provenance are pinned. Its README describes replaying real Rocket League game state and a bit-exactness goal; that is distinct from an independently inspectable public physics algorithm. Do not treat marketing claims as validation of MiMITA or as permission to copy proprietary data.

## Systematic owner comparison (first pass)

| Requested topic | MiMITA owner / source | RocketSim/Bullet owner | Confirmed source difference | Example / likely consequence | Status |
|---|---|---|---|---|---|
| 1. Wheel raycasts/contact | `src/vehicles/vehicle-system.cpp:3057-3120` | RocketSim `src/Sim/btVehicleRL/btVehicleRL.cpp:137-205`; `:215-228` | MiMITA samples three lateral rays, sweeps previous-pose positions when previously grounded, and adds wall/ceiling reach. RocketSim does one ray from each wheel hardpoint per tick. | Each of MiMITA's three query rays can extend half a wheel width either side of center; a hit only on an outer ray can turn an otherwise unsupported wheel into support. Historical `wall.gap` events exist; causal defect not proven from that alone. | Source difference confirmed; runtime consequence hypothesis. |
| 2. Suspension/damping | `vehicle-system.cpp:3542-3590` | RocketSim `src/Sim/btVehicleRL/btVehicleRL.cpp:164-179,270-302` | The low-dot fallback is source-equivalent: both set relative suspension velocity to 0 and inverse clip to 10 at denominator ≤0.1. Differences still to measure: MiMITA caps compression damping so it cannot reverse approach velocity and caps impulse at `12000*dt`; RocketSim computes raw spring-minus-damper force, clips negative force to zero, then applies `force*dt + extraPushback`. | With `dt=1/120`, MiMITA's hard impulse cap is 100 N·s per wheel before springScale; RocketSim has no equivalent cap in this function. This is an exact source difference; its normal-operating importance remains unknown. | Source difference confirmed; runtime relevance unproven. |
| 3. Front/rear landing | `vehicle-system.cpp:3542-3545,3559-3567`; wheel telemetry around `:8080+` | RocketSim wheel constants and `btVehicleRL` apply per-wheel suspension at actual contact; Bullet `btRaycastVehicle` force per wheel | MiMITA has distinct front/rear force scales and divides damping mass by current contact count. This means a two-wheel rear landing has different effective damping/force than four-wheel support beyond geometry. | If mass is 180 kg and 2 wheels contact, per-wheel `wheelMass=90 kg`; with 4 it is 45 kg. Same contact velocity can double the allowed one-tick damping impulse. This is a deliberate implementation formula; whether it is correct requires matching RocketSim outputs. | Source confirmed; current failure not proven. Historical rear landing mismatch noted above. |
| 4. Wall adhesion | `vehicle-system.cpp` comments/path around `updateArcadeControls`; exact force lines need pinning in next pass; see existing audit `bullet-vs-mimita-parity-audit.md` | RocketSim `Car.cpp:485-495` sticky force; Bullet vehicle alone does not prescribe RL wall adhesion | Both MiMITA and RocketSim have contact-gated sticky force. Existing audit reports MiMITA-only remembered swept samples and extra reach, which can affect *contact classification* even where force magnitude is similar. User-approved contract forbids pull without current wheel contact. | Zero primary rays but a swept/extra envelope can keep grounded state, causing adhesion/jump resets despite no current physical support. Must distinguish real current contact from recovery probes in telemetry. | Existing source audit claim; re-verify exact current call path before changing. Runtime defect historical, current unknown. |
| 5. Friction/powerslide | `vehicle-system.cpp:3609-3619,3670-3688`; older non-RL friction branch `:2872` | `btVehicleRL.cpp` bilateral tire side impulse + curve and `btRaycastVehicle.cpp:updateFriction` friction clamp | RL path computes a damped side impulse proportional to `0.2 * effectiveMass * lateralCurve * mu * mass/3 * dt`; powerslide modifies steering/handbrake blend. The config may contain fields not consumed on RL path (audit says grip scales are inert). | For 180 kg, factor `mass/3=60`; at 120 Hz, side impulse scales as `0.2*effectiveMass*lateral*mu*0.5`; differing from Coulomb friction-circle cap means large drift angle may retain/reduce lateral speed unlike a force-limited tire. Needs paired state experiment. | Formula difference confirmed; powerslide feel defect not proven from source. |
| 6. Collision manifolds | `src/physics/physical-entity.cpp:210-280,380-500`; manifold gathering `:3834+` | Bullet `btPersistentManifold`; RocketSim Bullet world | MiMITA does persist a quantized contact impulse cache and warm-start, contrary to older assumptions that no persistent manifold existed. Its custom contacts are clustered/representative rather than proven identical to Bullet's persistent 4-point manifold refresh and feature matching. | Contacts quantized in local position at 0.02 m; movement across half a bin (0.01 m) can change cache key. Could disrupt warm-start at high-speed seams; this is a testable precision sensitivity, not proven instability. | Source difference confirmed; stable feature-level parity unknown. |
| 7. Collision impulse solve | `physical-entity.cpp:500-550` world contacts; car/ball at `:3191-3323`; restitution | Bullet sequential impulse solver; RocketSim uses Bullet contact solver plus RL callbacks | MiMITA warm-starts, runs 8 sequential iterations, accumulates normal impulse and clamps each tangent axis independently to `mu * normalImpulse`. Two independent tangent clamps form a square friction bound, unlike circular Coulomb limit. Ball/car pair uses one representative point and one normal impulse path. | At μN=10 N·s, two tangent components each at 10 can yield resultant 14.14 N·s, beyond circular limit 10. Potential excess friction/torque near diagonal slip. | Source confirmed; consequence hypothesis. |
| 8. Angular inertia | `physical-entity.cpp:155-193`; shape inertia construction `:155-178` | RocketSim `src/Sim/Car/Car.cpp:219-222`; `src/Sim/Ball/Ball.cpp:76-80`; Bullet shape `calculateLocalInertia` | Correction: MiMITA stores a **3-axis** inertia vector, rotates impulses into local coordinates and computes box principal moments from dimensions. RocketSim asks the Bullet compound car hitbox or sphere shape to calculate local inertia. No scalar-vs-tensor mismatch is established. Numerical parity still depends on same collider geometry, COM, mass and any Bullet compound-shape approximation. | For MiMITA box dimensions `x,y,z`, `Ix=m(y²+z²)/12`; Bullet computes from the compound child hitbox. Compare all three `I` values before considering angular behavior a solver defect. | Likely same model class; actual values need direct numerical extraction. |
| 9. Physics operation ordering | `physical-entity.cpp` 120 Hz advance (see `rl-freeplay-1to1.md` §2); `vehicle-system.cpp:3014-3024,3533+`; call site `:7660-7662`; controls `:7744+` | RocketSim `src/Sim/Car/Car.cpp:102-143`; `src/Sim/btVehicleRL/btVehicleRL.cpp:215-233` | RocketSim first pass transforms/raycasts wheels and computes friction; car controls, jump/flip/auto-roll happen next; second pass applies suspension then friction; boost follows. MiMITA computes and applies wheel arrays within `rlParityWheels`, then calls `updateArcadeControls`. The function has two passes, but their boundary and interleaving with controls differ. | A jump impulse currently occurs after MiMITA's wheel impulse application, while RocketSim jump happens between wheel pass one and pass two. This can alter same-tick contact response; exact state delta depends on the contact and jump impulses. | Source difference confirmed; runtime consequence unproven. |
| 10. Jump/dodge/flip availability | `vehicle-system.cpp:4033-4110,4125+`; jump input values in vehicle profile; current contract `rocketsim-parity.md` §1a | RocketSim `Car.cpp:548-593` jump, `:684-798` flip/double jump, `:307-314` availability | MiMITA user contract currently specifies all four wheels for new air-jump opportunity; RocketSim source commonly grounds at three contacts (audit prior). MiMITA jump hold is expressed as configured Δv ramp; RocketSim applies jump start impulse then acceleration while jump held/minimum time. Dodge/reset implementation includes MiMITA-specific rules and needs full numerical parity check. | Three vs four contacts makes a one-wheel-missing transition flip/jump availability differ. With `180 kg`, a 0.1 m/s Δv corresponds to 18 N·s impulse; compare per tick to RocketSim jump acceleration. | Contract/source difference confirmed; interpretation is intentional but surface class decision remains open. |
| 11. Ball drag/collisions | `physical-entity.h:185-189`; integration drag `physical-entity.cpp:1718-1737`; pair solve `:3191-3323`; analytic sphere noted in existing audit | RocketSim `src/RLConst.h:43-47`; `src/Sim/Ball/Ball.cpp:76-100,248-249`; Bullet `btRigidBody.cpp:159-163` | Both set ball linear damping/drag to 0.03 and sphere inertia from shape. MiMITA's per-tick factor is `1 - 0.03/120`; Bullet's exponential branch is `(1-0.03)^dt`. Car-ball materials agree at μ=2, restitution=0 per constants, while MiMITA chooses one projected COM-midpoint contact point and has a separate extra impulse. | At 120 Hz after one second: MiMITA `(1-0.03/120)^120 ≈ 0.97037`; Bullet `0.97^1 = 0.97`. Relative speed discrepancy is ≈0.0074 m/s from 20 m/s after one second (small, source-confirmed). A deliberately 1% model error would be 0.2 m/s, which is much larger. | Drag difference confirmed and numerically small at 120 Hz; car-ball contact-point/extra impulse require separate differential trace. |

## First-priority falsifiable implementation plan (research recommendation)

### P0. Resolve source identity and owner map

1. Treat RocketSim's vendored `libsrc/bullet3-3.24` as the exact Bullet source snapshot for this audit. Upstream SHA is not necessary unless provenance metadata is found later.
2. CatSim is now pinned to `9496c6f23892ead69f1cb78013b99ec187ee703b` and its scalar wheel/contact source is compared in `source-differential-2026-12-13.md`. The local mirror remains unavailable; immutable source permalinks preserve the code identity.
3. Re-open three existing docs named in the assignment and reconcile their current statements before changing any code. The 1:1 spec has a dated line mapping; source movement means all line numbers must be re-resolved at the next source pass.

### P1. High-confidence formula differential, no engine replacement

1. Build a deterministic *offline analytical comparison* (no MiMITA compile) from fixed states for suspension projection around `n·up = 0.1`, 2 vs 4 wheel contacts, and independent-axis vs circular friction clamping. Calculate both exact formulas from the pinned sources.
2. For a source-proven mismatch, propose one rule/owner change at a time. First derive the exact `btVehicleRL`/Bullet suspension algebra at the same oblique angles. Do not change `clipInv` unless a source or differential comparison demonstrates a mismatch.
3. Runtime defect proof must be a visible, identity-pinned `rl_arena` run with events for ray origin/hit/normal, wheel mask, load/impulse, pre/post linear/angular velocity and landing. Historical journals are not current proof.

### P2. Common differential test corpus

1. Pin deterministic initial states and inputs at 120 Hz: flat drive/coast; flat/front/rear drop; 2/3/4 wheel support; wall/floor seam; powered wall climb and release; steady lateral slip/powerslide; one chassis manifold impact; angular impulse around each principal axis; held/tap jump; dodge timing and reset; ball free decay and car-ball/world contacts.
2. Compare MiMITA native state to RocketSim first, since existing contract defines RocketSim as the accessible target. Use CatSim only where its pinned API can ingest the same state and its source supports the same observables. Do not infer that a black-box mismatch identifies the causal formula.
3. Record position, orientation, linear/angular velocity, wheel mask/contact point/normal, impulse decomposition, ball spin, and event order every simulation tick. Keep visual feel acceptance separate from numeric trace parity.

### P3. Decide engine reuse only from evidence

- Keep native solver if the remaining gaps are a short list of understood algorithms/configuration (current evidence suggests this is plausible).
- Consider replacing/adapting the shared contact owner only if representative box/sphere/mesh cases still fail after parity-correct broadphase, manifolds, material rules, and solver rows, and a pinned Bullet comparison shows improved results without breaking shared physical objects/performance.
- Do not integrate RocketSim wholesale merely to import its parameter values: its special car-ball impulse and wall support are game-specific, whereas MiMITA needs one shared physical world.
- CatSim's public README claims strong empirical match to the retail game; it is potentially valuable as an independent differential oracle but cannot establish which code-level change MiMITA needs without source/inputs/reproducible vectors.

## Required tests/assertions for a future implementation agent

- **Wheel support:** primary ray hits only; no swept/extended probe counted as load unless the behavior rule explicitly says so. Assert wheel mask and support normal against expected surfaces.
- **Suspension:** force is finite, nonnegative, continuous around the `n·up` clipping threshold, and compression damping never reverses approach velocity. Use at least three values on each side of the threshold.
- **Landing:** front-only, rear-only, diagonal two-wheel, and four-wheel drop; record first contact to stable support, rebound velocity, chassis manifold contact, and per-wheel load. No conclusion from generic “landed” alone.
- **Wall adhesion:** current contact mask > 0 iff adhesion is nonzero; jump release removes it immediately; record force vector and tick. Add a negative case with no ray hits but nearby wall.
- **Friction:** constrain resultant tangent impulse to intended friction bound; compare steady-state lateral velocity and 180° powerslide from identical initial states. Distinguish tire model from input routing/handbrake ramp.
- **Manifolds/solver:** stable contact feature IDs across small movement; compare contact count, warm-start reuse, iterations, normal/friction impulses, residual penetration and energy change. Check square-vs-circle friction bound explicitly.
- **Inertia:** apply equal angular impulses on each principal axis and compare measured Δω to reference inverse inertia; verify world/local frame transform under a rotated body.
- **Ordering:** record stages with one tick id and enforce causality: inputs → raycasts → friction measure → suspension/friction apply → other forces → integrate → world/pair contacts → sleep.
- **Jump/dodge:** transition matrix for 0–4 wheel contact, held/tap input, release, dodge direction, flip reset, and wall/ceiling support; compare ability flags and Δv/ω by tick.
- **Ball:** zero-contact decay over 1 s, sphere/world and car/ball impacts at center/off-center, separating contact, one hit/tick, pre/post impulse and angular velocity. Ensure client reconciliation is not counted as simulation physics.
- **All claims:** pinned source SHA, source line references, executable/game-DLL identity, run id, map/mode, workload, and journal path; source parity and runtime proof are separate.

## Remaining questions and blockers

- Exact standalone Bullet SHA associated with RocketSim's vendored Bullet 3.24 directory is not represented separately; the vendored snapshot at the pinned RocketSim commit is the reproducible pin.
- CatSim local mirror is still absent. The v0.1.3 immutable GitHub source pages were read; an offline full-tree clone/archive and exact game-data config mapping remain unavailable, so those asset-specific claims remain open.
- Current anisotropic chassis inertia representation: scalar inverse inertia observed in `physical-entity.cpp`, but per-entity construction may encode effective values; inspect the exact current RL entity initialization and RocketSim constants before ranking.
- Current `updateArcadeControls` wall adhesion order and the exact force-related code need a narrow line-number extraction in the next pass.
- Current contact manifold matching and pair impulse iteration coverage for dynamic-dynamic pairs needs source audit beyond the world-contact loop.
- Current live runtime is absent, so none of the cited historical symptoms can be called fixed or currently reproducible.

## Source line map captured this pass

- MiMITA wheels: `src/vehicles/vehicle-system.cpp:2989-3034`, `:3542-3590`, `:3670-3700`, `:7660-7662`.
- MiMITA jump/flip availability: `src/vehicles/vehicle-system.cpp:4033-4110`; additional jump/dodge starts from `:4125` onward.
- MiMITA world solver: `src/physics/physical-entity.cpp:210-280`, `:380-550`.
- MiMITA car-ball: `src/physics/physical-entity.cpp:3191-3323`; event/contact reporting starts `:3421`.
- MiMITA drag/integration: `src/physics/physical-entity.cpp:1718-1737`; profile note `src/physics/physical-entity.h:187-195`.
- RocketSim car order and controls: `C:/mimita-reference/rocketsim/src/Sim/Car/Car.cpp:_PreTickUpdate`, `_UpdateWheels`, `_UpdateJump`, `_UpdateDoubleJumpOrFlip` (re-resolve line numbers from pinned checkout).
- RocketSim ball: `C:/mimita-reference/rocketsim/src/Sim/Ball/Ball.cpp` (exact subroutine/line extraction remains to do).
- Bullet: vendored RocketSim `libsrc` fork; `btVehicleRL.cpp` and `btRaycastVehicle.cpp`; exact upstream SHA unresolved.

## Decision record for this research activation

Decision: preserve and extend source-level parity findings in this directory; do not change physics code, configs, builds, or runtime processes. Use RocketSim as first deterministic source comparator; keep Bullet as its underlying solver reference; treat CatSim as a candidate independent differential oracle after revision/source access is restored.
Rationale: current evidence shows substantial native implementation already exists, including warm-start and multiple solver stages; the highest-value next work is formula-level isolation rather than importing a second engine. CatSim's public README reports empirical exact replay results, but that claim is not a substitute for pinned source and matching initial-state data.
Falsifier: a pinned, repeatable comparison demonstrates the native contact/vehicle owners cannot meet the accepted scenario set after bounded algorithm fixes, while a Bullet/RocketSim-adapted candidate passes those same scenarios within the performance budget.

## Addendum: scalar differential pass (2026-12-13)

See [`source-differential-2026-12-13.md`](source-differential-2026-12-13.md) and the reproducible Python source reductions in `experiments/physics_differential.py`. The deterministic sweep covers 1,728 suspension states, 32,768 wheel-ray patterns, 2,000 matched-input friction impulses, and 600 friction-curve states. It confirms the low-dot relative-velocity branch mismatch, outer-ray wheel-count differences, conditional algebraic parity in the lateral impulse magnitude, a distinct effective-mass lever arm, and friction-curve differences caused by sampling velocity at different points. These are source/formula findings; none proves a current runtime defect. Fixed impulse application order alone is commutative in the scalar experiment. The prioritized native implementation experiments and expected values are recorded in the addendum report.
