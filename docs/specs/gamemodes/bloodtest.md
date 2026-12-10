# Bloodtest

**Purpose:** define the Bloodtest mode family, its default sandbox, and shared
physical-projectile combat, body damage/gore, movement, and bodycam targets.
**Audience:** gamemode, movement, camera, weapon, actor-damage, effects, and
multiplayer contributors.
**Does not:** create a second movement, damage, projectile, camera, or match
lifecycle owner, or claim runtime/visual acceptance without a pinned live run.

## Purpose

Bloodtest is a mode family and a testbed for physical weapons, body damage,
blood/viscera, articulated movement, and body-worn camera presentation. It uses
the shared match, spawn, movement, projectile, actor-damage, camera, and effects
owners. Retrograd, Homigrad, ZCity, and GMod modes are references for the target
feel, not promises to reproduce their internals.

## Variant family

- Selecting the root **Bloodtest** mode enters the free-play **Bloodtest:
  Sandbox** variant. This is the current default: a physical combat sandbox
  without TDM scoring or a forced round lifecycle.
- TDM remains a separate existing mode and is unchanged. Bloodtest's team
  rules are selected explicitly as **Bloodtest: TDM**; the TDM-specific
  lifecycle below applies only to that variant.
- The family supports separately selectable **Bloodtest: Juggernaut**,
  **Bloodtest: Hunt**, and **Bloodtest: Melee Boss** variants. Variants share
  Bloodtest's physical combat/body presentation owners and declare their own
  roster, scoring, respawn, and round rules. Adding a Bloodtest variant does not
  modify TDM.
- Hunt is the round-based hidden-role/murder-mystery style: a dead player stays
  out until the round resolves, then participates in the next round. The
  mentioned 3:50 is an illustrative wait, not a fixed duration; round length
  and role rules are variant-owned settings.
- The legacy team match behavior below is the desired **Bloodtest: TDM**
  contract. Existing `bloodtest_sandbox` content is consolidated as the root
  Bloodtest default rather than presented as a competing top-level identity.

## Bloodtest: TDM contract

- Players use shared multiplayer spawning, respawning, inventory, damage,
  projectile, and match lifecycle systems.
- RED and BLUE each have a configurable roster capacity, initially 25 actors
  per team. Players and any NPC roster fillers count toward that capacity.
- An active match lasts 180 seconds or until a team reaches 50 kills. If neither
  team reaches 50 when time expires, the result is a stalemate regardless of
  which team has the higher score. Actor respawns remain enabled during ACTIVE.
- The repeat loop uses a three-second JSON-configured intermission, ACTIVE, a
  JSON-configured results display (initial duration: five seconds), and another
  intermission. The three-second intermission is the only pre-match wait; there
  is no second countdown unless a future mode explicitly selects one.
- Results show the winner or stalemate and both team scores. The server repeats
  this lifecycle indefinitely while Bloodtest remains selected.
- Bloodtest uses the existing TDM team spawn and safe-fallback rules. Its map
  list begins with the maps in the TDM rotation. Any additional compatible map
  must provide valid RED/BLUE spawn groups or pass the shared validated fallback
  spawn rules; the mode must not depend on a map-specific code path.
- Players and NPCs share the mode's weapon set. Every Bloodtest firearm is a
  physical ballistic projectile with finite travel time and bullet drop;
  hitscan, instant beams, and hitscan fallback damage are forbidden. The
  planned roster is AK-47, M4A1, FAMAS, Desert Eagle, Judgment revolver,
  Glock 17, sawed-off double-barrel, AA-12, Uzi, a new sniper rifle, and the
  existing projectile shotgun. Individual specs define their distinct roles.
  The user has not yet
  selected which subset ships in the first playable slice; the mode loadout
  must allow a smaller staged roster without changing projectile authority.
- Bloodtest: TDM uses the `config/movement/movement-slowdm.json` movement profile.
  The file's current internal preset name is `heavy`; the runtime mapping must
  resolve this requested file unambiguously and give the Bloodtest profile a
  stable mode-facing identifier. Sprint enablement, speed multiplier, and
  stamina drain/recovery are mode-owned, JSON-configurable values.
- The mode forces first person and the `competitive_no_headless` avatar group
  for players and NPCs. The group is authoritative at spawn and presentation.
- The mode selects the bodycam camera profile and physical/hybrid weapon aim.
  Mouse-look target, body/head orientation, arms, and held weapon ease smoothly
  toward the requested facing. Each response is independently configurable in
  live JSON, bounded, and time-step aware. Visual smoothing must not redirect
  authoritative weapon shots or smooth fixed-tick collision/damage state.
- The mode forces first person and starts at a JSON-configured 100-degree FOV.
  Screenshot review may tune the value after the first prototype.
- Crosshair settings are mode-owned: thin red arms and alpha 200/255 as the
  initial visual target. Crosshair style is a HUD setting, not a wall-visibility
  aid.
- Player outlines, friendly outlines, enemy/friendly health bars, damage
  numbers, and hit markers are disabled. Actor hits are communicated through
  visible blood/body feedback; world hits use the world-impact presentation
  below.
- World geometry destruction is forced off for Bloodtest. Ordinary collision
  and projectile impacts remain active. The cause of reported floor
  fall-through is not attributed to destructible geometry or capsule collision
  until a pinned reproduction identifies the first failed collision stage; see
  `issue-2e7b0cd6f868`.
- `features.destructible_body_parts: true` enables shared player/NPC body-part
  health and destruction for this testing mode. Head/torso destruction is lethal.
- NPCs use a team-aware sightline behavior profile. They may travel to and hold
  useful angles, but may aim/fire only when the shared perception owner confirms
  a visible target. They do not track or shoot through walls. Health and damage
  remain controlled by normal role and weapon owners.
- NPCs respawn on the first eligible fixed simulation tick after death through
  the shared respawn lifecycle. Bloodtest's `respawn_seconds: 0.01` is the
  minimum nonzero mode respawn timer; it is not a zero-delay same-tick revive.
- Bodycam settings and Bloodtest weapon overrides are mode-owned JSON. Valid
  live updates affect the next applicable camera render, fixed-tick aim step, or
  weapon action without restarting the match or resetting team score, actor
  life, ammunition, reload state, or weapon cooldown. Field-specific migration
  rules are required for values that change existing weapon state, such as
  magazine capacity.
- Blood presentation and client blood feedback are enabled through the existing
  presentation policy.
- Initial Bloodtest maps do not require long sightlines. The map family supports
  long-sightline layouts as additional authored content without changing the
  combat or projectile rules.

## Weapons

- Every rifle, pistol, and shotgun round is a physical ballistic projectile
  with finite travel time, gravity drop, and authoritative swept world/actor
  collision at the fixed tick. No Bloodtest firearm uses hitscan, instant-beam,
  or hitscan fallback damage.
- Individual weapon contracts define role, fire mode, projectile count, recoil,
  reload, sound, and magazine values. The initial live roster may be smaller
  than the planned list; the selected subset remains a mode-owned weapon set.
- Automatic fire may batch projectile transport records and reuse pooled
  fixed-tick simulation work, but every round keeps an independent trajectory,
  collision, impact, damage event, and lifetime. Clients may predict projectiles
  but cannot author damage. See the shared projectile-firearm networking spec.
- Each weapon has JSON-configurable unequip and equip durations. A weapon is no
  longer fireable once unequipping begins; the incoming weapon becomes fireable
  after equipping completes. Mode overrides may tune these timings live without
  resetting ammunition, reload, cooldown, or match state.
- Firing and impact must not spawn rocket/grenade-style explosion effects. On
  world contact, reuse the shared impact/decal owners to place a material-aware
  3D bullet-hole mark and emit a short, pooled 3D debris burst. Effects use the
  shared effect owner, pooling, and configured budgets.
- Mode weapon overrides cover the weapon definition's gameplay and presentation
  fields, with the master weapon schema defining valid fields. Override
  resolution is a deep merge by weapon ID and is applied atomically to players
  and NPCs. It must not silently ignore fields or reset live weapon state when
  JSON reloads.
- Victim and shooter knockback are zero for these guns. The weapon impact still
  produces its specified world/body hit and gore response; any physical body
  impulse from the shared projectile contact path must be separately accounted
  for so it does not reintroduce unintended gameplay knockback.
- The Uzi starts at 30 rounds loaded and 180 reserve rounds. Its requested
  target empties a magazine in about 0.5 seconds; measure the cadence and server
  cost before treating that target as accepted.
- The Judgment starts with six rounds. The Glock 17 starts with 20 loaded and
  100 reserve. Other weapon capacities and final weapon ordering remain
  per-weapon balance decisions.
- Manual T/R reload procedures use the existing shared weapon-state system and
  the per-weapon state-machine contract in `../weapons/reload-modes.md`.

### Bodycam and hit presentation

- The first-person view is driven by the simulated head pose (`head_world`) and
  shows the actor's arms and weapon. Mouse look supplies the target pose; the
  head, arms, and physically aimed weapon settle toward it using separate
  JSON-tunable response/smoothing values.
- Camera/arm smoothing is presentation and control response. It must not alter
  the 60 Hz authoritative movement/contact simulation or make the weapon fire
  along a direction different from its authoritative physical muzzle.
- Fall damage is part of the same per-body-part impact-speed damage rule as
  other world contacts. Each landing contact uses that body's measured impact
  speed and the shared monotone damage curve; no separate fall-height formula
  or fall-only instant-kill rule exists.
- Actor hit presentation uses the shared server-confirmed impact position,
  direction, body part, and damage result. Clients render the blood spray and
  body-layer/part changes immediately from that event, without adding outlines,
  health bars, damage numbers, or hit markers as confirmation.

## Actor damage layers

Each visible body part has its own authoritative health in the shared actor body
state. Players and NPCs use the same six parts: head, torso, left arm, right arm,
left leg, and right leg. Each part starts at 100 health.

- Above two thirds health the part shows skin.
- At or below two thirds health the part exposes meat.
- At or below one third health the part exposes bone.
- At zero health the part is destroyed and disappears from rendering and hit
  validation.
- Head or torso destruction kills the actor.
- Arm or leg destruction removes that part while the actor may continue;
  destroyed parts remain gone on the corpse. A destroyed part is not left as a
  persistent physical limb.
- Part health resets on a new life and is replicated to every client through the
  shared snapshot path. Confirmed-damage events identify the damaged part and
  the resulting part state.
- Skin, meat, and bone are procedural nested shells generated from the existing
  part mesh; no separate authored layer geometry is required.

Blood and gore presentation scale with impact force and damage. Destroying a part
produces a larger spray, and surface splatter places larger decals near the
impact center with smaller decals toward the cone edges.

## Authored body, collision, and role movement

Bloodtest is also the sandbox for authoring and replaying body damage. The
creator workflow uses the shared actor/avatar rig data and body-part damage
owner; it must not create a second damage model. Each actor definition exposes
editable body dimensions, part transforms, mass, and named skeleton joints.
Skin, meat, and bone are render/damage layers bound to those same named parts.
The editor previews the skeleton and each damage layer independently, and a
saved body revision is the one used by the live test.

World movement collision is configured separately from damage hit geometry.
For the Bloodtest capsule locomotion profile, a creator chooses either one
whole-body capsule or a small set of torso/head/leg capsules. These capsules
drive world contact and the actor's shared movement state; they do not replace
the visible articulated body, skeleton joints, per-part damage traces, or
ragdoll body after death. The selected collision proxy is shown as an overlay
in the editor and is swept through the normal cached world broadphase at the
fixed 60 Hz gameplay tick. Ragdoll mode continues to use its articulated
physical-body collision rules; the capsule profile is a living-actor movement
mode, not a claim that a ragdoll is one capsule.

All roles use the same shared movement implementation and choose a movement
preset plus role-owned health/stamina values. Bloodtest selects the dedicated
`slowdm` profile sourced from `config/movement/movement-slowdm.json`; it must
not silently select the separately named `bloodtest`, `heavy`, or
`deliberate` profiles. The source file currently declares the name `heavy`, so
implementation must establish an unambiguous stable `slowdm` identifier while
keeping the requested tuning values. The profile provides Bloodtest's slower
ground pace, configurable jump behavior, sprint enablement and
acceleration/deceleration ramp, plus editable stamina capacity, drain, and
recovery. Its actual speed and jump values must be compared with the standard
TDM profile in a matched movement scenario before numerical acceptance is set.
This explicit Bloodtest profile is a scoped exception to the generic
no-timer-gating movement rule: only its authored jump-repeat delay may gate a
fresh jump edge. A press during the delay is discarded; it is not buffered and
holding jump does not auto-repeat. Sprint input ramps speed smoothly, and
releasing sprint ramps back to the role's normal target.

The data contract is: movement preset owns the movement kernel and base
quantities (`max_speed`, `jump_velocity`, acceleration, and friction). The role
may supply `movement_overrides` for `jump_repeat_delay_ticks`,
`sprint_speed_multiplier`, `sprint_ramp_up_ticks`, and
`sprint_ramp_down_ticks`; it also owns `max_health` and a `stamina` object with
`capacity`, `drain_per_second`, and `recovery_per_second`. When the role
resolves its movement preset, these values are passed to the same shared
player/NPC movement step. There is no separate monster or juggernaut movement
function. The authoring UI labels units and rejects negative durations/rates
and nonpositive capacities. The initial `slowdm` profile is the Bloodtest
baseline; role variants can select other existing presets for normal,
juggernaut, or monster speed/jump scale.

This shared profile family must support, at minimum, a normal fighter (100 HP,
normal speed), juggernaut (2,000 HP, very slow), and monster (1,000 HP, faster
with a stronger jump). These are role/preset data combinations, not separate
movement code paths. Use existing normal, `juggernaut`, and
`source_monster` movement presets as starting profiles where their measured
values fit those labels; the creator can tune the data without changing the
movement algorithm.

## Editor destruction and blood-effects test bench

In Map Editor Play Test, a creator can select a reusable projectile/object
definition, set its shape, dimensions, mass, initial velocity, impact material,
and launch point, then fire it at a live NPC or ragdoll. The test uses the same
fixed-tick projectile, collision, part-damage, and blood presentation owners as
normal play. It supports repeated shots against a resettable test actor and
replays a saved launch recipe so effect tuning is comparable. Object appearance
and physical shape can be authored independently of whether the launched
object is called a bullet. This is a local test tool; it cannot write damage
into saved map state or change authoritative combat rules.

The editor may reuse the shared animation timeline for body pose, impact pose,
and effect-timing preview. It shows per-tick projectile path, contact, damaged
part, body-layer transition, and blood-effect samples on one timeline. Scrubbing
is preview-only; applying a shot occurs only through the live local server test.
Reset restores the actor and test-scene state before another replay.

### Required Bloodtest runtime evidence

Emit these through the canonical per-process `events.jsonl` after the operation
has taken effect. High-frequency samples are bounded to a named actor and test
capture; ordinary gameplay records transitions only.

| Event | Required evidence |
|---|---|
| `bloodtest.body.definition.loaded` | `actor_id`, `role_id`, `body_revision`, `part_count`, `joint_count`, `part_dimensions_hash`, `mass_kg`, `valid:true` |
| `bloodtest.collision.profile.applied` | `actor_id`, `role_id`, `profile_id`, `proxy_kind`, `capsule_count`, `capsule_dimensions`, `fixed_tick:true` |
| `bloodtest.movement.profile.applied` | `actor_id`, `role_id`, `movement_preset`, `speed_mps`, `jump_impulse`, `jump_repeat_delay_ticks`, `sprint_ramp_ticks`, `stamina_capacity`, `stamina_drain_per_second`, `stamina_recovery_per_second` |
| `bloodtest.sprint.state` | `actor_id`, `tick`, `input_down`, `speed_target_mps`, `speed_current_mps`, `stamina_before`, `stamina_after` |
| `bloodtest.test-projectile.launched` | `capture_id`, `object_id`, `shape`, `dimensions`, `mass_kg`, `velocity_mps`, `target_id`, `replay_recipe_id` |
| `bloodtest.test-projectile.contact` | `capture_id`, `object_id`, `target_id`, `part_id`, `tick`, `impact_speed_mps`, `damage`, `body_revision` |
| `bloodtest.body-layer.changed` | `actor_id`, `part_id`, `health_before`, `health_after`, `layer_before`, `layer_after`, `tick` |
| `bloodtest.blood-effect.applied` | `capture_id`, `actor_id`, `part_id`, `impact_position`, `impact_force`, `effect_id`, `decal_count`, `result` |
| `bloodtest.test-projectile.replayed` | `capture_id`, `replay_recipe_id`, `shot_index`, `same_object_definition:true`, `same_launch_recipe:true`, `result` |

These events prove data resolution and simulation path only. Acceptance also
requires visual review of the collision overlay and body transitions, and a
human reviewer must watch repeated projectile trials to confirm the blood
response is visible and responds consistently to recorded impact. Multiplayer
and replication remain separate acceptance scenarios.

## 2026-11-24 vision update

These decisions refine the existing contract; they do not replace the shared
movement, projectile, damage, camera, or match owners.

- **Roster:** the first playable slice is AK-47, Judgment revolver, and the bat.
  Other listed weapons remain planned.
- **Bloodtest: TDM capacity:** 25v25 is the target, configurable, with
  `npc_count` 0–25. Load validation starts at 10v10 and scales only after the
  server holds 60 Hz.
- **Bloodtest: Sandbox:** root/default Bloodtest spawns free-roaming NPCs with
  a `passive`/`aggressive`/`mixed` toggle, instant respawn, and no score. The
  previous `bloodtest_sandbox` identifier is a compatibility alias, not a
  second top-level mode.
- **Respawn:** Bloodtest: TDM defaults to mode 2 (instant). Mode 1 (timer) is
  retained for compatibility. Mode 3 lets the downed player shoot a highlighted
  respawn target to return immediately; no timer is required. Sandbox uses
  instant respawn. Hunt does not respawn a dead actor until its round ends.
- **AK-47:** 65 damage at 0–20 m, 55 at 50 m, 45 at 80 m+, 3× head. Two body
  shots kill at 50 m. 30-round magazine, 9999 reserve.
- **Judgment:** 1-shot head, 2-shot body, 3× head, 9999 reserve.
- **Bat:** mace-like always-active capsule; incidental 1–5 damage scaled by
  run-in speed; active window 60–120; white/red active tint; windup, active,
  recovery, and return phases.
- **Gore layers:** use `assets/entity/player/default/bodylayers/mimita-meat-v3.glb`
  and `mimita-bone-v1.glb`, matched by part node name. Meat uses a blood texture
  and red tint; bone uses a pale tint. Materials may be refined later.
- **Local damage:** each part stores recent hit rays; the skin/meat fragments
  inside the ray radius are discarded to expose the next layer. High force is
  required to punch through bone.
- **Organs:** high-force torso hits may emit 1–3 colored organ primitives
  (liver/heart/lung-like) plus a dark cavity and rib hints. No fluid simulation.
- **Blood:** every hit may place wall blood behind the victim, scaled by force
  and direction. Decals fade after 30 seconds with hard caps.
- **World impact:** bullets use a small 3D bullet-hole mark (initial diameter
  0.05 m) plus an optional surface
  shockwave model or primitive. The rocket explosion mark is not used for
  bullets. Profiles are per weapon and JSON-owned.
- **Camera:** strong but aimable bodycam; two JSON presets (`aimable`,
  `horror`); head lean from movement; recoil from shot impulse. Fisheye mode 1
  affects the world only; mode 2 (world + UI) is specified but deferred.
- **Audio:** AK uses `akfire` / `akreload` / `akequip`; Judgment uses
  `judgementfire` / `judgementreload` / `judgementequip`. 3D hurt, death, and
  limb-destruction sounds are required.
- **Evidence:** `combat.hit.resolved`, `impact.surface.spawn/draw`,
  `impact.decal.spawn/render`, `actor.replica.trace`,
  `match.phase.changed`, `server.capacity.window`, `camera.look.trace`, and
  `weapon.reload.mode.changed` are the acceptance stream in the per-instance
  `events.jsonl`.

## 2026-11-25 presentation and gore lock

- **Mode 6 HUD:** fullscreen mode 6 composes the world, game GUI, HUD, and
  developer console in the 1024x768 scene target and stretches the whole frame
  together. A crisp/output-resolution HUD is an explicit opt-in mode, disabled
  by default. Only one HUD path may draw per frame; the console must not be
  drawn once in-scene and again after PostFX.
- **Proximity fade:** every mode inherits a master `presentation.proximity_fade`
  value of `inherit|on|off`. Bloodtest is `off`. The held weapon never inherits
  a proximity-fade discard from the player/world pass.
- **First person:** the local client hides its head and all attached cosmetics
  for first-person views. Remote clients always see the normal head and
  cosmetics. This is local presentation only and is not proximity fade.
- **Weapon origin:** Bloodtest keeps the physical muzzle as the authoritative
  bullet origin. A camera-origin mode may exist for other modes, but it is not
  the Bloodtest default. Weapon size, grip, stock, arm placement, and pose are
  the alignment controls.
- **Weapon pose:** the AK uses the `rifle` pose (right hand on the grip, left
  hand on the handguard, stock at the shoulder), not the revolver pose. Pose
  values live in `config/animations.json` and are hot-reloadable.
- **Gore mode 2:** actor life HP is 100 for lethality; each body part has a
  separate 1000-point gore health for layers. A part exposes meat at 250
  cumulative gore damage, bone at 500, and explodes at 1000. Mode 1 remains the
  current 100-point part model. An AK headshot can kill through actor HP while
  showing little or no meat/bone; a point-blank grenade at 2500 damage
  explodes the body.
- **Gore scope:** Bloodtest uses the maximum blood/gore profile. Modes without
  an explicit profile inherit the default minimal profile. Reuse the existing
  `blood_scale`, `blood_lifetime_scale`, impact-decal, and hit-effect owners;
  do not add a second gore system.
- **Camera:** mouse look stores a wish direction. A critically damped spring
  advances it at the fixed tick and the render interpolates the spring state.
  The spring stiffness, damping, maximum angular speed/acceleration, settle
  deadband, head amplitude, arm response, weapon stability, and force
  multipliers are JSON-tunable. The 0.01 s feel must not be implemented as a
  per-frame snap that jitters.
- **Evidence:** acceptance uses bounded `events.jsonl` records plus deterministic
  pixel probes. Required probes include opaque-black quad readback, held-weapon
  alpha/coverage, console/HUD draw count and stretch ratio, camera wish/current
  jitter, meat/bone AABB alignment, and corpse-hit position. A human visual
  review remains separate.

### 2026-11-25 runtime evidence

- `20261125_221051` (generation 651, mode 6): `ui.scene.draw_path` reported
  `whole_frame=true`, `scene_layer=true`, `hud_in_scene=true`,
  `postfx_hud=false`, and `console_draw_count=1`.
  `gamemode.presentation.policy` reported `proximity_fade=off`,
  `first_person_hide_cosmetics=true`, and `gore_mode=2`.
  `first_person.head_hidden` reported the local head and cosmetics hidden.
- `20261125_222447` (generation 654): `camera.bodycam.path` reported
  `third_person=false`, `force_first_person=true`, `ragdoll_aim_active=true`,
  `orientation_mode=head_world`, and `bodycam_override=true`.
  `camera.look.trace` reported `stiffness=200`, `damping=28`, and a settled
  sub-degree rotation error. The camera category was enabled only for this
  proof and restored afterward.
- `20261125_222546` (generation 654): `server.damage.applied` reported
  `gore_mode=2` with independent actor health and per-part gore accumulation
  (for example actor health `96->93` while head gore reached `3`). The
  250/500/1000 layer transitions still need a deterministic high-damage probe;
  see `issue-235e26db08aa`.

## 2026-11-26 presentation pass 2

- **Lens modes:** `presentation.bodycam.lens.chromatic_aberration_mode` is
  exclusive and resolves to exactly one of five modes:
  `mixed` (1: CA only through dark/background pixels, bright UI stays crisp),
  `world_only` (2: CA on the complete world, no fisheye/vignette, UI composited
  after PostFX), `normal` (3: no CA and no lens anywhere, black stays black),
  `world_and_ui` (4: CA on the complete world plus UI, world UI, 3D popups and
  PNGs), and `bodycam_special` (5: whole-frame bodycam presentation, described
  below). `full_world` is retained as an alias for `world_only`, and
  `background_only` for `mixed`. Bloodtest defaults to `world_only`.
  The live override is `lens_mode <1|2|3|4|5|config>`; `config` returns
  ownership to the gamemode JSON. Do not composite a normal world in front of a
  separate CA ghost world, and do not run a second HUD CA pass: the single
  PostFX pass owns CA.
- **Lens mode 5 `bodycam_special`:** the chosen presentation is uniform
  1024x768 world+UI stretched to the display (Option 1). The world and the HUD
  are both drawn into the 1024x768 scene target, PostFX runs on that frame
  (full-world CA when enabled, fisheye distortion, vignette, peripheral blur),
  and the whole frame is stretched to the output. Consequences: the HUD is
  stretched and, when CA is enabled, the HUD is CA'd too. `lens_ca on|off`
  toggles CA without changing the lens; when off, the stretched world and HUD
  keep the fisheye/vignette. The HUD-safe starting lens is
  `vignette 0.35`, `distortion 100`, `curve 0.5`, `zoom 1.0`,
  `edge_mode vignette`, `edge_radius 0.72`, `edge_softness 0.3`,
  `edge_darkness 0`, `peripheral_blur 4.0`, CA `0.8`.
  Considered but not implemented:
  - Option 2: world at 1024x768 stretched, HUD after PostFX at output
    resolution (crisp HUD, not stretched).
  - Option 3: world at 1024x768 stretched, HUD rendered at 1024x768 and
    stretched without CA (whole frame stretched, HUD not CA'd; needs a separate
    UI target).
- **Fullscreen mode 6:** fullscreen 6 is the borderless full-frame 1024x768
  stretched display mode. It is entered explicitly with the console command
  `fullscreen 6`; it is not the global default. `fullscreen 6` must apply live
  and keep the selected lens mode. The intentional upscale is currently soft;
  a sharpening/upscale pass is future work.
- **Mode 4 and whole-frame:** UI can receive CA only when it is drawn into the
  scene before PostFX. Mode 4 therefore requires whole-frame composition
  (`stretchesWholeFrame()`, fullscreen video mode 6). In a windowed launch the
  UI remains after PostFX and mode 4 is not claimed as proven. An
  output-resolution UI CA pass is future work.
- **Modes 2/3/4 and the lens:** the bodycam lens (fisheye, vignette, blur) is
  active only in modes 1 and 5. Modes 2/3/4 disable it so the clean-CA and
  normal presentations are not darkened or warped.
- **Proof:** `presentation_probe <tag> [mode]` applies the mode and a
  deterministic achromatic world+UI pattern, then reads the presented frame two
  frames later. The verdict asserts `mode_applied` and the expected world/UI
  CA scores, so a generation swap between switch and capture fails the record
  instead of producing mixed evidence. `presentation_stretch_probe` records the
  scene/output sizes, the stretch factors, the applied fullscreen mode, and a
  pixel verdict. The 2026-11-26 record is
  `docs/regressions/presentation/bloodtest-chromatic-aberration-modes-REG-2026-11-26.md`.
- **Camera:** Bloodtest uses `orientation_mode: mouse`. The bodycam spring
  follows the camera wish yaw/pitch, while the head/eye supplies position only.
  Moving and settled camera angles therefore use the same aim direction.
- **ADS:** per-weapon `ads` maps a camera-aligned sight offset, blend rate, and
  optional FOV. While RMB is held, the right-arm ADS target is locked against
  solver jitter; authoritative muzzle and damage behavior are unchanged.
- **Projectiles:** AK and Judgment use authoritative physical projectiles with
  no visible tracer or trail. Muzzle flash and material/world impact marks show
  firing and contact. Projectile visibility, if enabled for debugging, is a
  development-only overlay and never appears as a gameplay tracer.
- **Impacts:** Bloodtest bullet holes use a larger per-weapon scale. Bullet
  shockwaves use start alpha 0.5, end alpha 0.0, and 0.1 s (six ticks) with a
  larger start/end scale.
- **Corpse gore:** corpse hits use the same gore mode 2 part pool and
  `HitEffects` owner as living actors. `applyCorpseHit` advances skin -> meat ->
  bone -> destroyed and spawns the destroyed mist. `agent.corpseprobe` in
  `20261126_160721` observed `gore_damage=250 layer=1`,
  `gore_damage=500 layer=2`, and `gore_damage=1000 layer=3 destroyed`.
- **ADS evidence:** the same run's `agent.hold secondary 120` observed
  `weapon.ads.state ads_requested=true` and a rising blend. A human visual
  review of the final sight picture and a full blend=1.0 sample remain useful.

## Acceptance

1. Multiple human clients can join the arena and damage one another.
2. Point-blank muzzle contact is resolved by the physical projectile sweep.
3. Revolver shots and all shotgun pellets originate at the muzzle; pellets use
   deterministic spread and independent fixed-tick world/actor collision.
4. Faster impacts from the same configured weapon produce greater direct damage
   and stronger world impact inputs.
5. Swordsword damage follows its visible blade on any physical contact.
6. Arena destruction persists across match boundaries and clears after a map
   reload.
7. Blood presentation is visibly enabled in a real run.
8. Bloodtest NPCs resolve the `beginner` combat profile and respawn on the
   first eligible fixed simulation tick after death.
9. Part health crosses the meat, bone, and destroyed thresholds in a real run;
   head/torso destruction kills and limb destruction removes that part.
10. Both clients observe the same part health and visible layer.
11. Stronger impacts produce more and larger blood presentation than weak
    impacts, with splatter shrinking toward the cone edges.
12. A creator changes body dimensions and joint layout, saves, reloads, and
    sees the same revision in editor preview and the live test actor.
13. Each role uses the same movement path while health, speed, jump, sprint
    ramp, stamina, and living collision capsule differ as configured.
14. Repeating the same saved projectile recipe produces correlated contact,
    part transition, and blood-effect records and a visually reviewable result.
15. Gore chunk debris renders with its configured flesh, bone, or organ material,
    color, and size; no hit produces an untextured near-white block, and bone
    shards never draw as flat white boxes (`issue-48c90c86187d`).
16. Each Bloodtest variant sustains at least 240 rendered client FPS and 60
    authoritative server ticks per second in its declared acceptance workload,
    with target gore/impact effects active. A failed gate blocks acceptance.

## 2026-12-08 Retrograd / Homigrad movement and combat direction

This mode-specific target refines the slower Bloodtest profile. It does not
change MiMITA's default Source-like movement or shared damage, collision,
camera, animation, weapon, ragdoll, audio, and effect owners. The intended feel
is deliberately weighty, difficult to stop or reverse, physically readable,
and unforgiving. The timings below are initial authoring targets where marked;
they remain live-tunable and require measured play review.

### Movement and body pose

- Bloodtest uses grounded acceleration and linear deceleration rather than the
  default mode's instant horizontal velocity changes. From rest, forward input
  reaches walk speed in about 0.5 seconds (30 ticks). Releasing input reaches a
  full stop in about 0.5 seconds (30 ticks). Reversing direction first brakes
  to zero in about 0.5 seconds, then accelerates toward the opposite walk speed
  in about 0.5 seconds.
  Strafe movement follows this same momentum rule; lateral direction changes
  are not instant strafes.
- Sprint accelerates to 1.2 times walk speed in about 0.2 seconds (12 ticks), drains the
  shared stamina pool, and lowers the weapon. Releasing sprint returns to the
  normal weapon pose over 0.3 seconds (18 ticks) and decelerates to normal walk speed using
  the movement profile. Jumping, sprinting, and melee attacks consume stamina.
  Crouch changes both the actor stance and camera height through the shared
  stance/head pose, then returns smoothly on uncrouch.
- Walking camera bob is derived from the same locomotion phase used by leg IK:
  footfall phases produce subtle bounded vertical camera motion. It must not be
  an independent oscillator. Camera position is the actor's eye point with no
  additional positional offset; look pitch rotates the articulated body about
  the hip so head, torso, arms, and legs respond as one coherent pose.
- The body, weapon pose, iron sights, and camera share one authored pose chain.
  Weapon alignment is calibrated from the actual weapon sight/muzzle transforms
  and hand grips; no parallel camera-only aim correction may hide a mismatch.
  AK and Judgment/revolver each expose their sight and grip transforms as
  editable weapon data. RMB aiming must remain steady when held, including while
  looking down, and the visible sights, physical muzzle direction, and
  authoritative projectile direction must agree.
- Bloodtest has explicit step-up and walkable-surface authoring. The desired
  angular boundary is 70 degrees from horizontal inclusive as ground and above
  70 degrees as wall with sliding. Collision configuration and authored
  per-surface values must resolve through one shared traversal owner; editing
  `collisions.json` alone is not proof that a surface became walkable. See
  `../movement/surface-traversal.md` for surface metadata and step-up behavior.
- Jump costs 5 stamina per jump. A new jump requires the previous jump to have
  landed and the actor to settle, plus the editable 0.3–0.4 second minimum
  repeat delay. All timing is fixed-tick and Bloodtest-only; presses before the
  conditions are met are discarded, not buffered.
- Stamina capacity defaults to 100. Full sprint consumes the pool in 600 ticks
  (10 seconds); recovery defaults to 1 stamina per tick when not sprinting.
  These are editable starting values. At zero stamina, target movement speed is
  0.5x. At 5 or more stamina, it is 1.0x; the 0–5 response curve is editable.
- Crouch camera height eases with an editable duration. Camera bob follows all
  IK footfalls, including lateral and backward walking, using the same sampled
  footfall phase rather than an independent oscillator.

### Firearms, reload, and combat feedback

- Firearm recoil keeps the existing recoil model. Each shot also plays a quick
  weapon/arm kick of at most 0.2 seconds (12 ticks): arms rise sharply (about 40 degrees
  for the pistol example), camera rises slightly (about 5 degrees), and both
  settle back to the current aim pose. Repeated fire may occur while the weapon
  is still raised, so shots naturally deviate more at the kick's high point.
  These angles are calibration targets, not shared constants.
- Injury applies a configurable movement multiplier based on each damage event.
  Initial calibration points are 5 damage -> 0.9x walk speed recovering to 1.0x over 6
  ticks, and 50 damage -> 0.7x recovering over 12 ticks. Each damage tier,
  multiplier, and recovery duration is JSON-editable. Recovery eases back to
  1.0x; no separate hard hitstun is added by this rule.
- Shots use the weapon's physical sights and muzzle. No hitscan tracer is shown.
  A muzzle flash and a small 3D bullet-hole mark communicate world impacts; the
  suggested hole is a black sphere about 0.05 m across. A bullet passing close
  to a player produces a bounded near-miss flinch and a whizz sound without
  damage. Headshots use the shared damage owner; a sniper headshot at 300 m is
  intended to deal 350 damage and kill the default 100 HP actor, with the head
  gore result produced by normal part damage rather than a separate effect-only
  kill path. The sniper is a new weapon, and its model is authored in-engine
  with the Map Editor and used through the shared weapon asset path.
- Revolver manual reload uses the shared weapon-state owner. Press T to enter
  cylinder-load mode (a forced 0.5 second / 30 tick transition), press R once
  per round to load one available round (initial target 0.1 seconds / 6 ticks),
  then press T to leave the mode (a forced 0.5 second / 30 tick transition).
  Full cylinders ignore R. Firing is unavailable during either transition and
  load mode. All timings are editable in weapon JSON.
  Ammo changes are server validated, replicated, and cannot duplicate reserve.
  AK magazine reload remains weapon-specific and must not inherit the
  revolver's per-round cylinder behavior.

### Ragdoll, impact, and melee

- Pressing G on tick 1 enters full ragdoll. The earliest get-up request is G on
  tick 61. That begins a 30-tick (0.5 second) recovery; the actor is fully out
  of ragdoll by tick 91. These are tick-relative values and JSON-editable.
- E is the sole action-mode switch between full ragdoll and aim mode. The switch
  transition is 6 ticks (0.1 second), with a 12-tick (0.2 second) minimum
  between accepted switches; both are JSON-editable. In aim mode, torso/legs
  remain physical ragdoll while head/arms/weapon use the shooting pose. Holding
  W makes only the head lead; torso and arms follow the head, and legs follow
  the torso. Ragdoll camera orientation uses quaternions and has no pitch clamp.
- Ragdoll aim mode preserves physical torso/leg ragdoll while head, arms, and
  held weapon enter the weapon pose; the physical weapon direction is the shot
  direction. A player may enter ragdoll while airborne and switch to aim mode
  while sliding, retaining momentum. Space + G adds no scripted launch impulse:
  looking the articulated body upward creates angular/linear momentum through
  the body joints, and the resulting lift emerges from that physical motion.
- Impact damage is based on each physical body part's contact speed for both
  living actors and ragdolls, through the shared fixed-tick collision/damage
  path. Initial reference points are 1 damage
  at 15 m/s, 40 at 30 m/s, 80 at 50 m/s, and 120 at 60 m/s. Damage rises by
  linear interpolation and continues scaling above 60 m/s with no upper damage
  cap. There is no special fixed-speed instant-kill branch. Extreme impacts can
  destroy parts through normal part health and gore layers. Fall damage uses
  this same part-contact damage rule. Any pose-displacement
  damage must use measured part displacement and elapsed fixed ticks and must
  reject teleports/corrections as physical impact.
- Melee weapon weight affects stamina cost and movement. A heavy axe/sword takes
  about 0.4 seconds (24 ticks) to equip. An attack has windup, one fixed-tick active
  contact sample against the physical weapon hit volume, recovery, and return
  to idle. A heavy attack reduces movement to 0.7x during windup/active, then
  linearly restores speed during recovery, reaching 1.0x at idle. Weapon mass,
  stamina cost, timing, and attack pose are weapon data; shared melee collision
  validates contact.

### Gore and sound

- Bloodtest gore and bullet impacts use pooled 3D particles/decals and
  instanced geometry. The required 3D presentation must preserve the existing
  effect owner and fit measured CPU, GPU, memory, and replication budgets.
  Effect caps, reuse, lifetime, and distance/visibility behavior must prevent
  repeated gore from causing unbounded resource use.
- Footstep sound is selected from the contacted surface material (wood, grass,
  metal, concrete/rock, carpet) at the local player's IK footfall event. Nearby
  remote actors use replicated foot contacts or an equivalent bounded event;
  clients must not recompute remote IK solely to decide sound playback. Hurt,
  near-miss, flesh impact, bone impact, and body-part destruction sounds use
  authored variation sets (at least three variants for flesh, bone, and
  destruction) with deterministic event identity for replay.
- Hit-induced movement slow follows the damage-tier rule above. Hurt sounds and
  gore do not independently add more movement penalties.

### Additional observable contract

The shared event contract must expose bounded, sampled evidence for movement
acceleration/braking/reversal, camera-to-IK footfall phase, stance camera height,
weapon sight/muzzle/hand alignment, reload transitions and ammo conservation,
ragdoll lock and recovery, per-part impact speed/damage, melee active contact,
surface footfalls, near-miss effects, and 3D effect budget. Accuracy indicators
include target speed ramp/stop durations, sight-to-muzzle angular error,
camera bob phase error, tick-accurate cooldowns, and per-run resource peaks.
Bad events cover pose jitter, sight/muzzle divergence, stale or duplicated
ammo, invalid recovery timing, damage from nonphysical teleports, missed or
multi-tick melee damage, missing surface audio, and effect-budget overflow.
Events are transition-based or sampled/aggregated, never emitted per render
frame or per particle.

## Open decisions from the 2026-12-08 request

- Exact ease curve between the 0 and 5 stamina movement multipliers and the
  grounded-settle threshold after a jump; the editable 100 capacity / 600-tick
  sprint / 1-per-tick non-sprinting recovery defaults are accepted.
- Exact attack stamina-cost formula by weapon mass, and whether exhaustion
  affects melee attack availability beyond the documented speed penalty.
- The 70-degree slope threshold is measured from horizontal and inclusive as
  ground. The sliding response for slopes below 70 degrees still needs a
  numeric drag/slide rule.
- Whether T/R reload transitions can be cancelled by weapon switching or
  damage, and detailed animation/ejection behavior for each weapon.
- Exact event radius and visual/audio intensity for near-miss effects, and
  voice assets/selection rules. Near-miss flinch/whizz is the first effect slice;
  other gore/audio features follow in later implementation phases.
- Exact per-variant configuration identifiers and detailed rules for
  Juggernaut, Hunt roles, and Melee Boss. The family names/default selection
  and inheritance boundary are settled above.
- Visual/effect budgets per subsystem remain to be measured. Bloodtest is not
  complete until every enabled variant passes the 240 FPS client and 60 Hz
  authoritative server gates with its target effects active. These are
  acceptance gates, not proof that current code already meets them.

## Decision log

### 2026-12-08 — Bloodtest weighty combat direction

Decision: Bloodtest's desired movement and combat feel is weighty,
momentum-based, physically aligned to the head/eye camera, and more unforgiving
than MiMITA's default movement. The request's numerical examples are initial
targets where specified; ambiguous details stay open above. Existing shared
owners remain authoritative.
Rationale: the user wants a closer Retrograd/Homigrad/ZCity/GMod-inspired feel
while retaining editable, consistent physics and avoiding special-case damage
paths.
Evidence/context: user request in this chat, 2026-12-08.
Agreed by: user intent recorded; numeric/open decisions await clarification.

### 2026-12-09 — Bloodtest defaults to sandbox and has explicit variants

Decision: root Bloodtest opens Sandbox; TDM remains unchanged and Bloodtest's
team loop is an explicit Bloodtest: TDM variant. Juggernaut, Hunt, and Melee
Boss are separate variants. Hunt death lasts to round end, with 3:50 only an
example. Confirmed movement/reload/ragdoll/damage targets are recorded above;
the first implementation slice is near-miss flinch/whizz and all variants must
meet 240 FPS/60 Hz gates before acceptance.
Rationale: the user clarified that Bloodtest is its own mode family and should
not inherit or alter generic TDM defaults.
Evidence/context: user's numbered answers in chat, 2026-12-09.
Agreed by: user.

Body-layer exposure, part destruction, replicated part state, and force-scaled
blood remain runtime and human-review acceptance items. Build and configuration
evidence do not prove runtime, visual, or multiplayer acceptance.

## Related specifications

- [Team Deathmatch](teamdeathmatch.md)
- [Bodycam presentation](bodycam.md)
- [Gamemode runtime and JSON schema](gamemodes.md)
- [Weapons](../weapons/weapons.md)
- [Movement](../movement/movement.md)
- [NPC behavior](../npc-behavior/npc-behavior.md)
- [Destructible world](../destructible-world/destructible-world.md)
