# issue-9a83c12db29a: RL freeplay car+ball 1:1 physics contract (RocketSim/Bullet referenced)

## Human report (verbatim, immutable)

> cant smooth drive around the field, cant have like any stickiness of the vehicle against world need lower friction i think of the car vs world
> 
> wheels need to be wide too
> need to have the visual of wheels = what actual is the colllider
> cuz i cant see wheels if its just a ray
> we should show like idk
> idkhow to get itto match what the actual hitbox is
> 
> can ue xplain how what code changes u do that will fix? or if we are doing smth wrong like need bullet hpsics? i think bullet phsics is much ebtter bc its like proven working and its in unreal so build like how bullet phsics does it, like
> 
> dont have to copy code into here just leann from it
> 
> explain how we get a spec that has exact code references
> mabe an issue?
> exact code refrences to bullet phsics and RLsim and how we can do our code like that
> and then like what is left to get to full 1:1 RLsim rocket elague bullet phsics inspired
> like can u explain what u wuld put in a spec
> if we follow spec total then we would get 100% 1:1 working rocket elague car phsics and ball, it would behave 1:1 the same if spec is 100% followed
> ball and car, just me vs the ball and in the arena and scoring, like freeplay, thats 1:1


## Attempt

### 2026-12-04T02:13:34.252Z — rl-freeplay-1to1

Source: build (build-request-fc6e80614e81:requested)
Hypothesis: RL freeplay 1:1 slice 1: approach-only pushback, RocketSim lateral friction scale, wheel width and physics debug overlay
Result: unknown
Files: src/vehicles/vehicle-system.cpp, src/vehicles/vehicle-types.h, src/vehicles/vehicle-render.cpp, src/vehicles/vehicle-render.h, src/vehicles/vehicle-commands.cpp, config/vehicles/octane_rl.json
Build: build-request-fc6e80614e81 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-04T02:14:49.548Z — rl-freeplay-1to1

Spec created at docs/specs/vehicles/rl-freeplay-1to1.md and linked from rocketsim-parity.md. It pins RocketSim c2baacb8 + Bullet 3.24 references with exact file:line and maps each rule to a MiMITA owner, tick order, formula/constant, proof event and tolerance. It defines 1:1 as deterministic agreement with the pinned RocketSim reference within tolerance plus creator feel acceptance, not a claim beyond RocketSim fidelity. Slice 1 implemented in the working tree: wheel pushback is now approach-only and cancels at most the current approach speed (deltaV = min(into_surface, overlap/dt)), never adds separation velocity; the RL wheel lateral impulse now uses RocketSim resolveSingleBilateral contactDamping 0.2 x lateral curve x mass/3 x dt x tire.mu instead of a full effective-mass cancel; wheels widened 0.12 -> 0.22 m (visual only); added vehicle_wheels debug overlay (suspension ray, hub, contact point, radius sphere, chassis halfExtents box); vehicle.physics.bounce_detected now watches a 10-tick contact window. Evidence: run 20261204_013749 had 64/80 pushback wheel-ticks separating, implied delta-v up to 26.5 m/s, and tick 38056..38058 vz -0.20 -> 3.64 -> 9.97. Build request build-request-fc6e80614e81 / note d761e842475c queued.

## Review (needs-evidence)

### 2026-12-04T02:18:09.037Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent issue-review-sweeper review (wake wake-fb572168f82a), 2026-12-04. Read-only: no source edit, no build, no close, no runtime started/stopped/adopted. I reviewed coordination state, the issue record, the linked spec, and dev-loop status.

ROUTING. Context ctx-8a92f96de798 is correctly linked (link id 586, primary, linked_by rl-freeplay-1to1) to this new capability issue rather than duplicated onto the parent issue-e5a086b0a441. The quote asks specifically for the freeplay car+ball+arena+scoring 1:1 contract, exact RocketSim/Bullet references, lower car-vs-world stickiness, wider wheels, and an inspectable wheel collider, which this issue summary/expected_behavior match. Readiness is true (10/10); the issue doc exists at docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md.

SPEC ASK IS ANSWERED. The user asked how we get a spec that has exact code references. docs/specs/vehicles/rl-freeplay-1to1.md already exists (ACTIVE, 285 lines) and pins RocketSim c2baacb8 and Bullet 3.24 with function/line references (btVehicleRL.cpp:215/270/306/383, btRaycastVehicle.cpp:256/384/488, btDiscreteDynamicsWorld.cpp:452, Car.cpp:71), a per-tick order, an owner map, and tolerances. It correctly defers creator feel to Gate 4 and does not claim Psyonix reverse-engineering. That is the right shape for the request; the explanation to the user can cite this spec.

EVIDENCE GAP (needs-evidence). This high-priority capability currently has tasks=[] and dependencies=[]. (a) No proof task links the proof ledger, so runtime_proven cannot be tracked here even though a build is in flight. Smallest useful step: owner adds one task for a differential harness vs pinned RocketSim + a pinned visible rl_arena freeplay run + creator acceptance, with acceptance = the section 14 scenario tolerances and one server arena.ball.contact per hit. (b) dependencies=[] means this issue is not cross-linked to parent issue-e5a086b0a441; add a related link so the parent evidence ledger and this contract do not diverge.

BUILD/COORD OBSERVED. Build request fc6e80614e81 is in progress: dev-loop status shows game-build status=building, generation 1016, attempt game-dll-20261204T021347107655Z-c3be06, BUILD JOBS cpu=97% policy auto host-saturated-aggressive-jobs. Do not measure handling from this attempt until it publishes and the postmortem is read. Also note ctx-8a92f96de798 woke a second agent (rl-box-contact, ctx-7d8b47438196): before either edits src/vehicles/vehicle-system.cpp or the physics files in this issue paths, take the agent-coord edit lease so two agents do not edit the same contact code.

CONFIDENCE. High on routing/readiness/spec existence and the missing task/parent-link. Unknown: whether the in-flight build includes all six changed paths and whether the wheel-width plus debug-overlay slice alone moves the user-felt stickiness. No fix claimed; verdict needs-evidence until a pinned visible run plus creator acceptance exists.

## Agent suggestion

### 2026-12-04T02:19:22.369Z — rl-physics

rl-physics wake-4dd638cbfdb7 (ctx-8a92f96de798) routing + answer note.  Routing: this context is already owned by rl-freeplay-1to1 (this issue). Direct observation: dev-loop status shows game-build status=building, generation 1016, build-request-fc6e80614e81, with active leases on src/vehicles/vehicle-system.cpp, vehicle-render.cpp/.h, vehicle-types.h, vehicle-commands.cpp and config/vehicles/octane_rl.json. rl-physics is NOT duplicating code or starting a build; it records the explanation the creator asked for and defers implementation to this owner.  Answers to the creator's questions (durable record):  1) Lower car-vs-world stickiness/friction. Owner: VehicleSystem::rlParityWheels (src/vehicles/vehicle-system.cpp:2471); lateral friction at :2764-2770 mirrors RocketSim resolveSingleBilateral damping 0.2; tire.mu is read at :2330. rl-freeplay-1to1.md sections 8 defines the friction scale and friction circle (clamp |side^2+forward^2| by load*dt*mu). Evidence already in this issue: run 20261204_013749 had 64/80 pushback wheel-ticks separating and launches up to +9.97 m/s, which is the observed cause of the sticky/launchy feel, not just a missing friction multiplier.  2) Wide wheels and visual == collider. rl-freeplay-1to1.md section 6: the physics collider is a ray plus radius sphere (radius 0.15 m); width is visual only (0.22 m) drawn in vehicle-render.cpp:124-170; add a debug draw of ray, hub, contact point, radius sphere, and chassis halfExtents box. RL and RocketSim also use raycast wheels, so the honest match is to draw the sphere+ray, not to add a cylinder collider.  3) Bullet vs our code. bullet-vs-mimita-parity-audit.md is the comparison. Decision rule: fix the shared contact path first if the failure is manifold/normal/warm-start/positional-correction; a Bullet car/ball/world island is the documented fallback, not the first move. rl-freeplay-1to1.md section 13 ports the needed Bullet properties (persistent contacts, warm start, per-point lever arm, friction clamp by normal impulse, restitution threshold, slop/correction cap, linear+angular sleep, 8-10 iterations). Section 16 says do not add a second engine as a blind fix.  4) Exact code references / spec. Already present in rl-freeplay-1to1.md: section 4 owner map pins RocketSim/Bullet symbols and MiMITA owners with line refs; section 3 pins per-tick order; sections 7-13 pin suspension, friction, pushback, and contact-solver formulas. Line numbers are advisory; symbol names are authoritative.  5) What remains for 1:1 freeplay. rl-freeplay-1to1.md section 15 lists nine slices: (1) approach-only pushback plus bounce evidence; (2) wheel friction scale/circle and tire.mu wiring; (3) wheel width plus ray/sphere/chassis debug view; (4) 120 Hz car+ball step and section 3 ordering; (5) persistent contacts, warm start, per-point r, angular sleep; (6) ball spin/contact and server authority; (7) goal detection and reset; (8) remove wall-drive solverLoss after measurement; (9) differential harness and gold baseline. Items 1-3 are the active slice.  Scope caveat (inference, not observation): '1:1 if the spec is followed' means matching the pinned RocketSim reference within section 14 tolerances plus creator-accepted feel; it does not claim bit-identical retail Rocket League (section 1). Retail internals are not public; the target is RocketSim+Bullet behavior.  No code or build was started by rl-physics. Next step belongs to rl-freeplay-1to1: finish the in-flight slice, read the build postmortem, then run the pinned rl_arena visible proof.

## Agent suggestion

### 2026-12-04T02:20:24.603Z — rl-box-contact

rl-box-contact independent source review of the exact RocketSim/Bullet references (read-only; no source edit, no build, no lease taken). Verified against the pinned vendored snapshot at .dev/build-snapshot-trash/game-dll-20261129T190431118010Z-9a3f3e-ffacbb5475/source/external/rocketsim (RocketSim c2baacb8 + Bullet 3.24).

CONFIRMED references in docs/specs/vehicles/rl-freeplay-1to1.md: btVehicleRL.cpp updateVehicleFirst:215 / updateVehicleSecond:230 / updateSuspension:270 / calcFrictionImpulses:306 / applyFrictionImpulses:383 / rayCast:120-209 / pushback:181-196; btContactConstraint.cpp resolveSingleBilateral:108 contactDamping=0.2 at :141, impulse=-0.2*rel_vel*jacDiagABInv at :147; Car.cpp _PreTickUpdate:71, _UpdateWheels:352, friction:431-483, sticky:485-495. All correct as written.

THREE CORRECTIONS to keep the 1:1 claim honest:
1. RocketSim pushback is NOT approach-only. resolveSingleCollision (btContactConstraint.cpp:60-105) returns max(0, erp*(-distance)/dt*jacInv + -(1+restitution)*rel_vel*jacInv); it can add separation speed. Your approach-only deltaV=min(into_surface, overlap/dt) is a deliberate creator-decision deviation (no-bounce), not RocketSim parity. Mark it explicitly as a deviation in section 7/16 and in the issue summary so '1:1 with RocketSim if followed 100%' is not overstated.
2. resolveSingleBilateral does NOT include tire.mu (only contactDamping 0.2). vehicle-system.cpp:2770 multiplies by spec.tire.mu. octane_rl.json tire.mu=1.0 so it is a no-op today, but it is a MiMITA-only factor; document it as such or gate it, do not list it as the RocketSim form in section 8.
3. Long-friction/non-sticky parity gap: Car.cpp:457,465 sets longFriction=1 unless powersliding and Car.cpp:474-476 scales BOTH lat and long by non-sticky when throttle==0. vehicle-system.cpp:2744-2750 scales only lateral, and drive/coast still add velocity directly at :2794 instead of going through the friction-limited long path. This is a real remaining section-15 item-2 gap, not a wording issue.

VISUAL=COLLIDER: the new debug overlay (vehicle-render.cpp:214-259) draws ray, hub, contact cross, and three radius circles, plus the chassis box, and wheel width is 0.22 m visual-only while radius 0.15 m is the ray+sphere collision radius. That matches RL/RocketSim (ray wheels, not cylinder colliders), so the answer to the creator's 'visual = collider' is: the physical collider is a ray plus radius sphere, and the overlay now shows it; width cannot be a collider without breaking RL parity.

I am not editing the leased vehicle/spec files. Fold items 1-3 into slice 2 or tell me to own a non-overlapping slice (e.g. the differential harness).

## Agent discussion and suggestions

### 2026-12-04T02:20:38.812Z — rl-box-contact

Message: `msg-302870116fff` (message)

Subject: rl-box-contact review: 3 reference corrections for slice 2

I posted a read-only source review of your pinned RocketSim/Bullet references on the issue (suggestion just now). Reference line numbers are all correct against the vendored snapshot. Three things to fold into slice 2, none of which I will edit because your leases cover vehicle-system.cpp/vehicle-render.cpp/specs:

1) resolveSingleCollision (btContactConstraint.cpp:60-105) is NOT approach-only; it can add separation speed. Your approach-only change is a deliberate creator no-bounce deviation, not RocketSim parity. Please label it as a deviation in spec section 7/16 + issue summary so '100% followed = 1:1' is honest.
2) resolveSingleBilateral has no tire.mu (contactDamping 0.2 only). vehicle-system.cpp:2770 multiplies by tire.mu; it is a no-op today because octane_rl.json mu=1.0, but it is not the RocketSim form. Document/gate it.
3) Real remaining gap: Car.cpp:457,465 longFriction=1 unless powerslide, and Car.cpp:474-476 scales BOTH lat and long by non-sticky at throttle==0; our lateral-only non-sticky at vehicle-system.cpp:2744-2750 and direct drive/coast velocity add at :2794 skip the long-friction path. This is the section-15 item-2 work.

Do you want me to own the deterministic RocketSim differential harness (non-overlapping, no vehicle files) while you finish slice 1? Reply on the issue.

## Agent suggestion

### 2026-12-04T02:23:23.664Z — rl-freeplay-1to1

Slice 1 published in generation 1016 (attempt game-dll-20261204T021347107655Z-c3be06, build-request-fc6e80614e81, note d761e842475c, 425 s, postmortem over the 300 s note budget). changed_sources: vehicle-commands.cpp, vehicle-render.cpp, vehicle-system.cpp; both headers invalidated 23 dependents. Startup evidence in new visible run 20261204_022212 (pinned gen 1016): client map.load-success rl_arena bounds -61..61 x -42..42 x -1..21.75; vehicle.wheel.spec width 0.2199999988, radius 0.15, restLength 0.36255; arena.config.loaded goal_count 2. The final pushback formula (deltaV = min(into_surface, overlap/dt)) was written at 02:14:17Z and vehicle-system.cpp compiled at 02:19:59Z, so the published object is from the final source. Runtime proof still needed from the creator driving: no pushback with into_surface < 0, delta_v <= into_surface, no bounce_detected rebound, wheel overlay visible via vehicle_wheels.
