2026 12 20 0951 jorj

anim editor how it works flow wise
can u do somethign for me moneu wise

animation editor

1. open mimita 
2. go to m creations or create new thing
3. 3d creation, it alwas makes a new .mproj but 3d creation
4. im in a new 3d world
5. click "animation"
6. i see buttons like , 
   1. play/pause/reverse animaiton,
      1. play at like 1x speed, 0.5x speed, -0.5x speed, -99.0x speed, -1x speed, 999x speed
      2. press 1 button = play/pause toggle not separate buttons 
   2. current animation: mimita_sizing_6_sprint_001
      show the path to the animation as well, right click > open in file explorer > click it > it opens the file in explorer , and the file tiself is focused 
        this should be  a general function, normalized to be agnostic of oeprating system, anuone anuwhere can press this button thru any input device e.g. console  mobile pc smart tv  VR etc and it will do the same thing , for their device 
      1. list the animations that are alread existing in the repo/on disk right now
   3. tick timeline
      1. its like blender, 
      start tick
        default 1
      end tick
        default 60?
      click the playhead of the timeline and drag = it scrolls to each tick of the tiimeline, and the position of the cahracter updates live as i scroll it 
      e.g. tick 31 = im seeing teh pose of mi actor im editing at tick 31 of the animation that i have selected

click a part of the actor = show gizmos,
  reuse teh gizmos we have right now like 
    1 select
    2 move
    3 scale
    4 rotate
  at the tick im at, move the part/rotate it/scale it?
    do we need scale? yes probbably for other animaitons
      bc what if we want to have an explosion animation
      that would be a part getting bigger
      and then we can just save it as a animation object
        what file would it be saved as? 
          project.mproj > 3d > animations > theanim.json ?
            inside it ,its just like 
            tick 1:
              part (sha256 id) pos = 1,2,3
              same part orientn = 1,2,3
              same part scale = 1,1,1 
              ?
                but how to 
                bc this is an animation not jus for that speicifc part with that specific sha256 ID, 
                has to be for anything we apply it to
                e.g. the animation exists but we can define some parts like
                make a big monster animationa dn use it for a small monster, just re define what parts the animation is working on
                instead of big monster parts its using smaller monster parts 
    press a button to save it as whatverr i moved it to be , press this button = add keyframe
      do it as a console cmd first
        we have it already like rpl_kf or something
        but bind it to something idk what it is in blender 
        ueah i dont know 
        but 1. console cmd, 2. gui button calls that command, 3. binds if u want
          and binds are not like glfw_key_E 
          its input normalization
          so its like
          pressing a button = input.activate or somethign
          and then u can bind whatever controller whatever device to whatever 
      auto keyframe on/off
        SHOW A BIG THING SHOWING THAT ITS ON OR OFF BC IT CONFUSED ME IN BLENDER OSMETIMES 
        if auto keframe is on then whatever u do to whtever part u are editing, that auto saves in the animation
          if the animation is playing and u are moving the part around, hten each tick u move it around = the keyfraem for that part's position 
            click one keyframe = focused the keyframe/animation window
              todo we need a general focus function/window function
                and we should make the window itself defined thru lua so that we can edit how it works live 
                like a library of functions/lua things that the entire project uses often 
                and documentaiton automatic updating
    editing the parts, 
      turn auto keyframe: on
      click tick 1, 
      press M ,  make marker
      press f2, 
      write "windup", 
      move the parts to be like the start of a windup animation/start of the idle animation bc u might enter it from the idle animation 
      cool
      click tick 15
      press M, make marker "active"
      move parts to the active pose e.g. sword slashing, claws slashing, punching etc
      cool
      tick 30
      M > name "recovery"
      after active pose
      cool
      tick 45
      M > name "return to idle"
      put the limbs etc to be near the idle pose 
        or ideally, reuse library
          just get the idle pose that u want to have, 
          click it/drag it into whatever animation ur doing?
            it should append it to the animations that u alread have in that .mproj i think, 
            as a clone of the original one, like a clone of path/to/default mimita anim
              or later, a clone of someone else's anim they made
              or an object they made etc 
      cool , now i have this animation
      press "save animation" button in the animation timeline gui thing
      it saves it automatically as (iso 8601 time)-(whatever u write)
        so like
          2026-12-20T10:31:28.984Z-clawslash
            and inside of it it has metadata like
              user ID of who made it
                or liek sha256 id ? idk
              when made
              what .mproj its from
              etc expand later
        saves to path/to/idk
          c:/user profile/mimita/creations/mine
            creations/others
              this is where u get like
                ohter ppls .mprojs like
                  creations/others/2026-12-20T10:32:55.184Z-2ombiesword/info.json, /3d, /2d, /audio, /video, /code
                    and then itd be like 
                      /3d/weapons/epicsword.json
                        and in the .json its just like
                          part (name), (sha256 id) pos: 1,2,3
                          part orient: 1,1,1
                          part scale: 2,2,1
                          part children:
                            weld
                              welded to:
                                part 2, 3, 4, 5, 6
                          part color: 255,0,0
                          part material: lava
                          part material info:
                            density: like 999kg^3
                            friction: 0 = none, 1 = insta stop, so like 0.8?
                            etc, fillin other metadata here
                    then itd also be like 
                      serverscriptservice OR SOME Other method of having scritps
                        matbe in /code? idk
                      serverscriptservice/weapons/swordscript.lua
                        in here its like
                          idk, server/client stuff for how a sword attacking someone would work
                            evne better if we have like a generalized method of doing it so ppl dont have to fiugre out client/server , it just attacks them like normal , the code just works ideally 
      ok now i have the animation saved, i have default mimita anims, and the  new custom anim i made
      make a new actor
        give animation object as child of it?
          the animation object properties, it has this specific anim as its  animation that it has
          or several/multiple animatons
        then, serverscritpservice script has like
          if u are this speicfc actor, or an actor with this tag
            so we dont have specific actors doing specific htings 
          then
            when u are idle: do this anim
            when u attack: do this anim
            when u get hurt: do this anim
            when u walk/move: do this anim
            if doing nothing: idle 
        tehn we can expand for everuthing else




2026 10 27 1012 jorj doing animations

not sure what to do about arms in the animations, if a weapon is equipped mabye defer to the animations.json entry of it? 
but i dotn liek that i want to have like

one master list of weapons json so each weapon has all the values it could possibly have
not one big weapons.json

then each waepon has like its own animatons
bc weapons should be tools
and tools have their own aniamtions like
and u can reuse them
we alreaed have anim library
idk

### actual anim list 2026 10 27 1045

locomotion
0. idle 
1. walk
2. sprint
3. crouch
4. jump
5. falling
6. landing

combat

weapons

### general animations list all of them , for normal sized boy or girl avatars

walk
run
sprint

starting/stopping anim, e.g 50 m/s to 0 m/s maybe a quick anim  idk

dash
down dash
freeze 

knockback

jump
falling/in air(?)
landing
crouching, crouched, uncrouching

get hurt a little
get hurt normal
get hurt a lot

death 1?
death 2?

### weapons

chainsaw
equip?
idle
slash forward?

mace
equip
idle
slam down: windup, active, recovering, back to idle?

swordsword
equip
idle
left click 1x: slash down 
left click 2x: natural continuaition of being down, like, down then up/to the right

right click 1x: wide arc? sweep?
right click 2x and then hold: defensive pose, waepon is across ur whole body

### visuals

melee contact:

tick 1 of contact = white spehre like 0.5m diameter spehre, 0.5 alpha, bigger and more alpha when hitting harder

base = 0.5 diameter, 0.5 alpha, 123,123,123 color
max force = 1.0 diameter, 1.0 alpha, 255,255,255 color

tick 2 of cotnact = white sphere disappears, replaced with 
this spark effect png
"C:\mimita-v9\assets\textureshq\sparkv3.png"
"C:\mimita-v9\assets\textureshq\sparkv2.png"
"C:\mimita-v9\assets\textureshq\sparkv1.png"

tick 2 thru 6 = spark v1
tick 7 thru 13 = spark v2
tick 14 thru 20 = spark v3

client sided tick rate as well
all sparks configurable alpha and configurable random rotation
implementation owner: `config/hitfx.json` -> `meleeContact` (transient sparks
are effects, not decals). One contact effect per client tick is allowed.



2026-10-17 user decision (clarifies the earlier note): animation files may author rotations as Euler XYZ degrees or as quaternions. Convert either encoding to one normalized quaternion representation for runtime use. Keep the format names and coordinate spaces explicit so authors and code do not confuse local part rotation with world position.

// 2026-10-14T01:15:00Z
/* purpose
* define the desired behavior for authored, data-driven part animation
* give avatars (humanoids, monsters, flyers, crawlers, huge creatures) one
  animation format, one state machine, one runtime, and one live-edit path
* make "import a flying monster, name its wings in JSON, give it idle/fly/
  attack/hurt clips, and see it live" true
* this file DOES NOT define skeletal skinning, retargeting, or Blender authoring
* this file DOES NOT replace avatar-editor.md (transform normalization) or
  player-npc-systems movement/architecture documents
* this file DOES NOT require a second animation implementation for NPCs
*/

# Authoritative avatar and actor animation

Date: 2026-10-14
Status: SPECIFICATION — first implementation slice in progress
Owner: the animation owner (`Player` procedural animation + a shared
`AvatarAnimationRegistry`). Consumers: loader/render, movement, ragdoll/AimBody,
replication, and the Avatar Editor.

## Goal

A creator can take any rigid multipart `.glb` (humanoid, wasp, crawler,
centipede, giant) and, through JSON only:

1. declare which mesh nodes are which parts and what roles they play
   (`head`, `wing_L`, `stinger`, `tail_03`, ...);
2. give the avatar a set of named animation clips (`idle`, `fly`, `attack_1`,
   `hurt`, `death`, ...);
3. assign clips to states and triggers;
4. edit the clips live and see the result in the running game;
5. use the exact same clips for the player, NPCs, corpses, and remote replicas.

This applies to every intended humanoid avatar, including female-presenting
avatars; an avatar must not be skipped from animation mapping because of its
appearance category.

This spec is the source of truth for the animation *format*, the *state
machine*, the *runtime contract*, the *live-edit path*, and the *rendering of
arbitrary parts*. It builds on the normalized bind frame defined in
`docs/specs/avatar/avatar-editor.md`: every animated part rotates about its
derived joint pivot and channels are relative to the normalized rest pose.

## Does not

- Implement skeletal-skin/armature retargeting or import Blender action curves.
  The supported body is rigid multipart geometry (whether 6 parts or 100).
- Add a second animation path for NPCs. NPCs and players run the same clips.
- Replace movement physics. Movement owns *why/where an actor goes*; animation
  owns *what the parts do* while it goes.
- Change collision or hit detection for a part unless that part is declared
  `physical: true` in the rig.
- Bake animation into mesh data or the GLB.

## Design in one paragraph

A rigid multipart actor is described by a **rig**: an ordered list of **parts**,
each mapping a stable part name to a GLB node and a **role**. The rig lives in
`avatar.json` (per the decision to keep one file per avatar) under `rig`. Each
avatar may ship an **`animations.json`** next to `avatar.json`; it can `include`
clips from the **shared clip library** in `config/animations/`. A clip is a list
of **keyframes** at integer **ticks**; each keyframe names parts and gives per
part `translation`, an explicitly named Euler-degree or WXYZ-quaternion
rotation channel, and `scale`, plus an interpolation mode. A small **state machine** selects the active clip from
actor state (grounded/airborne/flying/crawling, attacking, hurt, dead) and
applies transitions with optional blend and one-shot semantics. The runtime
evaluates the active clip once per fixed tick, writes each part's `localTransform`
relative to its normalized rest pose, and the existing renderer draws every
declared part.

## Terminology

| Term | Meaning |
|---|---|
| **actor** | Anything with a `Player` body: local player, remote player, NPC, corpse, replay actor. |
| **rig** | The declared part list and movement capability for an avatar. |
| **part** | A named animatable unit mapped to one GLB node (a mesh node or an empty parent). |
| **role** | Semantic class of a part (`head`, `torso`, `arm`, `leg`, `wing`, `tail`, `stinger`, `weapon`, `helper`). |
| **channel** | One part's `translation` / `rotation` / `scale` over a clip. |
| **clip** | A named, ordered set of keyframes over `durationTicks`. |
| **keyframe** | Poses at one integer tick, with an interpolation mode to the next. |
| **state** | A logical behavior (`idle`, `locomotion`, `attack`, `hurt`, `death`) resolved to a clip. |
| **layer** | An additional clip/overlay composed on top of the base clip. |
| **blend** | Time-based interpolation between two poses or two clips. |
| **tick** | One fixed simulation step (60 Hz). Animation is tick- and velocity-driven, never render-frame-driven. |

## Owners

- **Loader / rig:** `player-loader` builds render parts and (optionally)
  physical parts from the rig; `AvatarSystem` owns the rig inside
  `avatar.json`.
- **Animation format + registry:** a new `AvatarAnimationRegistry`
  (`src/entities/player-avatar-animations.*`) parses `animations.json`, resolves
  `include`s from the shared library, and caches sets by avatar name.
- **Animation runtime:** `Player::updateProceduralAnimation` evaluates the
  active clip and writes part transforms. One implementation for all actors.
- **Movement capability:** movement presets + `rig.movement` decide
  gravity/hover/fly/crawl; movement reports state flags to animation.
- **Replication:** clients re-evaluate the same clips from replicated state;
  no new per-part wire format is required for client-visible NPCs.

## File layout and ownership

```
assets/avatars/<avatar>/
    avatar.json          # rig + movement + texture + policy; references animations
    animations.json      # optional: this avatar's clips, states, and includes
config/animations/
    library/<clip>.json  # shared, reusable clip files (any actor may include)
    <category>/<...>.json# optional shared overlays (weapon/reload/...)
    masterlist/animation-sets.json # ordered reusable clip/state sets
    settings.json        # priorities, hurt tiers, root translation, interpolation
config/animations.json   # legacy global profile; remains the default fallback
```

Rules:

- `avatar.json.animations` is either a relative path (default `"animations.json"`)
  or absent. Absent means "use the global fallback profile".
- `animations.json.include` is a list of repository-relative paths to shared
  clip files or directories. Includes are merged first; local definitions win.
- Shared clip files contain one or more named clips and never reference an
  avatar. They are the generalized library for "any avatar".
- Exactly one animation format version number at the top of every file.

## How to use this document

**Part I — task guide:** jump to “How to connect an animation to a player or
item,” “Quick tuning recipe,” “How to edit Melee playback timing,” and “NPC
tick-locked playback.” These sections describe the shortest path from an asset
change to a visible result.

**Part II — reference:** the clip/rig/state/runtime/replication sections define
the format and ownership rules. Read them when adding a new field, tool, or
actor type.

## Human avatar animation profiles

Every local and remote human avatar must resolve an avatar animation profile.
An avatar with no `animation_profile` and no valid `animations.json` must not
silently fall back to the old global procedural animation when keyframed clips
are expected. The default human profile is `general_set_1` with
`poseComposition: "layered"`. Monster-specific `authored_only` profiles remain
separate and must not receive human clips merely because their file lacks a
profile.

Generated `remote_*` human avatars must carry the source avatar's animation
profile or resolve a documented default. The registry emits `anim.set.bound`
and `anim.set.loaded`/`reload_rejected` events so a missing or invalid set is
visible instead of silently showing old animation.

## NPC tick-locked playback

An avatar animation profile may opt NPC actors into a fixed authored-tick clock:

```json
"animation_profile": {
  "set": "general_set_1",
  "npcTickLocked": true
}
```

When this field is true, actors marked as NPCs advance exactly one authored clip
tick for each fixed 60 Hz simulation tick. Movement speed, `speedMultiplier`,
`speedBased`, `speedScaleFromVelocity`, and the global walk-frequency knobs do
not scale that clock. The profile is still sampled once per simulation tick, and
render-pose interpolation remains presentation-only.

Remote replicas must advance by the elapsed server-tick delta, not by one render
frame and not by a single fixed step per snapshot. A snapshot gap advances the
clip by the number of ticks that actually elapsed, clamped to a bounded catch-up.
A repeated snapshot with the same server tick must not retime the clip.

This is an NPC-only option. The local player and remote human players using the
same avatar keep normal playback. NPC profiles without `npcTickLocked` keep their
existing playback behavior. Remote NPC replicas use the same flag because they
are presentation copies of NPC actors. Action clips with an authoritative phase
timeline continue to follow the action owner’s fixed-tick sample; the flag does
not retime their markers.

### Ordered sets, priorities, and runtime settings

`config/animations/masterlist/animation-sets.json` defines named reusable
sets. A set may include clips or directories and may provide a `states` map.
An avatar profile selects one with `"set": "<set-id>"`; the set is merged before
the avatar's own `include` and inline `states`, so avatar values still win.
`general_set_1` is the ordered set of every imported `mimita_sizing_6` clip.

`config/animations/settings.json` is hot-reloaded and owns runtime policy:
- `statePriorities`: integer priority per state. Higher wins. Defaults keep
  landing below locomotion, hurt above locomotion/landing, and death highest.
- `hurtTierMode`: `1` uses percent of max HP at hit time, `2` uses fixed damage.
- `hurtPercent` / `hurtFixed`: small/normal thresholds. The next tier is large.
- `rootTranslationMode`: `1` keeps authored part translation; `2` keeps rotation
  and soft-tethers every part's local translation to its socket budget. A clip may
  override this with its own `rootTranslationMode`.
- `rootTranslationLimits`: per-part tether budget in metres. Current default is
  `0.01` for torso, head, both arms, and both legs so the visible limb cannot
  drift far from the torso socket. Values are JSON-configurable.
- `animationAdvanceMode`: `1` advances by frame dt; `2` advances by elapsed
  authoritative server ticks. Mode 2 is the default for remote actors so every
  client advances clips at the same 60 Hz tick rate regardless of FPS.
- `crouchHeightScale`: crouch capsule height relative to standing. Default `0.5`;
  the capsule bottom stays on the ground and the camera eye height follows.
- `crouchLegSocketLiftM`: leg socket lift toward mid-torso while crouched.
  Default `0.35` m, configurable.
- `crouchSocketBlendSeconds`: blend time for the crouch socket lift.
- `renderPoseInterpolation`: when true, presentation blends between the last two
  fixed-tick poses. Gameplay, collision, and hitboxes still use the fixed pose.
- `deathPresentation`: `auto`, `animation`, `ragdoll`, or `disappear`. A mode may
  set `death_presentation`; `auto` uses the authored small-death clip when
  ragdoll is not presenting the death.

New state keys are supported by `AvatarStateMap`: `dash`, `downDash`, `freeze`,
`knockback`, `crouchWalk`, `crouchIn`, `crouchOut`, `equip`, `hurtSmall`, `hurtNormal`,
`hurtLarge`, `deathSmall`, and `death`. Missing states fall back to the old
behavior.

### Melee action clip availability

**Current workflow — 2026-10-18 15:55 EDT (19:55 UTC):** A clip in
`config/animations/library/` is not automatically part of an avatar's loaded
animation set. Until automatic discovery is implemented, add each Melee action
clip file to the active avatar's `animations.json` `include` list. Keep the
move's `animation_clip_id` in `config/weapons/<id>/config.json` matched to the clip ID in
that included file.

When a Melee action has no visible animation in game, check these links in
order:

1. Find the active avatar's animation profile from `avatar.json` (or its
   default `animations.json` path).
2. Confirm that profile's `include` list contains the file that defines the
   action's `animation_clip_id`.
3. Confirm that included file defines that exact clip ID, with no duplicate
   clip ID in the shared library.
4. Confirm the Melee action in `config/weapons/<id>/config.json` references that same ID.
5. Check the `anim.melee.clip_missing` diagnostic and profile fallback if the
   clip still does not appear.

**Future follow-up — OPEN:** Make shared Melee clips discoverable by the
action's clip ID without manually adding every action clip to each avatar
profile. Define how discovery remains deterministic when clip IDs collide and
how actor-specific profiles restrict eligible clips before replacing the
explicit-include workflow. Automatic discovery is not implemented yet.

## `avatar.json` rig contract

The rig is additive to the existing avatar schema and does not change the six
canonical names.

```json
{
  "player_model": "assets/entity/player/monsters/wasp/mimita-wasp-v1.glb",
  "body_frame_policy": "player_canonical",
  "body_transform_source": "model",
  "animations": "animations.json",
  "rig": {
    "version": 1,
    "movement": { "mode": "fly", "gravity_scale": 0.0, "hover": true },
    "parts": [
      { "name": "head",     "node": "head",      "role": "head",    "physical": true },
      { "name": "torso",    "node": "torso",     "role": "torso",   "physical": true },
      { "name": "leftArm",  "node": "leftArm",   "role": "arm",     "physical": true },
      { "name": "rightArm", "node": "rightArm",  "role": "arm",     "physical": true },
      { "name": "leftLeg",  "node": "leftLeg",   "role": "leg",     "physical": true },
      { "name": "rightLeg", "node": "rightLeg",  "role": "leg",     "physical": true },
      { "name": "leftWing", "node": "wing_L",    "role": "wing" },
      { "name": "rightWing","node": "wing_R",    "role": "wing" },
      { "name": "stinger",  "node": "stinger",   "role": "stinger" }
    ]
  }
}
```

Field rules:

- `parts[].name` is the stable animation key (must be unique). For the six
  canonical parts it must stay `head`, `torso`, `leftArm`, `rightArm`,
  `leftLeg`, `rightLeg` so humanoid clips remain compatible.
- `parts[].node` is the GLB node name (Blender `.NNN` suffix tolerated). If
  omitted, `name` is used as the node name.
- `parts[].role` is one of `head`, `torso`, `arm`, `leg`, `wing`, `tail`,
  `stinger`, `weapon`, `helper`. Roles drive default pivot derivation and
  default aim/collision behavior; a role-less part animates but is render-only.
- `parts[].physical` defaults to `true` for the six canonical names and `false`
  otherwise. Physical parts participate in collision, hitboxes, ragdoll, and
  AimBody; render-only parts are drawn and animated but not simulated.
- When `rig.parts` is absent, the loader falls back to the six canonical names
  and the current behavior, so every existing avatar keeps working.

### Movement capability

`rig.movement` declares the actor's locomotion capability:

| Field | Values | Meaning |
|---|---|---|
| `mode` | `walk`, `fly`, `crawl`, `swim` | Primary locomotion mode. Default `walk`. |
| `gravity_scale` | number ≥ 0 | Multiplier on world gravity. `0` = weightless (flyers). Default `1`. |
| `hover` | bool | When true the actor maintains a target altitude instead of falling. Default `false`. |
| `hover_height` | number | Preferred altitude above the ground/water when `hover`. |
| `altitude_change` | number | Max vertical speed the actor can command while flying. |

First slice implements `gravity_scale` and `hover` as a simple flag; richer
flight integration (steering, altitude sticks, banking) iterates later.

## `animations.json` contract

```json
{
  "version": 2,
  "include": ["config/animations/library/base_idle.json"],
  "states": {
    "default": "idle",
    "locomotion": { "walk": "walk", "fly": "fly", "crawl": "crawl" },
    "attack": "attack_1",
    "hurt": "hurt",
    "death": "death"
  },
  "clips": {
    "idle": {
      "durationTicks": 60,
      "loop": true,
      "speedBased": false,
      "keyframes": [
        { "tick": 0,  "interp": "smooth", "parts": { "torso": { "translation": [0, 0, 0.02], "rotationEulerDegrees": [0, 0, 0] } } },
        { "tick": 30, "interp": "smooth", "parts": { "torso": { "translation": [0, 0, 0.05], "rotationEulerDegrees": [0, 0, 2] } } },
        { "tick": 60, "interp": "smooth", "parts": { "torso": { "translation": [0, 0, 0.02], "rotationEulerDegrees": [0, 0, 0] } } }
      ]
    },
    "fly": {
      "durationTicks": 30,
      "loop": true,
      "speedBased": false,
      "keyframes": [
        { "tick": 0,  "interp": "linear", "parts": { "leftWing":  { "rotationEulerDegrees": [0, -45, 0] },
                                                     "rightWing": { "rotationEulerDegrees": [0,  45, 0] } } },
        { "tick": 15, "interp": "linear", "parts": { "leftWing":  { "rotationEulerDegrees": [0,  20, 0] },
                                                     "rightWing": { "rotationEulerDegrees": [0, -20, 0] } } },
        { "tick": 30, "interp": "linear", "parts": { "leftWing":  { "rotationEulerDegrees": [0, -45, 0] },
                                                     "rightWing": { "rotationEulerDegrees": [0,  45, 0] } } }
]
    }
  }
}
```

### Clip fields

| Field | Type | Default | Meaning |
|---|---|---|---|
| `durationTicks` | int | 60 | Clip length in fixed ticks. |
| `loop` | bool | true | Loop continuously, or clamp on the last keyframe. |
| `aimLayer` | bool | true | Apply AimBody over this clip. Set false to keep this clip's authored look pose unchanged. |
| `speedMultiplier` | float | 1.0 | Multiplies clip playback speed. |
| `lockTicks` | int | -1 | For a regular non-looping `playOneShot`, sets how long it holds. Phase-driven weapon actions are timed by their action owner. This does not currently enable interruptions. |
| `overrideMode` | string | priority | Parsed, but not currently used by the runtime. Do not rely on its values to interrupt clips. |
| `partMask` | array | [] | Optional part whitelist; empty owns every part. |
| `rootTranslationMode` | int | -1 | `1` keeps authored translation, `2` zeroes it, `-1` inherits settings. |
| `rootTranslationScale` | float | 1.0 | Multiplier on authored part translation. |
| `speedBased` | bool | true | Allow this clip's playback rate to scale with actor movement. |
| `speedScaleFromVelocity` | bool | true | When `speedBased`, map speed to playback rate. |
| `inputTriggered` | bool | false | Locomotion presence is input-driven, not speed-driven. |
| `tickBasedReturnToIdle` | bool | false | Play `return_to_idle`/`default` clip before settling. |
| `priority` | int | 0 | Added to the mapped state's priority during automatic state selection. It does not interrupt a locked weapon action. |
| `blendInTicks` | int | 0 | Parsed, but not currently used to blend poses. |
| `blendOutTicks` | int | 0 | Parsed, but not currently used to blend poses. |
| `markers` | array | [] | Optional named, clip-local timeline markers. Combat phase markers are authoritative for that action's phase boundaries; see below. |
| `keyframes` | array | required | Ordered keyframes. |
| `audio` | object | optional | Tick-addressed animation sounds; schema below. |

### How to connect an animation to a player or item

Think of animation setup as three separate steps: put the pose in the library,
tell an actor or item which clip names it can use, then map the game situations
to those names. A clip sitting in the library by itself will not play.

**For an avatar:** the current loader first checks
`assets/avatars/<avatar>/avatar.json` for an `animation_profile` object. That
profile can select a reusable set and then override its state map. For example,
Jason selects `general_set_1`; the set already contains the imported walk,
idle, sprint, jump, fall, landing, hurt, and death clips:

```json
"animation_profile": {
  "version": 2,
  "set": "general_set_1",
  "states": {
    "default": "mimita_sizing_6_idle_003",
    "locomotion": { "walk": "mimita_sizing_6_walk" },
    "run": "mimita_sizing_6_sprint_001",
    "hurt": "mimita_sizing_6_hurt_normal_001",
    "death": "mimita_sizing_6_dead"
  }
}
```

The set is defined in `config/animations/masterlist/animation-sets.json` and
its clips are files under `config/animations/library/`. Set clips and states
load first; the avatar profile's `include` files and inline `states` can replace
them. You can also omit `set` and list only the clip files you need in
`include`. If there is no inline `animation_profile`, the loader falls back to
the avatar's legacy `animations` filename (normally `animations.json`).

**For a weapon or held item:** its
`config/weapons/<id>/config.json` `animation_profile` points to a clip profile,
for example `config/animations/library/weapons/swordsword.json`. The profile's
`states.default` selects its held idle and `states.equip` selects its equip
clip. For a Melee move, the weapon's
`components.melee.actions.<action>.animation_clip_id` must exactly match a clip
ID included by that weapon profile. The weapon profile does not automatically
make every library clip available to every avatar.

### Which settings currently change playback

`config/animations/settings.json` is the shared, hot-reloaded policy file.
`statePriorities` gives each automatic state a base score. Each eligible clip's
`priority` is added to that score; the highest score wins on the next fixed
tick. Ties keep the earlier candidate in the runtime's selection order. For
example, `hurt: 60` beats `walk: 10` while a hurt timer is active. Raising hurt
or dash above another state makes it win more often whenever both are eligible.
Priority does not make a state eligible: the actor still needs to be hurt,
dashing, airborne, and so on.

For example, these values make hurt and dash beat equip and the lower movement
states more often:

```json
"statePriorities": {
  "idle": 0,
  "land": 5,
  "walk": 10,
  "run": 10,
  "jump": 20,
  "fall": 20,
  "crouch": 30,
  "crouchWalk": 30,
  "hurt": 85,
  "dash": 90,
  "downDash": 92,
  "freeze": 94,
  "attack": 80,
  "death": 100
}
```

These scores only choose among automatic candidates. In particular, raising
`hurt` above `attack` can beat an equip pose, but it still cannot break a locked
Melee attack clip.

### Damage animation modes during weapon attacks

The weapon's `config/weapons/<id>/config.json` owns
`damage_animation_mode`; it is not a damage, health, knockback, or contact
setting. It governs animation selection only while that weapon has an active
attack animation:

- **Mode 1 — preserve attack:** incoming damage does not replace or restart the
  active attack animation. Damage, health changes, hit effects, and knockback
  still apply normally. Damage received during the attack does not queue a
  delayed hurt animation for after the attack finishes. Damage received when no
  attack animation is active may select the normal hurt animation.
- **Mode 2 — damage interrupts:** incoming damage may select the hurt animation
  according to the normal hurt-state priority and interrupt the active attack
  animation. This is the compatibility default when the field is absent.

This damage-animation policy is separate from the melee contact-generation
modes: a physical-contact weapon or a click-triggered hitbox weapon may choose
either damage animation mode. Death and unrelated explicitly locked clips retain
their existing higher ownership rules; Mode 2 releases an active attack clip
when damage selects a hurt reaction.

`damage_animation_mode` is a top-level weapon field. Every per-weapon JSON
definition carries the field under the weapon masterlist contract; `null`
selects the Mode 2 compatibility default. A valid edit is picked up by the
weapon-definition reload path. Invalid values are rejected with the previous
valid definitions retained.

### Locomotion clips should interrupt one another

Walk, run, land, crouch, jump, and fall belong to the actor's movement pose
family. When the actor changes to a different eligible movement state, the new
state should take over on that fixed tick; the old clip should not finish just
because it is a one-shot. Examples: run replaces walk when speed crosses the
run threshold, movement replaces landing as soon as movement starts, and a new
crouch transition replaces the previous crouch transition. The latest actor
state is then reevaluated each tick, so stopping or becoming airborne selects
the appropriate current state.

This rule also applies when a movement state interrupts a weapon swing. The
action owner must stop the action at the same fixed tick as the pose change, so
later phase events and hitbox samples from the canceled move do not run. The
server is authoritative for Melee hitboxes; the client predicts the pose and
sends the existing action-cancel request. Remote actors stop showing the action
when the next inactive action snapshot arrives.

The selector now chooses one movement-family state at a time. Crouch plus
movement uses the dedicated `states.crouchWalk` clip; if a profile does not
provide it, the normal walk clip is used. Starting movement or becoming
airborne clears any crouch-in/out transition timer. Changing movement state
replaces the prior clip on that fixed tick.

The automatic state selection covers idle, walk/run, jump/fall, land, crouch,
crouch-walk, hurt tiers, dash/down-dash, freeze, knockback, respawn, equip, and death. An
avatar's `states` map tells the runtime which clip ID to use for those states.
The profile's `states.attack` value is parsed but not currently read by the
Player state selector. Its temporary equip candidate is scored under the
`attack` priority name, but takes the clip from `states.equip`. So mapping a
general clip to `states.attack` does not automatically play it. Weapon attacks
are triggered by their weapon action and `animation_clip_id`.

**Locked weapon actions:** the action owner supplies the attack clip and
authoritative phase timeline. State priorities alone do not replace that lock.
When a movement state changes during a Melee action, the client ends its local
action and sends the existing cancel request; the server ends the authoritative
action before any later hitbox sweep. Death, unequip, and held-shield changes
also end an action through their existing owners. A cancel does not undo hits or
impulses that already occurred.

`overrideMode`, `blendInTicks`, and `blendOutTicks` are present in the clip
format and parsed by the loader, but source inspection shows they are not yet
applied by playback. They should not be tuned as if they already control
interruptions or blending. Implementing those behaviors for weapon actions
needs a shared rule for interrupting the visible pose while keeping action
timing and hitbox sampling in agreement.

### Quick tuning recipe for more frequent state changes

1. Confirm the state exists in the avatar profile and points to the intended
   clip ID. Confirm the clip file is loaded by `set` or `include`.
2. In `config/animations/settings.json`, compare the state priorities. Raise the
   reaction that should win (for example `hurt`) above the states it should
   replace. Keep `death` highest.
3. If two eligible clips map to states with close scores, add a small positive
   clip `priority` to the one that should win. State and clip scores add
   together.
4. Save the JSON while the game runs; the animation profile and runtime
   settings hot-reload. Check the `anim.state.changed` event for `selected_state`,
   `selected_priority`, `from`, and `to`.
5. A movement transition cancels the active Melee move and its future hitbox
   samples. State priorities do not cancel an action by themselves.

### Clip markers and action timing

An animation clip owns its fixed-tick duration and any semantic timeline
markers used by its consumers. Markers are integer clip ticks. A melee action
clip includes exactly one each of `phase.windup`, `phase.active`,
`phase.recovery`, and `action.end`. The first three mark phase starts;
`action.end` is an exclusive endpoint and must equal `durationTicks`.
Therefore markers define half-open intervals `[start,end)`. For example,
duration 45 with markers at 0, 10, 25, and 45 means windup `[0,10)`, active
`[10,25)`, and recovery `[25,45)`. The last sampled pose is tick 44. A phase may
not be empty; markers must be strictly increasing.

`phase.windup` is the action's starting boundary and must be at tick 0. The
`phase.active` marker is the first active tick; `phase.recovery` is the first
recovery tick. To author a 10-tick windup, set `phase.active.tick` to 10; do
not move `phase.windup` to 10. To author a 15-tick active phase after that,
set `phase.recovery.tick` to 25. Recovery then continues up to, but not
including, `action.end`.

These marker values are editable in the exported clip JSON. Each required
Melee marker has two tick values: `sourceTick` is the Blender-authored pose
boundary, and `tick` is where that boundary plays in the engine. A fresh export
sets both values to the Blender marker's tick. To retime a clip, edit `tick`
and leave `sourceTick` unchanged. This preserves the authored pose boundary
while moving its playback time. New exports must write both values. Before
retiming an older clip that has no `sourceTick`, copy each current marker's
`tick` into `sourceTick` once; clips without `sourceTick` retain legacy direct
playback until migrated.

`durationTicks` equals the runtime `action.end.tick`, which is exclusive. For
example, runtime markers at 0, 10, 25, and 50 make the clip 50 ticks long:
windup is 10 ticks, active is 15 ticks, recovery is 25 ticks, and the final
sampled pose is tick 49. Changing the runtime end from 60 to 50 therefore also
changes `durationTicks` from 60 to 50. The source `action.end.sourceTick` remains
the authored end of the Blender pose timeline.

During playback, each interval between adjacent phase markers is mapped
linearly from its runtime `[tick]` interval to its authored `[sourceTick]`
interval. The engine samples the existing keyframe curve at that mapped source
position, including fractional source ticks; the normal keyframe interpolation
then supplies the pose. Thus shortening a phase speeds up its authored motion,
and lengthening a phase slows it down, without moving or re-exporting the pose
keyframes. A phase's speed ratio is its authored tick span divided by its
runtime tick span. For example, an authored active span of 20 ticks played in
5 ticks is 4x speed. Changing only `phase.active.tick` from 20 to 2 while
leaving recovery at 40 makes the windup 10x faster, but stretches the active
motion from 20 authored ticks across 38 runtime ticks; to make the active
motion faster too, move `phase.recovery.tick` closer as well.

#### Simple editing guide

Think of `sourceTick` as the page in Blender's flipbook where a pose was drawn.
Think of `tick` as when the game should show that page. To change the speed in
the game, edit `tick` and leave `sourceTick` alone. The engine slides through the
poses between the two marker lines; it does not move or redraw the Blender poses.

For example, Captain Falcon's `kick_a` starts with these marker values:

```json
"markers": [
  { "name": "phase.windup", "tick": 0, "sourceTick": 0 },
  { "name": "phase.active", "tick": 2, "sourceTick": 20 },
  { "name": "phase.recovery", "tick": 40, "sourceTick": 40 },
  { "name": "action.end", "tick": 59, "sourceTick": 59 }
]
```

Here is how to edit it:

1. Open `config/animations/library/melee/captainfalcon/kick_a.json` and find
   its `markers` list.
2. Change the playback `tick` numbers. Leave every `sourceTick` number alone.
   Keep the playback numbers in order: windup, active, recovery, end.
3. Keep `durationTicks` equal to the `action.end.tick` value. Save the file;
   the game reloads it, and new actions use the new timing.
4. If you export this clip again from Blender, choose **Preserve playback tick
   edits** in the exporter to keep your game timing. Choose **Reset playback
   ticks to Blender** only when you want Blender's marker positions back.

In the example, `phase.active.tick` is 2 but its Blender pose boundary is 20.
The windup therefore runs through 20 Blender ticks in 2 game ticks (10x faster).
Because recovery still begins at game tick 40, the active poses from Blender
ticks 20 to 40 are spread over 38 game ticks (about half speed). If you want
that active part faster too, move `phase.recovery.tick` closer, for example to
15. This makes active run from game tick 2 to 15; it also makes recovery start
earlier, so choose the number that gives you the timing you want.

Changing these playback markers changes both the visible pose timing and the
gameplay phase timing. For example, moving `phase.active.tick` also moves the
first tick when the move can hit. Keep the markers increasing and do not change
`sourceTick` when you are only tuning game speed.

```json
"markers": [
  { "name": "phase.windup", "tick": 0, "sourceTick": 0 },
  { "name": "phase.active", "tick": 10, "sourceTick": 20 },
  { "name": "phase.recovery", "tick": 15, "sourceTick": 40 },
  { "name": "action.end", "tick": 60, "sourceTick": 60 }
]
```

In this example, the active pose motion authored over 20 ticks plays over 5
runtime ticks, so it is 4x faster. `sourceTick` values must remain strictly
increasing and within the authored pose timeline. Runtime `tick` values must
remain strictly increasing and satisfy the existing phase and duration rules.

This keeps the total length and gameplay phase windows beside the authored
poses in one animation asset. A weapon action references one `animation_clip_id`
and may not repeat total duration, phase durations, or phase clip IDs. The
animation controls when the server considers the move windup, active, and
recovery; weapon data still owns hitbox geometry, damage, knockback, impulses,
input rules, and sound recipe. Hitbox per-tick overrides use active-phase-local
ticks, beginning at zero. A hitbox cannot be active outside the clip's active
interval.

Generic markers remain available for future consumers and events. Unknown
marker names are preserved/ignored by consumers that do not own them. Marker
ticks must be in `[0,durationTicks]`; only the exclusive `action.end` boundary
may equal duration. Event markers such as sounds occur on sampled ticks within
`[0,durationTicks)`.

For an action instance, the server and clients resolve the same clip content
revision and start tick. The server derives action phase and hit eligibility
from elapsed fixed ticks and that revision's markers. Clients use the same
timeline for pose and prediction; server authority/referee rules still decide
accepted gameplay results. Replication must identify the action/clip instance,
start tick, and content revision (or equivalent immutable timeline identity)
so a peer cannot apply different phase boundaries.

**OPEN:** whether a live edit changes the timeline of an already-running
action or whether that action pins the validated revision captured at start.
Whichever policy is selected must be consistent on server and clients; new
actions must use the newly accepted revision.

### Animation sound events

```json
"audio": {
  "onStartSoundId": "falcon_punch_start",
  "onStartPitchMultiplier": 1.0,
  "events": [
    { "tick": 12, "soundId": "falcon_punch_swing", "pitchMultiplier": 1.0 },
    { "tick": 18, "soundId": "falcon_punch_impact", "pitchMultiplier": 0.9 }
  ]
}
```

- `onStartSoundId` plays at clip-local tick 0 whenever a new clip instance
  starts, including an interrupted/retriggered Melee move.
- Each `events` entry plays once when playback reaches its integer clip tick.
  Exported markers must be quantized to simulation ticks; render frame rate
  cannot move a sound earlier or later.
- `pitchMultiplier` is optional, defaults to `1.0`, and scales the pitch from
  the resolved audio recipe for this event. Validate it as finite and within
  the audio owner's configured safe range; do not duplicate sound asset or
  device state inside the animation document.
- `onStartPitchMultiplier` applies the same audio-recipe multiplier rule to
  `onStartSoundId`; it defaults to `1.0`.
- Melee move sound ownership is in the selected `config/weapons/<id>/config.json` move-set
  definition, alongside input, hitboxes, percent, and knockback. A Melee action
  must define a start sound and may define phase-local sound events there; its
  clip must not duplicate those sound values. A new Melee action
  immediately stops the prior sound on that actor's Melee-animation channel
  and starts its tick-0 sound. Retriggering the same sound starts it from the
  beginning. This intentionally allows fast cancels to cut off earlier sounds.
  It does not interrupt music or unrelated world sounds.
- This channel rule is per actor, as a first implementation contract; whether
  the user intended one sound globally across the whole client remains open.
- Sound is presentation only. It cannot confirm a hit or alter simulation.
  Predicted and replicated events use a stable deduplication key composed of
  actor generation, action/clip instance ID, clip tick, and event index. A
  canceled clip emits no later markers; its replacement emits its tick-0 sound
  immediately.
- Sound IDs resolve through the existing audio/resource owner. Missing IDs
  produce a bounded diagnostic and do not stop animation.

### Animation-authored action timeline

Melee no longer retimes phase clips from durations in `config/weapons/<id>/config.json`.
One action references one authored clip. Its runtime `durationTicks` and phase
marker `tick` values define the complete action duration and exact server-tick
windup, active, and recovery windows. The same markers' `sourceTick` values
anchor those phase boundaries in the Blender-authored pose timeline. Playback
maps each runtime phase interval linearly onto its source interval, then
samples the existing keyframes there. Moving a marker's runtime `tick` therefore
changes both gameplay timing and the visible phase speed; no second timing file
or keyframe edits are required. This is the required/default Melee playback
behavior, not an optional mode.

This is the required/default Melee runtime behavior for every action using
`animation_clip_id`, not an optional playback mode. `config/weapons/<id>/config.json`
supplies that clip ID and non-timing combat data such as hitboxes and damage;
it may not also supply phase durations or separate phase clip IDs. The runtime
resolves the ID from `config/animations/library`, validates the four markers,
and derives duration and phase lengths from them. If the referenced clip or
its required markers are missing, ambiguous, or invalid, that action is
invalid; it never falls back to weapon-config timing. Existing actions with
only the old `phases` object remain an explicit migration compatibility path
until each is given a single clip and markers. That compatibility path does
not apply when an `animation_clip_id` is present.

Tick zero is the first action tick. For duration `N`, sample ticks `0` through
`N-1`; `action.end` at tick `N` is exclusive and means the action is complete
before sampling another action tick. At each fixed tick, derive the phase from
the half-open marker intervals. Only ticks in `phase.active` can evaluate the
move hitbox. The hitbox follows its named body part's evaluated transform.
Root movement remains separate, action-owned data expressed in the captured
camera-relative basis and simulated/collision-checked by the movement owner.

The retimed animation curve supplies the limb path, and the runtime timeline
controls hit eligibility. Swept hitbox queries must use the retimed fixed-tick
poses for each active tick; render frame time cannot stretch or shorten the
active window. Server and clients must use the same validated clip revision and
the same piecewise-linear source-tick mapping.

### Keyframe and part fields

| Field | Type | Meaning |
|---|---|---|
| `tick` | int | Fixed tick within the clip. |
| `interp` | string | Interpolation from this keyframe to the next: `linear`, `smooth`, `easein`, `easeout`, `easeinout`, `step`. Default `linear`. |
| `parts` | object | Map of part name → channel values. |
| part `translation` | `[x,y,z]` | Offset in the part's normalized rest frame (meters). |
| part `rotationEulerDegrees` | `[x,y,z]` | Euler angles in degrees in the part's local normalized rest frame, composed as `Rx * Ry * Rz` (`qx(x) * qy(y) * qz(z)`). |
| part `rotationQuaternionWxyz` | `[w,x,y,z]` | Quaternion orientation in the part's local normalized rest frame. Must be finite and non-zero; the loader normalizes it. |
| part `scale` | `[x,y,z]` | Multiplier on the part's mesh. Default `[1,1,1]`. |

### Rotation encoding and conversion

- New animation files use format `version: 2`. At a part keyframe, specify
  exactly one of `rotationEulerDegrees` or `rotationQuaternionWxyz`. Never
  provide both for the same part and keyframe. The explicit names identify
  both the encoding and the quaternion component order.
- Format `version: 1` remains readable for compatibility. Its legacy `rotation`
  array means Euler XYZ degrees with the same `Rx * Ry * Rz` composition. New or
  edited files must use version 2 and the explicit field names.
- All file encodings describe a local orientation around the part pivot,
  relative to its normalized rest pose. They are not world positions,
  world-space rotations, or accumulated transform deltas.
- On load/import, convert Euler XYZ degrees to a quaternion using
  `qx(x) * qy(y) * qz(z)` and normalize it. Normalize valid input quaternions
  too. The animation runtime stores and evaluates only normalized quaternions;
  it does not branch on whether the source was Euler or quaternion.
- If a tool needs Euler output, convert from the canonical quaternion with the
  same XYZ order and wrap each angle to `[-180, 180)`. For the rotation matrix
  `R = Rx * Ry * Rz`, extract `y = asin(clamp(R02, -1, 1))`; when
  `abs(cos(y)) > 1e-6`, extract `x = atan2(-R12, R22)` and
  `z = atan2(-R01, R00)`. At gimbal
  lock, set `z = 0` and extract `x = atan2(sign(sin(y)) * R10, R11)`. Euler
  output is for authoring/interchange; never accumulate it frame to frame.
- Reject zero-length or non-finite quaternions and non-finite Euler values at
  load/validation; retain the last valid pose and emit the bounded animation
  diagnostic. A quaternion and its negation represent the same orientation;
  interpolation must choose the equivalent sign that gives the shortest arc.
- Apply the keyframe easing to interpolation time, then use normalized
  shortest-arc spherical interpolation (SLERP) between the canonical endpoint
  quaternions. Euler values are converted before interpolation; do not lerp
  Euler components. Legacy version-1 clips therefore load, but their between-
  keyframe path can change from the old Euler-component interpolation and must
  be visually reviewed during migration.
- **Implementation alignment (source review, 2026-10-18):**
  `src/entities/player-animation-config.cpp` reads the explicit Euler and WXYZ
  quaternion fields into quaternion pose storage, and
  `src/entities/player-animation.cpp` interpolates those rotations with
  shortest-arc SLERP. This is source evidence; the conversion cases and visual
  equivalence still need their focused validation.

### Blender and file-to-runtime conversion pipeline

Every importer/exporter follows this sequence. It must not branch the runtime
based on whether Blender supplied Euler angles or a quaternion:

1. **Sample a pose at a simulation tick.** Blender frame/curve evaluation is
   converted to an integer 60 Hz tick by the exporter's declared sampling
   rule. In Blender 5, evaluate the selected Action's assigned-slot FCurves and
   construct the transform from its location, rotation, and scale channels;
   do not rely on a potentially stale background `evaluated.matrix_world`.
   Do not treat a Blender frame number as a game tick unless the scene rate
   proves the mapping is exactly 60 frames per second.
2. **Extract the local part orientation.** Remove parent/world transforms and
   express the pose relative to the part's normalized rest frame and pivot.
   The exported pose is a local orientation, never a world-space quaternion.
3. **Convert the authoring basis once.** Use the canonical avatar coordinate
   contract: Blender and MiMITA are Z-up; game forward is +X and lateral is +Y.
   Let `B` be the transform required to express the imported reference GLB and
   evaluated Blender pose in that normalized game basis (identity when the
   source already matches it). Convert a rotation matrix `R_source` to
   `R_game = B * R_source * inverse(B)`, then convert that matrix to a
   quaternion. Convert local translation offsets as `t_game = B * t_source`.
   The exporter reports the selected `B`; runtime must not guess another axis
   correction or apply the conversion again. For the supported Blender 5
   direct-child player rig and default player GLB, `B` is the selected rig
   root's stored quaternion basis (the supported scene has an identity active
   Euler transform and stores −90° around X in that quaternion), calibrated
   against the reference asset. Root translation and scale are excluded. This
   mapping applies only to that rig/reference pair; reject other rigs until
   their basis and pivots are verified.
4. **Normalize to the canonical runtime value.** For Euler input, interpret
   version-2 `rotationEulerDegrees` as XYZ degrees composed exactly as
   `Rx * Ry * Rz` (`qx * qy * qz`), then apply basis conversion and normalize.
   For quaternion input, interpret version-2
   `rotationQuaternionWxyz` as `[w,x,y,z]`, convert its orientation through the
   same basis mapping, then normalize. Do not reorder quaternion fields
   implicitly or apply the Euler conversion to a quaternion input.
5. **Validate before install.** Reject non-finite values, zero-length
   quaternions, duplicate encodings on one keyframe, missing part mappings,
   and invalid basis metadata. Report source encoding, basis policy, tick,
   part, and reason. Preserve the last valid animation set on failure.
6. **Use one internal representation.** Runtime channels store only normalized
   local quaternions. Interpolate them using shortest-arc SLERP after easing.
   Rendering converts the resulting orientation to its matrix at the pose
   boundary. Any Euler export is derived from that quaternion for display or
   authoring; it is never accumulated from the previous tick.

### Blender export density and pose export modes

The Blender exporter contract is defined in
[`blender-animation-authoring.md`](blender-animation-authoring.md). The default
`Authored keyframes` mode writes only the union of integral transform-key frames
from the selected Actions. Each exported key contains a complete evaluated rig
pose, and the runtime interpolates smoothly between keys. A 60-tick clip still
has `durationTicks: 60`; for keys at Blender frames 1, 15, 30, and 60, JSON ticks
are 0, 14, 29, and 59. The optional `Dense every tick` mode writes an evaluated
pose for every fixed 60 Hz game tick.

The standalone exporter offers two pose export modes:

- `Authored keyframes` is the default. Blender evaluates all selected part
  Actions at each integral authored transform-key frame; only those complete
  poses are exported. The game interpolates the sparse keys using the shared
  interpolation curve and shortest-arc quaternion SLERP.
- `Dense every tick` is optional. Blender evaluates and exports the complete
  pose for every game tick, making each tick's pose explicit in JSON.

For the first exporter version, the Blender scene must run at 60 FPS. The first
sampled Action frame maps to game tick 0 (so frames 1–60 map to ticks 0–59).
The exclusive end marker maps to `durationTicks`. See the Blender authoring
spec for the unanimated GLB reference pose, Z-up coordinate frame, marker
convention, and export UI behavior.

The two JSON encodings for the same pose must produce equivalent rotation
matrices within a documented floating-point tolerance. A golden conversion
fixture must cover identity, a single-axis quarter turn, a combined XYZ turn,
near-gimbal Euler input, quaternion sign reversal (`q` versus `-q`), and any
non-identity normalization basis. The exporter report and runtime diagnostics
must make the chosen basis and source encoding inspectable. The canonical axis
convention is decided by `avatar-editor.md`; the exact normalized GLB-to-runtime
matrix and pivot delta remain implementation prerequisites.

Blender JSON output uses two decimal places for serialized transform values;
negative zero and values that round to zero serialize as `0.0`, never scientific
notation. The runtime normalizes rounded quaternion components before use. This
is a readability/authoring precision rule, not a substitute for a correct basis
or pivot conversion. If visual review finds quaternion quantization too coarse,
quaternion precision may be increased independently while retaining zero
cleanup and non-scientific output.

Version-2 examples for the two supported authoring encodings:

```json
{ "tick": 0, "parts": {
    "leftArm": { "rotationEulerDegrees": [0, 0, 90] },
    "rightArm": { "rotationQuaternionWxyz": [0.7071068, 0, 0, 0.7071068] }
} }
```

Parts not named in a keyframe hold their rest pose. A clip may name any rig
part, plus the special key `plrOrigin` for whole-body root motion.

### Interpolation

- `linear`: component-wise lerp.
- `smooth`: smoothstep `t*t*(3-2t)`.
- `easein` / `easeout` / `easeinout`: standard ease curves.
- `step`: hold the previous keyframe until the next tick.
- Translation and scale use the selected interpolation curve component-wise.
  Rotation uses the canonical quaternion conversion and shortest-arc SLERP
  described above. Curves are per-keyframe, matching the request "define 4
  poses, each with its own smoothing mode".

### Shared library

- `config/animations/library/*.json` files contain `clips` only (plus
  `version`). They are merged into every avatar that `include`s them.
- A directory path in `include` (ends with `/`) includes every `*.json` in it,
  sorted by filename.
- Local `clips` override included clips of the same name. Include order is
  declaration order; later includes override earlier ones.
- The library is intentionally non-avatar-specific so a flying body, a crawling
  body, or a giant can share wing/tail/gait clips.

## Crouch and capsule

Crouch is a shared gameplay state, not a melee-only pose:

- Input is the shared `crouch` action (Left Ctrl by default) in every mode.
- `Player::crouching` selects the crouch/crouchWalk clip and is replicated in
  `NET_STATE_CROUCHING`.
- The actor capsule height scales by `crouchHeightScale` (default 0.5) and keeps
  its bottom anchored on the ground; radius is unchanged.
- The camera eye height follows the same scale.
- Leg sockets lift toward mid-torso by `crouchLegSocketLiftM` (default 0.35 m),
  blended over `crouchSocketBlendSeconds`.
- The server and client use the same crouch state and capsule scale for hit
  detection. A crouched actor must not be hit where the standing body used to be.
- The vertical anchor for crouch height is owned by
  `R-MOVE-CROUCH-ANCHOR-01` in `docs/specs/movement/movement.md`. The visible
  pose and its hit volume consume that same sampled mode and geometry; animation
  code does not calculate a second crouch collider or infer a different anchor.

## State machine

States are logical; clips are concrete. The machine is evaluated once per fixed
tick after movement and combat have produced their flags.

**Implementation status:** the current Player selector chooses the highest
scoring eligible automatic candidate each tick, using `statePriorities` plus
the chosen clip's `priority`. Movement states are mutually exclusive, including
the dedicated crouch-walk state. A `lockedClip` still wins before automatic
selection; the Melee action owner explicitly clears it when the movement-state
signature changes, and the server stops the authoritative action before its
next hitbox sweep. `states.attack` is still not connected to a general attack
trigger. Other transition rules below may not be implemented yet.

For the built-in actor-state selector, eligible states are scored each fixed
tick using `settings.json` priorities plus clip priority. The movement pose is
exclusive: grounded crouch plus movement selects `crouchWalk`; crouch without
movement selects crouch; otherwise the current walk/run, jump/fall, landing, or
idle state is selected. A new state starts at tick 0 and interrupts the old
clip. Landing is eligible only while grounded and not moving. If the profile
has no crouch-walk clip, the normal walk clip is used; if it has no landing
clip, the existing brief landing fallback remains.

| State | Entered when | Default clip resolution | Loop | One-shot |
|---|---|---|---|---|
| `idle` | not moving, alive | `states.default` | yes | no |
| `locomotion` | moving | `states.locomotion.<movement-mode>` | yes | no |
| `crouchWalk` | grounded, crouch held, moving | `states.crouchWalk` or locomotion fallback | yes | no |
| `crouch` | grounded, crouch held, not moving | `states.crouch` | yes | no |
| `attack` | an attack/hit edge this tick | `states.attack` | no | yes |
| `hurt` | damage taken edge | `states.hurt` | no | yes |
| `death` | actor died | `states.death` | no | terminal |
| `return_to_idle` | one-shot finished with `tickBasedReturnToIdle` | `states.default` | no | yes |

Target transition rules:

1. A higher-priority or higher-urgency trigger interrupts the current clip.
2. An interrupted clip stops at its current tick; the new clip starts at tick 0.
3. A one-shot clip plays to `durationTicks`; `attack`/`hurt` then fall back to
   `return_to_idle` if defined, then `idle`/`locomotion`.
4. `death` never returns.
5. If a state's clip is missing, fall back to `states.default`, then to the
   global fallback profile, then to the rest pose. Missing clips never crash and
   never produce NaNs.

An owning action system may explicitly replace a clip regardless of animation
priority. Melee uses this path: a newly accepted move cancels the current move
clip at that tick and starts the replacement at clip tick 0. The animation
system must not make the actor finish a long clip before honoring that action,
and it must not queue the canceled clip's later sound markers.

Triggers available to the state machine (produced by existing owners):

- movement mode (walk/fly/crawl) and "moving" boolean;
- attack edge (weapon fire / NPC attack);
- damage edge and current health;
- death;
- explicit command (`anim.play <clip>`) for editor/testing.

## Death reset

When an actor transitions from alive to dead, animation state resets immediately
on that fixed simulation tick. Clear any locked one-shot or action clip,
weapon-action pose, procedural melee pose, and transient animation timers
(including hurt, reload/equip, dash, landing, crouch, and knockback). Select the
actor's idle/default clip and keep it selected for the remainder of that life;
death, hurt, reload, weapon, locomotion, and other transient clips must not
resume or replace it while the actor remains dead. Weapon and reload pose
overlays are suppressed while dead so they cannot preserve a mid-action arm
pose. On respawn, normal state selection resumes from a clean state. This
animation reset does not change gameplay weapon runtime, inventory, or
authoritative death/respawn behavior.

## Layers and precedence

Composition order, lowest to highest:

1. base clip (state machine);
2. locomotion additive (gait, bob) if configured;
3. weapon/reload overlay (existing);
4. aim/camera limb follow (existing `aimbody.json`);
5. hit/freeze/dash overlays (existing);
6. explicit editor/command override.

Each layer is optional. A layer names parts and channel deltas; missing layers
are skipped. The existing hard-coded dash/freeze/reload overlays become the
default instance of these layers and are expressed for the rig's parts rather
than six fixed names.

### Exclusive authored-pose policy

An actor profile may select `poseComposition: "authored_only"` for a mode or
actor context that requires JSON keyframes to determine the base rig pose. In
this policy, sample the selected state/action clip and apply its part transforms
relative to the normalized rest pose. AimBody adds look pitch to the authored
base pose by default, including attacks. An individual clip may set
`aimLayer: false` when looking up or down would spoil its authored action.
Do not add locomotion sway, weapon/reload, camera-follow, dash/freeze, or other
procedural pose layers to those authored parts. State selection still chooses the appropriate
authored clip; it does not bypass the state machine or change the fixed-tick
clock.

The actor root remains owned by shared movement/collision. Part-local animation
does not move the authoritative root. Any root travel during an action must be
expressed by the action/movement owner and simulated through normal collision.
The selected clip's sampled part transforms are also the pose source for
attachments such as move hitboxes; rendering and hit testing must not use
different animation samples or apply a second procedural offset to only one of
them. If a required clip is missing, use that profile's explicit fallback and
emit a bounded diagnostic; never silently re-enable a suppressed overlay.

For NPCs and monsters, the final animation/AimBody/arm-ragdoll pose is consumed
by static-world final-pose containment after all pose writers. That owner may
translate the root until the final body and held-weapon collision meshes clear
nearby world geometry, but it must not rewrite the limb transforms sampled here.
See `docs/specs/npc-behavior/npc-behavior.md` and
`docs/architecture/collision/collision.md`.

The default policy remains the existing layered composition above. An
exclusive policy is opt-in and scoped to the actor/profile context, so Melee can
request it without changing other game modes or introducing a second animator.
The current Player runtime uses `authoredOnly` to suppress unrelated procedural,
weapon, dash, and freeze pose layers for Melee authored poses. It adds AimBody
unless the selected clip sets `aimLayer: false`. Matching rendered limbs and
hitbox attachments still need human runtime verification.

### Per-weapon right-arm physical pose

A Melee weapon may opt into `components.melee.arm_ragdoll`. In that mode the
right-arm node is owned by the shared ragdoll solver instead of the authored
clip; every other limb continues to sample the authored/procedural pose. LMB
uses the same ragdoll arm-extend motor as ragdoll mode rather than a separate
weapon motor. The solver runs at the fixed 60 Hz tick, writes only the right-arm
skeleton node, and then the normal model-world-transform update supplies the
weapon attachment and hitboxes. With `action_scoped` absent or false, the
authored action timeline and fixed swing animation are bypassed for that
weapon; contact remains the shared physical-melee path.

When `arm_ragdoll.action_scoped` is true, only an action with `arm_physics: true`
activates that solver. The action still uses its clip for timing and every
other part, while the right arm and attached weapon follow physical joints,
the world, and the motor. The motor drives during the action's active phase;
`movement_steer` adds the actor's movement direction to its target and
`downward_bias` aims the slam toward the ground. The actual arm/weapon contact
velocity, not a movement-speed damage bonus, feeds the existing physical
contact resolver. An action without `arm_physics` keeps its fixed clip.

## Runtime contract

- Evaluate once per fixed simulation tick (60 Hz), never per render frame.
  `renderPoseInterpolation` may blend the last two fixed poses for presentation
  only; it must not change collision, damage, hitboxes, or fixed-tick selection.
- No per-tick heap allocation in the hot path: pre-size part arrays when the
  rig loads; interpolation works in place over a cached scratch buffer.
- Setting a part writes `perfectPoseSkeleton.nodes[part.nodeIndex].localTransform`
  as `restLocal * poseMatrix(channel)` exactly as today, so physics, hitboxes,
  and rendering continue to agree.
- Parts with no keyframe in the active clip keep their rest local transform.
- Missing node, missing clip, or non-finite value → keep last valid pose and
  emit one bounded warning; never propagate NaN.
- Ragdoll/hybrid mode continues to own the final transform while active; when it
  releases, animation resumes from the current state.

## Grounded lead-foot guarantee (2026-12-03)

User report (verbatim): "assuming the server is 60hz animations always have at
least 1 foot in front so that it doenst loko like just floating thats the main
thing". The fix is a gait policy, not a clock policy.

While an actor is grounded, alive, not ragdolling, within the foot-IK LOD, and
the gait is enabled with a positive weight:

- At least one foot is `planted` and its ground target is at least
  `requiredLeadM` ahead of the hip at every fixed tick.
- `requiredLeadM` is `max(leadM, leadFraction * measuredLegReach)`, clamped to
  what the rigid leg can reach. `leadFraction`, `idleLeadFraction`, and
  `maxReachFraction` are per-avatar gait config.
- Moving stance band is `[requiredLeadM, requiredLeadM + stride * plantFraction]`.
  A planted foot never sweeps behind the hip plane. The swing foot travels from
  the previous plant to the next plant, so it is also at or beyond the lead.
- Idle uses a split stance: the lead foot is `+idleLeadM` ahead and the trail
  foot is `-idleLeadM` behind. Both have the same forward magnitude, so both can
  stay on the floor with equal rigid-leg length. The forward-most foot is the
  lead foot.
- Hip height follows the planted foot, so the planted foot stays on the floor.
- Airborne, ragdoll, dead, and far-LOD actors are excluded: they have no ground
  contact or no IK solve.
- A safety clamp pushes the forward-most foot to the lead line if weight blending
  or a degenerate constraint would violate it. A violation is reported, never
  silently accepted.

Good events:

- `anim.gait.lead` (sampled, ≤1 Hz for the diagnostic actor): `actor`, `avatar`,
  `moving`, `phase`, `speed_mps`, `required_m`, `left_lead_m`, `right_lead_m`,
  `forward_most_m`, `left_planted`, `right_planted`, `left_actual_lead_m`,
  `right_actual_lead_m`, `left_contact_m`, `right_contact_m`, `contact_ok`,
  `satisfied`.
- `anim.gait` keeps the phase/stride/root-offset fields and adds
  `required_lead_m`, `left_lead_m`, `right_lead_m`, `lead_satisfied`.

Bad events:

- `anim.gait.lead_violation`: grounded, gait enabled, and
  `forward_most_m < required_m - tolerance` after the safety clamp.
- `anim.gait.lead_unreachable`: the requested lead cannot fit the rigid leg at
  the current reach; the value was clamped.

Accuracy indicators:

- `forward_most_m >= required_m` in every sample for a grounded, enabled actor.
- `left_planted || right_planted` is true while grounded and gait enabled.
- The planted foot's actual world Z is within `footIk.groundOffsetM` plus a
  small tolerance of its ground sample.

## Tick-rate constants (2026-12-03)

Animation data and simulation time are different clocks. Both are 60 today, so
hardcoded `60.0f` conversions happened to work. They must not be conflated:

- `AnimTick::kAuthoredHz` (60) — authored clip/keyframe rate. `durationTicks`,
  phase source ticks, and override `tick_rate` convert to seconds with this.
- `MimitaNet::GAMEPLAY_SIMULATION_HZ` — gameplay simulation rate. `lockTicks`,
  action runtime phase ticks, and cooldown windows convert to seconds with this.
- `AnimTick::kAuthoredTicksPerSimTick` — one conversion for advancing authored
  clip ticks per simulation tick.

The runtime advances the clip by simulation-time seconds and samples authored
ticks by `kAuthoredHz`. Changing the simulation rate therefore keeps a 1.0 s
clip at 1.0 s of real time. Render interpolation remains presentation-only.

No wall-clock clip clock is added. If a loop visually slows, fix the produced
simulation rate or the work that prevents 60 ticks per second; do not compensate
by running animation on a different clock.

## No unintended pose jitter (2026-11-30)

Animation may only visibly step when the authored behavior intends a step (an
intentional snap, a teleport, a respawn, a hit reaction, a phase boundary). At
render rates above the 60 Hz simulation rate, the pose presented between two
fixed ticks must be a blend of those two ticks, never an alternating snap
between the client's interpolated root and the server's per-tick pose.

### Diagnosis contract

Good events:

- `anim.pose.interpolation.sampled` (sampled, ≤1 Hz per actor): `actor`,
  `render_frame`, `render_tick_fraction` (0..1), `last_tick`, `previous_tick`,
  `sample_tick`, `alpha`, `parts_interpolated`.
- `anim.pose.step.check` (sampled): `actor`, `max_step_m`, `budget_m`,
  `frame_ms`, `speed_mps` — the per-frame pose displacement against the actor's
  own movement budget.
- `anim.pose.tick_pair` (edge): `actor`, `root_tick`, `pose_tick`,
  `same_pair` — remote interpolation and limb pose must use the same tick pair.

Bad events:

- `anim.pose.interpolation.disabled`: `renderPoseInterpolation` is on, the live
  render alpha is pinned at 1.0 while the frame rate exceeds the tick rate, or
  `hasPreviousWorldTransform` is false for a moving actor. **Means:** live poses
  are snapping every tick.
- `anim.pose.snap`: a part's per-frame displacement exceeds
  `max(0.05 m, speed * frame_dt * 2.0)` without a declared teleport/respawn/
  action boundary. **Means:** unintended jitter or a stale previous pose.
- `anim.pose.tick_pair_mismatch`: the root is interpolated on one tick pair
  while the limbs are sampled on another. **Means:** foot sliding and visible
  jitter between client and server positions.
- `anim.pose.previous_stale`: `previousWorldTransform` survives a respawn,
  teleport, or avatar swap into the next life (the existing >8 m fallback is a
  symptom guard, not a fix).

Accuracy indicators:

- `alpha` advances monotonically between fixed ticks and wraps 1 → 0 exactly
  once per tick; sampled per actor at ≤1 Hz.
- `sample_tick = floor(render_time * 60)`; the root and every limb use the same
  `(previous_tick, last_tick, alpha)` pair.
- Per-frame pose step ≤ the movement budget except on declared boundaries;
  zero `anim.pose.snap` in a 10-minute idle/walk run.
- Animation events (sounds, hit windows, impact markers) still fire on fixed
  ticks only; interpolation never enables or retimes a hit.

Design rules:

- The live render path must set the presentation alpha from the live fixed-tick
  clock every render frame. Replay already does this; live play must not leave
  the alpha at its default 1.0.
- Interpolation uses the last two fixed poses and a cached scratch pose; it
  never re-simulates, samples a third tick, or changes a fixed-tick result.
- A root/teleport/respawn boundary resets the previous pose before the next
  render frame; the >8 m fallback remains only as a last-resort guard.
- Remote actor root interpolation and limb pose sampling share one tick pair;
  two independent interpolators are not allowed. Within the declared
  presentation stride for distant actors this is satisfied; see the 2026-12-13
  "Distant actor limb presentation may run below 60 Hz" decision.
- Tick-locked NPC playback stays 60 Hz; presentation blends it, and a lower
  tick or render rate must not be hidden by interpolation.

## Arm aim stability (2026-12-02)

Normal-play procedural arms may only visibly step or oscillate when the authored
behavior intends it (spawn, respawn, teleport, ragdoll transition, or an action
boundary). The absolute-arm aim layer that points an arm at the camera target
must follow that target with a bounded damped response at the fixed tick, for
players, NPCs, and remote replicas. It must not alternate between two
orientations while the camera and body are otherwise still.

### Diagnosis contract

Good events:

- `anim.arm.follow.sampled` (sampled, ≤1 Hz per selected actor; the existing
  `anim.pose.aim` record may carry the same fields instead of a second event):
  `actor`, `arm`, `response_s`, `step_deg` (local aim-correction rotation
  applied this fixed tick), `target_error_deg` (remaining angle to the undamped
  correction), `follow_blend`, `camera_pitch_deg`, `camera_yaw_rel_deg`,
  `gait_phase`, `ragdoll`, `dead`.

Bad events:

- `anim.arm.oscillation`: the arm's applied aim correction reverses direction at
  least three times in eight fixed ticks while `camera_still` is true and the
  shoulder target is inside tolerance. **Means:** the follow created a limit
  cycle.
- `anim.arm.snap`: the applied aim-correction step exceeds
  `max(5 deg, camera_step + shoulder_step + 5 deg)` without a declared boundary.
  **Means:** an undamped correction or a stale target.
- `anim.arm.target_stale`: the aim target was built from a previous-tick world
  transform while the actor moved more than the step budget. **Means:** the
  target stage is stale; damping must not hide it.

Accuracy indicators:

- Zero `anim.arm.oscillation` in a 10 s idle run and a 10 s walk run at a render
  rate above 60 Hz, on the local player and at least one NPC or remote actor.
- `step_deg` stays at or below the declared budget except on declared
  boundaries; after the camera stops, `target_error_deg` falls to the tolerance
  within the configured response plus one fixed tick and then stays there.
- `response_s = 0` preserves the pre-2026-12-02 behavior exactly (no damping).
- The visible arm pose remains the fixed-tick pose used by weapon attachment and
  hit capsules; no render-only arm pose is introduced.

Detector constants (2026-12-13): the oscillation detector counts direction
reversals inside an eight fixed-tick window, requires at least three reversals,
and treats the target as in tolerance at `target_error_deg <= 1.0`. A direction
reversal counts only when both successive correction rotation vectors are longer
than `0.05` deg, and only while `camera_still` is true with
`target_error_deg <= 1.0`; leaving either condition resets the reversal window
so normal convergence and camera motion are not reported (2026-12-19). Camera
stillness is a camera-forward step of at most `0.05` deg
per fixed tick. The arm snap budget is `max(5 deg, camera_step_deg + 5 deg)`.
These are detector thresholds, not pose tuning values; they are emitted in the
bad events so a sample can be re-evaluated without recompiling.

### R-ARM-AIM-01 - Weapon ADS arm follow has its own response

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | weapon ADS presentation | `docs/specs/animations/animations.md`; `src/entities/player-animation.cpp::Player::updateProceduralAnimation`; `src/entities/player-avatar-animations.cpp::pollAnimationRuntimeSettings` | - | 2026-12-09 |

When a weapon's ADS pose is requested or still blending out, both absolute-arm
follow corrections use `adsArmAimFollowResponseSeconds`. Outside that ADS
window, arms and the head use `armAimFollowResponseSeconds`; the head always
uses the normal response. The ADS-only value must not alter ordinary unarmed
or non-ADS movement. ADS response is sampled once per fixed simulation tick and
is hot-reloadable from
`config/animations/settings.json`.

Numbers: `armAimFollowResponseSeconds` and
`adsArmAimFollowResponseSeconds` (`config/animations/settings.json`). Both are
seconds, clamped to 0..1. The ADS field defaults to the normal field when it is
absent, preserving existing configurations.

Good events: `anim.settings.loaded` with both response values;
`weapon.ads.pose` with `ads_requested` and `blend`; `anim.pose.aim` with
`ads_requested`, `ads_blend`, `left_arm_follow_response_s`, and
`right_arm_follow_response_s` matching the active state.

Bad events: `anim.pose.aim` with `ads_blend > 0.001` and either arm using the
normal response; or `anim.pose.aim` with `ads_blend <= 0.001` and either arm
using the ADS response.

Falsifier: a pinned trace shows either arm selecting the wrong response for its
ADS state, or ordinary non-ADS arms change when only the ADS value changes.
Separate visual acceptance must still establish that the ADS value actually
reduces the reported jitter without unacceptable aim lag.

Design rules:

- Evaluate the follow once per fixed simulation tick, never per render frame.
- The normal response applies mode-wide to every actor; only weapon ADS arms
  select the ADS response under `R-ARM-AIM-01`. Both values hot-reload from
  `config/animations/settings.json`. Their code default is `0` (legacy
  behavior); the shipped config sets nonzero values.
- For a first-order damped follow,
  `follow_blend = 1 - exp(-dt / response_s)`. The local aim correction rotates
  from its previous applied value toward the current correction by that
  fraction. A declared boundary snaps to the target.
- Reset the previous applied correction on spawn, respawn, teleport, avatar
  swap, and ragdoll enter/exit. A large target jump is a boundary, not a reason
  to keep a slow catch-up.
- Build the target from the current fixed-tick camera and body state. If the
  target uses a previous-tick world transform, fix the target derivation rather
  than increasing damping.

Current state (2026-12-02): generation 957 published. Runtime
`20261202_070215_arm-aim-proof` (launch mode 7, counter_strike v4 + NPC,
generation 957) emitted `anim.pose.aim` with
`arm_aim_follow_response_s = 0.08`, per-arm `step_deg`,
`target_error_deg`, and `follow_blend` while walking and looking up/down.
Left-arm steps stayed mostly below 2 deg and the right arm below 5 deg on that
run; no matched before/after jitter distribution or NPC-specific actor sample
was captured, and human visual acceptance is still needed. Proof
`evidence-61a80ead04f9`; journal
`logs/2026-12-02/20261202_070215_arm-aim-proof/client-01/events.jsonl`.

Migration phases:

1. **2026-12-02:** shared damped follow and arm fields on the existing
   `anim.pose.aim` sample. No new render path and no authority change.
2. Add the bounded `anim.arm.oscillation`, `anim.arm.snap`, and
   `anim.arm.target_stale` detectors and run their acceptance scenario.

## Camera-dominant upper-body pose (2026-12-06)

For normal locomotion and idle, with camera aim data available and no exclusive
action pose selected, orient the head and both arms in world space toward camera
forward. Blend by spherical interpolation from the current procedural pose to
the camera-facing pose at `0.99`; the remaining `0.01` is the procedural pose.
Apply the same rule when no weapon is equipped, so idle arm sway cannot become
the dominant orientation. The torso's animation yaw must not be added again
after the world-space target is solved.

Apply orientation around each existing joint pivot. Preserve the local
translation for both shoulder origins and the neck origin; keep the arm roots
at the shoulders, the legs at the hips, and the head at the neck. This rule
changes orientation only. Keep fixed-tick pose ownership and existing
exclusive action, death, and ragdoll overrides.

Good evidence: `anim.pose.aim` records the camera blend weight and camera-to-
head/arm angular errors for unarmed idle, unarmed walking, and armed walking.
At the end of the blend, the remaining angular error is no more than `0.01`
times the pre-blend pose-to-camera error (plus 0.25 degrees of numeric
tolerance), and each joint pivot's local translation changes by at most
0.001 m due to aiming. Bad evidence: an unarmed arm keeps its full idle swing,
head/arm orientation changes when only torso animation yaw changes, or any
shoulder/neck/hip attachment origin moves because of the aim correction.
Runtime proof must use the exact published build and a visible run.

## Visual and hit-pose parity

The visible limb pose is the damage/hit pose. A separate invisible limb hitbox is
not allowed for ordinary actor damage.

- Hit capsules are derived from the same fixed-tick part transforms used to
  build the render pose and the socket hierarchy: torso, head, one capsule per
  arm, one capsule per leg.
- The server builds the same shapes from authoritative fixed-tick poses; the
  client uses the same function for prediction and hit feedback.
- A hit resolves to the visible part and maps to that limb's health. Do not
  resolve a limb hit against a single root box when the visible limb is elsewhere.
- Crouch shortens the capsule (`crouchHeightScale`, default 0.5) with the bottom
  anchored on the ground, so the crouched body cannot be hit where it no longer
  visually exists.
- Interpolation remains presentation-only: it may smooth the rendered limb, but
  it must not create a hit shape different from the authoritative fixed pose.
- Replacing every actor's movement/world collision with per-limb capsules is
  deferred to the monster/big-avatar collision work. This section owns damage and
  hit detection now.

## Rendering arbitrary parts

To make wings/stingers/tails visible, the loader and renderer generalize from
"six physical parts" to "all declared rig parts":

- The loader builds a render mesh for every rig part (physical and render-only)
  and records `nodeIndex` + local mesh bounds.
- Physical parts keep their current collision/ragdoll behavior. Render-only
  parts are drawn and animated but never simulated.
- The renderer draws physical parts first (existing path), then render-only
  parts, each with its own `worldTransform`.
- The legacy fallback (whole-model mesh) remains for models with no rig.

## Live editing

- Saving an avatar's `avatar.json` animation profile or any file it includes updates that
  avatar's clips in the running game. It never requires rebuilding or
  restarting the executable. This file is presentation data and its watcher is
  independent of the general gameplay-config hot-reload switch.
- The animation owner checks the avatar JSON, the selected animation file, and
  every included file at least once every 100 ms while actors are updating.
  After a successful save, the new set is installed at the next fixed
  simulation-tick boundary; the expected save-to-visible-update delay is at
  most 100 ms plus one 60 Hz tick, not counting a slow disk or editor save.
- Parse and validate a complete candidate before installing it. Install the
  complete set together so no actor can see a mixture of old and new clips.
  If a file is missing, half-written, malformed, or contains no valid clips,
  retain the last valid set and emit one bounded rejection event for that file
  revision. A later valid save is detected and applied without a restart.
- Existing players, NPCs, corpses, and remote replicas using that avatar all
  observe the same updated set. Do not require an avatar swap, respawn, editor
  button, or `anim.reload` after saving.
- An animation edit during a running state or Melee action keeps the actor's
  current state, action, and fixed-tick phase. The new clip data is sampled on
  the next tick at that state's current tick or normalized phase progress. It
  does not restart the action, replay sound markers, change hit windows, or
  alter movement/combat authority. Newly accepted actions use the new set.
- Saving an `avatar.json` rig change is different: re-import rig/model parts at
  the existing lifecycle-safe avatar/model boundary. A clip-only edit must not
  trigger model import or resource rebuilds.
- The Avatar Editor gains an Animation panel: choose a clip, play/pause/scrub,
  edit keyframes, add/remove states, and save to the avatar's `avatar.json`
  `animation_profile` and shared clip library.
- Editing an `avatar.json` `rig` re-imports parts at the lifecycle-safe
  boundary (same path as a model change).
- A terminal command `anim.play <clip>` and `anim.reload` provide the
  deterministic, no-GUI path used by the dev loop and evidence runs.

### Live-edit acceptance

With a game session already running, change one visible channel value in a
clip included by `assets/avatars/captainfalcon/avatar.json` and save it. Confirm the journal
records a higher `anim.set.reloaded` revision and the changed pose appears
within 100 ms plus one fixed tick, with no rebuild, restart, avatar swap, or
manual reload. Repeat while an action is active: its action and phase tick must
continue, and its hit window and sound markers must not move or replay. Then
save malformed JSON: the old pose must remain and one
`anim.set.reload_rejected` record must appear. Save valid JSON again and confirm
the next revision becomes visible. Human visual review confirms that the pose
change is clear and the actor does not stutter.

## Hot reload and lifecycle

1. Poll `animations.json`, its includes, and the animation-file selection in
   `avatar.json` for changes, at least every 100 ms while actors are updating.
2. Parse and validate a complete candidate without modifying the active set.
3. At the next fixed simulation tick, atomically replace the cached set in
   place so actors already holding it see the new clips safely.
4. Preserve the previous set on failure and emit one bounded
   `anim.set.reload_rejected` event per rejected file revision.
5. Emit `anim.set.reloaded` with avatar, included file paths, revision, clip
   count, and activation tick when a changed set becomes active.
6. A clip edit does not wait for spawn, respawn, teleport, map change, model
   change, avatar change, manual reload, or editor interaction. Rig/model edits
   still use their lifecycle-safe import boundary.
7. When a Melee library clip changes, reload the move-set data that reads its
   marker `tick` values. New actions use the edited phase boundaries and the
   matching piecewise pose map together; actions already in progress keep their
   captured timing until they finish.

## Diagnostics

All records use `StructuredLogger` and the canonical `events.jsonl`; no
animation-specific file.

- `anim.set.loaded` / `anim.set.reloaded`: avatar, source and included paths,
  revision, clip count, activation tick, state map, result.
- `anim.set.reload_rejected`: avatar, rejected source path, reason, and whether
  the previous valid set was retained; emit once for each changed bad revision.
- `anim.state.changed`: actor id/kind, from-state, to-state, clip, tick,
  trigger.
- `anim.clip.missing`: requested state/clip, fallback used.
- `anim.part.sample`: bounded (≤1/s) per-part tick, clip, channel, world
  transform for troubleshooting.
- `anim.rig.parts`: declared parts, roles, physical flag, resolved node index,
  whether the node was found.
- `anim.npc.ticklocked`: bound NPC tick-locked profile, actor, clip, clip tick,
  movement speed, and playback scale. Emit at most four times per second.

Diagnostics are off by default and enabled through the existing categorized
logging configuration.

## Replication

- Clients re-evaluate the same clips for NPCs and remote players from
  replicated transform + state flags, so no per-part wire format is required.
- Remote *players* may still layer the existing reconstructed wire limb pose on
  top; when present it wins for the six physical parts.
- Luau-owned primitive-part rigs use the `R-ENTITY-POSE-08` mode-5 wire path:
  up to 16 authored parts in shared rig order, local translation/rotation/scale
  channels, chunked only above six parts. Claim and `rig_info` on a
  dedicated-server player use the authored primitive layout (same node order
  and hash as the built `Player` skeleton), not the virtual canonical order, so
  every replicated slot maps to the same named part on server and clients.
- Animation is deterministic given (clip, tick, speed, state flags), so client
  and server agree without extra packets.
- Replay actors with an avatar animation set use the same shared state machine as
  live actors. Legacy recordings without a set retain their recorded body-part
  poses.
- If an avatar's animation set is unavailable on a client, it falls back to the
  global profile; the model still loads.

## Movement and animation coupling

- Movement capability (`rig.movement`) reports the locomotion mode and moving
  state to the animation state machine.
- `gravity_scale` and `hover` are applied by the movement/physics owner; the
  first slice implements them as a simple per-actor flag rather than full flight
  steering.
- Crawling uses the same pipeline with a `crawl` locomotion clip and a low
  profile; flying uses `fly` and weightlessness.
- The same mechanism serves the player and NPCs; capabilities come from the
  avatar rig and movement presets, not from actor type.

## Failure and backward compatibility

- No `rig` and no `animations.json`: behave exactly as today (global profile,
  six parts). This is the compatibility guarantee for every existing avatar.
- Invalid clip/keyframe: skip the bad clip or keyframe, keep the last valid
  pose, emit `anim.clip.missing`/validation.
- Unknown part in a clip: ignored with a bounded warning.
- Unknown node in the rig: the part is dropped from render with a warning; the
  rest of the avatar still loads.
- Non-finite or extreme channel values: rejected per keyframe.

## Tests

Pure/model (no game required):

- rig parse: canonical defaults, custom parts, suffix-tolerant node names,
  `physical` defaults;
- clip parse: translation, both version-2 rotation encodings, legacy version-1
  rotation, scale, per-keyframe interp, loop/duration;
- interpolation: linear/smooth/ease curves at known ticks, Euler/quaternion
  equivalence, shortest-arc SLERP, normalization, and invalid-value rejection;
- include/merge precedence and override order;
- state machine: transitions, one-shot completion, interruption at tick,
  missing-clip fallback.

Runtime (dev loop, `docs/specs/debug-logging/AI-fix-live.md`):

1. publish a fresh executable through `python devscripts/dev-loop.py`;
2. `avatar.load <flyer>`; confirm `anim.set.loaded` and `anim.rig.parts`;
3. observe `fly` state, wing motion, hover altitude, and `anim.state.changed`;
4. trigger attack and damage; confirm one-shot `attack`/`hurt` then return;
5. load an NPC with the same avatar and confirm identical clip playback;
6. load the default avatar and confirm unchanged behavior.
7. enable `npcTickLocked` on an NPC avatar profile and compare clip tick over
   the same simulation window at low and high movement speed; each simulation
   tick must advance one authored tick for NPCs while the player and an unset
   NPC profile keep existing playback.

## Acceptance

Human acceptance (not provable by build):

- a flying monster imports, its wings are selected via `avatar.json.rig`, and
  `idle`/`fly`/`attack`/`hurt` clips play and are editable live;
- a crawling monster and a huge monster reuse the same format;
- the default humanoid is visually unchanged.

## Implementation slices

1. **Format + registry:** version-2 explicit Euler/quaternion encodings,
   version-1 compatibility, normalized quaternion runtime channels, `rig` in
   `avatar.json`, `AvatarAnimationRegistry` with shared-library includes and
   global fallback, generalized interpolation. *(in progress)*
2. **Arbitrary-part rendering:** build and draw render-only rig parts.
3. **State machine + gravity/hover:** states/triggers and the simple movement
   capability flag.
4. **Editor + live edit:** animation panel, `anim.play`/`anim.reload`.
5. **Flying monster end-to-end**, then crawling and huge creatures.
6. **Replication/NPC parity and acceptance evidence.**

## Related documents

- `docs/specs/avatar/avatar-editor.md` (rigid-part transform/pivot contract)
- `docs/architecture/player-npc-systems/npc-movement.md` (actor capabilities)
- `docs/architecture/collision/actor-vs-actor-collisions.md` (NPC pose order)
- `docs/specs/movement/movement.md`
- `docs/specs/debug-logging/debug-logging.md`,
  `docs/specs/debug-logging/AI-fix-live.md`
- `docs/workflows/runtime-scenario-validation.md`
- `docs/architecture/json-configuration/json-configuration.md`
- `config/animations/readmewhat.md` (original intent)
- `docs/specs/animations/blender-animation-authoring.md` (Blender action export
  proposal and unresolved exporter/rig decisions; rotation encoding is defined
  in this file)

## Action phase pose contract (2026-11-29)

This section is the single contract for authored action timelines used by
weapons, NPC melee, and monster attacks. It extends the clip marker contract
above; it does not replace it. The in-game editor authors it, the runtime
samples it, and weapons/attacks consume it.

### Data shape

An action may be defined by a clip (markers + keyframes) or by procedural phase
data when no clip is authored. Both resolve to the same evaluated pose per
fixed tick.

```json
"action": {
  "id": "claw_swing",
  "total_ticks": 34,
  "phases": { "windup": 6, "active": 8, "recovery": 12, "return": 8 },
  "pose": {
    "mode": "sparse",
    "tracks": {
      "head":     [{ "tick": 0, "rot": [0, 0, 0], "pos": [0, 0, 0] }],
      "rightArm": [{ "tick": 0, "rot": [55, 5, 40] },
                   { "tick": 6, "rot": [100, 25, 75] },
                   { "tick": 14, "rot": [15, -20, -30] },
                   { "tick": 26, "rot": [55, 5, 40] }],
      "torso":    [{ "tick": 0, "rot": [0, 0, 0] }]
    }
  },
  "attachment": {
    "windup":   { "offset": [0, 0, 0], "rotation": [0, 0, 0] },
    "active":   { "offset": [0, 0, 0], "rotation": [0, 0, 0] },
    "recovery": { "offset": [0, 0, 0], "rotation": [0, 0, 0] },
    "return":   { "offset": [0, 0, 0], "rotation": [0, 0, 0] }
  },
  "return_to": "idle"
}
```

Rules:

- **Phases** are half-open fixed-tick intervals. `windup` starts at tick 0;
  `active` is the first damage-eligible tick; `recovery` is the first
  non-damaging recovery tick; `return` is a presentation-only segment that
  blends to `return_to` (a base/idle pose or clip) and is never damage-eligible.
  A phase may not be empty. `total_ticks` equals the sum.
- **Per-tick pose**: `pose.mode = "dense"` stores one key per simulated tick;
  `"sparse"` interpolates between keys. Any rig part (head, torso, arms, legs,
  and authored extra parts) may carry a track. A clip with markers takes
  precedence over procedural phase data when both exist; the editor must show
  which source is active.
- **Attachment**: one transform per phase for the hand/weapon socket. It is
  applied in addition to the part pose, so the visible weapon, collision shape,
  and hit volume stay aligned.
- **Return to idle**: `return` is authored explicitly; when it is absent the
  runtime uses the existing `tickBasedReturnToIdle` clip rule. Both must produce
  the same observable behavior: pose settles to the idle/base pose, never snaps.
- **Authority**: only ticks inside `active` may damage. Damage, eligibility, and
  hit results remain server-owned and use the shared combat owner. Presentation,
  preview, and editor sampling may never enable a damage tick.
- **Validation**: empty or overlapping phases, `return` before `recovery`, a key
  outside `total_ticks`, an unknown part, or a missing attachment phase is a
  validation error (`action.phase.invalid` / `action.attachment.missing`) that
  keeps the last valid action.
- **Storage**: weapon actions live in the weapon config
  (`components.melee.actions.<id>`); monster attacks live in the monster attack
  definition beside the avatar and reference the same shape; NPC claw swings use
  the weapon action path. Clips remain in the animation library/overrides.
- **Marker retiming source**: retimed markers are only authoritative when the
  consumer reads an override-aware timeline source. Until that source exists,
  the editor must show the base marker timing and must not present a retimed
  marker as live gameplay. This is a named gap for the melee clip-timeline index
  (`src/combat/weapon-melee-config.cpp`), not an editor permission.

### Evaluation and ownership

- One evaluator samples the action at a fixed tick and returns per-part local
  transforms plus the attachment transform. Client rendering, server pose, hit
  volumes, and editor preview call the same evaluator.
- No per-tick allocation; missing data keeps the last valid pose and logs once.
- Events: good `action.phase.resolved` (action, tick, phase), `action.pose.sampled`
  (sampled per second, not per tick), `action.attachment.resolved` (phase);
  bad `action.phase.invalid`, `action.pose.missing`, `action.attachment.missing`,
  `action.damage_outside_active` (must never fire).

### Acceptance

1. Author a windup/active/recovery/return action with per-tick right-arm keys and
   per-phase attachment; preview and live play show the same poses and the same
   active window.
2. Step to a tick in each phase and confirm the phase label, the pose, and the
   attachment come from that phase; return settles to idle with no snap.
3. Damage occurs only on active ticks; the same action never damages during
   windup, recovery, or return.
4. A clip-based action and a procedural action with the same timings produce the
   same phase boundaries and active window.
5. Human check of the motion, the active window, and the return-to-idle.

### History: pose jitter report (2026-11-30)

User report (verbatim): "client anim pos and server anim pos jittering between
them like every tick making jittering and not smooth to look at".

Investigation so far (code facts, runtime not yet pinned to a specific stage):

- The live fixed-tick loop does set the presentation alpha from the live clock
  (`setAnimationRenderAlpha(simClock.alpha())` in
  `src/engine/engine-tick-replay.cpp`), so pose interpolation is nominally
  active. The earlier suspicion that alpha is stuck at `1.0` in live play is
  **disproven**; samples show fractional alpha values.
- `playerRenderPartTransform` rejects interpolation when the previous-to-current
  part step exceeds 8 m and returns the raw current pose. Runtime samples show
  such large steps (`actor.pose.interpolation` with 8 m and 253 m), which are
  boundary/stale-previous poses and produce a visible one-frame snap.
- Remote actor root motion is interpolated in
  `src/network/multiplayer-interpolation.cpp` with a delayed, monotonic render
  tick and snap-gap handling; the limb pose is sampled from the fixed tick. The
  two can disagree even though each is smooth on its own.

Candidate stages to isolate, in order: (1) stale previous pose across
respawn/teleport/avatar swap; (2) root interpolation tick vs pose tick mismatch
for remote actors; (3) local prediction reconciliation; (4) per-part pose
sampling/alpha bookkeeping across catch-up ticks. The spec events above exist to
name whichever stage is responsible on the next pinned run. Regression record:
`docs/regressions/animations/pose-jitter-REG-2026-11-30.md`.

## Decision log

### 2026-12-05 — Prioritize weapon aim and hold stable idle foot plants

Context: user report recorded in `issue-7c963343e9bf` and
`ctx-cee546a7d93a`:

> can u make it so  the animations like when walking the arms dont flaail around and when u sittin gsitll th elegs dont constant try to find ground just stick to ur best good enouhg spot
>
> and when holding a weapon + walking around like the arms and head have more  override oevr the animation IK stuff  bc the rockeet launcher has to aim
> all the wepoans have to aim way higher  up in the phsical gun aim modes to acutal hit the target, like if u just aim at center of screen normal then the gun aim point is like at the ground

Decision: During ordinary firearm locomotion, weapon aim owns the final arm
orientation and the head follows the same look target. Locomotion may contribute
small secondary motion, but cannot swing the muzzle away from the target. Keep
explicit authored action, reload, death, ragdoll, and other exclusive poses in
control when selected. While stationary, reuse the best reachable idle foot
ground target; reacquire only when the root moves materially, ground validity
changes, a teleport/respawn occurs, or the target becomes blocked/unreachable.
In physical aim mode, align the final visible barrel and physical shot direction
to the camera's center-screen target using the existing per-weapon transforms;
do not add a universal elevation offset or change the authoritative collision
path.

Good evidence: stable final arm/head direction while walking; a stable idle
plant identity and target across stationary ticks on stable ground; and a
bounded comparison of camera target, final barrel direction, and physical shot
direction. A centered target must be hit by the authoritative path for each
tested weapon/mode. Report plant changes per stationary sample and angular
errors before/after. Bad evidence is repeated idle plant replacement with no
root/surface change, an arm/muzzle that follows the walk swing instead of aim,
or a centered target missed because the physical barrel points at the ground.
Human visual review remains required; one weapon does not prove all weapons.

Rationale: The user reports arm flail during walking, repeated foot-ground
search while stationary, and all physical-mode weapons needing excessive upward
manual aim to hit centered targets. Existing contracts already require aim
during normal movement and foot lock/release; this decision makes firearm aim
priority and idle target persistence explicit while preserving exclusive action
poses and fixed-tick ownership.

### 2026-12-02 — Normal-play arm follow is damped mode-wide for every actor

Decision: Add a shared, hot-reloadable damped follow
(`armAimFollowResponseSeconds`) to the normal-play absolute-arm aim layer for
players, NPCs, and remote replicas; `0` preserves the pre-2026-12-02 behavior.

Rationale: The user reports both procedural arms jitter in normal play and
requires the fix to cover NPCs with one shared value. Code inspection shows the
absolute-arm correction is applied after the pose spring with no temporal
damping, and its target uses a previous-tick world transform.

Evidence/context: `issue-1510df0047db`; user contexts `ctx-8e102b479723` and
`ctx-45813052b070`; `src/entities/player-animation.cpp` absolute-arm block;
`src/entities/player-avatar-animations.*` settings owner.

Agreed by: user (2026-12-02), arm-aim-stability.

### 2026-12-03 — Guarantee a grounded lead foot; keep animation tick-locked

Decision: Add a lead-foot guarantee to the distance-phased gait for grounded
idle, walk, run, and crouch-walk on humans and NPCs inside the foot-IK LOD. Use
a split idle stance and a forward-shifted moving stance band. Keep attack,
hurt, and other action poses on authoritative simulation ticks. Do not add a
wall-clock animation clock; a slow loop is a performance defect to fix at its
source. Name the authored-animation and simulation-rate constants instead of
hardcoding 60 Hz in animation/action timing.

Rationale: The current gait targets both feet under the hip at idle and lets a
planted foot sweep back to the hip plane while moving, so no foot is clearly in
front for part of the cycle and actors can read as floating. The user explicitly
rejected making animation run on a different clock from the server and chose to
fix the slow server instead. The live NPC run showed animation is only ~1.55 ms
of a 515.9 ms NPC-second; collision and physics dominate.

Evidence/context: `issue-c752fd0da291`; user contexts `ctx-486257f1c16b` and
`ctx-888e96f872bd`; run `20261203_172446` (`server.tick.rate` 12.2-28.9 Hz,
`npc.phase-window` animation 1.55 ms vs collision 159.8 ms and physics 192.2 ms).

### 2026-12-06 — Camera owns 99% of head and arm orientation

Decision: During normal idle and locomotion, blend the head and arm world
orientation 99% toward camera forward and leave 1% to procedural pose. Use the
same weight while unarmed. Solve against world-space camera forward so torso
animation orientation does not rotate the final look direction again. Preserve
local joint translations at both shoulders and the neck; hip attachment points
remain unchanged because the gait is outside this orientation-only change.

Rationale: The user reports unarmed arm jitter and asks for head and arms to
face camera forward with a 99/1 camera/procedural split while keeping the
existing shoulder, hip, and neck attachments. Source inspection found the
existing idle arms and head receive sinusoidal rotation in `player-animation.cpp`
and the normal arm/head camera weights default to 0.9; the relative-yaw layer is
applied after the torso-space pose. The resulting weighted relative rotation
does not meet the requested 99/1 world-space rule. Runtime jitter remains to be
confirmed in a pinned visible run.

Evidence/context: `ctx-035a8e128591`, linked to `issue-7c963343e9bf`;
`src/entities/player-animation.cpp` idle sway and AimBody layers.

Falsifiable check: in unarmed idle and walk and armed walk, compare camera-to-
head/arm angular error before/after the aim layer and log the three joint local
translations. Pass only when residual direction error is at most 1% of the
pre-blend error plus 0.25 degrees, each pivot translation shifts at most
0.001 m from aiming, and a visible runtime sample shows no unarmed oscillation
beyond the 1% procedural contribution.

### 2026-12-09 — Reversible aim-down jitter trial

Decision: Raise the shipped `armAimFollowResponseSeconds` from `0.08` to
`0.16` for a live trial of the user's Bloodtest RMB aim-down jitter report.
This is a reversible tuning experiment using the existing hot-reloadable JSON
setting; it is not a confirmed root-cause fix. It applies to the shared
normal-play arm follow in all modes because the setting currently has one
mode-wide owner.

Rationale: A longer response reduces each fixed-tick correction when the camera
target moves slightly, which may make the reported held-aim jitter easier to
hold still. The source also has a direct-snap path for aim changes over 60
degrees, so damping alone may not fix the actual cause. The live Bloodtest
attempt on 2026-12-09 failed before client acceptance, and no arm behavior was
observed.

Falsifiable check: In a pinned Bloodtest run, hold RMB and aim down through the
reported unstable range. Compare the arm step and target error at `0.08` and
`0.16`. Keep `0.16` only if the arm visibly holds steadier without unacceptable
aim lag; otherwise revert the JSON value and instrument/fix the first unstable
stage. Runtime proof and human visual acceptance are pending.

Evidence/context: `issue-1510df0047db`; run attempt
`20261209_013203` did not reach gameplay because the client timed out before
server acceptance. The setting load event in that run reported `0.08`.

### 2026-12-09 — Keep the jitter response scoped to weapon ADS

Decision: Preserve `armAimFollowResponseSeconds: 0.08` for normal movement and
add the independent `adsArmAimFollowResponseSeconds: 0.16` control, selected
only while weapon ADS is requested or the ADS pose is blending out.

This supersedes the earlier broad `Reversible aim-down jitter trial`: the
user clarified that normal arm movement is stable, so the 0.16 trial now applies
only to weapon ADS arms. The earlier entry remains as the history of the first
attempt and its unobserved runtime result.

Rationale: The user clarified that normal movement is steady and jitter occurs
only while aiming in with a weapon. A shared response would change normal arms
without addressing the reported scope. The existing `adsWanted` state and
`adsPose.blend` value are the ADS behavior owners, so the follow can use that
state directly.

Options considered: keep one shared response (rejected because it changes
normal movement the user says is already stable); use only `adsWanted` (rejected
because the response would switch off while the visible ADS pose is still
blending out); use `adsWanted || adsPose.blend > 0.001` (chosen to cover the
active and exit blend).

Falsifiable check: `anim.pose.aim` reports normal `0.08` response with
`ads_blend <= 0.001` and ADS `0.16` response while requested or blending out;
changing the ADS JSON field must not change normal arms. In a visible Bloodtest
run, hold RMB and aim down across the reported unstable angle and confirm the
arm is steadier without unacceptable lag. Runtime check and visual acceptance
are pending because the preceding launch did not reach gameplay.

Evidence/context: exact user correction in `issue-1510df0047db`; rule
`R-ARM-AIM-01`.

### 2026-12-13 — Detectors report stale/interpolated poses instead of hiding them

The smoothness diagnosis contract gained required good events and bad detectors
on 2026-11-30 and 2026-12-02, but at HEAD only `anim.pose.aim` existed, limited
to one diagnostic actor at 1 Hz with dead actors excluded. Measurement is now
implemented in the existing owners before any pose or aim tuning:
`anim.pose.step.check`, `anim.pose.snap`, `anim.pose.tick_pair`,
`anim.pose.tick_pair_mismatch`, `anim.pose.interpolation.sampled`,
`anim.pose.interpolation.disabled`, `anim.pose.previous_stale`,
`anim.arm.oscillation`, `anim.arm.snap`, and `anim.arm.target_stale`.

The pose-step owner is `Player::updateModelWorldTransforms` because it is the one
function every actor class runs before presentation; the tick-pair owner is the
fixed-tick caller that knows whether the pose advanced (`physicsMainUpdate`) and
the remote replica update that knows the interpolated root tick. The arm
detectors read the existing `ArmAimFollowState`; the head/arm aim solve is
unchanged. Detector thresholds are recorded in the diagnosis contract above and
emitted in each bad event.

Bounded sampling: step/interpolation samples are per actor at 1 Hz, bad events
are edge-triggered with a 1 Hz per-actor cap, and the arm detectors select the
configured diagnostic actor plus at most four recently active actors.

Falsifiable check: a pinned run shows each event for the local player, a local
NPC, and a remote actor; a deliberately strided or budget-skipped pose makes
`anim.pose.tick_pair_mismatch` fire; removing the emitters makes the matching
regression assertion fail as NOT TESTED rather than pass.

Evidence/context: `issue-7c963343e9bf`; owner map in
`docs/investigations/2026-12-13-animation-pose-event-owner-map.md`.

### 2026-12-13 — Distant actor limb presentation may run below 60 Hz

Decision (user): mid- and far-range replicated actors may present limb poses below
60 Hz. The performance stride in
`src/network/multiplayer-interpolation.cpp` (`animationStrideTicks` 1/2/4 by camera
distance) and the NPC presentation budget are legitimate for those actors, and a
root/limb tick-pair lag inside the declared stride is not a defect. The 60 Hz
tick-lock requirement applies to the local predicted player and to actors inside
the near presentation band.

Consequence for evidence: `anim.pose.tick_pair_mismatch` must stay zero when the
lag is within `declared_stride_ticks`; a beyond-stride lag, or any lag on a
near-band actor, remains a defect. A smoke test must not report the documented
stride as jitter.

Rationale: the user accepted the existing distance-based work-avoidance instead of
raising the animation budget for distant actors. Near-field smoothness is the
requirement; distant limb cadence is a presentation cost decision.

Falsifiable check: on a pinned candidate, `anim.pose.tick_pair_mismatch` is zero
while `anim.pose.tick_pair` still reports `declared_stride_ticks` 2 or 4 for
distant actors, and the near-band/local rows show no over-budget step.

Evidence/context: user decision in this session; `issue-7c963343e9bf`; culling
cadence table in `docs/specs/performance/culling-and-work-avoidance.md`.

## Authored NPC idle animation evidence (2026-12-19)

Rule `R-NPC-IDLE-ANIM-01` (see `docs/specs/entity-editor/entity-editor.md`):
the existing animation override registry and pose pipeline remain the single
animation owner. An authored override is saved per avatar/clip through
`anim_editor` commands; runtime NPCs consume it through the existing avatar
animation set and tick-locked NPC playback. `anim.override.applied` is emitted
at most 4 Hz per process with actor, avatar, clip, sampled tick and track
count; it is diagnostic evidence, not a new animation state owner.



### 2026-12-19 — Ordinary NPC updates advance pose; still-camera arm deadband

Context: `issue-1c71e7c4bbfa`, Set 36 run `20261219_202000` (game generation
1401). Server emitted 104 `anim.pose.tick_pair_mismatch` events for local NPCs
whose update ran while the stride/budget skipped animation, and 13 server + 6
client `anim.arm.oscillation` events where the applied arm correction reversed
by sub-degree amounts inside the 1° tolerance with the camera still.

Decision: every executed NPC update advances its procedural pose
(`animateNpc = true` in `src/npc/npc.cpp`); presentation LOD still
controls how often the actor is updated. Measured animation cost was ~0.7 ms/s
total across nine NPCs, so skipping pose during an executed update was not a
meaningful saving. For absolute arm corrections, when the camera is still and
both the previous and candidate correction remain inside the 1° oscillation
tolerance, hold the previous correction (deadband) instead of chasing
sub-degree clip-gait jitter; camera motion, target jumps, and errors above 1°
bypass the deadband. Remote replication stride remains governed by the
2026-12-13 decision.

Falsifiable check: a pinned Set 36 run has zero `anim.pose.tick_pair_mismatch`
and zero `anim.arm.oscillation`, while camera-moving aim still follows the
target and `anim.arm.snap` remains bounded. Result: gen1406 run
`20261219_210354` recorded zero of both events (pose mismatch 104→0, arm
oscillation 18→0) while `anim.pose.snap` remained bounded/diagnostic (264
server + 386 client samples).

### 2026-12-19 - Luau owns authored animation behavior

Decision: `R-ANIM-LUA-01`. Context `ctx-91038af753f8`. The creator wants
animation behavior and its composition editable in Luau. C++ supplies the
reusable mechanisms. JSON can hold optional declarative settings and imported
asset metadata. A creator must be able to change animation decisions and poses
in a script without rebuilding C++ or editing a JSON behavior table.

#### R-ANIM-LUA-01 - Scripted animation composition

- Luau owns authored state selection, transitions, clip selection, part masks,
  layer weights, procedural pose requests, and timing policy. The same script
  may compose reusable clips and keyframes defined in Luau.
- C++ owns rig validation, quaternion math, interpolation, pose sampling,
  rendering, safe execution budgets and the final pose application. Expose
  reviewed primitives through the existing capability registry and host.
  Keep one final pose owner in Player::updateProceduralAnimation or its
  successor. Do not create a second competing pose writer.
- Locomotion can own legs while a script owns arms. A full arm layer replaces
  locomotion arm motion in the chosen coordinate space. The shoulder remains
  attached to its socket. Torso motion cannot silently reintroduce arm sway
  into a layer that explicitly excludes it. Define layer order and coordinate
  space explicitly. Blend transitions from the last evaluated pose.
- Client presentation scripts may choose visual poses from read-only actor
  state. Shared gameplay state remains server authoritative. Visual scripts
  cannot change physics, collision or shared state by writing a pose. Any
  gameplay-relevant pose requires an explicitly validated authoritative path.
- Scripts are versioned project content. Validate before activation and switch
  at a safe boundary. Keep the last valid revision on error, identify the
  source and line, and isolate budget overruns. All clients must resolve the
  same pinned revision for shared presentation. The engine must retain a
  documented fallback for actors without a script during migration.
- JSON remains valid for asset references, import metadata, defaults and simple
  settings. Do not require JSON state machines or C++ branches to express
  creator-authored behavior. Existing profiles remain readable until migrated.

#### Observable proof

Proposed event contract for implementation

| Event | Required evidence |
|---|---|
| `anim.script.activated` | actor, script id, source hash, tick, previous hash |
| `anim.script.pose_applied` | actor, script hash, selected layers, part mask, weights, coordinate space, tick |
| `anim.script.rejected` | script id, source hash, phase, line when available, reason, retained hash |
| `anim.script.budget_exceeded` | actor, script hash, tick, budget and fallback |

A walking actor with an independent arm layer must retain leg locomotion.
At layer weight 1, changing only the walk phase must leave the arm's specified
orientation unchanged in the declared reference space, within 1 degree.
At weight 0, the base pose must be recovered. A valid script edit must change
the visible pose without a native rebuild. An invalid edit must retain the
previous valid revision. Capture the exact run, script hashes, tick samples,
and visible result. A successful build alone cannot prove this rule.

#### Example of creator intent

The following is illustrative Luau policy, not an existing engine API. The
native binding must implement and validate the returned layer description.

```lua
local function compose(state)
    local layers = {
        { clip = state.moving and "walk" or "idle", weight = 1 },
    }
    if state.independentArms then
        table.insert(layers, {
            clip = "arms_rest_forward",
            parts = { "leftArm", "rightArm" },
            space = "actor",
            weight = 1,
            blendSeconds = 0.15,
        })
    end
    return layers
end

return { compose = compose }
```

Implementation evidence and migration work belong in the linked issue.
The current C++ and JSON paths remain active until the script path is proven.

Migration and runtime proof are tracked in issue-aba1be512746.

### 2026-12-22 — R-ANIM-LUA-02 procedural pose, planted feet and look ragdoll

Status: implementation contract for issue-00cc93774728 (spec written before
engine behavior changes). This extends R-ANIM-LUA-01 and R-LUA-MOTION-05.

#### Luau schema (animation.procedural)

motion.set_policy animation may carry a validated procedural object. When
it is active for an actor, the procedural owner is the only pose source in
Player::updateProceduralAnimation; legacy clips, idle sway, gait, weapon
poses, ADS gestures and AimBody look offsets do not leak into the pose.

- nabled (bool, default false).
- 
eutral: optional per-part table keyed head, 	orso, leftArm,
  
ightArm, leftLeg, 
ightLeg. Each part accepts 
otation (Euler XYZ
  degrees, finite, each axis -180..180), 	ranslation (metres, each axis
  -1..1), and scale (each axis 0.25..2.5). Omitted parts default to zero
  rotation, zero translation, unit scale. Neutral is the pose held while no
  authored look offset applies; movement does not select a clip.
- look: optional table with nabled (default true) and per-part rules for
  	orso, head, leftArm, 
ightArm. Each rule accepts pitch_weight and
  yaw_weight (-2..2), pitch_limit_deg and yaw_limit_deg (0..120), and
  smoothing_seconds (0..2). Look input is the actor's look elevation
  (look_pitch_deg, positive up) and look yaw relative to body facing
  (look_yaw_deg). The offset is clamped to the limits, exponentially smoothed
  at the fixed 60 Hz tick with the part's smoothing seconds, then composed in
  the part's local frame: pitch about the lateral axis (local Z, positive up
  bends the torso backward about the hips; negative bends forward), yaw about
  the local up axis (local Y). Torso, head and arms follow the camera/aim look
  direction; legs remain neutral except foot IK.
- oot_ik: optional table with nabled (default false), step_distance_m
  (0.1..1.5), lift_height_m (0..0.6), step_seconds (0.05..1.0),
  max_reach_m (0.2..1.5), ground_offset_m (-0.2..0.2),
  max_step_height_m (0.05..0.8), 
esponse_seconds (0..0.5), and
  max_hip_angle_deg (5..80). C++ raycasts the world below the desired foot
  position, checks the ground normal and step height, clamps to the rigid-leg
  reach, and keeps each foot planted at its world anchor while the anchor is
  within step_distance_m and reachable. When either limit is exceeded, one
  foot steps at a time: its target moves with smoothstep interpolation over
  step_seconds and vertical lift sin(pi*t) * lift_height_m; on completion
  it becomes the new plant. If no safe reachable ground exists the old plant
  is retained and the reach/residual diagnostic reports the limit.
- 
agdoll: optional table with nabled (bool, default false) and mode
  (hybrid, default). When enabled, the existing RagdollModeSystem active
  ragdoll body runs for players and NPCs in hybrid mode: the procedural pose
  is the limb target, look direction drives torso/head torque, joints/world
  collision apply, and the movement root stays authoritative. Clearing or
  disabling the policy returns to legacy animation without changing the saved
  camera/settings.

#### Authority and ownership

- Luau owns neutral pose values, look weights/limits/smoothing, foot step
  parameters and ragdoll enable/mode. C++ owns validation, raycasts, rigid-leg
  IK math, spring/damping, quaternion math, world collision and the single
  final pose application in Player::updateProceduralAnimation. The existing
  RagdollModeSystem remains the only ragdoll physics owner.
- Policy validation and replication use the existing MotionPolicy revision
  and PACKET_LUAU_SNAPSHOT kind 4. Invalid procedural fields reject the whole
  save with motion.policy.rejected / nim.script.rejected and retain the
  last valid revision. Live reload swaps the validated revision at the next
  safe tick without a C++ rebuild.
- Other modes have no active policy and keep legacy animation unchanged.

#### Good and bad events

- Good: nim.procedural.pose (bounded per actor: actor, actor_kind, avatar,
  revision, script_hash, tick, look input, per-part applied pitch/yaw,
  torso/head world forward Z, finite, planted/stepping/slip/lift/reach/step
  count, ragdoll enabled) and nim.procedural.ragdoll (bounded per actor:
  mode, torso/head target error degrees, max angular speed, tether error,
  finite). motion.policy.activated includes procedural enable/look/foot/ragdoll
  fields and nim.script.activated includes procedural counts.
- Bad: nim.procedural.invalid for non-finite pose output or invalid runtime
  state; nim.procedural.foot_violation when a planted foot's slip or a
  step's clearance/reach violates the configured budget. nim.script.rejected
  reports invalid policy edits with retained hash.

#### Acceptance and measurement

- A moving player and NPC holding neutral shows no legacy locomotion leakage;
  a live edit changes neutral/look/foot/ragdoll parameters and the running
  pose without rebuilding.
- Look up produces positive torso pitch and torso-forward-up (backward lean
  about hips); look down produces negative pitch and forward lean; head/arms
  follow smoothly within the configured limits and smoothing.
- Planted feet stay within the configured slip tolerance at rest and between
  steps; each step clears the ground by at least 0.02 m and lands at a safe
  reachable point; step_count advances only after reach/step threshold.
- Ragdoll body stays finite, bounded in angular speed and target error, and
  recovers toward the look target without drift; player and NPC are sampled
  separately.
- Invalid procedural edits retain the last valid revision/hash; default-mode
  run records zero procedural/policy events. Human visual review remains
  separate from technical proof.

### 2026-12-22 — Scripted foot IK units and pose-local correction

Decision: scripted `foot_ik` metre fields are converted at the solver
boundary using 2 world units per metre (matching the 3.6-unit = 1.8 m avatar
capsule and the 2 units/meter movement scale). `max_reach_m` is the maximum
horizontal anchor-to-hip reach in metres and is clamped to 0.80 of the
measured rigid leg reach. The rigid-leg correction is solved as a total
pose-local rotation composed incrementally from the current foot direction to
the target direction, using the parent rest linear transform so non-uniform
avatar rest scales do not distort the applied rotation. Samples from the
previous tick's world transforms are moved into the current root frame
(position, yaw and render-root offset delta) before solving. Slip, lift,
residual and clearance diagnostics are reported in metres.

Evidence: run 20261222_023031 on generation 1473 showed script thresholds
treated as world units triggering perpetual stepping at rest, world-space
quaternion conjugation with scaled rest matrices leaving the leg stuck at the
70 degree clamp with 1.70 -> 1.615 foot-hip length change, and stale-root
sampling adding root displacement to planted slip. Context
`issue-00cc93774728`.

Alternatives rejected because: scaling avatars or movement to 1 unit/m would
change unrelated gameplay and collision behaviour; world-space quaternion
conjugation cannot represent an arbitrary rotation through non-uniform rig
scale; converting diagnostics only would leave the controller thresholds and
reach clamps wrong.

Falsifiable check: on the pinned generation, a stationary player and NPC hold
zero planted slip without advancing `step_count`, moving actors step only
when the horizontal threshold is exceeded, steps clear the ground by at least
0.02 m, and `anim.procedural.foot_violation` count is zero.

Follow-up decision (same day): the solver refreshes part world transforms from
the current movement root once at entry (`Player::updateModelWorldTransforms`)
instead of applying a root delta, because some callers already refreshed after
movement and a delta double-shifted samples. Dynamic root height considers
only planted legs (balanced between two planted feet), and a stepping rigid
leg is aimed at the target height on its leg sphere; the swing landing target
is refreshed each tick relative to the current hip and capped to the configured
horizontal reach so the body cannot outrun the landing point. The scripted
solver does not call `AnimGait::observeGrounding`; it captures the prior root
offset before sampling and logs `root_offset_before` / `root_offset_desired`
so offset math is self-contained. Evidence: run 20261222_033410 on generation
1475 showed `observeGrounding` mutating the offset during reset while samples
used the old offset, and fixed swing targets drifting beyond reach while the
actor moved (root clamped at -1.2, feet below ground, reach-limited). Earlier
run 20261222_024529 on generation 1474 showed planted slip 0.03-0.05 m for
normal NPC stance, larger spikes when a stepping target lowered the body, and
lift overshoot when a lifted target was closer than the rigid leg length.

Second follow-up decision (same day): `anim.procedural.pose` slip and step
clearance are reported from the predicted post-correction foot (computed from
the applied pose-local rotation), not from the pre-correction sample, because
the root can move up to 0.108 m in one 60 Hz tick at 6.5 m/s and pre-correction
slip would count root displacement as planted slip. Server weapon-contact
proxies (`contact_actor_*`, CPU-only collision poses) set
`Player::collisionPoseOnly` and skip creator script animation policy. Remote
presentation forces `animationStrideTicks = 1` while a procedural policy is
active so planted-foot IK solves against the root every tick. Scripted foot IK
returns skipReason 2 while `ground.onGround` is false, keeping anchors through
the 0.15 s grace without lowering the render root during jumps. Evidence: run
20261222_034952 on generation 1476 showed pre-correction slip spikes, 118
violations from contact proxies, remote LOD stride drift, and an airborne
player root pulled to -1.2 with feet below ground.

Third follow-up decision (same day): on a script revision change (including
initial activation) the procedural runtime skips foot IK for one tick
(`skipReason = 6`) so the authored neutral pose is applied before sampling
foot anchors; otherwise anchors captured from the legacy idle pose can need
more than `max_hip_angle_deg` to hold. When a step completes and the other
planted foot already exceeds its step/reach threshold, its step starts on the
same tick so the completion tick never tries to hold an unreachable anchor.
Evidence: run 20261222_044459 on generation 1478 had 30 player violations from
spawn anchors captured from the legacy pose (86 degree correction clamped at
70) and one NPC completion-tick violation at ffatest_npc_4 tick 998.

Fourth follow-up decision (same day): under procedural ragdoll,
`RagdollModeSystem::syncAimToPlayer` preserves the leg nodes' animation world
transforms across the physical torso/head/arm writeback. It captures each leg
node's world transform before the writeback, refreshes parent world transforms
after the torso write, and sets the leg local transform to
`inverse(parentWorld) * preservedLegWorld`. Evidence: run 20261222_052614 on
generation 1481 showed actual leg hip world transforms rotating with physical
torso motion (left/right hip separation changed from X to Z) while predicted
post-IK foot stayed on target; avatar legs are descendants of torso.

Final implementation decision (same day): scripted foot IK now returns an
absolute local leg pose rotation computed from the current actual leg pose and
the target direction in the parent rest frame, clamped relative to the
authored neutral leg rotation. Player::updateProceduralAnimation computes look
targets and applies the script torso pose before the solver samples parent
world transforms, so the parent frame used by the solver matches the rendered
pose. Ragdoll writeback restores authored skeleton ancestors instead of
leaving them at identity and preserves leg node world transforms for the
rendered ragdoll frame; the next animation tick resets leg local transforms
from the script pose before solving. Evidence: run 20261222_062818 on
generation 1486 passes 14/14 assertions with zero foot violations; player
planted slip max 0.065 m, NPC 0.037 m, step_count up to 28 (player) and 86
(NPC), look/torso/head ranges measured; pinned default-mode run 20261222_063056
on the same generation passes 9/9 with zero policy/procedural/ragdoll events.
Gate 2 human visual review remains pending.

### 2026-12-22 — Procedural animation and ragdoll direction

Issue `issue-00cc93774728` records the creator's decisions. Expand ffatest.
Creators should define upper-body look tracking and planted-foot stepping in
Luau. C++ may supply bounded raycasts, IK and physics primitives. The creator
also wants physical ragdoll body motion driven by look direction. Specify
the relationship between normal locomotion, active ragdoll and recovery
before implementing that behavior. Keep a single final pose owner and
preserve other modes. New model creation is deferred.

The earlier generation 1465 clip-selection proof does not demonstrate
procedural pose authoring or ragdoll behavior. Reuse R-ANIM-LUA-01 and
R-LUA-MOTION-05 as the starting contracts. Add bounded pose, foot contact,
stability and live-reload evidence to the implementation spec.

### 2026-12-22 — R-ANIM-EDITOR-TRANSPORT-01 editor transport, timeline ruler, auto-key

User request (animations.md top: play/pause/reverse, fractional and negative
speeds, one play/pause toggle, tick timeline with draggable playhead, big
auto-key on/off indicator, marker authoring). First implementation slice
(issues `issue-aba1be512746`, `issue-00cc93774728`, `issue-848a5ba01470`):

- MapEditor animation preview owns a deterministic editor transport clock in
  `MapEditor::tick`: speed (`-8..8`, finite non-zero), paused state, loop/end
  clamping, bounded `anim.editor.transport` samples (max ~4/s), and exact tick
  sampling through `Player::playOneShotAtTick`. Preview never writes gameplay
  authority, collision, or damage.
- `anim_pause`, `anim_resume`, `anim_speed <mult>`, `anim_step <ticks>`, and
  `anim_autokey [0|1]` terminal commands; panel Pause/Resume, speed, Step +/-5,
  and Auto Key ON/OFF controls.
- Auto Key defaults ON to preserve prior behavior; OFF rejects viewport gizmo
  and nudge edits with `anim.editor.key.rejected` (`reason=auto_key_off`) while
  explicit Key still works.
- Animation part lookup now searches `physicalBody.extraParts` as well as
  `physicalBody.parts` (fixes pick/gizmo mismatch for render-only rig parts).
- Edit panel draws a tick timeline ruler with key markers and playhead for the
  selected part; `anim.editor.scrubbed` includes part.

Good events: `anim.editor.transport` (mode play/pause/resume/speed/step, tick,
duration_ticks, speed, paused, loop), `anim.editor.auto_key` (enabled),
`anim.editor.key.rejected` for auto-key-off edits, and `anim.editor.scrubbed`
with part. Pending: single Play/Pause toggle button matching the request,
project-scoped clip lifecycle/assignment, Luau arbitrary clip playback,
click-drag playhead, marker authoring/retime, per-key selection/drag/easing,
rig authoring, and general property keyframes (slices 9–12). Visual and
pinned-runtime proof are required; compile/link is not acceptance.

### 2026-12-22 — R-ANIM-EDITOR-CLIP-01 standalone new-clip lifecycle and assignment

Owners: `AnimationOverrideRegistry` (per-avatar files under
`config/animations/overrides/<avatar>/<clip>.json`), `AvatarAnimationRegistry`
(per-avatar clip sets), `MapEditor` clip draft/transport, and `NpcPreset`
(map-local preset assignment consumed by `MimitaNpcTemplate`/Play Test).

A standalone clip file has `"standalone": true`, `clip`, `avatar`,
`duration_ticks`, `loop`, `tick_rate`, and the existing per-part
rotation/translation/scale track format. `anim_new <clip> [duration_ticks]
[loop 0|1]` creates it from the current animation preview target's avatar with
one identity key at tick 0 for each current physical/extra part, selects it,
and rejects an existing clip id, empty id, or out-of-range duration
(`1..600`, default 60). `MapEditor` lists the standalone clip together with the
avatar set's base clips, uses its authored duration/loop, and saves edits
through the existing override save path (`anim.editor.override.saved` gains
`standalone`, `duration_ticks`, `loop`). `AvatarAnimationRegistry` loads
standalone override files discovered for the avatar (as well as normal base
clips), so save, invalidate/reload, `anim_list`, panel selection, `anim_play`,
and scrub/transport work after reopening or a generation reload. A standalone
clip is authored-pose playback: speed is not velocity-scaled, root translation
is kept (`rootTranslationMode=1`), and procedural aim layer is off
(`aimLayer=false`).

`anim_assign [clip]` assigns the current/new clip id to the selected authored
actor's resolved `NpcPreset.animation` when the actor has a map-local preset;
validation failures emit `anim.editor.clip.assign_rejected` and leave document
revision unchanged, while success pushes undo, marks the map dirty, and emits
`anim.editor.clip.assigned` with actor/preset/before/after/clip/revision. Play
Test spawn events and `npc.template.spawned` include the assigned
`preset_animation` so the existing template binding owns propagation.

Good events: `anim.editor.clip.created` (clip, avatar, path, duration_ticks,
loop, parts, standalone=true, content_hash, revision), `anim.editor.override.saved`,
`anim.editor.reloaded`, `anim.editor.preview.started`/`anim.editor.scrubbed`
for the new clip, `anim.override.applied` during sampled playback,
`anim.editor.clip.assigned`, and Play Test `map-editor.actor.playtest.spawned`
with `preset_animation=clip`. Bad events: `anim.editor.clip.rejected`
(empty/duplicate/range), `anim.editor.save.rejected`,
`anim.editor.reload_rejected`, or an assigned clip that disappears from the
avatar set after reload. Rejected alternatives: editing built-in library files
under `config/animations/library` (would mutate shared base content instead of
an authored override), a second clip storage format (duplicates the existing
override parser/sampler), or writing per-actor animation blobs into
`map.json` (bypasses `NpcPreset`/`MimitaNpcTemplate` ownership).

### 2026-12-26 — R-ARM-AIM-02 independent camera-follow upper-body presentation

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | normal locomotion and physical/hybrid AimBody presentation | `docs/specs/animations/animations.md`; `src/entities/player-animation.cpp::Player::updateProceduralAnimation`; `src/ragdoll/ragdoll-mode.cpp`; `src/entities/aimbody-config.*` | - | 2026-12-26 |

Context `ctx-20517c55600e`, issue `issue-03b31bc765b6`. The creator reported
that walking animations make the arms and head look aimed down, and asked for
arms and head to follow camera look with their own pitch/yaw weights while
walking, running, jumping and other clips continue normally.

Decision: keep one final pose owner in `Player::updateProceduralAnimation` and
one ragdoll owner in `RagdollModeSystem`. Do not edit the walking clip JSON and
do not add a second animation system. A presentation layer is composed from
`config/aimbody.json` (`presentation`) and can be overridden by the existing
Luau `animation.procedural` policy in `mode = "layer"`. The layer changes only
orientation of the selected parts; it never writes gameplay state or moves the
shoulder/neck socket.

Fields per part (`leftArm`, `rightArm`, `head`):

- `pitch_weight`, `yaw_weight` (`-2..2`): camera look pitch/yaw degrees applied
  per degree of camera look relative to the actor facing.
- `pitch_limit_deg`, `yaw_limit_deg` (`0..120`).
- `locomotion_weight` (`0..1`): `1` fully replaces the clip orientation for
  that part, `0` leaves the clip pose unchanged, fractional blends.
- `blend_seconds` (`0..2`): transition time for changing the layer weight.

Composition order: base clip (including clip overrides) -> scripted animation
layers -> independent presentation layer for selected parts -> weapon/ADS,
recoil, reload, melee exclusive and procedural overrides. Dead, ragdoll death,
and exclusive authored poses keep their existing priority. ADS weapon aim keeps
camera-forward weapon alignment.

In physical/hybrid AimBody the captured presentation target is authoritative
for an independent part: hybrid springs and post-physics stabilization must not
re-center it on the walk clip or the torso-relative clip pose, and the head/arm
range clamp must use the presentation target rather than the walk pose.
Shoulder and neck joint positions remain attached; orientation changes are
applied around the existing pivot. Transitions use the existing bounded damped
follow (no snap except spawn/respawn/avatar swap).

Good events: `anim.pose.aim` / `anim.presentation.applied` carrying camera
forward, active clip/state, configured weights, requested and applied
orientations, and angular error; `AIMBODY_LIVE_SAMPLE` carrying the same for
physical/hybrid applied orientation. Bad events: walk phase changes a full-weight
independent arm/head orientation by more than `1°`, shoulder/neck pivot moves
more than `0.001 m` from aiming, or the physical target is overridden by clip
re-centering.

Falsifiable check: in a pinned isolated run, neutral forward, look up/down,
walking, jumping and a layer weight transition are sampled; at weight 1 changing
only the walk phase leaves the arm/head orientation within `1°`, at weight 0 the
original clip returns, legs keep walking, and requested-vs-applied angular error
is reported. Visual acceptance remains a separate human check.

### 2026-12-22 — R-ANIM-EDITOR-TIMELINE-01 draggable timeline playhead/keys and live part preview

The animation panel timeline ruler is interactive on the shared UI input
router: clicking/dragging on the ruler scrubs the preview to the nearest
integer authored tick, and clicking/dragging a key marker on the selected
part's track moves that key (all authored channels at that tick) with one undo
snapshot per drag. Key ticks are clamped to `0..duration_ticks-1`; duplicate
ticks merge by last-authored position; dragging updates `mAnimationScrubTick`
and the live pose via `playOneShotAtTick` at the new tick so the preview and
saved key tick stay aligned. The panel continues to list every physical and
extra body part (`anim_part <name|next|prev>`), easing cycles through
linear/smooth/ease-in/ease-out/in-out/step and applies to the selected key,
and auto-key ON commits nudges/gizmo edits at the current tick while OFF
rejects them with `anim.editor.key.rejected` (`reason=auto_key_off`).

Good events: `anim.editor.key.moved` (clip, part, from_tick, tick, channels,
revision/dirty) on drag release when the tick changed, `anim.editor.scrubbed`
with the exact new tick during drag/scrub, `anim.editor.key.added` with
interpolation, and `anim.editor.preview.started` showing the preview path.
Bad events: a key dragged outside the clip range, preview tick differing from
the key tick, a key move without undo snapshot, or gameplay events while
scrubbing (the preview is presentation-only). Falsifiable check: on a pinned
run with a new/standalone clip, drag the ruler from tick 0 to tick N so
`anim.editor.scrubbed` reports N and pose/preview tick matches; click the key
marker, drag it to a new tick, verify `anim.editor.key.moved` and saved JSON
key tick; cycle easing and verify the key's `interp` changes; choose a
supported limb (`leftArm`) and key/nudge it; repeat with auto-key OFF and
confirm rejection; then play and sample the clip (`anim.override.applied`),
save/reload and verify the same key tick/interp. Remaining scope: timeline
marker authoring/retime, gizmo handle dragging per key, per-key selection
within a dense track, and custom rig/joint authoring (slices 11-12).

### 2026-12-22 — R-ANIM-EDITOR-CLIP-01 remote NPC assigned-clip replication

Owner: existing snapshot wire `vipReserved` reserved byte on `SnapshotEntity` /
`CompactEntityData` (same 187-byte compact layout, carries the map
`npc_presets` index; `255` means none), `ServerNpc` (`src/network/server.h`),
`rebuildServerNpcMap` / `makeNpcEntity`
(`src/network/server-npcs.cpp`), client snapshot apply
(`src/network/multiplayer-tick.cpp`), and the per-thread assigned-clip map in
`src/entities/player-avatar-animations.cpp` (`npcAssignedAnimationClip` /
`setNpcAssignedAnimationClip`) consumed by `updateProceduralAnimation`
(`src/entities/player-animation.cpp`). This keeps the widely included
`packet-snapshot.h` and `player.h` layouts untouched while preserving the same
single preset/animation owners.

The server resolves each live NPC's `MimitaNpcTemplate::Binding` against the
authoritative map's `npc_presets` list and replicates the preset index (`255`
means no assigned preset). Authored map actors use reserved high IDs
(`0x40000000+`) so mode roster/round-reset actors cannot overwrite them. Before spawning or adopting authored actors on a
new map session, the server mirrors the authoritative `npc_presets` into
`MimitaNpcTemplate::syncFromRegistry` (including dedicated/isolated servers
that do not run the client Play Test pre-sync) and emits one
`npc.template.registry-synced` event (`map`, `preset_count`), so mode
round-reset/respawn keeps the authored appearance and assigned animation.
The client reads the same authoritative map config
snapshot already delivered for the map, resolves the preset's `animation`
clip id, and stores it on the remote NPC replica. For a stationary/idle remote
NPC, `updateProceduralAnimation` selects that assigned clip as its idle clip
when the clip exists in the NPC avatar's `AvatarAnimationRegistry` set;
locomotion, reactions and one-shot actions keep their existing priority and
clip owner. Missing assigned clips fall back to the avatar default and emit
bounded `anim.editor.clip_missing` events (`actor`, `avatar`, `clip`).

Good events: `anim.override.applied` with the assigned clip id and authored
clip tick on each client rendering that NPC, `anim.state.changed` with
`assigned_clip`, and Play Test `map-editor.actor.playtest.spawned` /
`npc.template.spawned` carrying `preset_animation`. Bad events: the client
renders the avatar default while the assigned clip exists in its set,
different clients select different clips for the same actor identity, a
non-NPC player inherits the field, or `anim.editor.clip_missing` without a
matching fallback. Falsifiable check: create a standalone clip, assign it to
an authored actor preset, run Play Test with two clients against one server,
and observe both client journals emitting `anim.override.applied` for the same
NPC entity name/identity with the assigned clip and advancing clip ticks. No
custom animation/network protocol beyond the existing snapshot + map-config
owners is introduced; rejected alternatives were a second clip packet, a
per-client local-only animation table, and encoding clip names in the
existing 32-byte avatar field.

### 2026-12-26 — R-ANIM-LUA-03 full Luau skeleton ownership

Context: `ctx-27ebf1d28afe` (`issue-aba1be512746`). This rule supersedes the
fixed six-part procedural interpretation for actors explicitly claimed by a
Luau script while keeping the existing R-ANIM-LUA-01/02 policy path intact as
a compatibility surface.

- A server world script may call `mimita.animation.claim(actor_id, options)`
  for a live player or NPC. Claiming selects **full Luau ownership** for that
  actor: legacy state selection, clips, weapon/ADS pose, idle sway, AimBody,
  procedural foot fallback, ragdoll capture and recovery contribute no pose.
- Claim carries an optional neutral pose keyed by stable rig node name. Until
  the script submits a pose the final owner writes that neutral pose. No legacy
  pose is held during claim, reload or an invalid save.
- `mimita.animation.set_pose(actor_id, {parts=...})` submits the complete
  owned-node local pose for the current fixed tick. Node names resolve against
  the live skeleton, including arbitrary extra rig nodes. Each node supports
  local rotation (Euler XYZ degrees), translation and scale. Unknown nodes,
  unsupported spaces, non-finite values and out-of-range values reject the
  whole intent atomically; the previous valid pose remains.
- The single writer remains `Player::updateProceduralAnimation`; its
  Luau-owned branch runs before legacy freeze and ragdoll branches, writes the
  skeleton local transforms once, updates world transforms once and returns.
  No second pose writer is introduced.
- Ownership and pose are server-authoritative. Luau execution, validation and
  application happen on the server fixed tick. Replication and client
  convergence remain a separate proof requirement until a pose snapshot path
  is implemented and measured; legacy client pose recomputation must not be
  counted as Luau ownership proof.
- Evidence comes from the owners doing the work. The Luau capability emits
  `anim.script.evaluated` for an accepted callback sample. The final skeleton
  owner emits `anim.script.pose_applied` with requested and applied local/world
  transforms, parent transform, quaternion/Euler, errors, rig hash, script
  hash, revision, pose intent id and `legacy_contribution=0`. The renderer emits
  `anim.script.render_consumed` with the render frame id and the pose identity
  it consumed. Lifecycle evidence uses `anim.script.activated` and
  `luau.animation.pose_rejected` / `luau.animation.claim_rejected`.
- Invalid saves keep the previous valid script VM and therefore its claims and
  poses. A valid replacement closes the old script's claims into neutral hold
  before the new script claims and submits.
- Good events: claim revision matches the saved script hash; applied node
  transforms match requested within declared tolerance; render consumption
  references the same revision/intent and a later frame id than application;
  legacy sentinels do not move a claimed limb. Bad events: any legacy weight,
  a requested value reported as applied without reading the skeleton, rejected
  intent changing one node, or a render event emitted without a real draw call.
- Decision: reuse the existing project script file/watch/compile/reload owners
  and the existing final pose owner. Rejected alternatives were a second
  per-actor animation runtime, a client-side pose evaluator, extending the
  fixed `animation.procedural` six-part schema, and storing poses in animation
  JSON. Falsifiable check: on one published generation, claim a player and NPC
  from a project script, save a limb-angle edit through the in-game editor,
  observe hash A -> B, a new revision, a changed applied skeleton transform
  and a rendered frame consuming it with no rebuild and no animation JSON
  change.

### 2026-12-31 — Primitive-part rig under R-ANIM-LUA-03 (context `ctx-e38c5aa8cf20`)

Primitive-part actors added by `R-MAP-EDITOR-AUTHORED-ACTOR-01` reuse the same
`LuauAnim` owner as avatars. Their synthetic skeleton root is
`__primitive_root` and each authored part is one named node with one
`PhysicalBodyPart`. `animation.rig_info` returns those actual part names and a
rest-hierarchy hash; `animation.claim` and `animation.set_pose` accept named
parts with local rotation/translation/scale, reject unknown names/non-finite or
out-of-range values atomically, and keep the last valid pose. A primitive rig
with more than six parts rejects claim because the existing mode-5
`RagdollStatePacket` has six slots.

The server writes the accepted pose to the primitive skeleton before NPC
body samples/snapshots are built each fixed tick, so collision/hit validation follows the
animated parts. Replication uses mode-5 slots in `rig_info.nodes` order:
`position` = local translation, `orientation` = local rotation quaternion,
`hitCenter` = local scale. Clients interpolate through the existing
`RagdollReplicationState` prev/target buffer, apply the local pose to the
primitive skeleton, and emit bounded 30 Hz `anim.primitive.pose.applied` samples
(part names, local/world transforms, tick/source tick) for continuity
measurement; 30 Hz is twice the packet arrival rate so consecutive samples do
not alias the packet rate. Mode-5 sampling presents one arriving packet interval behind the
newest packet (`now - clamp(targetMs - prevMs, 60..120 ms)`) so a two-sample
buffer interpolates across the interval, hands off continuously at the next
packet, and does not compress a late or batched delivery into a fast spike. A fixed 100 ms delay with only two samples falls before `prevMs` at
the 15 Hz snapshot arrival and would step every packet; the shared
`RagdollReplicationState::sample` fallback is left unchanged for other modes
and filed as `issue-c3e55bcb26e8` (2026-12-31, context `ctx-e38c5aa8cf20`).
The client's procedural animation returns before legacy branches for primitive
rigs; no second pose writer is added. Good evidence: consecutive applied
samples advance by small bounded angular/position steps with no discontinuity
after packet interpolation; both clients match while the script holds one
pose. Bad evidence: a snap, a rejected pose changing a node, or rendered parts
diverging from server hitboxes.

### 2026-12-31 — Explicit ownership across skeleton, root and presentation (context `ctx-bc540cac257d`)

Evidence from run `20261231_193825`, generation 1764, showed that a server full
claim did not suppress every writer. The client's local player received mode-5
Luau poses while also emitting legacy `anim.override.applied`, `anim.pose.aim`,
`anim.arm.solve.trace`, `anim.ik.foot` and `anim.gait`. Root presentation still
applied gait offset and legacy `deathAnim` rotation in
`Player::updateModelWorldTransforms`; AimBody/arm ragdoll ran after animation;
claim replacement and first pose delivery cleared to neutral/rest. Mode-5
`sourceTick` was a pose revision rather than a server tick, client interpolation
used packet arrival time, and canonical mode-5 carried rotations only. The snap
diagnostic subtracted root translation but not root rotation and classified
remote replicas as local.

Decision: one explicit ownership state per actor is authoritative on the server
and replicated to clients independently of any single pose sample. Full
ownership covers every skeleton node channel and animation-owned root offset
and rotation; the physical movement root and collision capsule remain owned by
movement. Legacy state selection, clips, weapon/ADS pose, idle sway, AimBody,
gait offset, foot IK, death rotation, ragdoll capture and other animation
contributors write nothing to owned channels. Partial ownership is an explicit
node/channel mask: legacy evaluates only unowned channels, and Luau layers are
composed by the single `Player::updateProceduralAnimation` owner. No contributor
may mutate the skeleton directly after that final commit.

A valid script replacement retains the last valid pose until the replacement's
first valid pose is applied, then transitions from it using the script-declared
blend duration. An invalid save retains both the previous VM/pose and ownership.
Explicit release or fallback transitions from the last final pose to legacy over
the declared fallback duration; it does not clear to rest or neutral unless no
previous pose exists. `neutral` applies only before the first valid pose on a
new claim.

Pose samples carry the server tick, ownership revision and mask, and every
channel the ownership mask claims. Clients interpolate poses against the same
server-tick timeline as the actor root; the local player uses the same ownership
gate and presentation path as remote replicas and must never run local legacy
animation under a full server claim. Interpolation uses quaternions for rotation
and bounded tick-based windows. A pose arriving late or lost holds/interpolates
within the declared bound rather than falling back to a competing writer.

Diagnostics measure pose change in the actor/root frame, removing root
translation and rotation, and classify authored motion, ownership transitions,
fallback and hard resets separately. `anim.pose.snap` must not be used as a
complete smoothness proof, but every remaining warning must name its cause.
Good evidence: zero legacy contributor events for a full actor including the
local player, explicit ownership events before pose delivery, server-tick pose
and root pairing, zero unexplained root-relative snaps, and live script edits
changing the presented pose without a native build. Bad evidence: any legacy
write on an owned channel, a rest/neutral jump on reload or first pose, root
rotation attributed as a limb snap, or remote-replica misclassification.
