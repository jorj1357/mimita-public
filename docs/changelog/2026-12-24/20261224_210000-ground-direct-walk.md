# Task

- Task ID: issue-0192328187b8
- Session ID: work-bb2f5017bd97
- Owner: grounded-direct-walk
- Focus: R-MOVE-GROUND-DIRECT-01
- Summary: Add opt-in direct grounded steering and verify the live movement path.
- Status: Implemented and live flat-probe evidence recorded. External impulse and surface acceptance remain open.
- Date, time, timezone: 2026-12-24 UTC
- Branch: codex/creative-studio
- Base commit: c24bc7c6c6cd6816bf3321683ef17c6cb9e2d27a
- Final commit: uncommitted shared checkout

# Pre-existing changes

Other shared-checkout changes were preserved. The implementation patch below is scoped to this task. Coordination tools also appended evidence to the existing issue and build-friction record and created the recorder-start issue.

# Requested behavior

Grounded walking immediately follows normalized WASD input at ground speed. Airborne turns retain momentum and use Source projection acceleration. Valid landing jumps preserve carry. The direct policy is opt-in through motion.set_policy, with source as the default.

# Decision record

## Change: direct grounded steering

- Problem and observed evidence: issue-0192328187b8, run 20261224_191424 retained 12.116 m/s forward after switching left at 20 m/s. Run 20261224_204530 exposed a camera-relative packet/world-space mismatch in the direct path.
- Options considered:
  1. Increase Source ground acceleration and friction - rejected because perpendicular carry can remain and tuning would alter compatibility behavior.
  2. Overwrite total velocity each tick - rejected because it would erase external impulses and jump carry.
  3. Direct only the walking base velocity and convert direct-mode server input at the boundary - chosen.
- Why this option: It preserves the existing Source default, airborne controller, collision response and protected dash ownership.
- Falsifiable check: A supported ordinary turn should produce at most 0.1 m/s perpendicular velocity after processing. Matched steady client/server horizontal velocity should agree. A jump and air turn should retain the prior horizontal component.
- Rollback: Revert the scoped patch below and remove the probe templates and scenario. Preserve unrelated checkout changes.
- Specification: docs/specs/movement/movement.md, R-MOVE-GROUND-DIRECT-01 and its dated decision log.

# Specification alignment

The shared movement owner handles direct base velocity, early jump resolution, stable support, impulse separation and existing dash protection. The Luau policy validates and replicates ground_direction_mode. The direct-mode server adapter converts packet camera axes into the world-space input expected by the kernel.

# Exact implementation changes

The unified patch below quotes the before and after text with exact line ranges. Added files had no prior text. Context lines are unchanged.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/specs/movement/movement.md` | See patch | See patch | Direct steering or probe evidence | Reverse only this task patch |
| `src/motion/motion-policy.cpp` | See patch | See patch | Direct steering or probe evidence | Reverse only this task patch |
| `src/motion/motion-policy.h` | See patch | See patch | Direct steering or probe evidence | Reverse only this task patch |
| `src/physics/movement/movement-step.cpp` | See patch | See patch | Direct steering or probe evidence | Reverse only this task patch |
| `src/physics/movement/movement-types.h` | See patch | See patch | Direct steering or probe evidence | Reverse only this task patch |
| `src/network/server-players.cpp` | See patch | See patch | Direct steering or probe evidence | Reverse only this task patch |
| `config/world-projects/templates/ground-direct-probe/map.json` | No prior text | See patch | Direct steering or probe evidence | Reverse only this task patch |
| `config/world-projects/templates/ground-direct-probe/scripts/main.luau` | No prior text | See patch | Direct steering or probe evidence | Reverse only this task patch |
| `config/world-projects/templates/ground-direct-probe/template.json` | No prior text | See patch | Direct steering or probe evidence | Reverse only this task patch |
| `config/world-projects/templates/ground-source-probe/map.json` | No prior text | See patch | Direct steering or probe evidence | Reverse only this task patch |
| `config/world-projects/templates/ground-source-probe/scripts/main.luau` | No prior text | See patch | Direct steering or probe evidence | Reverse only this task patch |
| `config/world-projects/templates/ground-source-probe/template.json` | No prior text | See patch | Direct steering or probe evidence | Reverse only this task patch |
| `devscripts/scenarios/ground_direct_probe.json` | No prior text | See patch | Direct steering or probe evidence | Reverse only this task patch |

# Contract / ABI changes

The movement configuration and policy structures gain fields. The serialized policy accepts source or direct, with direct limited to Source movement. Existing policies default to source. The game DLL was rebuilt and published.

# State / schema changes

The optional Luau movement field ground_direction_mode defaults to source. No saved-world migration is required.

# Deleted paths

None.

# Diagnostics

The motion policy activation event reports ground_direction_mode and the policy hash. The scenario captures client input, world direction, grounded state, velocity and server actor state. Result metadata pins and verifies the DLL generation. Input is sampled before the corresponding movement result.

# Validation

- Build: root dev-loop approved request build-request-5a68080704f4 published generation 1559, SHA ac4f3e66f1c583b318190c334c46fd5bbcbd5a0996645d22899f0768cf36a0bd. Build success proves compilation and linking.
- Build postmortem: .dev/build-timings/game-dll-20261224T205238780623Z-92b9da.json. Total 85.812 s against 45 s expected, with 34.169 s changed-source preflight, 33.670 s server-players.cpp compile and 11.395 s link. Evidence appended to issue-7d3dcfd7433b.
- Live: python devscripts/dev-loop.py --scenario-file devscripts/scenarios/ground_direct_probe.json. Run 20261224_205531 passed six event assertions. Both client and server verified generation 1559.
- Result: logs/2026-12-24/20261224_205531/scenario-results/ground_direct_probe-scenario-ground_direct_probe-206e57d9.json.
- Journals: logs/2026-12-24/20261224_205531/client-01/events.jsonl and server-01/events.jsonl.
- Recordings: devscripts/scenarios/user/scenario-20261224_205555-ground-direct-probe.jsonl and scenario-20261224_205658-ground-source-probe.jsonl.
- The scenario opens local projects ground-direct-probe-r5 and ground-source-probe-r5. If absent, create them with worldproject creator_template using the matching ground-direct-probe and ground-source-probe templates before running. Existing projects are preserved.

# Measured evidence

- Baseline: run 20261224_191424, tick 336 retained 12.116 m/s perpendicular. Original Source compatibility probe on generation 1559 retained 6.974 m/s perpendicular at tick 1225.
- Direct: W/A/W/D each commanded for 300 ticks with short gaps. First processed movements at ticks 1393, 1719 and 2047 were aligned at 20 m/s. Reversal at 2507 reached (0,20), diagonal at 2797 reached (-14.142,-14.142) m/s. Among 372 raw grounded samples in the first 1250 frames, maximum perpendicular velocity was 0 m/s.
- Air turn: tick 3002 (0,-20) became (-0.4,-20) at 3003 and (-0.8,-20) at 3004. Dash at 3090 retained 30 m/s horizontal speed. Repeated jumps at 3285, 3341 and 3401 retained 20 m/s horizontal with 7.5 m/s vertical. Release decayed through existing friction.
- Client/server comparison: 503 steady samples matched by server tick and local wish, with five preceding unchanged wish frames. Mean and maximum horizontal velocity differences were 0 m/s. This is a steady-state comparison, not exhaustive prediction replay proof.
- Earlier generation 1558 showed a camera/world coordinate mismatch. Generation 1559 corrects the direct-mode server boundary. Raw grounded flags intermittently drop on the flat probe, so the kernel also recognizes bounded stable world support.

# Regression review

The reported behavior is a requested customization of Source ground steering. The recorder startup issue is tracked separately as issue-80dac2406f13. The source compatibility path remains available.

# Human acceptance

Gameplay feel and visual acceptance remain unreviewed. Knockback, slopes, moving platforms and edge behavior still need dedicated live checks. No claim of full acceptance is made.

# Agent handoff context

Keep issue-0192328187b8 open for the remaining external impulse and surface checks. Use generation 1559 or a newer verified generation and capture the authoritative and predicted states for those cases. Do not repeat the already recorded flat-ground comparison without a relevant change.

# How to reverse

Reverse only the scoped patch below. Added probe files can be removed individually after checking ownership. Preserve all unrelated shared-checkout changes.

# Related feature record

docs/specs/movement/movement.md, R-MOVE-GROUND-DIRECT-01. Issue evidence is on issue-0192328187b8.

# Final landing-transition run

The earlier run used wider jump spacing. The final scenario shortened the two jump delays to 500 ms. Run 20261224_210125 passed all six event assertions with generation 1559. Result logs/2026-12-24/20261224_210125/scenario-results/ground_direct_probe-scenario-ground_direct_probe-36d62775.json. Journals are in the same run's client-01 and server-01 directories.

Final recordings: devscripts/scenarios/user/scenario-20261224_210149-ground-direct-probe.jsonl and scenario-20261224_210249-ground-source-probe.jsonl. The direct recording shows ground contact at tick 3296, jump input at 3297 and vertical velocity 7.5 m/s at 3298 with horizontal carry (0,-20) m/s. The air turn at 2943–2944 changed (0,-20) to (-0.4,-20). Dash at 3023 reached (0,-30). The 547 steady matched client/server samples had mean and maximum horizontal difference 0 m/s. First processed direct turns at 1386, 1697 and 2006 aligned at 20 m/s. Reversal at 2460 reached (0,20), and diagonal at 2739 reached (-14.142,-14.142). The Source comparison retained 6.974 m/s perpendicular at tick 1212. A recorded input can precede its resulting velocity by one row.

# Exact patch

~~~diff
diff --git a/docs/specs/movement/movement.md b/docs/specs/movement/movement.md
index fdd4d2762..b65f2f6dd 100644
--- a/docs/specs/movement/movement.md
+++ b/docs/specs/movement/movement.md
@@ -1637,2 +1637,95 @@ Decision log
   issue-2d5ecc26fffc and context ctx-cf464cfc983c. Check both capture states
   in Payload on mimita-pipes.
+
+## R-MOVE-GROUND-DIRECT-01 - Optional direct grounded steering
+
+Decision log
+
+2026-12-24 - User decision, issue-0192328187b8, ctx-74d910c71183.
+Source ground acceleration retains perpendicular velocity after a direction
+change. Run 20261224_191424 recorded 12.116 m/s of old forward velocity
+at tick 336 after switching left. Keep Source ground behavior as the default
+for existing policies and offer ground_direction_mode = "direct" in the
+Source motion policy. Direct walking sets horizontal base velocity to normalized
+input times the scaled ground speed on grounded ticks with input. Diagonals
+have the same speed as cardinal input. With no input, use existing ground
+friction. Source air acceleration remains the airborne controller.
+
+Resolve a valid jump before direct ground steering, including an immediate
+landing jump. Preserve external impulse as a separate contribution in direct
+mode so walking cannot erase it. Use the existing impulse friction and collision
+paths. Retain dash momentum protection while it is active and use the existing
+collision and surface response for slopes and moving supports. A fresh movement
+direction may take control of protected dash momentum under the existing dash
+rules. Client and server consume the same validated, replicated policy.
+
+Good evidence: on the flat probe, each ordinary grounded input switch reaches
+the desired horizontal base velocity on its first simulation tick, within
+0.1 m/s. Capture input, velocity, grounded state, policy and generation per tick.
+Air turns retain the previous component and add velocity along the wish direction.
+An immediate landing jump retains horizontal carry. Compare dash and knockback
+with walking, release input, test reversals and diagonals, and compare matching
+client/server ticks. Disabled mode must reproduce the existing Source response.
+
+Bad evidence: perpendicular walking velocity exceeds 0.1 m/s on an ordinary
+grounded switch, a valid jump loses carry to ground steering, an external impulse
+is erased by walking, or matching client/server policy and inputs diverge.
+Runtime proof and human feel review remain separate from compilation.
+
+2026-12-24 - Supported contact gaps. Run 20261224_202513 recorded
+alternating raw ground flags on the flat probe while stable ground and world
+contact remained true. At tick 1346 the new direction received air acceleration
+before direct steering at tick 1347. For direct mode, treat one fixed tick of
+lost raw ground with stable world support and nonpositive vertical velocity as
+grounded for walking and valid ground jumps. A real upward jump or loss of world
+contact remains airborne. Verify the first simulated movement after a switch
+and a jump from support, plus walking off an edge.
+
+2026-12-24 - Tick-start support. Gen 1557 run 20261224_203914
+still recorded an occasional air acceleration tick on a direction switch
+before the post-collision ground step. Apply direct walking from tick-start
+support before collision, unless a jump or protected dash owns the velocity.
+Collision remains responsible for clipping movement. Preserve the post-contact
+jump decision for a landing in the same tick. Verify the first processed
+direction change and airborne turns in a new recording.
+
+2026-12-24 - Generation 1558, run 20261224_204530. The direct probe
+reached 20 m/s aligned velocity on the first processed supported movement
+after turns, reversal and diagonal input. The air turn at ticks 3015–3017
+retained -20 m/s forward and added -0.4 then -0.8 m/s sideways. Dash and
+repeated jumps retained horizontal carry. The source comparison retained
+perpendicular velocity. The recorder samples new input before its movement
+result and raw contact flags intermittently drop on this flat map.
+Client/server velocity agreement remains unproven. A same-server-tick and
+wish comparison includes large sign differences in the server velocity field.
+Verify the authoritative movement state and sampling alignment, then test
+knockback, slopes and moving platforms before accepting the rule.
+
+2026-12-24 - Coordinate boundary. In run 20261224_204530, the client
+recorded world-space movement while the server consumed camera-relative
+packet axes as world-space movement. At yaw -90 degrees, forward maps to
+world (0,-1). Convert direct-mode server commands using the packet camera
+basis before the shared kernel. Preserve camera-relative input in the server
+input owner for subsequent fallback commands. Source compatibility mode
+keeps its existing path. Verify matched world directions and velocity on
+both sides with the pinned live run.
+
+2026-12-24 - Generation 1559, run 20261224_205531. After converting
+camera-relative packet input at the server boundary, 503 steady samples
+matched by server tick and input had 0 m/s horizontal velocity difference.
+The direct probe reached 20 m/s aligned on the first processed movement
+after turns and reversal, and 14.142 m/s on each diagonal axis. The air
+turn at ticks 3002–3003 retained -20 m/s forward and added -0.4 m/s
+sideways. Dash reached -30 m/s and repeated jumps retained -20 m/s.
+The source comparison retained 6.974 m/s perpendicular at tick 1225.
+Raw ground flags intermittently drop on the flat map. Capture input is
+sampled before its movement result. Knockback, slopes, moving platforms,
+and human feel remain to be verified.
+
+2026-12-24 - Landing transition, run 20261224_210125, generation 1559.
+The tightened jump probe recorded ground contact at tick 3296, jump input
+at 3297, and vertical velocity 7.5 m/s at 3298 with horizontal carry
+of 20 m/s. The direct turn samples reached aligned velocity on the next
+processed tick. A separate 547-sample steady client/server comparison
+recorded zero horizontal velocity difference. Input and velocity in a
+recorder row can straddle the simulation step.
diff --git a/src/motion/motion-policy.cpp b/src/motion/motion-policy.cpp
index a31c492c2..3fee883d6 100644
--- a/src/motion/motion-policy.cpp
+++ b/src/motion/motion-policy.cpp
@@ -201,4 +201,16 @@ bool parseMovement(const json& spec, MotionMovementPolicy& out,
         return false;
     }
+    if (!readString(spec, "ground_direction_mode", out.groundDirectionMode, "movement", error)) return false;
+    out.groundDirectionMode = lower(out.groundDirectionMode);
+    if (out.groundDirectionMode != "source" && out.groundDirectionMode != "direct")
+    {
+        error = "movement.ground_direction_mode must be source or direct";
+        return false;
+    }
+    if (out.groundDirectionMode == "direct" && out.mode != "source")
+    {
+        error = "movement.ground_direction_mode direct requires source mode";
+        return false;
+    }
     if (!readNumber(spec, "ground_speed", out.groundSpeed, 0.5f, 60.0f, true, "movement", error)) return false;
     if (!readNumber(spec, "ground_acceleration", out.groundAcceleration, 0.0f, 5000.0f, true, "movement", error)) return false;
@@ -622,4 +634,5 @@ json policyToPayload(const MotionPolicy& policy)
         payload["movement"] = {
             {"mode", m.mode},
+            {"ground_direction_mode", m.groundDirectionMode},
             {"ground_speed", m.groundSpeed},
             {"air_speed", m.airSpeed},
@@ -779,4 +792,5 @@ void emitActivated(const MotionPolicy& policy, const char* source,
         {"movement_enabled", policy.movement.enabled},
         {"movement_mode", policy.movement.mode},
+        {"ground_direction_mode", policy.movement.groundDirectionMode},
         {"ground_speed", policy.movement.groundSpeed},
         {"crouch_speed", policy.movement.crouchSpeed},
@@ -1003,4 +1017,5 @@ void applyMovementOverlay(MovementConfig& config)
     else
         config.walkMode = MovementWalkMode::Override;
+    config.directGroundDirection = m.groundDirectionMode == "direct";
     config.groundSpeed = m.groundSpeed;
     config.airSpeed = m.airSpeed;
diff --git a/src/motion/motion-policy.h b/src/motion/motion-policy.h
index 00d9dcf30..8b8db14f7 100644
--- a/src/motion/motion-policy.h
+++ b/src/motion/motion-policy.h
@@ -27,4 +27,5 @@ struct MotionMovementPolicy
     bool enabled = false;
     std::string mode = "source";
+    std::string groundDirectionMode = "source";
     float groundSpeed = 20.0f;
     float airSpeed = 20.0f;
diff --git a/src/network/server-players.cpp b/src/network/server-players.cpp
index 8a3652e59..4490c0305 100644
--- a/src/network/server-players.cpp
+++ b/src/network/server-players.cpp
@@ -1758,4 +1758,18 @@ void simulatePlayer(ServerPlayer& p, const HeadlessWorld& world)
             : makeCurrentRuntimeMovementConfig();
         LuauMotionPolicy::applyMovementOverlay(cfg);
+        // R-MOVE-GROUND-DIRECT-01: input packets carry camera-relative axes.
+        // The shared movement kernel consumes world-space directions.
+        const glm::vec2 packetWish = p.input.wish;
+        if (cfg.directGroundDirection)
+        {
+            glm::vec2 forward(cmd.horizontalCameraForward.x,
+                              cmd.horizontalCameraForward.y);
+            const float length = glm::length(forward);
+            forward = length > 0.0001f
+                ? forward / length : movementHorizontalForwardFromYaw(cmd.lookYaw);
+            const glm::vec2 right(forward.y, -forward.x);
+            cmd.moveAxes = movementClampUnitOrZero(
+                right * cmd.moveAxes.x + forward * cmd.moveAxes.y);
+        }
         MovementState state = movementStateFromServerPlayer(p);
         const MovementConfig effectiveCfg =
@@ -1783,4 +1797,7 @@ void simulatePlayer(ServerPlayer& p, const HeadlessWorld& world)
             state, cmd, effectiveCfg, collision, SERVER_DT, preEvents);
         applyMovementStateToServerPlayer(stepResult.state, p);
+        // Keep the input owner in packet coordinates for fallback commands.
+        if (cfg.directGroundDirection)
+            p.input.wish = packetWish;
         p.clientStateUpdated = false;
         LuauMotionPolicy::maybeEmitMovementSample(
diff --git a/src/physics/movement/movement-step.cpp b/src/physics/movement/movement-step.cpp
index 7330c76ce..9b14091f8 100644
--- a/src/physics/movement/movement-step.cpp
+++ b/src/physics/movement/movement-step.cpp
@@ -1286,5 +1286,6 @@ void applySourceExternalImpulse(MovementState& state,
     glm::vec2 extXY(ext.x, ext.y);
     const float impulseSpeed = glm::length(extXY);
-    if (impulseSpeed > config.maximumExternalImpulseSpeed && impulseSpeed > 0.0f) {
+    if ((!config.directGroundDirection || config.maximumExternalImpulseSpeed > 0.0f) &&
+        impulseSpeed > config.maximumExternalImpulseSpeed && impulseSpeed > 0.0f) {
         extXY *= config.maximumExternalImpulseSpeed / impulseSpeed;
         ext.x = extXY.x;
@@ -1316,4 +1317,19 @@ void applySourceGround(MovementState& state,
         frictionAmount *= config.landingOverspeedBleed;
 
+    // R-MOVE-GROUND-DIRECT-01: ordinary walking owns base XY only.
+    // Protected dash velocity and external impulse retain their existing owners.
+    const glm::vec2 wish = movementClampUnitOrZero(command.moveAxes);
+    if (config.directGroundDirection && movementHasMoveInput(wish) &&
+        !state.dashMomentumProtection.active)
+    {
+        vel = movementNormalizeDirectionOrZero(wish) * maxSpeed;
+        state.baseVelocity.x = vel.x;
+        state.baseVelocity.y = vel.y;
+        if (config.groundSnap &&
+            std::fabs(state.baseVelocity.z) <= config.velocityClipEpsilon)
+            state.baseVelocity.z = 0.0f;
+        return;
+    }
+
     // PM_Friction (horizontal only, every grounded tick).
     float speed = glm::length(vel);
@@ -1329,5 +1345,4 @@ void applySourceGround(MovementState& state,
 
     // PM_Accelerate along wishdir (wishspeed capped to maxspeed).
-    const glm::vec2 wish = movementClampUnitOrZero(command.moveAxes);
     if (movementHasMoveInput(wish)) {
         const glm::vec2 wishDir = movementNormalizeDirectionOrZero(wish);
@@ -1419,5 +1434,12 @@ void applySourceAir(MovementState& state,
     state.airDebug.cappedWishSpeed = wishspd;
 
-    state.airDebug.currentSpeed = glm::dot(vel, wishDir);
+    const glm::vec2 projectedVelocity = config.directGroundDirection
+        ? vel + glm::vec2(state.externalImpulse) : vel;
+    if (config.directGroundDirection)
+    {
+        state.airDebug.horizontalVelocity = projectedVelocity;
+        state.airDebug.horizontalSpeed = glm::length(projectedVelocity);
+    }
+    state.airDebug.currentSpeed = glm::dot(projectedVelocity, wishDir);
     if (state.airDebug.horizontalSpeed <= 0.1f)
         return; // MiMITA Source contract: air input cannot launch from rest.
@@ -1472,4 +1494,15 @@ void applySourceAir(MovementState& state,
 }
 
+// R-MOVE-GROUND-DIRECT-01: collision can omit the raw ground flag for
+// one tick while the actor remains on the same world support.
+bool sourceDirectGrounded(const MovementState& state, const MovementConfig& config,
+                          float dt)
+{
+    return state.ground.onGround ||
+        (config.directGroundDirection && state.ground.stableOnGround &&
+         state.ground.hasWorldContact && state.baseVelocity.z <= 0.0f &&
+         state.ground.groundLostTimerSeconds <= dt * 1.01f);
+}
+
 // Dispatcher: runs the Source step every tick (friction even with no input).
 void applySourceMovement(MovementState& state,
@@ -1486,7 +1519,8 @@ void applySourceMovement(MovementState& state,
             std::max(0.0f, state.dash.dashGraceTimerSeconds - dt);
 
-    const bool jumpingNow = state.ground.onGround &&
+    const bool grounded = sourceDirectGrounded(state, config, dt);
+    const bool jumpingNow = grounded &&
         (command.jumpPressed || (config.autoBhopEnabled && command.jumpHeld));
-    if (state.ground.onGround && !jumpingNow) {
+    if (grounded && !jumpingNow) {
         state.airDebug.branch = MovementAirDebug::Branch::Ground;
         state.airDebug.hasInput = movementHasMoveInput(command.moveAxes);
@@ -1638,5 +1672,6 @@ void applyBasicFriction(MovementState& state,
         const float frictionOverride =
             std::clamp(state.dash.frictionOverride, 0.0f, 1.0f);
-        if (config.impulseFrictionMode == MovementImpulseFrictionMode::Source)
+        if (config.directGroundDirection ||
+            config.impulseFrictionMode == MovementImpulseFrictionMode::Source)
             applySourceExternalImpulse(state, config, dt);
         else
@@ -1687,5 +1722,14 @@ void applyPreCollisionBasicMovement(MovementState& state,
     // separate-tank decay behavior (impulse_friction_mode / external_impulse_decay
     // / impulse_carry_seconds in the movement preset), restoring the old tests.
-    if (config.walkMode != MovementWalkMode::Compose)
+    // Direct steering keeps horizontal impulses separate from walking.
+    // Vertical impulse still enters base velocity so gravity integrates it.
+    if (config.walkMode == MovementWalkMode::Source && config.directGroundDirection)
+    {
+        state.baseVelocity.z += state.externalImpulse.z / std::max(
+            0.0001f, config.externalImpulseResistanceMultiplier);
+        state.externalImpulse.z = 0.0f;
+    }
+    if (config.walkMode != MovementWalkMode::Compose &&
+        !(config.walkMode == MovementWalkMode::Source && config.directGroundDirection))
     {
         const float impulseResistance = std::max(
@@ -1713,4 +1757,31 @@ void applyPreCollisionBasicMovement(MovementState& state,
     }
 
+    // R-MOVE-GROUND-DIRECT-01: steer from support at the start of the tick.
+    // A collision can lose its raw ground flag for one tick on a flat floor.
+    // Leave jump and dash velocity to their existing action owners.
+    const bool jumpRequested = command.jumpPressed ||
+        (command.jumpHeld && (!state.jump.jumpHeldPreviously || config.autoBhopEnabled)) ||
+        state.jump.jumpIntentTimerSeconds > 0.0f;
+    const float dt = movementClampStepDelta(fixedDt, config);
+    if (config.walkMode == MovementWalkMode::Source && config.directGroundDirection &&
+        sourceDirectGrounded(state, config, dt) && !jumpRequested &&
+        !command.dashPressed && !state.dashMomentumProtection.active &&
+        movementHasMoveInput(command.moveAxes))
+    {
+        MovementConfig walkConfig = config;
+        if (command.crouchHeld)
+        {
+            const float crouchSpeed = LuauMotionPolicy::crouchSpeedOverride();
+            if (crouchSpeed > 0.0f)
+            {
+                walkConfig.groundSpeed = std::min(walkConfig.groundSpeed, crouchSpeed);
+                if (walkConfig.sourceMaxSpeed > 0.0f)
+                    walkConfig.sourceMaxSpeed =
+                        std::min(walkConfig.sourceMaxSpeed, crouchSpeed);
+            }
+        }
+        applySourceGround(state, command, walkConfig, dt);
+    }
+
     state.previousMoveAxes = state.lastInputMoveAxes;
     state.lastInputMoveAxes = movementClampUnitOrZero(command.moveAxes);
@@ -1809,8 +1880,24 @@ static MovementStepResult applyPostCollisionMovementInternal(
             applyBasicExternalImpulseControl(state, command);
         }
-    } else if (specialMovementEnabled && !sourceMode) {
+    } else if (specialMovementEnabled && (!sourceMode || config.directGroundDirection)) {
         updateDashMomentumProtectionForWalk(state, command);
     }
 
+    // Resolve a valid jump before direct ground steering can replace carry.
+    // The normal jump pass below still handles all other cases.
+    const bool earlyJump = sourceMode && config.directGroundDirection &&
+        sourceDirectGrounded(state, config, dt) &&
+        (command.jumpPressed || (command.jumpHeld && !state.jump.jumpHeldPreviously) ||
+         (config.autoBhopEnabled && command.jumpHeld) ||
+         state.jump.jumpIntentTimerSeconds > 0.0f);
+    if (earlyJump)
+    {
+        const bool rawGrounded = state.ground.onGround;
+        state.ground.onGround = true;
+        applyBasicJump(state, command, config, dt, &events);
+        if (!events.didGroundJump)
+            state.ground.onGround = rawGrounded;
+    }
+
     // Luau-authored policy crouch speed (metres/second). Applied in the shared
     // kernel so client prediction and server authority use the same value.
@@ -1845,5 +1932,6 @@ static MovementStepResult applyPostCollisionMovementInternal(
     if (specialMovementEnabled)
         applySpecialMovementPostCollision(state, command, config, dt, events);
-    applyBasicJump(state, command, config, dt, &events);
+    if (!earlyJump)
+        applyBasicJump(state, command, config, dt, &events);
     if (!sourceMode)
         applyBasicFrictionOverrideRecovery(state, command);
diff --git a/src/physics/movement/movement-types.h b/src/physics/movement/movement-types.h
index 5750f73b5..44529a388 100644
--- a/src/physics/movement/movement-types.h
+++ b/src/physics/movement/movement-types.h
@@ -593,4 +593,6 @@ struct MovementConfig {
 
     MovementWalkMode walkMode = MovementWalkMode::Override;
+    // Optional direct ground steering for Source movement.
+    bool directGroundDirection = false;
     // Keep the legacy replacement behavior as the built-in fallback. Presets
     // can opt into additive jumps explicitly (the active Source preset does).

--- /dev/null
+++ b/config/world-projects/templates/ground-direct-probe/map.json
@@ -0,0 +1,120 @@
+{
+  "schema_version": 1,
+  "bomb_sites": [],
+  "bomb": {
+    "plant_seconds": 3.0,
+    "defuse_seconds": 5.0,
+    "explosion_seconds": 40.0
+  },
+  "entities": [
+    {
+      "id": "spawn_player",
+      "name": "Aim Trainer Spawn",
+      "type": "spawnpoint",
+      "position": [
+        0,
+        0,
+        2
+      ],
+      "size": [
+        1,
+        1,
+        1
+      ],
+      "yaw": 0,
+      "radius": 1,
+      "enabled": true,
+      "visible": true,
+      "tag": "player_spawn"
+    }
+  ],
+  "blocks": [
+    {
+      "id": "floor_main",
+      "name": "Matte Black Floor",
+      "shape": "box",
+      "position": [
+        0,
+        0,
+        -0.25
+      ],
+      "size": [
+        2048,
+        2048,
+        0.5
+      ],
+      "rotationEuler": [
+        0,
+        0,
+        0
+      ],
+      "material": "assets/textureshq/aimtrainer_black.png",
+      "faces": [
+        "",
+        "",
+        "",
+        "",
+        "",
+        ""
+      ],
+      "face_uv_scale": [
+        0.0,
+        0.0,
+        0.0,
+        0.0,
+        0.0,
+        0.0,
+        0.0,
+        0.0,
+        0.0,
+        0.0,
+        0.0,
+        0.0
+      ],
+      "uv_scale": [
+        1.0,
+        1.0
+      ],
+      "color": [
+        0.018,
+        0.018,
+        0.022,
+        1
+      ],
+      "opacity": 1.0,
+      "enabled": true,
+      "collision": true,
+      "anchored": true,
+      "tags": [],
+      "material_preset": "",
+      "profile": []
+    }
+  ],
+  "environment": {
+    "present": true,
+    "daynight_enabled": false,
+    "ambient_color": [
+      1.0,
+      1.0,
+      1.0
+    ],
+    "ambient_intensity": 1.25,
+    "fog_enabled": true,
+    "fog_color": [
+      0.0,
+      0.0,
+      0.0
+    ],
+    "fog_start_m": 25.0,
+    "fog_end_m": 80.0,
+    "fog_density": 0.015,
+    "fog_density_mode": false,
+    "rain_enabled": false,
+    "skybox_enabled": false,
+    "skybox_folder": "blue",
+    "start_hour": 12.0,
+    "cycle_seconds": 240.0,
+    "day_intensity": 1.0,
+    "night_intensity": 0.5
+  }
+}

--- /dev/null
+++ b/config/world-projects/templates/ground-direct-probe/scripts/main.luau
@@ -0,0 +1,19 @@
+-- @bind world
+-- @capabilities motion.set_policy
+-- R-MOVE-GROUND-DIRECT-01: flat-ground and airborne policy probe.
+mimita.motion.set_policy({
+    movement = {
+        mode = "source",
+        ground_direction_mode = "direct",
+        ground_speed = 20.0,
+        ground_acceleration = 7.0,
+        friction = 6.0,
+        air_acceleration = 1.2,
+        air_max_wishspeed = 1.2,
+        air_speed_gain_multiplier = 1.0,
+        jump_velocity = 7.5,
+        gravity = -20.0,
+        auto_bhop = true,
+        dash = true,
+    },
+})

--- /dev/null
+++ b/config/world-projects/templates/ground-direct-probe/template.json
@@ -0,0 +1,19 @@
+{
+  "template_id": "ground-direct-probe",
+  "version": 1,
+  "title": "Ground Direction Probe",
+  "description": "Flat movement policy verification arena.",
+  "map": "map.json",
+  "scripts": [
+    {
+      "script_id": "main",
+      "path": "scripts/main.luau",
+      "kind": "world",
+      "context": "server",
+      "api_version": "1",
+      "capabilities": [
+        "motion.set_policy"
+      ]
+    }
+  ]
+}

--- /dev/null
+++ b/config/world-projects/templates/ground-source-probe/map.json
@@ -0,0 +1,120 @@
+{
+  "schema_version": 1,
+  "bomb_sites": [],
+  "bomb": {
+    "plant_seconds": 3.0,
+    "defuse_seconds": 5.0,
+    "explosion_seconds": 40.0
+  },
+  "entities": [
+    {
+      "id": "spawn_player",
+      "name": "Aim Trainer Spawn",
+      "type": "spawnpoint",
+      "position": [
+        0,
+        0,
+        2
+      ],
+      "size": [
+        1,
+        1,
+        1
+      ],
+      "yaw": 0,
+      "radius": 1,
+      "enabled": true,
+      "visible": true,
+      "tag": "player_spawn"
+    }
+  ],
+  "blocks": [
+    {
+      "id": "floor_main",
+      "name": "Matte Black Floor",
+      "shape": "box",
+      "position": [
+        0,
+        0,
+        -0.25
+      ],
+      "size": [
+        2048,
+        2048,
+        0.5
+      ],
+      "rotationEuler": [
+        0,
+        0,
+        0
+      ],
+      "material": "assets/textureshq/aimtrainer_black.png",
+      "faces": [
+        "",
+        "",
+        "",
+        "",
+        "",
+        ""
+      ],
+      "face_uv_scale": [
+        0.0,
+        0.0,
+        0.0,
+        0.0,
+        0.0,
+        0.0,
+        0.0,
+        0.0,
+        0.0,
+        0.0,
+        0.0,
+        0.0
+      ],
+      "uv_scale": [
+        1.0,
+        1.0
+      ],
+      "color": [
+        0.018,
+        0.018,
+        0.022,
+        1
+      ],
+      "opacity": 1.0,
+      "enabled": true,
+      "collision": true,
+      "anchored": true,
+      "tags": [],
+      "material_preset": "",
+      "profile": []
+    }
+  ],
+  "environment": {
+    "present": true,
+    "daynight_enabled": false,
+    "ambient_color": [
+      1.0,
+      1.0,
+      1.0
+    ],
+    "ambient_intensity": 1.25,
+    "fog_enabled": true,
+    "fog_color": [
+      0.0,
+      0.0,
+      0.0
+    ],
+    "fog_start_m": 25.0,
+    "fog_end_m": 80.0,
+    "fog_density": 0.015,
+    "fog_density_mode": false,
+    "rain_enabled": false,
+    "skybox_enabled": false,
+    "skybox_folder": "blue",
+    "start_hour": 12.0,
+    "cycle_seconds": 240.0,
+    "day_intensity": 1.0,
+    "night_intensity": 0.5
+  }
+}

--- /dev/null
+++ b/config/world-projects/templates/ground-source-probe/scripts/main.luau
@@ -0,0 +1,19 @@
+-- @bind world
+-- @capabilities motion.set_policy
+-- R-MOVE-GROUND-DIRECT-01: flat-ground and airborne policy probe.
+mimita.motion.set_policy({
+    movement = {
+        mode = "source",
+        ground_direction_mode = "source",
+        ground_speed = 20.0,
+        ground_acceleration = 7.0,
+        friction = 6.0,
+        air_acceleration = 1.2,
+        air_max_wishspeed = 1.2,
+        air_speed_gain_multiplier = 1.0,
+        jump_velocity = 7.5,
+        gravity = -20.0,
+        auto_bhop = true,
+        dash = true,
+    },
+})

--- /dev/null
+++ b/config/world-projects/templates/ground-source-probe/template.json
@@ -0,0 +1,19 @@
+{
+  "template_id": "ground-source-probe",
+  "version": 1,
+  "title": "Source Ground Direction Probe",
+  "description": "Flat movement policy verification arena.",
+  "map": "map.json",
+  "scripts": [
+    {
+      "script_id": "main",
+      "path": "scripts/main.luau",
+      "kind": "world",
+      "context": "server",
+      "api_version": "1",
+      "capabilities": [
+        "motion.set_policy"
+      ]
+    }
+  ]
+}

--- /dev/null
+++ b/devscripts/scenarios/ground_direct_probe.json
@@ -0,0 +1,349 @@
+{
+  "schema_version": 1,
+  "id": "ground_direct_probe",
+  "description": "R-MOVE-GROUND-DIRECT-01: flat ground direction, reversal, diagonal, release, jump and dash recording.",
+  "launch": {
+    "profile": "rpg-grasslands",
+    "launch_mode": "82",
+    "map": "grasslands",
+    "visibility": "visible",
+    "run_scope": "isolated",
+    "reuse_matching_run": false
+  },
+  "steps": [
+    {
+      "id": "create_probe",
+      "command": "worldproject",
+      "args": [
+        "open",
+        "ground-direct-probe-r5"
+      ],
+      "delay_ms_after": 3000,
+      "timeout_seconds": 75
+    },
+    {
+      "id": "play",
+      "command": "mapeditor",
+      "args": [
+        "play_local",
+        "ground-direct-probe-r5"
+      ],
+      "delay_ms_after": 15000,
+      "timeout_seconds": 75
+    },
+    {
+      "id": "policy",
+      "wait_for_event": "motion.policy.activated",
+      "where": {
+        "ground_direction_mode": "direct"
+      },
+      "timeout_seconds": 30
+    },
+    {
+      "id": "walk_before_record",
+      "command": "agent.move",
+      "args": [
+        "1",
+        "0",
+        "120"
+      ],
+      "delay_ms_after": 900
+    },
+    {
+      "id": "record_launch",
+      "command": "agent.action",
+      "args": [
+        "jump"
+      ],
+      "delay_ms_after": 250
+    },
+    {
+      "id": "record",
+      "command": "scenario_startrecord",
+      "args": [
+        "ground-direct-probe"
+      ],
+      "delay_ms_after": 800
+    },
+    {
+      "id": "forward",
+      "command": "agent.move",
+      "args": [
+        "1",
+        "0",
+        "300"
+      ],
+      "delay_ms_after": 5100
+    },
+    {
+      "id": "left",
+      "command": "agent.move",
+      "args": [
+        "0",
+        "1",
+        "300"
+      ],
+      "delay_ms_after": 5100
+    },
+    {
+      "id": "forward_again",
+      "command": "agent.move",
+      "args": [
+        "1",
+        "0",
+        "300"
+      ],
+      "delay_ms_after": 5100
+    },
+    {
+      "id": "right",
+      "command": "agent.move",
+      "args": [
+        "0",
+        "-1",
+        "300"
+      ],
+      "delay_ms_after": 5100
+    },
+    {
+      "id": "reversal_start",
+      "command": "agent.move",
+      "args": [
+        "1",
+        "0",
+        "120"
+      ],
+      "delay_ms_after": 2050
+    },
+    {
+      "id": "reverse",
+      "command": "agent.move",
+      "args": [
+        "-1",
+        "0",
+        "120"
+      ],
+      "delay_ms_after": 2050
+    },
+    {
+      "id": "diagonal_start",
+      "command": "agent.move",
+      "args": [
+        "1",
+        "0",
+        "120"
+      ],
+      "delay_ms_after": 2050
+    },
+    {
+      "id": "diagonal",
+      "command": "agent.move",
+      "args": [
+        "1",
+        "1",
+        "120"
+      ],
+      "delay_ms_after": 2050
+    },
+    {
+      "id": "jump_move",
+      "command": "agent.move",
+      "args": [
+        "1",
+        "0",
+        "120"
+      ],
+      "delay_ms_after": 350
+    },
+    {
+      "id": "jump",
+      "command": "agent.action",
+      "args": [
+        "jump"
+      ],
+      "delay_ms_after": 150
+    },
+    {
+      "id": "air_turn",
+      "command": "agent.move",
+      "args": [
+        "0",
+        "1",
+        "30"
+      ],
+      "delay_ms_after": 650
+    },
+    {
+      "id": "dash_move",
+      "command": "agent.move",
+      "args": [
+        "1",
+        "0",
+        "120"
+      ],
+      "delay_ms_after": 350
+    },
+    {
+      "id": "dash",
+      "command": "agent.action",
+      "args": [
+        "dash"
+      ],
+      "delay_ms_after": 2200
+    },
+    {
+      "id": "bhop_move",
+      "command": "agent.move",
+      "args": [
+        "1",
+        "0",
+        "180"
+      ],
+      "delay_ms_after": 300
+    },
+    {
+      "id": "bhop_jump_1",
+      "command": "agent.action",
+      "args": [
+        "jump"
+      ],
+      "delay_ms_after": 500
+    },
+    {
+      "id": "bhop_jump_2",
+      "command": "agent.action",
+      "args": [
+        "jump"
+      ],
+      "delay_ms_after": 500
+    },
+    {
+      "id": "bhop_jump_3",
+      "command": "agent.action",
+      "args": [
+        "jump"
+      ],
+      "delay_ms_after": 900
+    },
+    {
+      "id": "stop_record",
+      "command": "scenario_endrecord",
+      "args": [],
+      "delay_ms_after": 500
+    },
+    {
+      "id": "source_policy",
+      "command": "worldproject",
+      "args": [
+        "open",
+        "ground-source-probe-r5"
+      ],
+      "delay_ms_after": 3000,
+      "timeout_seconds": 75
+    },
+    {
+      "id": "source_play",
+      "command": "mapeditor",
+      "args": [
+        "play_local",
+        "ground-source-probe-r5"
+      ],
+      "delay_ms_after": 15000,
+      "timeout_seconds": 75
+    },
+    {
+      "id": "source_active",
+      "wait_for_event": "motion.policy.activated",
+      "where": {
+        "ground_direction_mode": "source"
+      },
+      "timeout_seconds": 25
+    },
+    {
+      "id": "source_walk_before_record",
+      "command": "agent.move",
+      "args": [
+        "1",
+        "0",
+        "120"
+      ],
+      "delay_ms_after": 883
+    },
+    {
+      "id": "source_record_launch",
+      "command": "agent.action",
+      "args": [
+        "jump"
+      ],
+      "delay_ms_after": 250
+    },
+    {
+      "id": "source_record",
+      "command": "scenario_startrecord",
+      "args": [
+        "ground-source-probe"
+      ],
+      "delay_ms_after": 800
+    },
+    {
+      "id": "source_forward",
+      "command": "agent.move",
+      "args": [
+        "1",
+        "0",
+        "120"
+      ],
+      "delay_ms_after": 2050
+    },
+    {
+      "id": "source_left",
+      "command": "agent.move",
+      "args": [
+        "0",
+        "1",
+        "120"
+      ],
+      "delay_ms_after": 2050
+    },
+    {
+      "id": "source_stop",
+      "command": "scenario_endrecord",
+      "args": [],
+      "delay_ms_after": 500
+    }
+  ],
+  "assertions": [
+    {
+      "type": "event_present",
+      "event": "motion.policy.activated",
+      "where": {
+        "ground_direction_mode": "direct"
+      }
+    },
+    {
+      "type": "event_present",
+      "event": "scenario.record.started"
+    },
+    {
+      "type": "event_present",
+      "event": "scenario.record.completed"
+    },
+    {
+      "type": "event_absent",
+      "event": "process.crash"
+    },
+    {
+      "type": "event_present",
+      "event": "motion.policy.activated",
+      "where": {
+        "ground_direction_mode": "source"
+      }
+    },
+    {
+      "type": "event_count_at_least",
+      "event": "scenario.record.completed",
+      "minimum": 2
+    }
+  ],
+  "timeout_seconds": 240
+}

~~~
