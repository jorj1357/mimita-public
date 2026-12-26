# Luau-authored movement and animation for players and NPCs

Status: DRAFT for review. Source implementation added 2026-12-21; runtime
proof passed on generation 1465 (runs 20261222_000958 and 20261222_001116).
Human visual review (Gate 2) remains pending and has not been claimed.
Handoff: `docs/workflows/luau-player-npc-motion-handoff.md`.
Implementation issue: `issue-f7861e3563d0`.
Related work: `issue-66dded389b23` (ffatest), `issue-aba1be512746`
(`R-ANIM-LUA-01`).

## Goal

A creator can author movement policy, camera FOV and animation behavior in
the in-game Luau editor for both players and NPCs. The ffatest creation
demonstrates a slower Counter Strike style with distinct, stable animations
using the existing boy/girl body GLBs. Saving a valid script updates the
running creation without a C++ rebuild. Other modes retain their defaults.

## Existing owners and gaps

| Area | Inspect first | Current source finding |
|---|---|---|
| Movement | `docs/specs/movement/movement.md`, shared movement kernel and `MovementJsonConfig` | Implemented: `src/motion/motion-policy.cpp` validates/overlays `MovementConfig`; consumed by `makeCurrentRuntimeMovementConfig()` (`movement-conversion.cpp`), client/NPC `physicsMainUpdate_Internal` (`physics-mini.cpp`), server player simulation (`server-players.cpp`) and crouch speed via `applySprintToMovementConfig` (`movement-step.cpp`) |
| NPC input | `npc.set_move_input`, `npc.clear_move_input` in the Luau registry and host | Scripted NPC input exists and remains separate from movement policy; NPC physics uses the same effective policy overlay as players |
| Camera | `src/network/community-match-client.cpp`, camera owner, actor presets | Implemented: `motion.set_policy` camera section replicated via `PACKET_LUAU_SNAPSHOT` kind 4; `engine-tick-camera.cpp` applies `camera.policy.*` over `CamConfig` without mutating saved settings and restores on clear/reset; `config/actor-presets/ffatest.json` no longer forces FOV 100 |
| Animation | `docs/specs/animations/animations.md`, `R-ANIM-LUA-01`, `Player::updateProceduralAnimation`, avatar animation registry | Implemented source path: `motion.set_policy` animation section -> `LuauMotionPolicy` -> `Player::updateProceduralAnimation` (same final overlay/pose owner); states select clips, layers compose part masks in actor space, per-actor transition blend from last composed pose, bounded `anim.script.*` events |
| Creation | `config/world-projects/templates/ffatest/scripts/main.luau`, `config/movement/movement-ffatest.json` | Template script now declares `motion.set_policy` and owns slower CS-style movement, editable FOV and distinct idle/walk/strafe/crouch/jump/land composition; template mode/actor preset no longer selects competing movement/FOV JSON |

Runtime verification passed for the new source path on generation 1465
(see Runtime proof below). The legacy preset files remain available for other
modes and for rollback; `ffatest` no longer references `movement_preset` or
`camera_fov`.

## Capability matrix (source audit, 2026-12-21)

| Rule | Capability | Script registration | Native consumer | Source status | Runtime proof |
|---|---|---|---|---|---|
| R-LUA-MOTION-01 | Shared movement policy | `motion.set_policy` in `config/luau/capabilities.json`; `api_motion_set_policy` in `luau-script-host.cpp` | `LuauMotionPolicy::applyMovementOverlay`, `crouchSpeedOverride`; shared kernel `movement-step.cpp`; player/NPC callers | supported | proven in run 20261222_000958 (speed/crouch/client+server samples) |
| R-LUA-MOTION-02 | Camera policy | same capability + snapshot kind 4 (`motion-policy.h`) | `server-gamemode.cpp` snapshot send; `multiplayer-tick.cpp` client apply; `engine-tick-camera.cpp` effective FOV/aim transition/restore | supported | proven in run 20261222_000958 (FOV 95 -> 110 -> 95, restore) |
| R-LUA-MOTION-02 | Client FOV restore | `CommunityMatchClient::reset` clears client policy; server `closeRuntime` broadcasts clear | `engine-tick-camera.cpp` emits `camera.policy.restored`, reads unmodified `CamConfig` | supported | proven in run 20261222_000958 (`previous_fov=95`, `restored_fov=100`) |
| R-LUA-MOTION-03 | Animation state/layer composition | animation section of `motion.set_policy` | `Player::updateProceduralAnimation` in `player-animation.cpp`; `AnimOverlayBuffer`; avatar clip registry `AvatarAnimationRegistry`; same fixed-tick pose owner | supported (source) | proven in run 20261222_000958 (3251 pose events, boy and girl GLB rigs, arm layer) |
| R-LUA-MOTION-03 | Visual-only separation | policy capability is server-context only; client slot is replicated read-only | client scripts cannot mutate authoritative pose/movement; pose path is shared server-published revision | supported | proven: replicated revisions in run 20261222_000958; no client API denial |
| R-LUA-MOTION-04 | Validation/rollback/cleanup | `parseSpec` in `motion-policy.cpp`; compile/rollback in `luau-script-host.cpp`; `failScript` and `closeRuntime` clear policy | `motion.policy.rejected` retains prior revision/hash; `reloadRuntime` keeps valid VM on compile failure | supported (source) | proven in run 20261222_000958 (compile reject, semantic reject rev2 retained, match_reset clear) |
| R-LUA-MOTION-04 | Live reload without rebuild | `worldproject script-save` / external `working/scripts/main.luau` poll (`pollRuntime`) | server/client reload path; `motion.set_policy` top-level runs on new VM; snapshot kind 4 update | supported (source) | proven in run 20261222_000958 (rev1 -> rev2 on saved script, same generation 1465) |

Every new event is emitted through `StructuredLogger`: `motion.policy.activated`,
`motion.policy.rejected`, `motion.policy.cleared`, `motion.movement.sample`,
`camera.policy.applied`, `camera.policy.restored`, `anim.script.activated`,
`anim.script.pose_applied`, `anim.script.rejected`, `anim.script.cleared`.

### Policy schema, precedence and cleanup

- Movement values are metres/second, seconds, degrees or unitless factors as
  named in `motion.set_policy`'s registry description. `source` mode maps
  `ground_speed` to `sourceMaxSpeed` and `friction` to `sourceFriction`;
  `mimita`/`accel`/`smash` map `friction` to `groundFrictionAmount`.
  `crouch_speed` caps effective ground speed while crouch is held without
  changing the shared `MovementConfig` struct layout.
- Camera precedence is: active Luau camera policy > mode `aim_fov` > actor
  preset/mode FOV > `CamConfig`/player settings. The policy reads and writes
  only effective camera FOV; it never mutates `config/camconfig.json` or the
  player's saved settings. Clear/reload/reconnect transitions back to
  `CamConfig` and emits `camera.policy.restored`.
- Animation state clips and layer masks are validated by the server; every
  actor evaluates the same revision at the fixed tick. Layers compose in
  listed order in `actor` space; a weight-1 layer fully replaces the base
  channel for its masked parts. Transitions blend from the last composed pose
  using the state/layer `blend_seconds`; clip time resets only on clip change,
  not per frame. Invalid clip/part names are rejected before activation.
- The server owns activation and increments a monotonic revision only when
  the canonical policy changes. Clients apply the validated snapshot at the
  next safe client boundary; script failure, runtime close and match reset
  clear scoped policy. Unchanged calls are idempotent and return the current
  revision.

## Currently working / open gaps

- Source implementation: complete for the shared policy owner, movement
  overlay, camera policy, animation composition and ffatest template migration.
- Runtime proof: passed on generation 1465; see Runtime proof below for pinned
  build, script hashes, run IDs, journals, measurements and screenshots.
- Human visual review (Gate 2): pending. Screenshots are captured evidence,
  not human acceptance.
- Known implementation note: `motion.set_policy` currently publishes only
  from server-context scripts; a client-only visual animation override API
  remains intentionally absent to keep gameplay pose authority single-owned.
- Clip coverage gap: the boy and girl body GLBs prove the ffatest clip set on
  `abusiveboy`, `girllargev2`, `girllargev3` and `demongirlv2`; however
  `demongirlv2` lacks the `mimita_sizing_6_defend` clip used by the arms layer,
  and some non-ffatest-preset avatars in the run (`monsterbrute`, remote
  avatars, an empty avatar) lack selected clips. Those actors fall back to the
  legacy clip or skip the layer with bounded `anim.script.rejected` reasons
  (`layer_clip_missing`, `clip_missing_on_rig`) rather than applying a wrong
  clip. Aligning every avatar's clip library is follow-up asset work.

## Target behavior

### R-LUA-MOTION-01 — Shared movement policy

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | players and NPCs | shared movement kernel + Luau host | - | 2026-12-21 |

Luau selects and tunes a validated, mode-scoped movement policy for players
and NPCs. Expose ground speed, acceleration, deceleration, friction, air
control, jump timing, crouch speed and ability gates. Keep ground rules
independent of air strafe. NPC input decisions and movement physics remain
separate. Both actor kinds use the same policy semantics and shared collision
and integration. Player input still comes from the player.

Numbers: policy fields and units must be documented in the capability schema.
The ffatest slower profile is editable in its Luau script; tune values with
measured speed and acceleration. Avoid changing global defaults.

Good events: record actor, tick, policy revision, effective ground/air state,
input and velocity at bounded sample points. Bad events: invalid policy
applied, player/server prediction mismatch, stale revision after exit.
Falsifier: the same grounded input changes when only air tuning changes.

The server validates and publishes the effective policy revision. Client
prediction uses the same validated values and activation tick. If the script
selects state-dependent policy, define a deterministic shared resolution
contract. Do not depend on unsynchronized client Lua decisions for physics.

### R-LUA-MOTION-02 — Camera policy

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | creation camera | existing camera owner + Luau host | - | 2026-12-21 |

Luau selects bounded base FOV, aim FOV scale and transition duration.
Client presentation applies the effective policy with documented precedence
over the creation's actor preset. Preserve the user's previous settings on
exit. FOV changes must not alter gameplay movement or pose authority.

Numbers: FOV units and transition seconds are documented in the schema.
Good events: effective FOV, policy revision, transition state and restoration.
Bad events: non-finite FOV or a persistent override after leaving.
Falsifier: the live script changes its FOV value but the effective view stays
at the old forced preset value.

### R-LUA-MOTION-03 — Animation composition

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | player and NPC animation | existing pose owner, R-ANIM-LUA-01 | - | 2026-12-21 |

Luau selects states, clips, timing, part masks, layers and blend weights
using the reviewed animation primitives. Reuse existing GLB meshes and rig
mapping. Provide idle, walk, strafe, crouch, jump and land policies for
ffatest. Keep arms independently composable from legs and torso. Use the
existing fixed-tick evaluator and render interpolation. Preserve phase and
blend from the last evaluated pose across transitions. Avoid resetting
clip time every frame or silently applying competing procedural motion.

Numbers: blend durations, weights and clip timing are script settings.
Good events: actor, script hash, tick, state, layers, masks, weights and
applied pose. Bad events: invalid rig channels, non-finite poses, budget
overruns or two writers for the same pose. Falsifier: changing walk phase
moves an arm that a full-weight independent layer holds fixed.

Visual-only client scripts use read-only state. Any pose affecting hit
volumes or gameplay requires the shared validated authoritative pose path.
Respect `R-ANIM-LUA-01` for coordinates, layer order and fallback. Under
`R-ARM-AIM-02` (`issue-03b31bc765b6`), `animation.procedural.mode = "layer"`
with a `parts` mask applies the procedural neutral/look pose only to those
parts over the normal clip; the default `"replace"` keeps the prior full-pose
behavior.

### R-LUA-MOTION-04 — Live authoring and cleanup

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | script lifecycle | Luau host and existing policy owners | - | 2026-12-21 |

Validate a new script revision before activation. Publish at a safe tick
boundary, retain the last valid revision on error, and report source line
and reason. Bound script work. Clear scoped policies on mode exit, despawn,
disconnect and script failure. Maintain legacy behavior for actors without
a script. Reuse existing revision and permission mechanisms.

Good events: revision activated or rejected with retained hash, actor and
tick; policy restored on exit. Bad events: duplicate callbacks, stale
policies or partial application. Falsifier: an invalid edit changes the
active policy or crashes the game.

## Acceptance

1. Open My Creations > ffatest. Edit movement, FOV and animation policy in
   the in-game Luau editor. Save and observe the change without a C++ build.
2. Compare player and NPC movement with the same input policy. Verify
   ground/air separation, crouch, jump and server/client prediction agreement.
3. Observe idle/walk/crouch/jump/land transitions on both body rigs and
   an NPC. Check stable blends and independent arm layers in motion.
4. Verify FOV transitions, previous settings on exit, valid reload and
   invalid-edit rollback. Preserve default behavior in another mode.
5. Pin build, script hash, run IDs and client/server journals. Record numeric
   speed, prediction error and pose continuity. Obtain human visual review.

## Implementation order

Audit existing capabilities and owners first. Review the policy schema and
activation contract, then implement shared movement, camera and animation
interfaces through existing owners. Migrate ffatest policy and prove the
live editor workflow. Use the root dev-loop for builds and runtime proof.
Resolve exact tuning values and clip assets during review.

## Runtime proof (2026-12-22)

### Pinned identities

- Source issue: `issue-f7861e3563d0`. Spec: this document.
- Game DLL: generation **1465**, attempt
  `game-dll-20261222T000901883904Z-a9952b`, build request
  `build-request-1255babb296d`, path
  `build/game/generation-1465/game-g1465.dll`, SHA-256
  `a23bc518a80970dd18234fcd2808c0b79517e008896d86d90457dfc1c0a6894a`.
- Executable identity in both runs: `.dev/builds/2026-12-20T23-22-33.198663Z/mimita.exe`,
  SHA-256 `375cfa21e5e65165ef5958f99b274793cde7c6de99260b74a886335cfb644802`,
  source generation 6, launch mode 82, map `grasslands`.
- Template script SHA-256 (initial and restored):
  `5efb2c8a0e799656277b2e9d0287eb6e01860629beb9cbac607350bab9670554`.
- Live-edit script SHA-256 (rev 2):
  `ac86c3551956f5eb2c4fed9950c503a8311d8adaaaeb31afc9f40483bd278f6c`.
- Main scenario `devscripts/scenarios/ffatest_luau_motion_v1.json`, run
  **`20261222_000958`**: verdict **PASS 17/17**, journals
  `logs/2026-12-22/20261222_000958/client-01/events.jsonl` and
  `logs/2026-12-22/20261222_000958/server-01/events.jsonl`, result
  `logs/2026-12-22/20261222_000958/scenario-results/`.
- Second-mode scenario `devscripts/scenarios/ffatest_luau_motion_default_mode_v1.json`,
  run **`20261222_001116`**: verdict **PASS 7/7** on the same DLL; zero
  `motion.policy.*`, `motion.movement.sample`, `camera.policy.*` or
  `anim.script.*` events and zero `process.crash`.
- Screenshots (client-01/screenshots):
  `6265-ffatest_motion_airborne.png`,
  `7007-ffatest_motion_before_edit.png`,
  `9339-ffatest_motion_after_edit.png`,
  `333-ffatest_motion_restored.png`. These are captured evidence only;
  **Gate 2 human visual review has not been performed**.
- Local working project `%LOCALAPPDATA%/Mimita/WorldProjects/ffatest/working/scripts/main.luau`
  matches the template hash above after the test restored it; the previous
  working project was backed up to `ffatest/luau-motion-backup-20261221-185224`.

### Ledger of proven behavior

| Claim | Evidence from run 20261222_000958 |
|---|---|
| Policy revision replicated | `motion.policy.activated` rev 1 from `server_lua` and `replicated`: mode `source`, ground speed 6.5 m/s, base FOV 95, 10 states, 1 layer, script hash `5efb2c8a...`; rev 2 identical for client with 12.0 m/s, FOV 110, clip edits; rev 3 restored 6.5/95. |
| Live edit without rebuild | `worldproject script-save` at t=43.45 produced `luau.script.reloaded` and rev 2 (`motion.policy.activated`, `anim.script.activated`, `camera.policy.applied` target 110) while the process kept generation 1465. No build was requested between runs. |
| Invalid edit rollback | Compile error save produced `code_editor.live_reload.rejected reason=compile_error`; policy remained rev 2. Semantic invalid save (`ground_speed=999`) produced `motion.policy.rejected` with `movement.ground_speed out of range [0.500000, 60.000000]`, retaining revision 2 and hash `ac86c355...`. Movement afterwards stayed on rev 2 (post-teleport max 12.019 m/s client). |
| Movement policy (player) | Post-teleport samples with non-zero input: client max **6.507 m/s** (rev 1) and **12.019 m/s** (rev 2); server max **6.411 m/s** and **11.767 m/s**. Crouch cap: client settled **3.000 m/s**, server settled **2.870 m/s** under `crouch_speed=3.0`, proving `simulate-tick` crouch input propagation. Jump/airborne samples and fall/jump states observed. |
| Movement policy (NPCs) | Server `motion.movement.sample` present for every revision: rev 1 n=35 post-tick-1000, p50 4.79 m/s, p90 6.52, max 9.25; rev 2 n=180, p50 7.10, p90 11.42, max 16.55; rev 3 n=37, p50 3.53. NPC samples include combat/collision impulses above the ground cap; normal medians track the policy. |
| Prediction agreement | `local.reconcile` 60 one-second windows: 0 **hard** corrections; 17 soft corrections total, all in 3 teleport/respawn-boundary windows (6.895 m at spawn/teleport transition, 0.331 m and 0.420 m after explicit teleports). The **36 clean post-teleport windows** (t=30.32-48.41, 51.41-57.42, 58.42-67.43) all reported `corrections=0` and `max_correction_error_m=0.0`. |
| Camera policy and restore | `camera.policy.applied` reached 95.0 (rev 1), 110.0 (rev 2) and 95.0 (rev 3); rev 2 first sample transitioned smoothly (95.16 ... 110.0). On Play Test exit, `motion.policy.client_cleared reason=match_reset` and `camera.policy.restored previous_fov=95.0 restored_fov=100.0` emitted. |
| Animation states and clips | 3251 `anim.script.pose_applied` events across 16 actors and revisions 1-3, zero non-finite pose values. State counts: walk 1457, strafe_left 516, strafe_right 515, fall 439, jump 197, idle 109, crouch_walk 8, run 5, land 5. Rev 2 switched idle to `mimita_sizing_6_idle_005` and walk/strafe_left to `mimita_sizing_6_walk20261018`; rev 1/2/3 each show clip/state transitions. |
| Boy and girl body rigs | Boy rig (`abusiveboy`, local player + NPC/contact actors) applied all state families and the `mimita_sizing_6_defend` arms layer (mask `["leftArm","rightArm"]`, weight 1.0, actor space). Girl GLB rigs (`girllargev2`, `girllargev3` using `girl-large-mimita-v*.glb`; `demongirlv2` using `mimita-girl-v7.glb`) on NPCs/contact actors applied scripted idle/walk/strafe/jump/fall clips. `demongirlv2` skipped the defend layer with `layer_clip_missing` rather than applying a wrong clip. Local ffatest role forces `abusiveboy`, so girl-rig proof is on replicated NPC/map actors. |
| Blend continuity | 2186 state/clip transitions across the run; `blend_alpha` spans transitions with 2182 start frames at 0.0, intermediate samples (e.g. 0.024-0.998) and 825 fully settled frames at 1.0. Clip time and final pose remain inside `Player::updateProceduralAnimation` (single pose owner). |
| Performance | Client `performance.fps` sample reports avg frame ~2.05 ms; `PlayerAnimation` scope 16750 calls, 905.8 ms total, **0.054 ms avg**, 4.97 ms max over the run; `EngineTick::Simulate` 2580 calls, 931 ms total, 0.361 ms avg, 3.53 ms max. Server `physics_advance_kinematics` avg ~0.155 ms. No policy-related stall or crash recorded. |
| Cleanup / default mode | Working project script restored to template hash; second-mode run 20261222_001116 passed 7/7 with zero motion/camera/anim policy events, demonstrating legacy defaults remain in other modes. |

### Remaining gaps / follow-up

- Gate 2 human visual review is still required; do not record acceptance until
  a human reviews movement, FOV, clip transitions, blends and arm layers in
  motion.
- Avatar clip coverage: `demongirlv2` lacks `mimita_sizing_6_defend`, and
  non-ffatest avatars (`monsterbrute`, remote avatars, empty avatar) fell back
  via `anim.script.rejected` (`layer_clip_missing` 12, `clip_missing_on_rig`
  10). The ffatest preset pair `abusiveboy`/`abusivegirl3` has the full clip
  set.
- No client-side `motion.set_policy` mutation; the replicated read-only client
  path is intentional.
- Observed pre-teleport/spawn samples can exceed the ground cap because of
  spawn/fall/combat impulses; clean ground movement windows obey the policy.
- `config/movement/movement-ffatest.json` remains a pre-existing unrelated
  dirty file and is no longer referenced by ffatest mode/preset.

## Decision log

### 2026-12-21 — Creator control

Decision: Luau owns authored policy and composition for players and NPCs.
C++ owns reusable simulation, validation and pose evaluation. Reuse body
meshes with mode-specific clips. Context `ctx-96ad59c1666b` and
`ctx-8609dc495549`.

### 2026-12-21 — Shared validated policy owner

Decision: one server-validated `MotionPolicy` revision (`src/motion/motion-policy.*`)
carries movement, camera and animation sections; the server publishes the
same validated JSON to clients over `PACKET_LUAU_SNAPSHOT` kind 4. Movement
overlay is applied at the existing `MovementConfig` consumer points and the
existing shared kernel performs all collision/integration; camera policy is
applied by the existing camera owner without mutating saved settings; pose
composition is performed inside `Player::updateProceduralAnimation` using the
existing avatar clip registry and final overlay. Legacy JSON presets and
procedural/pose fallbacks remain active for actors without a policy and for
all other modes.

Alternatives rejected: per-script arbitrary client decisions (unsynchronized
prediction), a second pose writer (violates `R-ANIM-LUA-01`), direct mutation
of `config/movement/movement-ffatest.json` at runtime (not creator-editable
in-project policy and leaves competing JSON decisions), and expanded
`MovementConfig` fields (315-source header fan-out without a current owner
need; crouch cap is applied in the shared sprint/crouch config helper).

Falsifiable check: a live `script-save` on ffatest produces a new
`motion.policy.activated` revision, `motion.movement.sample` speed changes for
both player and NPC, `camera.policy.applied` shows the new base FOV, and
`anim.script.pose_applied` shows the edited state/layer clip; an invalid save
emits `code_editor.live_reload.rejected` / `motion.policy.rejected` while the
previous revision continues to drive movement and pose. Issue
`issue-f7861e3563d0`.

### 2026-12-22 — Runtime proof with single policy owner

Decision: Keep the single server-validated motion policy revision, the shared
movement kernel, the existing camera owner and `Player::updateProceduralAnimation`
as the only owners, and treat the generation 1465 runs as the runtime proof
while leaving Gate 2 human visual review open. Context
`issue-f7861e3563d0`.

Alternatives rejected because: a client-side physics prediction policy would
duplicate authority; a second pose writer would violate `R-ANIM-LUA-01`; and
mutating `config/movement/movement-ffatest.json` would not be creator-editable
or restore safely on exit.

Falsifiable check: the pinned run 20261222_000958 passes 17/17, the second-mode
run 20261222_001116 passes 7/7, live save changes rev1->rev2 speed/FOV/clips at
generation 1465, invalid saves retain the previous revision, and leaving the
creation emits `camera.policy.restored` (95 -> 100).

## Clarification — full Lua pose authoring

### R-LUA-MOTION-05 — Neutral until the script authors motion

The user wants movement behavior and animations authored in Luau for players
and NPCs. With the mode's animation policy active and no authored motion
selected, the body keeps a normal standing neutral pose while moving. No
default walk, arm sway, aim or procedural locomotion is added. A neutral
standing pose may be authored per rig so it need not be the raw GLB bind pose.
Movement still follows the shared validated simulation.

Luau must be able to define poses/keyframes, timing, transitions, masks and
state selection. Clip selection alone is insufficient. Reuse
`R-ANIM-LUA-01` and the existing pose owner. With an active explicit neutral
policy, missing authored motion holds neutral and reports a bounded diagnostic.
Other modes retain their existing fallback. Define handling for required
gameplay reactions and rig validation before activation.

The generation 1465 path lets Luau select existing clips, speed, blends and
layers. Native code still selects locomotion state and can fall back to
legacy locomotion when a clip is missing. This is partial support for the
clarified requirement.

Proof must show a moving player and NPC holding the same authored neutral
pose, then changing pose from Lua keyframes after a live save. Check that
legacy locomotion does not leak into unselected limbs. Verify invalid edits
retain the last valid revision and default modes remain unchanged.

Context `ctx-36253025853a`. Related animation issue `issue-aba1be512746`.

### R-LUA-MOTION-05 implementation contract (2026-12-22)

The procedural authoring contract lives in
docs/specs/animations/animations.md (R-ANIM-LUA-02). The ffatest template
uses motion.set_policy({animation={procedural={...}}}) with explicit neutral
part poses, look rules for torso/head/arms, planted-foot IK parameters and
look-driven hybrid ragdoll enablement. Procedural mode suppresses legacy
locomotion/aim/weapon pose leakage; legacy modes without an active policy keep
their existing behavior. Proof requires player and NPC nim.procedural.pose
samples, foot slip/step clearance metrics, ragdoll stability samples, live
edit revision change, invalid edit retention and default-mode isolation.
Decision: keep C++ as the owner of raycasts/IK/physics and Luau as the owner of
pose values, weights, limits and smoothing; no second pose writer or separate
animation engine. Alternatives rejected because: script-side physics would
duplicate authority and collision; clip-only animation cannot express planted
feet or look-driven procedural bends. Falsifiable check: run
fatest_luau_procedural_anim_v1 on a pinned generation and observe the
good events with bounded metrics, plus a live-edit revision and rejected
invalid edit.

Pinned proof (2026-12-22): generation 1486 DLL
`9d3361d9ac519ec607430eb83b1912e15417f24323070f1b05a99d9805340f63`
passed `ffatest_luau_procedural_anim_v1` run 20261222_062818 (14/14, zero foot
violations; live edit rev1->2->rejected->3, camera 95->100 restored) and
pinned default-mode run 20261222_063056 (9/9, zero policy/procedural/ragdoll
events). Scripted foot IK uses absolute local leg pose rotations and the
script torso look frame is applied before foot IK; see R-ANIM-LUA-02 decision
log. Human visual review remains pending.

### Avatar choice for ffatest

The user proposed Jason as the mode's new default avatar. The existing
`jason` asset is a candidate. Check rig mapping, neutral pose and clip
coverage before changing the mode-specific avatar policy. Preserve the
existing defaults outside ffatest. Final avatar choice remains tentative.
