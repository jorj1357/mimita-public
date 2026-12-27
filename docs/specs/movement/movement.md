2026 10 21 1651 jorj todo 
inv
idk
explain this super well
how can we expand to be even bette rlike

matbe even 4d moves 
would be fun 

MiMITA Player Movement Specification
Date: July 21, 2026
Status: Target default movement behavior and migration reference
Scope: Player-controlled movement, collision, touch resets, knockback interaction, prediction, validation, and replication

> ## HARD RULE — NO COOLDOWNS, NO BUFFERS, NO TIMER BALANCING
>
> Movement abilities are immediate. **If the user presses a button, do the thing
> on the tick it is sampled.** There is **no input buffer** (no 150 ms or any
> other press buffer) or cooldown in the default movement path. Default dash,
> down-dash, jump, freeze, walk, air movement, and contact reset are gated only
> by availability and a fresh input edge. Do not add a timer as a substitute
> for a contact, an edge, or an availability flag. A named, explicitly authored
> mode profile may define a jump-repeat delay (Bloodtest capsule locomotion is
> the first such profile); this is an availability rule applied to a fresh
> press, never an input buffer, and it must not affect default movement or
> unrelated presets. That scoped exception is specified in
> `docs/specs/gamemodes/bloodtest.md`.
>
> The hot movement owns the input edge (the key-down transition). The input layer
> only samples raw key state. A buffer or cooldown added to the default path is
> a regression: see `docs/regressions/collisions/dash-down-dash-REG-2026-09-23.md`.

## Ramps, walls, and contact-reset traversal (2026-11-29)

- Any slope angle is valid traversal geometry: **5-85 degrees is a ramp**;
  **90 degrees is a wall**.
- Touching literally anything restores movement abilities (already an invariant
  above). This applies to walls as well as floors.
- An actor MAY dash into or along a wall, jump on it, and chain jumps while
  holding jump to climb it. A rocket jump off a wall is legal.
- There is no angle-based ability gate: the surface normal decides what the
  surface is for steering, not whether movement is allowed.
- NPCs use the same rules. The NPC movement/traversal layer MUST be able to
  select a wall climb, a wall jump, and a wall rocket jump as normal movement,
  not only as a stuck-recovery fallback.
- Decision reference: user chat `ctx-7a75457a993b`; Payload §22 links this
  requirement. Acceptance is event-based: wall contact + repeated jump/dash/
  rocket events and net height gain, with no tunneling.

## Crouch hitbox anchor modes

### R-MOVE-CROUCH-ANCHOR-01 - Selected crouch anchor owns the actor's vertical hit shape

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | shared player/NPC crouch collision and jump-crouch traversal | `docs/specs/movement/movement.md`; shared anchored-capsule geometry, `Player::getCapsule`, `Player::getOBB`, actor-pair collision, and server projectile hit capsules | - | 2026-12-13 |

Numbers: `crouchHeightScale` and `crouchHitboxAnchorMode` in
`config/animations/settings.json`. Modes are integers 1..3. The selected anchor
defaults to mode 3 (top anchored); users may select modes 1..3. The selected anchor
error is at most `0.001 m` at the sampled simulation tick. `Pending:
issue-ca8250fd4846` (event producers and runtime proof).

Good events: `anim.settings.loaded` records `crouch_hitbox_anchor_mode`.
`crouch.capsule` records actor, tick, authority, mode, center Z, bottom Z, top
Z, and anchor error. `crouch.capsule` with `action=jump_launch` records jump
kind and launch velocity; `action=jump_landed` records landing position and
world contact. Client/server geometry samples agree within `0.001 m` for the
same actor and tick. In a mode-3 run, a crouched jump lands on a measured ledge
above the standing-leg obstruction with the same launch velocity as mode 1.

Bad events: `crouch.capsule` with `anchor_error_m > 0.001` or a server/client
pair whose actor/tick geometry differs by more than `0.001 m`; a mode-3 crouch
jump launch velocity that differs from mode 1 under otherwise identical
conditions; or a mode-3 trial blocked by the lower body extent on a ledge the
raised boundary is intended to clear.

Falsifier: the sampled top/bottom do not follow the selected anchor within
`0.001 m`, a consumer uses a different mode at the same tick, mode 3 changes
jump launch strength, or a controlled mode-3 jump+crouch trial cannot clear a
ledge whose obstruction is the standing lower-body extent.

Design:

1. Mode 1 preserves today's behavior: shrink from the top and keep the bottom
   fixed at its pre-crouch world height.
2. Mode 2 shrinks equally from the top and bottom, keeping the vertical
   midpoint fixed.
3. Mode 3 shrinks from the bottom and keeps the top fixed, raising the lower
   collision boundary.
4. The same selected shape and sampled mode drive movement collision,
   prediction/reconciliation, replicated hit volumes, and server damage
   validation. Per-limb hit shapes must follow the same visible crouched pose;
   the capsule fallback must use the same anchor.
5. With jump and crouch held together in mode 3, the raised lower boundary is
   used by the existing jump/contact/step-up path so the player can clear and
   land on higher surfaces. This rule does not silently increase jump launch
   velocity or change the general step-up limit; any such tuning requires an
   explicit measured value and a separate reviewed decision.

Mode 3 is the only mode where crouch+jump uses the raised lower collision
boundary to clear ledges. The anchor change does not modify the configured jump
impulse or resulting launch velocity. The collision geometry may change a
collision-limited trajectory or apex; those are measured outcomes, not a
promise that every jump path remains identical. The mode setting and crouch
shape are sampled from the shared animation runtime settings and consumed by
movement and hit-volume owners.

Decision log:

### 2026-12-27 — Split movement contact/lifecycle from movement state

Decision: Move `MovementLifecycleIdentity`/`sameMovementLifecycle` into
`physics/movement/movement-lifecycle.h` and the canonical contact vocabulary
(`MovementContactKind`, `MovementContactSource`, `MovementShapeKind`,
`MovementSubshape`, `MovementContact`, contact set/history/reset results) into
`physics/movement/movement-contact-types.h`. `movement-types.h` includes both;
`physics-collision.h` forward-declares the contact vocabulary and
`physics-collision-shared.h` includes the contact header instead of the full
state header. Split movement report validation vocabulary from
`MovementValidationResult` so server/multiplayer headers do not include the
full `MovementState` payload unless they call the validation result API.

Rationale: Header fan-out measurements on generation 1654 showed
`movement-types.h` affected 193 TUs through six headers, with 130 reached via
`movement-validation.h` and 100 via `physics-collision.h`; transport headers
only needed report/config/counter declarations. The split keeps one owner for
each type, preserves all movement fields, formulas, 60 Hz ordering, packet
layouts, and behavior, and isolates future contact or validation edits.

Evidence/context: `issue-25f5d7eea1d8`, context `ctx-4d53a8e0b158`,
`docs/architecture/headers/header-hygiene.md`.

Falsifiable check: canonical post-build depfiles show `movement-types.h`,
`movement-validation.h`, `physics-collision.h`, `multiplayer-context.h`, and
`server.h` transmission reduced, new headers under 100 TUs, and pinned runtime
join/movement/snapshot proof still passes with no movement formula change.

### 2026-12-13 — Draft three vertical crouch anchors

Decision: Preserve the current bottom-anchored mode as mode 1; define centered
shrink as mode 2 and top-anchored shrink as mode 3. In mode 3, jump+crouch raises
the lower collision boundary to clear higher ledges, without changing jump
launch strength or apex.

Rationale: `Player::getCapsule()` and `Player::getOBB()` currently shrink by the
shared crouch scale and shift down to keep the bottom fixed. The request adds
two anchor choices and links raised legs to higher-surface traversal. Collision
shape, rendered pose, and server hit validation have separate consumers, so a
single sampled mode and cross-owner evidence are required before code changes.

Evidence/context: `issue-ca8250fd4846`, user context `ctx-79f12f8e31ae`, and the
user clarification recorded in the issue discussion: “raise hitbox boundary
and keep jump strngth the same”; source inspection of `src/entities/player.cpp`,
`src/sim/simulate-tick.cpp`, and `src/network/server-projectiles.cpp`.

Agreed by: user (2026-12-13 clarification); code-owner review through runtime
proof remains pending.

### 2026-12-13 — Keep the jump-strength claim to launch velocity

Decision: The crouch anchor change must not modify jump impulse or launch
velocity. Do not require equal apex: the changed capsule can alter collision
contacts and therefore the collision-limited path. Record apex as a runtime
measurement when useful, but do not treat it as guaranteed equal.

Rationale: The user asked to keep jump strength the same. Equal launch velocity
directly verifies that requirement; equal apex would also depend on geometry,
headroom, contact, and landing conditions.

Evidence/context: The user's clarification “raise hitbox boundary and keep jump
strngth the same”, `issue-ca8250fd4846`, and its runtime proof contract.

### 2026-12-13 — Make raised crouch boundary the default

Decision: Default `crouchHitboxAnchorMode` to mode 3 so crouching raises the
lower hitbox boundary by default. Modes 1 and 2 remain selectable in the same
runtime setting. The crouch change does not modify jump impulse or launch
velocity; apex may vary where collision contacts differ.

Rationale: The user's clarification explicitly requested a raised boundary and
unchanged jump strength. Defaulting to mode 1 would preserve the old crouch
boundary and fail to make the requested change visible without an extra config
edit.

Evidence/context: `issue-ca8250fd4846`, user context `ctx-79f12f8e31ae`, and the
follow-up clarification: “raise hitbox boundary and keep jump strngth the same”.

## NPC technique numbers are not movement physics (2026-12-03)

This file owns the physical movement rules and values. It does not own the
numbers that decide when an NPC chooses a technique. NPC technique chances,
cooldowns, hold ticks, enable flags, and weights live in
`config/behavior-profiles.json` (`techniques.*`) and
`config/npc-difficulty.json`; the decision logic lives in C++. The NPC layer
must use these shared physics values rather than copying dash impulse, air
acceleration, gravity, or speed caps into its own tuning file.

Down-dash into a normal slope remains intentionally allowed to launch. Do not
add NPC-specific safety logic that removes it; respect the resolved `flat`
surface rule in `docs/specs/movement/surface-traversal.md`.

________________


<!-- 2026-09-07T00:00:00Z
Source mode is the fundamental movement model. It should stay as close as
practical to TF2/Source movement: grounded movement uses ground friction and
acceleration, while air strafing is an airborne-only mechanic layered on top.
-->

1. End goal
MiMITA movement MUST!!!!!!!!!!!!!!!! feel immediate, controllable, chainable, and intentionally arcade-like. Make it weird and jank. Exploitable. No hitstun no animation locks no nothing that stops u from  doing a new valid input every frame at 999fps 
The default movement style is based on direct player control rather than realistic inertia:
* WASD changes horizontal velocity instantly.
   * Not vertical 
   * U kep ur current vertical velocity 
* Vertical velocity is preserved unless a vertical ability or knockback changes it.
* Players may keep explosion or knockback momentum until they intentionally press movement.
* Touching literally anything restores movement abilities.!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
* Players can intentionally chain jumps, dashes, down dashes, freeze, explosions, walls, players, weapons, projectiles, slopes, and future moving objects.
* The movement is supposed to feel ridiculous, expressive, and exploitable in a good way.
   * Like an anime battle 
* The current local collision feel is the reference behavior and must not be accidentally simplified during networking work.
   * As of 7 21 2026 its good local collisions BUT
   * We need
   * Client server architecture
   * For movement too
   * Also its nice to ahve it defined waht even we want 
MiMITA movement is not trying to simulate realistic human movement.
It is trying to create a highly expressive system where players discover techniques and combine them, similar to how movement systems in games like Super Smash Bros. Melee create depth through chaining, canceling, timing, and player invention.
The initial networking model is intentionally client-trusting for ordinary movement:
The client is initially authoritative over ordinary movement outcomes. The server performs sanity checks, collision correction, lifecycle validation, and impossible-state rejection.
Later, stricter anti-cheat and server authority may be added.
For now, the priority is:
make movement fun
make movement immediate
make movement replicate correctly
reject only obviously impossible movement
The protocol and shared movement structures must still be designed so stronger server authority, input acknowledgement, rewind, and replay can be enabled later without rewriting the movement game or changing its feel.
________________


2. Fundamental movement rule
The core movement contract is:
previous MovementState
+ one MovementCommand
+ MovementConfig
+ collision/contact results
+ external movement events
= next MovementState
+ MovementStepEvents
Movement rules must be independent from:
* Rendering
* Audio
* Effects
* Network transport
* Client/server identity
* Replay identity
* Input polling libraries
* Global singleton state
The same reusable gameplay functions should be callable by:
* The visible client
* A listen server
* A dedicated server
* Replay simulation
* Tests
* Future authoritative prediction and replay systems
* NPCS!!!!!!!!!!!!!!!!
Client and server wrappers may have different authority responsibilities, but movement math and movement definitions must not be separately reimplemented.
* Never ever 
* EVER EVER EVE NEVER EVER  RE DEFINE IT IF IT ALREADT EXISTS 
There must be one definition of movement behavior.
one movement rule
one movement configuration
one collision meaning
one set of formulas
Never create separate copies for:
client movement
server movement
host movement
offline movement
replay movement
Those systems should call the same reusable movement functions.
Client and server literally should ideally be dumb
All the math and logic exists in these other separate files and then server/client files both just call functions from those files 
________________


3. Simulation timing and coordinate rules

Timing precedence:

* Input is sampled every render frame so local intent is recognized with the
  minimum possible latency.
* Local prediction and local display may update every render frame.
* Authoritative gameplay movement, collision, and damage use the fixed 60 Hz
  simulation tick.
* Network replication sends movement snapshots at up to 60 Hz; remote clients
  may see movement on the next received snapshot.
* Remote rendering interpolates or predicts received state and never changes
  authoritative gameplay state.
* Client prediction, server simulation, replay, and tests call the same shared
  movement rules.

If informal notes conflict with a normative section, the normative section wins.
If two normative sections conflict, the task is `NEEDS_SPEC_DECISION` until the
specification is clarified.

Default gameplay simulation:
constexpr uint32_t MOVEMENT_SIMULATION_HZ = 60;
constexpr float MOVEMENT_FIXED_DT = 1.0f / 60.0f;
Rendering is separate and may run at any frame rate.
But in game tick rate is 60hz
Later, we will make it like adjustable, like 120hz 240hz 999hz whatever 
But just do 60hz for now 
A player may render at:
30 FPS
60 FPS
144 FPS
240 FPS
500 FPS
999 FPS
Gameplay movement still simulates at 60 fixed ticks per second.
Coordinate rules:
* World Z is vertical.
* Horizontal movement uses world X/Y.
* Camera-relative movement ignores camera pitch for horizontal direction.
   * So if ur looking up, u dont walk up/down, u just keep walking forward. U only move along x/y , horizontal axis, using the walk 
* W means horizontal camera forward.
* S means horizontal camera backward.
* Up Arrow is an alternate forward input, equivalent to W.
* Down Arrow is an alternate backward input, equivalent to S.
* A means camera-relative left.
* D means camera-relative right.
* Diagonal input is normalized before applying normal movement or dash direction.
Gameplay results must not depend on rendering frame rate.!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
* This game is supposed to b e good good good  on ANY device
* Good device
* Bad device
* Etc
* Anything 
* Anywhere 
* U can run this on a potato ideally at AT LEAST 240fps 
Rendering should interpolate smoothly between simulation states so movement does not appear as:
player is here
then instantly there
then instantly there again
But animations and instant snapping is fun if we have sweep collisions and arms/limbs interact withthe world bc the should. Like ur arms legs head torso and weapon all should collide with the world and authoritatively move ur position 
The initial target preserves the current local movement tick ordering unless an implementation audit proves that a small ordering change is required for shared simulation.
Any ordering change that affects feel must be explicitly documented and tested.
________________


4. Canonical default values
The initial default movement configuration is: (these are all float values i think? In the cpp code? 7 21 2026) 
Setting
	Default
	Simulation rate
	60 Hz
	Fixed timestep
	1 / 60 second
	Ground movement speed
	20.0
	Air movement speed
	20.0
	Gravity
	-58.0
	Jump strength
	19.0
	Jump buffer
	0.12 seconds
	Coyote time
	0.001 seconds
	Air jumps
	1
	Dash horizontal impulse
	50.0
	Down-dash vertical speed
	-100.0
	Freeze maximum duration
	5.0 seconds
	Maximum fall speed
	400.0
	Maximum external horizontal impulse speed
	Initially current canonical value
	External impulse decay
	Initially current canonical value
	Walkable slope dot
	Current local collision value
	Collision skin
	Current local collision value
	Maximum step height
	Approximately 0.25 (but lowk i dont know if we evenuse this? 7 21 2026)
	Player radius
	Preserve current local value
	Player height
	Preserve current local value
	The existing local collision configuration is the source of truth until deliberately revised.!!!!!!!!!!!!!!!!!!!!!!!!!
* BUT STILL DONT MAKE IT 
* OK THIS IS GOOD AS OF 7 21 2026
* IT CANNOT just be full local.
* It needs to be 
* Client server
* All things need to be good and awesome for client/server architecture
* Movement, weapons, collisions, npcs, etc 
* Mimita is working when i can play with someone on the other side of the world + 7 other people inbetween us all in different countries, and we can all chat, and move around and shoot each other REAL TIME and it WORKS no crashing nonothing 
Values should live in one canonical movement configuration source.
Client and server must not keep conflicting copies such as:
client dash = 50
server dash = 100
Future movement modes may add:
* Acceleration
* Momentum-preserving air control
* Quake-like movement
* Source-like movement
* Glide movement
Cuz 7 20 2026 i tried to add the bhop cs style movement
* I prob just didnt do it super good
* But i didnt like it thaaaat much
* But i still do want to have that as an option eventually 
* But its whateve r
The default mode remains instant horizontal velocity control.
________________


5. Movement command model
OK , CLIENTS HAVE INSTANT MOVEMENT ON THEIR CLEINTS. IT DOES NOT WAIT FOR TICKS IT WAITS FOR FRAMES, ITS PER FRAME. IF UR AT 999 FPS U CAN MOVE 999 TIMES PER SECOND ON UR SCREEN, IT JUST GETS TRANSMITTED TO SERVER AT A MAX OF (tick rate) SO TICKRATE IS 60HZ AS OF 7 21 2026 ok 
No waiting
NO WAITING for movement 
One fixed-tick movement command conceptually contains:
struct MovementCommand
{
    uint32_t sequence = 0;
    uint64_t clientSimulationTick = 0;


    uint32_t spawnGeneration = 0;
    uint16_t transformEpoch = 0;


    float moveX = 0.0f;
    float moveY = 0.0f;


    float lookYaw = 0.0f;
    float lookPitch = 0.0f;


    glm::vec3 horizontalCameraForward{
        1.0f,
        0.0f,
        0.0f
    };


    bool jumpHeld = false;
    bool dashPressed = false;
    bool downDashPressed = false;
    bool freezeHeld = false;


    bool movementDirectionPressed = false;
    bool movementDirectionChanged = false;
};
The runtime structure may use normal types.
A later network representation may quantize and pack values to reduce packet size. And probably should 7 21 2026 
Action classification:
* WASD direction: held state plus edge/change detection
   * Input up/down
   * For dash stuff 
* Jump: held
* Dash: edge-triggered
* Down dash: edge-triggered
* Freeze: held
* Movement direction change: edge/change state
Dash requires a fresh Shift press.
Down dash requires a fresh Q press.
The movement command does not claim:
* Final position
* Final velocity
* Successful collision
* Successful dash
* Successful jump
* Final knockback result
During the initial client-trusting phase, reported position and velocity may remain in network packets.
They must remain clearly separated from the reusable movement-command contract.
________________


6. Movement state model
The deterministic movement state should conceptually contain:
struct MovementState
{
    glm::vec3 position{0.0f};


    glm::vec3 baseVelocity{0.0f};
    glm::vec3 externalImpulse{0.0f};


    float yaw = 0.0f;
    float sizeScale = 1.0f;


    bool alive = true;


    GroundState ground;
    JumpState jump;
    DashState dash;
    DownDashState downDash;
    FreezeState freeze;


    DashMomentumProtection dashMomentumProtection;
    ContactState contact;
};
Base velocity
Base velocity is owned by ordinary movement and player abilities:
* WASD movement
* Gravity
* Jump
* Air jump
* Dash
* Down dash
* Future direct movement abilities
External impulse
External impulse is owned by outside forces:
* Rocket knockback
* Grenade knockback
* Weapon recoil
* Enemy attacks
* Melee
* Environmental force
* Moving structures
* Future hazards
Normal WASD input may overwrite horizontal base velocity and cancel horizontal external impulse.
Vertical base velocity and vertical external impulse are not erased by ordinary WASD movement.
One-tick events such as: ALSO THESE I KNOW, it sas one tick, these to the client feel LIKE ONE FRAME. LIKE INSTANT. The just get transmitted to the server AS IF THE only happened for 1 tick. NO ACTUAL WAITING FOR 1 TICK 
didJump
didDash
didDownDash
didFreeze
landed
touchedWall
must not be confused with persistent movement state.
________________


7. Walking and direct horizontal control
Default movement uses instant horizontal velocity assignment. It ASSIGNS ur verlocities. No influence no acceleration it just does it.
ALSO
I think, like 7 21 2026 i think 
Ueah , ok so the revolver for example, when u shoot it, it pushes u back in the opposite direction u shot it from. So shoot forward = knocknack impulse backward
When u press WASD, it overwrites that external velocitt and sets it to 0. So ur just like at no knockback at all bc u pressed WASD once. I like that, later we build it so it doenst do that , like give an option or a mode where it doesnt do that, but i like that for now.
When ordinary WASD movement takes control:
baseVelocity.x =
    normalizedWishDirection.x * selectedMoveSpeed;


baseVelocity.y =
    normalizedWishDirection.y * selectedMoveSpeed;
Where:
selectedMoveSpeed =
    onGround
        ? groundMoveSpeed
        : airMoveSpeed;
Initial values:
groundMoveSpeed = 20.0f;
airMoveSpeed = 20.0f;
Rules:
1. WASD affects X/Y.
2. WASD does not overwrite Z.
   1. Z is like carried over from all the other sources of velocity changing things 
3. Diagonal movement is normalized.
4. In the default instant-control mode, grounded and airborne movement both
   accept horizontal input, but Source mode uses separate ground and air
   movement rules: air-strafe logic is airborne-only.
5. Pressing or intentionally changing movement direction cancels horizontal knockback momentum.
6. No movement input allows existing velocity and external impulse to continue.
7. Jump does not cancel knockback.
8. Dash does not cancel knockback.
9. Freeze suppresses horizontal motion but does not delete stored knockback.
10. Weapon use does not cancel knockback unless that weapon applies another force.
   1. If shooting forward = knockback impulse backward of idk force 50
   2. That means
   3. Shoot forward = pushed back
   4. So , turn around, shoot that way = pushed again.
   5. But both should acncel each other out kinda. 
Example:
Player is not holding WASD.


Explosion launches player through the air.


Player continues moving smoothly from knockback.


Player presses W.


Horizontal movement becomes camera-forward speed 20.


Vertical movement remains unchanged.
Future movement modes may support acceleration or preserved air momentum.
They must not silently replace the default instant movement style.
________________

## 2026-09-20 freeze correction (authoritative)

The older prose above saying that vertical movement remains active is superseded
by this section. While freeze is active, both horizontal and vertical velocity
are suppressed. Freeze strength decays exponentially over 300 fixed ticks:
`strength = exp(-5.0f * elapsedTicks / 300.0f)`. Movement pass-through is
`1.0f - strength`. At tick 300, strength is approximately 0.67%.

### Source mode baseline

Source mode is the fundamental movement model for the TF2/Source-like preset.
Its baseline behavior is:

* Grounded movement uses Source-style ground friction and acceleration.
* Grounded WASD may provide ordinary horizontal movement, including lateral A/D movement.
* Grounded movement does not run `PM_AirAccelerate`, air-strafe steering, or air-strafe speed gain.
* Airborne movement uses Source-style air acceleration and may use air strafing when air control is enabled.
* Air strafing must never be applied while `grounded == true`.

Optional mechanics such as bhopping, air-speed gain, dash momentum, knockback
carry, and speed caps are layered on top of this baseline and must not change
which branch owns grounded versus airborne movement.

The shared Source movement dispatcher must classify each simulation step as
grounded or airborne before applying movement:

```cpp
if (state.ground.onGround && !jumpingNow) {
    applySourceGround(state, command, config, dt);
} else if (config.airControlEnabled) {
    applySourceAir(state, command, config, dt);
}
```

The grounded branch owns only ground friction and ground acceleration. The
airborne branch owns air acceleration and air-strafe speed gain. A jump or
autobhop transition must be treated as airborne after the jump state changes,
so the jump tick cannot accidentally apply grounded air-strafe behavior.


8. Dash and dash-momentum protection
Dash is omnidirectional. NOT RIGHT NOW IT SUCKS RIGHT NOW but ideallt is like that 
Dash works:
* On the ground
* In the air
* On slopes
* Near walls
* Near other collidable objects
Input:
Fresh Left Shift press
Dash does not repeat while Shift remains held.
The player must release and press Shift again for another dash attempt.
Dash direction
1. If WASD input exists, dash uses the normalized camera-relative WASD direction.
2. If no WASD input exists, dash uses normalized horizontal camera forward.
3. Camera pitch does not point the horizontal dash upward or downward.
Examples:
Shift
→ dash forward


A + Shift
→ dash left


W + A + Shift
→ dash forward-left


S + D + Shift
→ dash backward-right
Default effect:
baseVelocity.x += dashDirection.x * 50.0f;
baseVelocity.y += dashDirection.y * 50.0f;
Dash adds horizontal velocity.
It does not replace prior velocity.
It does not delete external impulse. Rather it adds to it.
Dash-momentum protection
The WASD combination used to trigger dash must not immediately overwrite the dash merely because those keys remain held.
Example:
Hold W+A.


Press Shift.


Dash forward-left.


Continue holding W+A.


Dash momentum remains.


Release W+A.


Momentum remains.


Later press D.


D is a new movement press.


Normal movement now overwrites X/Y velocity.!!!!!!!!!!
Exact rule:
* Record the movement direction active when dash begins.
* While the same movement combination remains continuously held, walking does not overwrite dash momentum.
* Releasing the movement keys does not erase dash momentum.
* A later fresh movement press ends protection.
* A meaningful movement-direction change ends protection.
* Lifecycle resets clear dash-momentum protection.
* Touching something resets dash availability but does not erase existing velocity.
Ground dash is intentionally allowed.
Ground friction and collision may make ground dash weaker on flat ground while creating interesting effects on slopes and edges.
Dash consumes dash availability once.
Touching anything restores dash availability. Bc its an ability and touching anything restores all abilities. 
________________


9. Jump, held jump, and wall climbing
Default jump strength:
baseVelocity.z =
    19.0f * jumpSizeScale;
Keep:
Jump buffer: 0.12 seconds
Coyote time: 0.001 seconds
Air jumps: 1
Jump is a held action:
While Space remains held, the movement system attempts to jump whenever a valid jump resource becomes available.
The client does not need to send a new jump event every tick. Like absolutely dont send it every single tick. AND AGAIN clients jump INSTANT on their screen. Its per frame. We just send out info 60hz tick rate max. So we dont clog servers. 
It may send:
jumpHeld = true;
The movement simulation decides when a jump is valid.
Ground jump
A valid ground jump occurs when:
player is grounded
or
player is inside the configured coyote window
Ground jump:
* Sets vertical base velocity to jump strength
* Leaves horizontal base velocity unchanged
* Leaves external impulse unchanged
* Consumes the current ground-jump opportunity
* Makes one air jump available
* Produces a ground-jump event
Air jump
The player has one air jump.
A valid air jump:
* Sets vertical base velocity to jump strength
* Does not overwrite horizontal velocity
* Does not delete external impulse
* Consumes the air jump
* Produces an air-jump event
Touch-reset climbing
Touching any valid gameplay contact restores jump resources. Bc jump is an ability, definitely air jump is an ability, ground jump im not sure? 7 21 2026 todo figure out and define better 
Therefore:
Hold Space against wall
→ touch wall
→ jump restores
→ held Space attempts jump
→ player jumps again
→ touch wall again
→ repeat
This creates wall climbing.
This behavior is intentional.
A single tick must not execute the same restored resource more than once.
AND FOR CLIENT INSTANT FEEL, HTE SAME FRAME CANT DO IT MORE THAN ONCE. 1 frame = 1 action. So u can do bunches of actions over and over with a super quick framereate but it only sends 1 time to the server 60hz rate 
________________

## Melee-specific selectable jump input

The SSBM mode may select one of two jump-input policies in its movement
profile, intended to be stored in `config/movement/movement-smash.json`:

- `press`: the existing behavior; the jump starts immediately on a valid
  Space press using the existing movement jump values.
- `hold_scaled`: the jump still starts immediately on the valid Space press at
  the configured minimum strength. While Space remains held, the fixed-tick
  movement owner adds the configured upward boost, scaling from the 1-tick
  minimum to the 10-tick maximum. Releasing Space stops further boost; holding
  past 10 ticks adds no more. The min/max strength and charge duration are
  movement-profile values, not Melee-only constants in C++.

Both policies use existing jump availability, gravity, collision, and actor
collider owners. Static-world ceiling contact restores the air-jump resource in
Melee. The client predicts the local jump immediately and transmits held state
through the normal input command at no more than the shared 60-Hz simulation
rate; it does not send a packet for every render frame. This is a mode/profile
input policy, not an input buffer or cooldown. Other modes keep their configured
`press` behavior unless their own movement profile selects another policy.

This is a desired configuration contract; the existing movement parser and
runtime must be inspected before claiming that the named fields or selectable
policy are implemented.

________________

10. Down dash
Down dash is the active downward ability.
The old Ground Return ability is obsolete. NOT GOOD!!!!!!!!!1
It should be removed after compatibility checks prove nothing still depends on it.
Input:
Fresh Q press
u have to let go of Q then press it again to do another down dash if u want to do it 
Default result:
baseVelocity.z = -100.0f;
Rules:
* Works in the air
* Works while grounded
* Preserves horizontal base velocity
* Preserves horizontal external impulse
* Replaces current vertical base velocity with -100
   * It REPLACES it
   * It SETS ur Z velocity to -100.  No influence no additions. It SETS it.
* Does not erase vertical external impulse unless collision requires it
* Consumes down-dash availability
* Touching anything restores down-dash availability
* Holding Q does not repeatedly down dash
* Every down dash requires a fresh Q press
Grounded down dash is intentional.
On flat ground it may resolve immediately.
On slopes, edges, seams, moving objects, or unusual geometry, it may launch the player strongly. This is AWESOME and we want that. That is good jank, interaction between systems that wasnt intended but found.
Those interactions are part of the movement system.
Do not automatically remove them because they look unrealistic. We lowk prefer things that look unrealistic. Bc on the inside i feel unrealistic. All the time people telling me u cant do this. Cant do that. Nope the server thinks ur hacking. Nope its boots on the ground no floating no flying around. Nope this that that adn this no fun no fun allowed. SHUTUp!!!!!!!!!!!!!!!1 this game  for fun. Max max max fun. Not  for realism. Realism fits WITHIN fun,  sometimes fun is NOT realist.c 
________________


11. Freeze
Freeze is a held movement ability activated with E.
Core goals:
* Immediate horizontal stop
   * THE FRAME u press freeze, it does it 
* Freeze suppresses vertical movement too.
* Horizontal external knockback is retained
* Freeze strength decays exponentially for 300 fixed ticks (5 seconds at 60 Hz).
* Touching anything restores full freeze
* Releasing ends freeze immediately
* Releasing and pressing again in midair does not recharge it
Activation
When freeze activates with full availability: (touching world makes it go back to full avialabilitty)
baseVelocity.x = 0.0f;
baseVelocity.y = 0.0f;


freeze.active = true;
freeze.timer = 0.0f;
freeze.available = false;
Vertical base velocity remains.
Vertical external impulse remains.
Horizontal pass-through curve
float u =
    clamp(
        freeze.timer / 5.0f,
        0.0f,
        1.0f
    );


float horizontalPassThrough =
    pow(u, 4.0f);
WE HAVE A FUNCTION FOR THE FREEZE STREGNTH I HAVE NO IDE AWHERE IT IS BUT 7 21 2026 THE REPO HAS THE FUNCTION FOR FREEZE STRegnth drop off. So just do that again. 
Approximate behavior:
Time held
	Horizontal force allowed
	0 sec
	0%
	1 sec
	0.16%
	2 sec
	2.56%
	3 sec
	12.96%
	4 sec
	40.96%
	5 sec
	100%
	Freeze remains extremely strong early.
It becomes much weaker near seconds four and five.
Applied movement while frozen
Conceptually:
appliedHorizontalVelocity =
    baseVelocity.xy * horizontalPassThrough
    +
    externalImpulse.xy * horizontalPassThrough;
Vertical movement is unaffected:
appliedVerticalVelocity =
    baseVelocity.z
    +
    externalImpulse.z;
This means the player can:
hold freeze
shoot downward
receive vertical knockback
launch upward
Stored external impulse
Freeze does not delete external horizontal impulse.
External impulse continues normal decay while freeze is held.
Example:
Player has external impulse 1000.


Player activates freeze.


Horizontal movement is almost fully suppressed, and decays over the freeze's strength decay curve.


Vertical movement remains active.


starting impulse of 1000 continues decaying internally.


Freeze becomes weaker.


More of the remaining impulse starts moving the player.


At tick 300, remaining horizontal and vertical movement passes through at
approximately 99.33%. The hot policy uses `exp(-5.0f * ticks / 300.0f)` for
freeze strength and `1.0f - freezeStrength` for pass-through.
Release and recharge
* Releasing E immediately ends active freeze.
* Re-pressing E without touching something does not restore full strength. It doenst even let u do a freeze bc u havent reset the ability.
   * Todo addd a dry fire for abilities? Like a weak effect thats like “No ability!” 
* At five seconds, holding E may continue, but freeze has no remaining horizontal suppression.
* Touching anything restores full freeze strength.
* If E remains held during contact, freeze  DOES NOT return to full strength.
   * Freeze requires a new fresh E press to begin freeze again
* If E is not held, contact restores availability for the next press likenormal. It restores regardless of E held or not
Freeze does not suppress:
* Gravity
* Jump velocity
* Down dash
* Rocket jump Z force
* Grenade jump Z force
* Vertical recoil
* Vertical knockback
________________


12. Universal contact reset
Universal contact reset is a defining MiMITA movement rule.
Touching anything that participates in gameplay contact resets all touch-reset movement abilities.
Qualifying contacts include:
* Ground
* Wall
* Ceiling
* Slope
* Step
* Static map geometry
* Moving platform
* Moving structure
* Ladder
* Water
* Another player
* Player root body
* Player body part
* Weapon collision
* Friendly weapon
* Enemy weapon
* Own weapon when it creates real contact
* Projectile contact
* Friendly projectile
* Enemy projectile
* Own projectile
* Rolling grenade
* Explosion radius influence
* Future collidable gameplay objects
A qualifying contact restores:
air jump
dash
down dash
freeze
future TouchReset abilities
If Space is held when contact restores jump:
the movement simulation attempts another jump
andthen it should work if its doable


like a wall jump in mimita means 
walk into the wall
hold space
u will climb the wall bc u keep resetting ur jump over and over and over


todo 7 21 2026 how to send htis to server without bugging it?
i know we just send jump held true/false, we cant send like abilities reset over and over, matbe like abilities allowed , jump = true? everu tick? idk 
If E is held when contact restores freeze:
freeze timer resets to 0
freeze strength returns to full
BUT U DONT GET THE FREEZE FULL STRENGTH BACK UNLESS U LET GO OF FREEZE THEN PRESS IT AGAIN


so 


1. hold E, for 5 sec, go to 0% freeze strength
2. touch the ground, still holding E
3. now im at 100% freeze strength, but the current freeze i have , from when i went to 0% strength, is still active, so i have 0% stregnth. 
Explosion influence counts as a contact reset even without direct projectile-body contact.
The explosion should emit a deduplicated reset event.
A duplicate network event must not apply unrelated effects twice.
Dead players do not receive or consume movement resets. Bc like. U know. Theyre dead. Cant move if ur dead. 
________________


13. Collision and world interaction
The current local collision feel is the reference.
Preserve:
* Root capsule collision
* Body collision
* Weapon collision
* Sweep and slide
* Depenetration
* Ground recovery
* Step-up
* Slope interaction
* Ceiling response
* Wall response
* Stuck recovery
* Existing collision skin
* Existing tolerances
* Existing size scaling where intended
The shared movement simulation should query an abstract collision interface.
It should not directly depend on a rendering world or headless server type.
Conceptual interface TODO THIS NOT FINAL 7 21 2026 MAKE FINAL
class MovementCollisionWorld
{
public:
    virtual CapsuleSweepResult sweepPlayerCapsule(
        const CapsuleSweepInput& input
    ) const = 0;


    virtual ContactSet queryPlayerBodyContacts(
        const BodyContactInput& input
    ) const = 0;


    virtual ContactSet queryWeaponContacts(
        const WeaponContactInput& input
    ) const = 0;


    virtual GroundQueryResult queryGround(
        const GroundQueryInput& input
    ) const = 0;


    virtual DynamicContactSet queryDynamicGameplayContacts(
        const DynamicContactInput& input
    ) const = 0;
};
Client and server may store the map differently.
Their collision semantics must match. EXACTLY MUST MATCH NO DIFFERENCE. BOTH IDEALLY USE THE SAME EXACT FUNCTIONS
Step-up
Actor-vs-world final pose
Animation, procedural pose, AimBody, and ragdoll may move body parts freely,
but static-world collision must consume the final transforms, not a stale
pre-animation pose. The actor root is the only translation authority: final-pose
containment may move the root until the final body and held-weapon collision
meshes are clear, and must not rewrite limb transforms or animation samples.
Player final-pose behavior is included. The local player runs containment after
animation/AimBody and again after WeaponSystem updates the current weapon pose.
`actor-final-pose.cpp` is the shared owner for players, NPCs, and monsters after
AimBody/arm ragdoll. Petting, leaning, or hanging on geometry with the held
weapon is intentional: weapon contact may lift and support the actor at ledges
and edges, just like body contact. It is not presentation-only.

A single scaled capsule is not the static-world hitbox for a tall, wide, thin,
or multi-limb monster. Render and collision meshes may be separate; collision
meshes may be decimated under an explicit budget. Optional limb capsule proxies
are allowed only as documented coarse/LOD or actor-pair shapes, not as hidden
world hitboxes.

Step-up remains enabled.
Initial maximum step height:
maxStepHeight = 0.25f;
Slopes
Down dash against slopes is intentionally allowed to create launches.
Do not add safety logic that removes slope launches unless the behavior is proven to be a collision bug.
Prefer like 99/100 times to add UNSAFE logic. Things that if abused or exploited  allow for huge movement speed increases or “Unbalanced” gameplau. I want unbalanced. Its in the name of fun spirit of fun. Unbalanced again is something that fits within the broader  idea of “fun”. So if its fun then keep it.
Body and weapon collision
Body and weapon collision are gameplay.
They are not presentation-only.
They must eventually exist in multiplayer authority and contact replication. Cuz right now the dont.
BUT 
LIKE OK
This is defined better in collision spec here: https://docs.google.com/document/d/1uTxOkciwKHtSzBm4rKxxMqMshNGttK9TOk8ju3uBu-E/edit?tab=t.uo9zem1su2ua 
But
Mimita characters are like minecraft characters. 
Head, arms, torso, legs.
But each of these limbs interacts with the world directly. 
So ur arm being on a ledge =  u wont fall. Ur arm is a auhtoriitve position setter of ur player’s position.
Same with ur weapon.
If ur shotgun is held in front of u. And u walk into a wall. U should NOT be able to just go into the wall. The shotgun is welded to ur arm ur body etc. and it doenst just let u walk into walls. 7 21 2026 this behavior is not present in client/server architecture new update but we do later. 
ALSO THIS M FAVORITE PART
Reloads and other weapon poses have weird ridiculous  poses and values. I think for the shotgun reload the gun literallt goes off to ur right and floats there for like 1.5 seconds. 
U should 1000000% BE ABLE TO HANG on things using thta. Its welded to ur arm right? Ok and ur arm is authoitirve to ur position right?
Ok this means shotgun should be able to hover 5 meters to ur right and u should be able to just hang there fora s long as the reload pose is alive, so u can kinda float
Touching bodies and weapons also triggers universal reset. A plauers weapons touching world triggers universal abilities reset too.
________________


14. Knockback and external impulse
All knockback enters movement through explicit external impulse state or an equivalent event timeline.
Sources include:
* Rocket explosion
* Grenade explosion
* Projectile contact
* Weapon recoil
* Enemy attack
* Melee
* Environmental hazard
* Moving structure
Conceptual application:
externalImpulse += calculatedImpulse;
Rules:
* No WASD means external impulse keeps moving the player.
* Fresh WASD input cancels horizontal external impulse.
* WASD does not cancel vertical external impulse.
* Jump does not cancel external impulse.
* Dash does not cancel external impulse.
* Down dash does not cancel horizontal external impulse.
* Freeze suppresses horizontal external impulse.
* Freeze does not delete external impulse.
* Freeze does not suppress vertical external impulse.
* External impulse continues normal decay while frozen.
Explosion knockback may do two things:
apply external impulse
reset movement abilities
Those are separate results of one explosion.
Predicted and authoritative knockback must use stable IDs.
Duplicate confirmations must not apply force twice.
________________


15. Death, respawn, teleport, and reconnect
Dead players:
* Do not run normal movement
* Do not jump
* Do not dash
* Do not down dash
* Do not freeze
* Do not consume contact-reset events
* Do not accumulate movement commands for later replay
Respawn creates a clean movement state:
position = authoritative spawn position


base velocity = spawn velocity
normally zero


external impulse = zero


ground state = recomputed


air jump = available


dash = available


down dash = available


freeze = fully available


freeze timer = zero


dash-momentum protection = cleared


old contact events = cleared


old prediction history = cleared


old command history = cleared or generation-gated
Every life uses: TODO CONFIRM THIS IDK IF THIS IS THE ACTUAL NAME OF THE SPAWN THING BU I KNOW WE HAV  A AUTHORITIVE SPAWN FUNCTION AND WE NEED TO USE ONLT THAT 7 21 2026 
spawnGeneration
Teleports, reconnects, map transitions, and authoritative position replacement use:
TODO CONFIRM THIS IDK IF THIS IS THE ACTUAL NAME OF THE SPAWN THING BU I KNOW WE HAV  A AUTHORITIVE TRANSFORM EPOCH thing AND WE NEED TO USE ONLT THAT 7 21 2026 


transformEpoch
Old-life commands and events must not affect a new life.
A player must be able to:
join
move
use abilities
die
respawn
move again
use abilities again
repeat forever

________________
16. Initial client-authoritative networking model
The first target prioritizes responsiveness and implementation speed.
For ordinary movement:
1. Client captures movement input.


2. Client runs movement immediately.


3. Client sends intent and resulting movement state.


4. Server validates ownership, lifecycle, finite values,
   plausible speed, trajectory, bounds, and impossible transitions.


5. Server performs collision correction or rejects impossible state.


6. Server distributes accepted movement state.


7. Other clients interpolate that player.
The server initially trusts reasonable movement outcomes.
The server still rejects or corrects:
* NaN
* Infinity
* Impossible map position
* Movement while dead
* Old-life movement
* Wrong transform epoch
* Extreme unsupported velocity
* Huge teleport
* Movement through obviously blocking geometry
* Wrong player ownership
* Malformed input
* Impossible lifecycle transitions
This phase is intentionally not strong anti-cheat.
It must be documented honestly as a client-trusting movement policy.
The server remains authoritative over:
* Health
* Damage
* Death
* Respawn generation
* Match state
* Score
* Inventory
* Ammo
* Weapon cooldown
* Authoritative projectiles
* Authoritative explosions
Later wehn i can figure it out  movement can be more server authoritative but for now its fine. I just want to run around and have fun. I dont want to have desync either like if  someone on high ping is desncrhonizing from where the actually are and im getting shot behind walls and stuff that sucks. But whatver 
________________


17. Shared simulation and future authority
Even during the client-trusting phase, movement should be represented through shared structures and reusable functions. AND DONT DUPLCIATE ALREDT EXISTING things . client server both use SAME FUNCTIONS client server dont know dontcare if its client or server the just both do the same math both do the same functions. Same numbers etc.
Target API:
MovementStepResult simulateCharacterMovement(
    MovementState& state,
    const MovementCommand& command,
    const MovementConfig& config,
    const MovementCollisionWorld& world,
    std::span<const MovementExternalEvent> externalEvents,
    float fixedDt
);
The function owns:
* Movement math
* Timers
* Ability availability
* Freeze pass-through
* Universal resets
* Collision response
* Movement events
The function does not:
* Send packets
* Render
* Play sounds
* Spawn visual effects
* Decide authority
* Read GLFW
* Know client versus server
* Know host versus dedicated server
Future stricter movement authority may use:
client creates sequenced commands


client predicts shared movement


server runs the same movement function


server acknowledges processed sequence


client rewinds to authoritative state


client replays unacknowledged commands


visible model smooths correction
This future upgrade must not redesign:
* Walking
* Jump
* Dash
* Down dash
* Freeze
* Universal reset
* Collision feel
* Knockback behavior
________________


18. Replication, prediction, and correction
Local player
Local movement always reacts immediately.
The player never waits for a round trip to:
* Walk
* Jump
* Air jump
* Dash
* Down dash
* Freeze
* Receive predicted self-knockback
* Receive predicted explosion reset
Remote players
Remote players use:
* Snapshot interpolation
* Short interpolation buffer
* Linear position interpolation initially
* Angular interpolation
* Limited extrapolation
* Hard lifecycle reset for respawn or teleport
Remote private inputs do not normally need to be predicted.
Correction levels
Small disagreement
* Correct quietly
* Smooth visible model
* Smooth camera offset
* Avoid changing gameplay feel
* Server disagreement visuals link: https://docs.google.com/document/d/1uTxOkciwKHtSzBm4rKxxMqMshNGttK9TOk8ju3uBu-E/edit?tab=t.81l3pnizgdad 
*  do these 
Medium disagreement
* Correct gameplay state
* Smooth visual representation
* Record diagnostics
* Server disagreement visuals link: https://docs.google.com/document/d/1uTxOkciwKHtSzBm4rKxxMqMshNGttK9TOk8ju3uBu-E/edit?tab=t.81l3pnizgdad 
*  do these but bigger
Major disagreement
* Replace invalid gameplay state
* Clear invalid prediction
* Clear invalid contact history
* Show optional server-disagreement effect
* Never leave collision on the wrong side of a wall
* Server disagreement visuals link: https://docs.google.com/document/d/1uTxOkciwKHtSzBm4rKxxMqMshNGttK9TOk8ju3uBu-E/edit?tab=t.81l3pnizgdad 
*  do these but HUGEly huge effect
Future replay must preserve:
* Dash-momentum protection
* Held-jump behavior
* Touch resets
* Explosion resets
* External impulse
* Freeze timer
* Freeze pass-through
* Spawn generation
* Transform epoch
________________


19. Testing requirements
Deterministic movement tests
Test as of 7 21 2026: 
* Ground speed 20
* Air speed 20
* Instant WASD overwrite
* WASD preserves Z
* No input preserves momentum
* Fresh movement cancels horizontal knockback
* Jump preserves momentum
* Jump strength 19
* One air jump
* Held Space jumps after reset
* Wall climbing
* Omnidirectional dash
* Camera-forward dash fallback
* Dash adds 50
* Held dash direction does not erase dash
* New movement input erases dash momentum
* Shift requires a fresh press
* Down dash sets Z to -100
* Down dash preserves X/Y
* Grounded slope down dash
* Freeze immediately stops horizontal movement
* Freeze preserves vertical movement
* Fourth-power freeze curve
* Stored knockback remains during freeze
* Touch restores freeze
* Release ends freeze
* Re-press without touch does not recharge
* Every contact resets abilities
* Explosion resets abilities
* Duplicate explosion reset is deduplicated
* Step-up
* Slope behavior
* Body contact
* Weapon contact
* Player contact
* Projectile contact
* Death disables movement
* Respawn restores movement
* Old-life events are rejected
Network tests
Test:
* Two clients
* Same computer
* Different computers
* Direct ICE
* Relay when available
* 0 ms latency
* 50 ms latency
* 100 ms latency
* 250 ms latency
* 500 ms latency
* Jitter
* Packet loss
* Duplication
* Reordering
* Burst delivery
* Disconnect
* Reconnect
* Death and respawn repeated 50 times
Manual feel tests
Verify:
* Instant movement still feels the same
* Rocket knockback remains smooth
* Grenade knockback remains smooth
* Slope down dash still launches the player
* Wall-jump chains work
* Player contact resets abilities
* Weapon contact resets abilities
* Projectile contact resets abilities
* Explosion resets abilities
* Freeze plus downward shooting launches upward
* Dash follows camera-relative WASD
* Holding dash keys does not cancel dash
* New movement input takes control instantly
________________


20. Implementation and migration order
Stage 0 — Preserve behavior
* Keep the current movement-code report
* Keep rocket and grenade regression tests
* Add movement baseline tests
* Do not change feel
Stage 1 — Shared movement data
Introduce:
MovementCommand
MovementState
MovementConfig
MovementStepEvents
MovementExternalEvent
conversion helpers
No runtime behavior change.
Stage 2 — Shared movement kernel
Extract current local movement and collision behavior into reusable functions.
Apply intentional changes:
* Omnidirectional ground and air dash
* Dash-momentum protection
* Remove Ground Return
* Ground-capable down dash
* Horizontal-only freeze
* Fourth-power freeze curve
* Universal reset
* Explosion reset events
Do not change network authority in the same task.
Stage 3 — Client-trusting network integration
* Client simulates and reports movement
* Server validates sanity
* Server validates lifecycle
* Server validates bounds
* Server validates collision
* Server replicates accepted state
Stage 4 — Dynamic collision replication
Add consistent multiplayer contact for:
* Players
* Bodies
* Weapons
* Projectiles
* Explosions
* Moving structures
All relevant contacts trigger universal reset.
Stage 5 — Sequenced commands
Add:
* Input sequence
* Client tick
* Recent-command bundling
* Duplicate rejection
* Old-life rejection
* Held and edge action semantics
Stage 6 — Prediction history
Add:
* lastProcessedInputSequence
* Prediction history
* External event history
* Contact history
* Rewind
* Replay
* Render-only smoothing
Stage 7 — Optional stronger server authority
Later:
* Server derives movement from commands
* Client position becomes diagnostic
* Server acknowledges inputs
* Client rewinds and replays
* Anti-cheat becomes stricter
This is an authority upgrade, not a movement redesign.
Stage 8 — Worldwide validation
Test:
* High latency
* Jitter
* Loss
* Duplication
* Reordering
* Interruption
* Reconnect
* Repeated respawn
* Projectile and movement interactions
________________


Canonical design summary
instant horizontal player control


vertical momentum preserved


external knockback persists until WASD takes control


omnidirectional additive dash


dash momentum survives held trigger direction


new movement input overwrites horizontal velocity


one air jump


held jump attempts whenever contact restores it


Q down dash at -100


down dash works on ground and slopes


five-second horizontal-only freeze


vertical knockback always passes through freeze


freeze suppresses but does not delete horizontal impulse


touching literally anything resets every movement ability


explosions also reset abilities


current local collision feel is preserved


client movement is initially trusted after sanity validation


shared structures preserve a path to stronger authority later
This document is the target MiMITA movement reference.
Every future movement or networking task should compare its changes against this specification.

## User-reported large movement disagreement — 2026-10-16

The user reports seeing roughly 25 m between their client position and the server's
position, followed by repeated correction/rubber-banding toward an old position
when returning near it. They suspect collision or passing through world geometry,
but the cause is unverified. Track this with networking's snapshot, input
acknowledgement, collision correction, and major-error correction requirements.

Do not resolve this by blindly accepting client transforms or disabling world
collision. First capture predicted position, server position, last processed input,
correction class/reason, collision result, map bounds, and transform/lifecycle
identity at the first divergence. The desired result is responsive movement with
valid collision and a bounded, explainable correction that does not keep pulling
the player toward obsolete state.

## Consistent bounce on physical impacts — 2026-11-01

**Desired behavior:** every physical collision impact produces a reliable bounce
response. Contact category, actor turning, and finite edge or corner geometry
must not silently remove the response. This includes weapon-to-world impacts,
actor-to-world body contacts, actor-pair contacts, and impacts while the actor is
turning or steering.

Use the shared collision response and fixed 60 Hz gameplay path. Adjacent
triangle features may be merged when they represent one physical contact; they
must not turn one impact into repeated artificial impulses or suppress its
bounce. The exact response magnitudes and how sustained resting contact differs
from a new impact remain tuning decisions and must be verified with representative
runtime scenarios.

Status 2026-11-03: bounce applies to every impact surface, including walkable
slopes. A flat floor that is already supporting the actor is treated as support,
not a new impact, so ordinary walking does not micro-bounce. Slopes and walls
use the configured bounce normal; tangential velocity is retained according to
`bounce.friction`. Do not project a walkable slope impact to a near-stop.

## R-MOVE-SIM-REPLAY-01 — Movement runs with replay capture off

The fixed gameplay tick must run independently of replay recording. Disabling
capture must leave recording off while preserving input, movement and network
prediction. Playback and freecam retain their documented simulation gates.

Good events: with replay_record 0, agent.move.applied reaches start and end
with advancing movement_simulation_tick and nonzero position displacement.
With capture enabled the same movement remains available.

Bad events: a completed movement command remains at tick 0 while recording is
off, or ordinary movement silently enables replay capture.

Decision log

- 2026-12-20 — Keep simulation independent of replay capture. Launch mode 79
  disables recording and skipped the shared tick. In isolated run
  20261221_040806, enabling replay_record restored movement. This follows
  issue-2d5ecc26fffc and context ctx-cf464cfc983c. Check both capture states
  in Payload on mimita-pipes.

## R-MOVE-GROUND-DIRECT-01 - Optional direct grounded steering

Decision log

2026-12-24 - User decision, issue-0192328187b8, ctx-74d910c71183.
Source ground acceleration retains perpendicular velocity after a direction
change. Run 20261224_191424 recorded 12.116 m/s of old forward velocity
at tick 336 after switching left. Keep Source ground behavior as the default
for existing policies and offer ground_direction_mode = "direct" in the
Source motion policy. Direct walking sets horizontal base velocity to normalized
input times the scaled ground speed on grounded ticks with input. Diagonals
have the same speed as cardinal input. With no input, use existing ground
friction. Source air acceleration remains the airborne controller.

Resolve a valid jump before direct ground steering, including an immediate
landing jump. Preserve external impulse as a separate contribution in direct
mode so walking cannot erase it. Use the existing impulse friction and collision
paths. Retain dash momentum protection while it is active and use the existing
collision and surface response for slopes and moving supports. A fresh movement
direction may take control of protected dash momentum under the existing dash
rules. Client and server consume the same validated, replicated policy.

Good evidence: on the flat probe, each ordinary grounded input switch reaches
the desired horizontal base velocity on its first simulation tick, within
0.1 m/s. Capture input, velocity, grounded state, policy and generation per tick.
Air turns retain the previous component and add velocity along the wish direction.
An immediate landing jump retains horizontal carry. Compare dash and knockback
with walking, release input, test reversals and diagonals, and compare matching
client/server ticks. Disabled mode must reproduce the existing Source response.

Bad evidence: perpendicular walking velocity exceeds 0.1 m/s on an ordinary
grounded switch, a valid jump loses carry to ground steering, an external impulse
is erased by walking, or matching client/server policy and inputs diverge.
Runtime proof and human feel review remain separate from compilation.

2026-12-24 - Supported contact gaps. Run 20261224_202513 recorded
alternating raw ground flags on the flat probe while stable ground and world
contact remained true. At tick 1346 the new direction received air acceleration
before direct steering at tick 1347. For direct mode, treat one fixed tick of
lost raw ground with stable world support and nonpositive vertical velocity as
grounded for walking and valid ground jumps. A real upward jump or loss of world
contact remains airborne. Verify the first simulated movement after a switch
and a jump from support, plus walking off an edge.

2026-12-24 - Tick-start support. Gen 1557 run 20261224_203914
still recorded an occasional air acceleration tick on a direction switch
before the post-collision ground step. Apply direct walking from tick-start
support before collision, unless a jump or protected dash owns the velocity.
Collision remains responsible for clipping movement. Preserve the post-contact
jump decision for a landing in the same tick. Verify the first processed
direction change and airborne turns in a new recording.

2026-12-24 - Generation 1558, run 20261224_204530. The direct probe
reached 20 m/s aligned velocity on the first processed supported movement
after turns, reversal and diagonal input. The air turn at ticks 3015–3017
retained -20 m/s forward and added -0.4 then -0.8 m/s sideways. Dash and
repeated jumps retained horizontal carry. The source comparison retained
perpendicular velocity. The recorder samples new input before its movement
result and raw contact flags intermittently drop on this flat map.
Client/server velocity agreement remains unproven. A same-server-tick and
wish comparison includes large sign differences in the server velocity field.
Verify the authoritative movement state and sampling alignment, then test
knockback, slopes and moving platforms before accepting the rule.

2026-12-24 - Coordinate boundary. In run 20261224_204530, the client
recorded world-space movement while the server consumed camera-relative
packet axes as world-space movement. At yaw -90 degrees, forward maps to
world (0,-1). Convert direct-mode server commands using the packet camera
basis before the shared kernel. Preserve camera-relative input in the server
input owner for subsequent fallback commands. Source compatibility mode
keeps its existing path. Verify matched world directions and velocity on
both sides with the pinned live run.

2026-12-24 - Generation 1559, run 20261224_205531. After converting
camera-relative packet input at the server boundary, 503 steady samples
matched by server tick and input had 0 m/s horizontal velocity difference.
The direct probe reached 20 m/s aligned on the first processed movement
after turns and reversal, and 14.142 m/s on each diagonal axis. The air
turn at ticks 3002–3003 retained -20 m/s forward and added -0.4 m/s
sideways. Dash reached -30 m/s and repeated jumps retained -20 m/s.
The source comparison retained 6.974 m/s perpendicular at tick 1225.
Raw ground flags intermittently drop on the flat map. Capture input is
sampled before its movement result. Knockback, slopes, moving platforms,
and human feel remain to be verified.

2026-12-24 - Landing transition, run 20261224_210125, generation 1559.
The tightened jump probe recorded ground contact at tick 3296, jump input
at 3297, and vertical velocity 7.5 m/s at 3298 with horizontal carry
of 20 m/s. The direct turn samples reached aligned velocity on the next
processed tick. A separate 547-sample steady client/server comparison
recorded zero horizontal velocity difference. Input and velocity in a
recorder row can straddle the simulation step.

2026-12-27 — Header-fanout movement ownership, issue-25f5d7eea1d8, context
ctx-42b02d2cdb53. Move Player's movement-contact set/history, air debug, and
sprint state into one contiguous `PlayerMovementState` behind an opaque
deep-copying handle in `physics/movement/player-movement-state.h`; keep the
fixed 60 Hz movement formulas, fields, and copy/move/reset behavior unchanged.
`player.h` must stop including `movement-types.h`; only real movement readers
include the new header and cache one state reference per tick. This is a
header-ownership decision, not a new movement model. Falsifiable check:
canonical post-build depfiles show the new owner fanout near its real readers
and substantially below player.h's 228 TUs, while pinned movement proof shows
no material tick-time regression; if the measured indirection cost regresses,
fallback keeps hot contact/history by value and moves only cold debug/sprint
fields. Measured in generation 1648: movement-types.h 270 -> 193,
player-movement-state.h 14, player.h 228; inline get fast paths keep a single
pointer load. Isolated run 20261227_165126 loaded generation 1648, joined,
applied `agent.move 1 0 60` for 60 ticks with displacement, and logged server
players_avg_ms median 0.5903 ms (p95 0.8979 ms) over 67 windows at median
59.964 Hz; host contention caused snapshot starvation, so this is behavior
evidence and a raw timing sample rather than a clean matched baseline.
