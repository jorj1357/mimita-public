2026 10 21 1606 todo 
WE NEE TO MAKE A  
MIGRATION 
EXPLAIN

BC 
right now
weapons.json
too big

creategodballdefinition


WeaponDefinition createNothingDefinition();
WeaponDefinition createRevolverDefinition();
WeaponDefinition createGodballDefinition();
WeaponDefinition createShotgunDefinition();
WeaponDefinition createSwordswordDefinition();
WeaponDefinition createOpRevolverDefinition();
WeaponDefinition createAa12Definition();
WeaponDefinition createRocketLauncherDefinition();
WeaponDefinition createGrenadeLauncherDefinition();
WeaponDefinition createAdminRevolverDefinition();
WeaponDefinition createHafsDefinition();
WeaponDefinition createProjectileRifleDefinition();
WeaponDefinition createBigShotgunDefinition();
WeaponDefinition createLargeMachineGunDefinition();
this is from  C:\mimita-v9\src\combat\weapon-data.h
as of 2026 10 21 1606

not good
just 

just make 1 funcion
make 1 deifntiion
weapondefinition createweapondefinition
thats  all
then 
comonents inside that funciton
teh function can have like 50 arguemnts or whatver
idk
j just more efficient and generla

bc if we have 
100,000,000 wapons
items
tools
1 json not  supprot that

so

new ideal arhcitecuer is like

old: 
config\weapons.json

new:

config\tools\weapons\revolver\config.json
and in there
its like
what .glb it uses
what  value it damage
how much dmg
how much  in clip how much reload
how much recoilbc 

bc if we od it liek this then we can jus tcopt and paste recoil pattern from weapon abc to ther revovler
so
no editing the big .json manual
migrate over itme this but 
todo do this this is huge 

2026 10 20 1655 jorj todo explain 
why is revovler
sucking so much dickckkkkkk
15 damaeg OR 45
like noo inbetweeen
we need more editable in weapons.json
and make it so each weapon gets its own .json
like

config/weapons/revovler/revovler.json
so u can add other stuff in the foder later if we want?
idk 

2026 10 07 1039 jorj todo  we do not

like
this 
we are gonan run out of  space if we nede to do createLargeMachineGunDefinition every time we want to  make a new weapon

so do this 
or think more abt this too
but 
todo we need liek  actual richtecutr chnage i we want to do user created toosl etc 

Yes—the current approach will become a bottleneck if every weapon needs a C++ function.

Right now the flow is:

```text
createRevolverDefinition()
createShotgunDefinition()
createLargeMachineGunDefinition()
...
registerWeaponFromJson(...)
```

That means JSON only modifies definitions that C++ already created. It cannot create a brand-new weapon by itself.

A better design is a data-driven factory:

```text
weapons.json
   ↓
parse each weapon object
   ↓
create generic WeaponDefinition
   ↓
register by ID
```

Then adding a weapon would only require JSON:

```json
"large_machine_gun": {
  "id": "large_machine_gun",
  "slot": 17,
  "behavior_type": "hitscan",
  "fire_mode": "automatic",
  "damage": 35,
  "sound": {
    "shoot": "weapon/machinegun/machinegunshoot"
  }
}
```

No `createLargeMachineGunDefinition()` would be needed.

The C++ code should own reusable behavior types:

- hitscan
- projectile
- melee
- grenade
- automatic fire
- semi-automatic fire
- reload behavior
- audio playback
- recoil
- damage and knockback

JSON should own individual weapon data:

- ID and display name
- slot
- model
- damage
- fire delay
- magazine size
- sounds
- visual tuning
- custom parameters

The migration path should be:

1. Keep the current built-in functions temporarily as fallback/default definitions.
2. Teach the JSON loader to construct definitions when an ID does not already exist.
3. Migrate existing weapons gradually from C++ constructors to JSON-only entries.
4. Delete the old constructors once JSON produces equivalent definitions.
5. Add validation that every weapon set references a registered weapon and every weapon has a valid behavior type.

For 100,000 weapons, the registry should also use:

- hash lookup by weapon ID
- numeric runtime IDs for packets instead of sending long strings
- compact shared behavior data
- lazy loading for models, sounds, and textures
- weapon-set indexes instead of scanning all weapons
- separate metadata from heavy assets

So the long-term architecture should be:

```text
JSON weapon data
      ↓
generic definition factory
      ↓
shared weapon behavior systems
      ↓
numeric runtime/network IDs
```

The LMG fix we just made is correct for the current system, but it exposes the architectural limitation: the JSON already described the LMG completely, yet it still needed a C++ registration function. A data-driven factory would remove that unnecessary step.

9 20 2026 1049 est jorj - weapons emerge from tools, tools are the greater entity thing here, entity => tool => weapon => generic weapon behaviors => allows defininig revolver, shotgun, knife, shield , etc, as well as othe r tools like portal gun, skateboard, banana peel, grappling hook, gravirt coil, etc 

9 9 2026 1341 est jorj -  and written as a  todo to clearly state the camera config should not  mess with weapon recoil values at all  from - C:\mimita-priv-v8\docs\features\camsway-realisticish\camsway.md

9 8 2026 1107 est jorj - add to this doc that all weapons shoudl be switchable from hitscan to projectile bc i want ot have projectiles like
mass: 3000kg
speed: 999999m/s
this makes emergent force reactions like knockback for plaeyrs and how big of a hole it destructs in the world, relates to C:\mimita-priv-v8\docs\specs\destructible-world\destructible-world.md

9 7 2026 1701 est jorj - todo, confirm that this is like
a single weapon object exists, and all other weapons are just diffrent implementations of that.

e.g. 
weapon struct 
ammo, reserver ammo, damage, hitscan or projectile, etc

so u can make 
revovler: 1337 ammo, 6 in clip, like 10 dmg per shot, hitscan
shotgun: hitscan, pelllet
swrod: its a melee so prob counts as a projectile?
grenade: phsics object that explodes
shield: phsics object that nullifies or blocks damage or dampens knockback or dont even add a shield bc shields are annoying 
this all relates to  the expansion toward like a  easier to  edit mode, and adding an LMG and a minigun for juggernaut mode for retrograd mode that i want to  do and need to credit them and link their game entirely to them and their server bc that game is awesome 

also 7 9 2026 1717 jorj - todo expand this to includ grenades and explosives liek that, and also being able to switch hitscan weapons from  hitsacn to being  projectile, like imagine  minigun that shoots rockets, and it doenst lag the server and has insatnt client side prediciton for all clients and just sends minimal data to the server. should work with 999 ppl firing that minigun in all random directions , it should  not lag or chug or go below  tick rate it should be like  just normal work that is fine for it to do 

Weapon system spec after full client/server architecture change
Date: 7/18/2026
End goal
There is no separate local-play gameplay path.
There is only client/server gameplay.
Even when one player is playing alone:
* mimita.exe --server runs the authoritative server.
* The visible game runs as a client.
* The client sends requests to the server.
* The server validates those requests.
* The server updates authoritative state.
* The server replicates confirmed results to every client.
The host player follows the same gameplay rules as every remote player.
The host has extremely low latency because the server is running on the same computer, but the host is not allowed to bypass server validation.
The pattern is always:
client intent
    ↓
client prediction
- for explosions and instant feedback
- so rocket launcher instantly knocks me back, collisions instantly move me, etc
    ↓
server validation
    ↓
authoritative simulation
    ↓
server replication
    ↓
client reconciliation

________________
Core weapon architecture
Every weapon is a different configuration of the same WeaponDefinition struct.
There should not be completely separate systems such as:
GrenadeLauncherWeapon
RocketLauncherWeapon
ShotgunWeapon
RevolverWeapon
Instead, all weapons use the same reusable systems:
psuedocode 7 18 2026, not final:


weapon definition
weapon runtime
fire validation
hitscan system
projectile system
melee system
damage system
knockback system
explosion system
effects system
client prediction
server replication
The weapon definition selects which systems are used and supplies their configuration.
________________


## Authoritative direction: data-defined items, components, and identity

The target architecture is one generic data loader and registry for items and
tools. A weapon is one kind of item/tool definition. Adding a new weapon must
not require a new `create<Weapon>Definition()` function, a new weapon-specific
packet, or a new weapon-specific firing system when existing behavior
components can express it.

Each definition has a stable string `id` and display metadata, plus zero or
more reusable behavior components. Initial component families include
inventory/equip, ammo, trigger/cooldown, hitscan, projectile, melee, explosion,
throwable, damage, knockback, recoil, effects, and tool actions. A definition
may combine compatible components; a projectile may also use explosion,
damage, and knockback components. A non-weapon tool may have tool actions
without being forced into weapon damage behavior. C++ owns reusable component
implementations; JSON owns per-item selection and values. Schemas validate
required fields and reject unsupported combinations with a clear diagnostic.

Stable definition identity, runtime instance identity, and hotbar position are
separate concepts:

- `definition_id` identifies behavior and presentation (for example,
  `rocket_launcher`).
- `instance_id` identifies one owned item and its independent runtime state,
  such as magazine ammo, reload, and cooldown. If inventory guarantees one
  instance per definition, the definition ID may serve as the instance key;
  that rule must be explicit and enforced.
- `hotbar_index` is a presentation/input position chosen by the active weapon
  set. It maps to an item identity and may change between sets. It is never
  weapon identity or proof that a particular weapon is equipped.
- Legacy native slot values are a temporary compatibility boundary.
  Gameplay validation, ownership, attacks, and persistent item state must not
  depend on duplicating the same integer across files.

The server owns inventory and equipped item identity. Equip requests identify
an owned item/instance; the server validates ownership and mode allowlist,
updates authoritative equipped identity/revision, and replicates acceptance.
An attack request identifies the item/instance that produced it. The server
validates it against authoritative equipped history at the validated
simulation tick and spawn generation, then resolves behavior from the
definition registry. Hotbar indices may be diagnostic context but never the
deciding identity check. Prediction, viewmodels, HUD, and animation resolve
the same item identity.

Migration preserves behavior before deleting constructors or slot paths:
load existing definitions through the generic loader, compare resolved
components and values to the existing runtime definition, then migrate one
behavior family at a time. Keep an explicit compatibility adapter only while
old data must load; ID and native-slot state must not remain competing
authorities. Generic request protocols remain bounded and versioned; adding
content must not require growing a packet per weapon.

Acceptance before calling this architecture complete:

1. Add a test weapon through
   `config/weapons/<weapon-id>/<weapon-id>.json` and referenced assets only,
   with no per-weapon C++ constructor or packet.
2. Put that weapon in two sets at different hotbar positions; both must equip,
   predict, attack, and replicate the same stable identity.
3. Reorder a set without changing definitions; no wrong-weapon rejection or
   wrong viewmodel may result.
4. Die and respawn without manual re-equip; verify server/client equipped
   identity, ammo policy, spawn generation, and prediction before first fire.
5. Forged, unowned, disallowed, stale-generation, and unequipped identities
   reject with reasons; legal attacks succeed.
6. Verify hitscan, projectile/explosive, melee, throwable, and non-weapon tool
   definitions select only their declared reusable components.

### Data-only additions and live reload boundary

When all needed component implementations already exist, adding a weapon must
require only a validated per-weapon JSON file and referenced assets; it must
not require a C++ edit or rebuild. The canonical path is
`config/weapons/<weapon-id>/config.json`. The generic loader discovers
those files, constructs definitions, resolves component IDs, validates
cross-references, and publishes one registry snapshot by stable ID. Do not
keep a second editable copy of the same definition in a growing aggregate
`config/weapons.json`.

Migration from the current aggregate file happens gradually. Each weapon has
one canonical definition at a time: the loader may read the old aggregate as a
temporary compatibility source until that weapon is migrated, then the
per-weapon file becomes its source of truth. If both files contain that
weapon, the per-weapon file wins and the duplicate aggregate entry is ignored.
Record the migration state and remove the compatibility read only after all
required weapons have moved. The per-weapon folder can also hold related
weapon-specific metadata and asset references without enlarging one central
file.
A new mechanic or component implementation still requires one shared C++
implementation; JSON chooses and configures existing capabilities and is not
arbitrary executable code.

Weapon definition reload is atomic at a fixed-tick boundary. The loader parses
and validates a candidate snapshot first. On failure it keeps the last valid
snapshot and reports the definition ID, path, and reason. On success it
publishes one revision/hash. The authoritative server owns that revision for
an online match and clients must use the matching definition for prediction
and presentation. Existing projectiles/attacks retain the definition revision
they began with; subsequent attacks use the new revision. A new or changed
asset path must go through existing model, texture, and audio asset
load/reload owners; a missing asset fails visibly without invalidating the
last valid weapon snapshot. Runtime acceptance must prove edit -> detected
reload -> valid revision -> client/server agreement -> visible new behavior
without restarting the process. Until proven, call a JSON field
hot-reloadable only when its owning loader supports it.

This is the desired architecture, not a claim about current implementation.
The existing `createRevolverDefinition()`-style registrations and slot-based
equip plumbing are migration debt and must be measured before removal.

### Grenade effect component (2026-10-31)

Throwable weapons own their grenade policy in the same per-weapon definition.
The shared top-level `grenade_effect` object selects and configures the reusable
area-effect implementation:

```json
"grenade_effect": {
  "enabled": true,
  "area_kind": "fire|smoke|darkbang|none",
  "radius": 5.0,
  "height": 3.0,
  "duration_ticks": 420,
  "fuse_ticks": 120,
  "damage_per_tick": 10,
  "damage_interval_ticks": 5,
  "damages_enemies_only": false,
  "spawns_area_effect": true,
  "direct_effect_distance": 1.0,
  "max_effect_distance": 20.0,
  "not_looking_multiplier": 0.5,
  "no_line_of_sight_multiplier": 0.05,
  "visual_ticks": 30,
  "visual_radius": 6.0,
  "visual_alpha_start": 0.5,
  "visual_alpha_end": 0.0,
  "visual_color_rgb": [0.0, 0.0, 0.0],
  "camera_overlay": "world_hud",
  "audio_on_apply": "weapon/darkbang/brownnoise"
}
```

**Simulation time rule.** Authoritative gameplay time is integer fixed ticks at
60 Hz. Grenade and area-effect configuration therefore uses `*_ticks` fields.
`*_seconds` may be accepted only as a legacy load-time convenience and is
converted to ticks immediately. Client display derives seconds as
`ticks / 60` and may show two decimals. Structured logs carry the authoritative
`tick` and may also include derived seconds. Server simulation, client
prediction, and replay compare ticks, never render frames.

`GrenadeRegistry` publishes this block from the weapon registry and reloads
with the same atomic weapon-config snapshot. `config/grenades.json` is retired;
do not create a second grenade-policy source. `grenade_effect` is the single
owner of grenade fuse and lifetime; `custom_params.fuseTime` must not appear on
grenade weapons. Player throws, NPC throws, client prediction, and the local
persistent-physics path must all derive the fuse from the same `fuse_ticks`.

Frag splash uses the shared damage path and may author `splashEdgeDamage` for
center-to-edge interpolation (default frag: 1000 center / 25 edge). Frag damage
is applied for one fixed tick; the visible blast-radius sphere is presentation
only and must not become a second damage volume. Fire damages all actors,
including the thrower, and is avoided by NPCs. Smoke blocks NPC line of sight.
Darkbang owns an effect radius, a short visual radius sphere, camera-inside
world/GUI darkening, and global sound ducking.

### Throwable projectile physics and presentation

Frag, smoke, fire, and darkbang are inventory throwables that share the
grenade-launcher projectile simulation. The held grenade is presentation only:
it has no actor/world weapon collider. The spawned sphere projectile owns world
contacts, bounces, fuse, and its rendered appearance. Throwing has no movement
impulse on the thrower; camera/arm feedback may still run, and explosion
knockback remains governed by that grenade's separate damage settings.

Per-weapon launch and bounce tuning is resolved from the existing weapon
definition: `projectile_speed` is forward launch speed, `custom_params.upBias`
is added vertically, `custom_params.gravity` and `drag` govern flight, and
`projectile_radius`, `bounceRestitution`, `bounceFriction`, and `maxBounceCount`
govern the projectile collision and bounce. Grenade fuse remains exclusively
`grenade_effect.fuse_ticks`. Clicking throws immediately; there is no charge
hold. These values are loaded by the shared weapon snapshot, not by a separate
grenade physics registry.

The named grenade defaults currently use 22 m/s forward speed, 5.5 m/s upward
bias, 0.28 m collision radius, 20 m/s² gravity, 0.05 drag, 0.92 restitution,
0.04 friction, and at most 30 bounces. Tune each type in its own weapon config.
The shared renderer uses its cached procedural cylinder when
`projectileVisualSphere` is zero; its per-type dimensions, tint, outline, and
glow are defined in that grenade's `custom_params`. `projectileModelPath` can
select an optional GLB model. The optional dynamic point light is also per type:
`projectileLightEnabled`, `projectileLightOffsetX/Y/Z`, color, intensity, and
radius control a light that follows the projectile origin plus its configured
offset. The light is submitted through the shared capped dynamic-light pool.

The journal records `grenade.equipped-collision` when a held grenade is
resolved without a collision capsule/mesh, `grenade.thrower-impulse` for the
no-push throw contract, `grenade.spawn` with the authoritative projectile
shape, velocity, and physics values, and `grenade.bounce` with contact normal,
speed before/after, restitution, friction, and bounce count.

The in-game Map Editor does not yet author reusable weapon/projectile model
assets. Editor-based grenade model creation remains future work; current
presentation uses the shared procedural cylinder and the existing optional GLB
model reference.

### Linear impact falloff: revolver first (2026-10-20)

The revolver's hit damage must vary linearly between a minimum of 15 and a
maximum of 45, rather than choosing only one of those values. Use one
normalized impact factor derived from hit distance and impact angle:

```text
damage = 15 + impactFactor * (45 - 15)
```

Close, direct hits approach 45 damage. Far, shallow/glancing hits approach 15.
Use this same shared rule for the revolver and other weapons with impact
falloff; each weapon's JSON defines its own minimum/maximum damage. The same
impact factor should scale knockback linearly:
close, direct hits push harder; far, shallow hits push less. Exact distance
range, angle normalization, and per-weapon knockback bounds remain TODOs; do
not invent them here.

This is the first damage-falloff behavior to implement for the revolver and
other weapons. The note that the behavior is already working is user-reported
as of 2026-10-20; it is not a runtime verification in this specification edit.

### SSBM mode: one equipped move-set definition

**DECIDED direction for Captain Falcon Melee:** represent the entire A/B move
set as one stable item/definition ID, `captain_falcon_moveset`, with all attack
actions as children of its reusable `melee` behavior component. Put each
action's inputs, grounded/airborne conditions, tap count/window, one stable
animation clip ID, animated-part hitboxes, percent, knockback,
movement/root-motion settings, sound IDs, pitch and volume multipliers, sound
offsets, and shield damage in that one per-weapon JSON definition. The
referenced animation asset owns total duration and windup/active/recovery
boundaries; do not duplicate timing or per-phase clip references here.
The selected `config/weaponsets.json` loadout references this one definition;
it must not duplicate its move data or list each attack as an equipable weapon.
The fighter keeps this moveset active for the whole match and across respawns.
The first playable SSBM NPC receives that exact same weapon-set reference and
equipped definition ID/revision as the human fighter. It uses the shared melee
action system and may not inherit a generic NPC weapon inventory or fall back
to revolver, shotgun, rocket launcher, or another conventional weapon. The
role/loadout resolution must be reapplied on respawn, and runtime evidence
must identify the effective equipped definition for both actors. A hotbar
slot is not the identity of the moveset and must not be needed to restore it.

The target data shape is conceptually:

```json
{
  "id": "captain_falcon_moveset",
  "display_name": "Captain Falcon Moveset",
  "behavior_type": "melee",
  "components": {
    "melee": {
      "actions": {
        "a_ground_punch": {
          "input": { "button": "primary", "actor_state": "grounded" },
          "animation_clip_id": "punch_a",
          "hitboxes": [
            {
              "id": "right_hand_hit",
              "active_start_tick": 0,
              "active_end_tick": 0,
              "attached_part": "rightHand",
              "shape": "capsule",
              "size": [0.0, 0.0, 0.0],
              "local_offset": [0.0, 0.0, 0.0],
              "attachment_mode": "animated_limb"
            }
          ],
          "damage": { "base_percent": 0.0, "shield_damage": 0.0 },
          "knockback": { "base_impulse": 0.0 },
          "audio": {
            "on_start": {
              "sound_id": "falcon_punch_start",
              "pitch_multiplier": 1.0,
              "volume_multiplier": 1.0,
              "spatial_offset_m": [0.0, 0.0, 0.0]
            },
            "events": [
              {
                "phase": "active",
                "tick": 2,
                "sound_id": "falcon_punch_impact",
                "pitch_multiplier": 1.0,
                "volume_multiplier": 1.0,
                "spatial_offset_m": [0.0, 0.0, 0.0]
              }
            ]
          }
        }
      }
    }
  }
}
```

`attachment_mode` is `animated_limb` or the migration-only `camera_basis`.
`animated_limb` is the required default for newly authored Melee hitboxes:
resolve the named part's sampled authored animation pose, apply
`local_offset` in that part's local model frame, then apply the actor root
position and captured model yaw. Camera direction or pitch must never enter
this position transform. The server uses the same clip sample and model-rest
transform as the client; if it cannot resolve the clip, named part, or rest
transform, it skips that hitbox and emits a bounded diagnostic. It must not
fall back to a camera-basis guess. `camera_basis` exists only to load legacy
content and must be explicitly selected. This mode selects a transform owner;
it does not retune shape size or limb-local offset.

This is an illustrative schema, not a current parser contract. The referenced
clip's `durationTicks` and phase markers in the animation asset are the only
timing source; phase lengths and phase-specific clip IDs are intentionally
absent here. Zero-sized hitbox and damage values are placeholders, not playable
tuning values. Exact keys, defaults, validation, supported hitbox shapes, and
asset ID resolution must be finalized against the existing JSON loader and
animation/audio interfaces before implementation.
Each attack remains data, while shared C++ systems interpret known fields.
`audio.on_start` plays at action tick 0; each additional audio event is keyed
by phase and phase-local server tick, and must fall within the animation-owned
phase interval. `pitch_multiplier` scales the pitch
resolved by the shared audio recipe. The action definition is the sole sound
owner for a Melee move; its referenced animation clips do not repeat that move's
sound values.
JSON cannot contain executable behavior. For example, the downward special's
root movement is a configurable displacement in the captured attack basis
(`forward`, `right`, `up`) applied over configured server ticks and collision
checked by the movement owner. Melee attack hitboxes require swept overlap only;
no separate visible-limb proximity test is used. Each action phase may have a
configurable impulse event, including an air-attack impulse on the first active
tick. For grab, the initial sphere radius is 1 meter and its size defines
range; stronger movement and a closer contact point produce a stronger result.
The user's `+5 m forward / -10 m up` describes an example only; do not hard-code
it as a default.

### Shared contact force and impulse input

Collision owns contact geometry and contact direction; weapon/combat owns the
resulting damage and impulse. This force rule applies to contact/impact moves
such as Melee; hitscan and projectile weapons keep their authored damage rules
unless they explicitly opt into it. The reusable combat input combines relative
impact speed with approach angle/directness and any move-authored strength.
Slow, shallow/glancing contact yields low force; fast, direct contact yields
high force. That force scales both percent added and knockback magnitude, while
the configured hitbox overlap determines whether a contact exists. The exact
normalization curves, percent contribution, and caps remain JSON-configurable
combat policy; do not put damage formulas in collision geometry code. Melee's
open formula must be settled or given provisional tuning before final balance.

Input resolution uses the authoritative action state at the input tick:
grounded/airborne state, held buttons, press edges, and server-tick double-click
window. The active action ID is replicated along with definition ID/revision
and actor generation. Input press-edge ordering is part of the input command so
conflicting modifiers resolve by the last press on both peers. The client
immediately predicts the action and candidate contact/result; the server uses
the Melee referee contract in `../networking/networking.md` to accept plausible
history or reject an impossible result. Hotbar index is never attack identity.
When a valid JSON revision is atomically activated during a match, new actions
use it immediately from the next fixed tick; an action already in progress
retains the revision it started with. Replicate the revision/hash to clients
before accepting actions using it. Runtime JSON reload is available only after
the generic loader supports arbitrary definitions and safely publishes
matching client/server revisions; the current implementation audit below says
that a new arbitrary ID alone is not yet registered.

### Current implementation audit — 2026-10-16

The runtime is mixed, not yet the target architecture above:

As of 2026-10-27, the 34 existing definitions have been split into
`config/weapons/<id>/config.json`; `config/weapons/masterlist/weapon-masterlist.json`
defines their common top-level field contract. The runtime overlays these
files on the legacy aggregate compatibility read. This migration does not by
itself make every listed capability generic or make a skateboard usable: the
weapon execution paths and actor inventory remain specialized. New arbitrary
tool IDs need an end-to-end runtime and network acceptance pass.

- `src/combat/weapon-data.cpp::registerBuiltinWeapons()` first loads
  `config/weapons.json`, then calls one `create...Definition()` function per
  built-in and registers each result. `src/combat/weapon-json-config.cpp::registerWeaponFromJson()`
  applies JSON values to an already-created definition; it does not currently
  construct and register an arbitrary new definition from a JSON key alone.
- `config/weapons.json` stores each definition's `slot` (Rocket Launcher is
  native slot 7 in the inspected checkout). `config/weaponsets.json` stores
  arrays of weapon IDs; their array positions are the logical hotbar positions.
  Those are different numbers with a conversion path, not a single slot value
  that should be copied everywhere.
- `src/terminal/weapon-commands.cpp::nativeSlotForCommunitySlot()` maps a
  logical position through the selected set to a weapon ID and then to its
  native definition slot. The server has corresponding mapping helpers in
  `src/network/server-gamemode.cpp` and resolves equip input in
  `src/network/server-packets.cpp::playerNativeSlotForEquip()`.
- The generic attack packet already identifies the definition through
  `weaponDefNetworkId`; `src/network/server-attack.cpp` resolves that ID but
  then validates `shooter.equippedSlot == def->slot`. Thus an attack does not
  authorize itself from the client's slot number, but equip/respawn state is
  still represented and compared using native slots. The present report is
  consistent with stale or missing equip state around a life transition; the
  selected journal does not prove which transition lost it.
- `reloadBuiltinWeaponsIfChanged()` polls the JSON file and rebuilds the
  existing built-in registry after a detected file change. Since registration
  still iterates the fixed constructor list, adding an arbitrary new JSON ID
  alone does not create a registered weapon. Source inspection is not proof
  that every JSON field, referenced model/sound/texture, or client/server
  definition revision reloads and agrees live; those require runtime acceptance.

This audit is source/config evidence, not a runtime proof that every configured
weapon takes this path. Re-audit the owners before implementation because the
repository may change.

WeaponDefinition
WeaponDefinition contains permanent weapon configuration.
It describes the rules of the weapon.
It does not contain current ammo, current cooldown, current reload progress, or other changing state.
Conceptual structure:
enum class FireType
{
    Hitscan,
    Projectile,
    Melee
};


enum class SpreadType
{
    None,
    FixedPattern
};


enum class TriggerType
{
    SemiAutomatic,
    Automatic,
};


struct AmmoDefinition
{
    bool enabled = true; // false means infinite ammo like for a sword or melee object


    int magazineSize = 1;
    int reserveSize = 0;


    float reloadDurationSeconds = 1.0f; // default, i think weapon changes this? 7 18 2026 
    int ammoConsumedPerShot = 1;
};


struct FireDefinition
{
    FireType type = FireType::Hitscan;
 TriggerType triggerType= TriggerType::SemiAutomatic;


 float fireDelaySeconds = 0.2f; // defualt again


    int shotCount = 1;


    SpreadType spreadType = SpreadType::None;
    float spreadDegrees = 0.0f;
};


struct HitscanDefinition
{
    bool enabled = false;


    float range = 1000.0f;
    float radius = 0.0f; // radius of hitscan beam, i think controlled by weapons.json or a similar hot-reloadable thing? 
};


struct ProjectileDefinition
{
    bool enabled = false;


    float speed = 40.0f; // all defaults
    float radius = 0.2f;
    float gravityScale = 1.0f; // this IS THE 1 PLACE THAT OWNS GRAVITY NOWHERE ELSE 


    bool bounceEnabled = false;
    float bounceRestitution = 0.5f;
    float friction = 0.2f;


    float maximumLifetimeSeconds = 10.0f;
};


struct MeleeDefinition
{
    bool enabled = false;


    float range = 2.0f;
    float radius = 0.5f;
    Shape shape = Shape::Block // shape block, shape sphere, shape elognated sphere, shape cylinder, shape cone... etc 7 18 2026
    float activeDurationTicks = 6.0f; // after this much ticks, instantly delete it
    Style style = Style::Godball // style hitbox, like smash, and style godball means, check if we're near a plauer, if we are, check if godball is touching them/intersecting them, if we are, check the speeed/force/impact/angle etc of the touch from this tick to prev tick, then do damage based on that force value, every tick we are intersecting them
};


struct DamageDefinition
{
    bool enabled = true;


    float directDamage = 0.0f;
    float bodyPartMultiplier = 1.0f; // default 1.0f, but for head, torso, legs etc, arms 
};


struct KnockbackDefinition
{
    bool enabled = false;


    float directForce = 0.0f;
    float selfForceMultiplier = 1.0f; // need different knockback values for X/Y (horizontal) and Z (up/down, Z is up in mimita)
};


struct ExplosionDefinition
{
    bool enabled = false;


    float radius = 0.0f;
    float damage = 0.0f;
    float knockbackForce = 0.0f;


    bool explodeOnImpact = false;
    bool explodeOnFuse = false;


    float fuseSeconds = 0.0f;
};


struct RecoilDefinition
{
    bool enabled = false;


    float strength = 0.0f;
};


struct WeaponEffectsDefinition
{
    std::string fireSound; // put relateive paths foe these
    std::string muzzleEffect;
    std::string projectileTrailEffect;
    std::string impactEffect;
    std::string explosionEffect; // call the single effect part system i think? for any effect, should just be 1 effect part that handles sounds and hitfx vfx and stuff, 
    std::string explosionSound;
};


struct WeaponDefinition
{
    std::string id; // stable identity, e.g. "revolver"; never a hotbar slot
    std::string displayName; // godball,revolver, shotgun, rocket launcher... 


    AmmoDefinition ammo;
    FireDefinition fire;


    HitscanDefinition hitscan;
    ProjectileDefinition projectile;
    MeleeDefinition melee;


    DamageDefinition damage;
    KnockbackDefinition knockback;
    ExplosionDefinition explosion;


    RecoilDefinition recoil;
    WeaponEffectsDefinition effects;
};

________________
Example weapon definitions
Revolver
fire type: hitscan
trigger type: semi automatic
shot count: 1
spread: none
magazine: 6
reserve: 1337
fire delay: 0.2 seconds
direct damage: enabled
knockback: enabled
recoil: enabled
projectile: disabled
melee: disabled
explosion: disabled
Shotgun
fire type: hitscan
trigger type: semi automatic
shot count: 15
spread: fixed pattern
magazine: configurable
reserve: configurable
direct damage: applied separately for every ray
knockback: accumulated from all confirmed pellet hits
projectile: disabled
melee: disabled
explosion: disabled
Grenade launcher
fire type: projectile
trigger type: semi automatic
shot count: 1
spread: none
magazine: 4
reserve: 1337
projectile speed: configurable
projectile gravity: enabled
projectile collision: sphere
projectile bounce: enabled
direct damage: optional
explosion: enabled
explosion on fuse: enabled
explosion on impact: configurable
knockback: enabled
recoil: enabled
Sword
fire type: melee
trigger type: semi automatic
shot count: 1
ammo: disabled
spread: none
projectile: disabled
hitscan: disabled
melee collision volume: enabled
direct damage: enabled
knockback: enabled
explosion: disabled
shotCount means how many attack traces or projectiles one trigger press creates.
For a shotgun, shotCount = 15 creates 15 hitscan rays.
For a grenade launcher, shotCount = 1 creates one projectile.
For a sword, shotCount = 1 creates one melee attack volume.
________________

## Mode-scoped execution types

Weapon execution type may be selected by the resolved mode weapon definition.
An override MUST apply consistently to client prediction and server authority
for the same match, without mutating the global definition used by other
modes. A mode that switches a hitscan firearm to physical projectiles retains
its authored damage, cadence, ammo, spread, and pellet count unless that mode's
contract explicitly changes them. A shotgun's pellets are independent
projectiles when its resolved mode definition selects projectile execution;
they are not rays with a projectile visual attached.

For TDM, the desired mode-scoped revolver and shotgun projectile contract is in
[`../gamemodes/teamdeathmatch.md`](../gamemodes/teamdeathmatch.md#tdm-fast-projectile-firearms).
That section is authoritative for TDM speeds, pellet count, isolation from
other modes, and human feel acceptance. Runtime proof must use the shared
attack/projectile/damage owners and correlate causal events by stable IDs; a
mode or weapon name alone is not sufficient proof that the projectile path
executed.

Decision log — 2026-12-13, issue `issue-0eb35083fb73`: allow a mode's resolved
weapon definition to choose execution type while preserving shared global
weapon definitions for unaffected modes. Rationale: the user requested
TDM-only fast projectile behavior for two firearms that other modes share. The
falsifiable check is a TDM projectile runtime run and a non-TDM hitscan control.

________________


Reload 
Ok so 
* 7 18 2026 this might not need to be in ths section?
* But
* All weapons 
* Auto relaod, when unequipped
* So,
* Reveolver boom boom boom!
* 6 in clip to 3 in clip
* Switch to shotgun = INSTANT start revovler auto reload in backgrund
* Then, when i equip it, it is fullt laoded again 
* Also, rocket launcher adn grenade launcher load 1 rocket/grenade at a time, like tf2 


Reload issue 7 22 2026
Ok so also
* 7 22 2026 
* The 
* There should be a single reload function
* Todo define it fullt here i dotn know what it looks like or where it is in the code
* I think ideally , write it in the google doc like the specifics treat this google doc like the super duper brain for mimita and then make the code match the doc as best it can, and if it cant then the doc is meesd up 
* But
* Reload has a issue


Important finding already visible
The spawn processing does this:
player.weaponRuntimes.clear();
Then rebuilds each runtime from the authoritative spawn entries:
reconcileAuthoritativeWeaponRuntime(
    mpContext,
    player,
    slot.weaponDefNetworkId,
    slot.magazineAmmo,
    slot.reserveAmmo,
    ...
);
That is reasonable only if:
1. Every weapon is present in the spawn packet.
2. Every network weapon ID maps correctly.
3. The reconciler creates the local runtime with both ammo values.
4. No later generic weapon initialization recreates it using defaults or zeroes.
5. A stale state revision cannot overwrite newer ammo.
The authoritative packet structures do contain separate magazine and reserve values, and reload results send both values back.
So the reserve ammo is probably being lost in one of these places:
server weapon initialization
spawn packet population
network-ID → weapon-ID mapping
authoritative runtime reconciliation
local runtime recreation
HUD reading the wrong runtime
fire confirmation applying incomplete state
Reload architecture: your intended rule is correct
There should be one canonical reload transition, conceptually:
ReloadResult tryStartReload(
    WeaponRuntime& runtime,
    const WeaponDefinition& definition,
    uint64_t currentTick,
    ReloadReason reason);
Both manual and automatic reload should call it:
tryStartReload(runtime, definition, tick, ReloadReason::Manual);
tryStartReload(runtime, definition, tick, ReloadReason::EmptyMagazine);
tryStartReload(runtime, definition, tick, ReloadReason::Unequipped);
Then one canonical completion function:
ReloadCompletionResult completeReload(
    WeaponRuntime& runtime,
    const WeaponDefinition& definition,
    uint64_t currentTick);
It should own all actual ammo math:
needed = magazineSize - magazineAmmo;
transferred = min(needed, reserveAmmo);


magazineAmmo += transferred;
reserveAmmo -= transferred;
No rocket-specific, grenade-specific, shotgun-specific, client-only, or server-only ammo-transfer formulas.
Your weapons specification already says all weapons should be configurations of shared reusable systems, not separate weapon implementations.


Aim system


Default: camforward
* Origin: muzzle barrel tip
* End: cam forward
* True parallel to cam forward, no farpoint
* I think this is like CS? Or tf2? Idk 
* But keep it like this 

When RMB arm pointing is enabled, the right arm's physical target must account
for the equipped weapon's measured grip-to-muzzle axis and weapon-to-arm
transform so the barrel points along camera forward. Apply the configured arm
rotation correction only when no valid weapon barrel axis is available;
applying it after solving the measured weapon frame would rotate an already
aligned weapon away from camera forward. Preserve additive recoil after the aim
target is solved.


Others but dont use 7 18 2026 
* Crosshair
   * The spot in world u click on is where ur shot goes
   * Like roblox, click on smth behind u = shoot behind u 
* Worldcrosshair
   * The spot from the muzzle tip to the spot on world that cam forward hits, that spot is where the gun bullet goes
   * But the corsshair is on that spot in the world
* Farpoint
   * 999999.0f away point
   * Not true parallel so it sucks 
WeaponRuntime
WeaponRuntime stores the changing state of one weapon owned by one player.
Conceptual structure:
struct WeaponRuntime
{
    int currentMagazineAmmo = 0;
    int currentReserveAmmo = 0;


    uint64_t nextAllowedFireTick = 0;
    uint64_t reloadCompleteTick = 0;


    bool isReloading = false;


    uint32_t nextAttackRequestId = 1;
    uint32_t nextConfirmedShotId = 1;
};
Example:
WeaponDefinition:
grenade launcher magazine size = 4


Player 1 WeaponRuntime:
current magazine ammo = 2
is reloading = false


Player 2 WeaponRuntime:
current magazine ammo = 4
is reloading = true
The definition is shared.
The runtime is unique for each player weapon instance.
________________


AttackRequest
When a client wants to fire/attack (with any weapon, even melee even godball), it sends an AttackRequest.
Conceptual structure:
struct AttackRequest
{
    uint32_t requestId;


    EntityId playerId;
    WeaponId weaponId;


    uint64_t clientSimulationTick;
    uint32_t inputCommandSequence;


    glm::vec3 aimOrigin;
    glm::vec3 aimDirection;


    glm::vec3 predictedMuzzlePosition;
};
The request contains intent.
The request identifies the client's predicted action and its time in the
input stream. Every weapon family predicts its local action and plausible
contact immediately. It may include bounded per-target contact/result claims
defined by
[`../networking/contact-authority.md`](../networking/contact-authority.md).
The server is a plausibility referee: it validates claims against mapped
historical state and adopts a valid predicted result as canonical. It does not
run a second independent trace whose small timing or interpolation differences
silently turn a client-visible hit into a miss. The shared damage owner still
applies the accepted result and publishes it to all clients. Client prediction
does not permanently write shared health, death, or score.
The client must never send these as authoritative outcome assertions:
I killed player 2
My grenade exploded here and damaged these players
It may send bounded predicted contact candidates for server validation under
the shared contact policy; a candidate is not an authoritative outcome.
Projectile and melee requests also carry their predicted launch/contact
candidate, stable IDs, actor generations, and mapped action/contact tick. The
server validates and confirms or corrects that candidate under the shared
contact policy; it does not defer all visible feedback until confirmation.
Request delivery and cooldown ordering follow
[`../networking/networking.md`](../networking/networking.md#weapon-request-ordering-under-server-load).
________________


Full grenade launcher flow
Phase 1: client input
On client simulation tick 1000:
Player presses attack.
The client reads the currently equipped weapon definition.
The client sees:
fire type = projectile
shot count = 1
projectile enabled = true
explosion enabled = true
The client performs lightweight prediction checks:
Does my predicted state say I am alive?
Does my predicted state say I have ammo?
Does my predicted state say the cooldown is finished?
Am I not currently reloading?
These checks are only for responsiveness.
The server will repeat the real checks.
If these lightweight checks pass, instantly spawn/do this request, for the client only, replicate to others later.
E.g. do knockback to self instantly, spawn projectile instantly, do explosions instantly for instant rocket launcher rocket jumping
________________


Phase 2: create the attack request
The client creates:
request ID: 481
weapon: grenade_launcher
client tick: 1000
aim origin: muzzle position
aim direction: normalized XYZ direction
predicted muzzle position: current weapon muzzle
The client sends this request to the server.
sendAttackRequest(request);

________________
Phase 3: instant client prediction
The client does not wait for the server response before showing immediate feedback.
The client immediately predicts:
temporary ammo decreases from 4 to 3
fire animation plays
muzzle flash appears
fire sound plays
recoil is applied
predicted grenade is spawned
The predicted grenade receives:
prediction owner: local client
source attack request ID: 481
position: predicted muzzle position
velocity: aim direction × projectile speed
The grenade begins moving immediately using the shared loose-object physics system.
THERE IS ONLY 1 SYSTEM LIKE THIS. THER IS NO OTHER ONES. CLIENT, AND SERVER, BOTH USE THIS SAME PHYSICS SIMULATION SYSTEM.
simulateLooseObject(
    predictedGrenade.state,
    predictedGrenade.physicsConfig,
    clientPhysicsWorld,
    fixedDeltaTime);
The predicted grenade may:
move
fall
collide
bounce
roll
reach its fuse time
However, its state is still predicted.
The client does not have final authority over damage or death.
________________


Phase 4: server receives request
The server receives attack request 481.
The server finds:
player
equipped weapon
weapon definition
authoritative weapon runtime
authoritative player state
The server validates:
Does the player exist?
Is the player connected?
Is the player alive?
Is grenade_launcher actually equipped?
Does the player have at least one ammo?
Was the weapon's authoritative cooldown complete at the validated action tick,
not merely at packet receive or processing time?
Is the player not already reloading?
Is request ID 481 new?
Is the aim direction finite and normalized?
Is the muzzle position reasonably close to the real player weapon?
Is the request recent enough?
If any important check fails, the server rejects the request.
If all checks pass, the server accepts it.
________________


Phase 5: server accepts the shot
The server updates authoritative weapon runtime:
authoritative ammo: 4 → 3
next allowed fire tick: validated action tick + fire delay
The server creates an authoritative projectile.
Todo 7 18 2026 can we make this naming more similar? Looseobject is a projectile, like, projectile fits within looseobject 
ProjectileEntity grenade =
    projectileSystem.spawnProjectile(
        grenadeLauncherDefinition,
        authoritativeMuzzlePosition,
        validatedAimDirection,
        playerId);
The authoritative grenade stores:
server projectile ID
owner player ID
source request ID 481
weapon definition ID
spawn tick
position
velocity
remaining fuse ticks
collision shape
bounce properties
explosion configuration
The server sends AttackConfirmed to all clients.
request ID: 481
server projectile ID: 9821
server spawn tick: 1001
authoritative position
authoritative velocity
authoritative ammo: 3

________________
Phase 6: local client reconciles prediction
The firing client receives confirmation for request 481.
Remember we alreadt fired and have knockback and stuff. Now we just have small corrections that are server authoritative. 7 18 2026 maybe? 
It searches for the predicted grenade whose source request ID is 481.
It finds the predicted grenade and associates it with server projectile 9821.
predicted projectile
        becomes
confirmed network projectile
The client compares:
predicted position
authoritative position


predicted velocity
authoritative velocity
If the difference is small:
smoothly blend toward server state
If the difference is large:
correct toward server state more aggressively
The client does not spawn a second visible grenade.
The existing predicted grenade is adopted by the authoritative projectile.
________________


Phase 7: other clients receive the shot
Other clients did not predict this grenade because they did not fire it.
When they receive AttackConfirmed, they create a replicated grenade:
server projectile ID: 9821
position: authoritative spawn position
velocity: authoritative spawn velocity
They simulate it locally using the same loose-object physics system.
AGAIN JUST 1 . THERE IS JUST 1 WE USE EVERWHERE EVERUONE USES THE SAME VALUE S
Dont hardcode new values dont make another function that is different for multiplayer vs local vs single vs  etc. just 1. Its jsut 1 that server/clients call.
This reduces bandwidth and produces smooth movement.
________________


Shared projectile physics
The server and clients use the same deterministic loose-object physics logic!!!!!!!!!!!!!!!!
The simulation function does not know whether it is running on a client or server.
LooseObjectStepResult simulateLooseObject(
    LooseObjectState& state,
    const LooseObjectConfig& config,
    const PhysicsWorld& world,
    float fixedDeltaTime);
It performs:
gravity
velocity integration
continuous collision sweep
collision response
bounce
friction
rolling
penetration prevention
sleep detection
It returns collision information.
struct LooseObjectStepResult
{
    bool collided;
    EntityId collidedEntity;
    glm::vec3 collisionPoint;
    glm::vec3 collisionNormal;
    float impactSpeed;
};
It does not:
send network packets
apply weapon damage
deduct ammo
decide whether the caller is authoritative
spawn visual effects
know what a grenade launcher is

________________
Server projectile simulation
The server simulates every active authoritative grenade every server tick.
Target server simulation rate:
60 simulation ticks per second
The projectile simulation may be 60 Hz even when network snapshots are sent less frequently.
Example:
server tick 1: simulate
server tick 2: simulate
server tick 3: simulate and send snapshot
server tick 4: simulate
server tick 5: simulate
server tick 6: simulate and send snapshot
The projectile is still simulated at 60 Hz.
Only the network transmission rate is lower.
________________


Melee weapons 
Continuous Physical-Contact Weapons
Purpose
Godball and Swordsword are not temporary melee hitboxes.
They are persistent physical weapon shapes whose motion and overlap with player body parts create damage and knockback.
Both weapons use one reusable system:
PhysicalContactWeaponSystem
There must not be separate systems such as:
GodballDamageSystem
SwordTouchDamageSystem
SwordHitboxSystem
Godball and Swordsword are different configurations of the same generic physical-contact weapon system.
The existing weapon architecture still applies:
WeaponDefinition
↓
generic weapon runtime
↓
shared physical-contact simulation
↓
predicted local feedback
↓
authoritative server damage and knockback
↓
generic confirmed contact event
↓
client reconciliation
The overall client/server rule remains unchanged:
client predicts immediate feedback
server owns real damage, knockback, health, death, and score

________________
1. Physical-contact weapon family
Add a generic weapon execution family:
enum class WeaponExecutionType
{
    Hitscan,
    Projectile,
    PhysicalContact
};
PhysicalContact means:
the weapon exists continuously
its shape moves through the world
its previous and current transforms are known
the system sweeps between those transforms
the system also checks current overlap
damage may occur every simulation tick while intersecting
Physical-contact weapons are not required to create a new AttackRequest every tick.
Equipping and controlling the weapon determines its physical transform.
The contact system evaluates its interaction every fixed gameplay tick.
________________


2. Shared physical-contact definition
Conceptual configuration:
enum class PhysicalWeaponShape
{
    Sphere,
    Capsule
};


enum class PhysicalWeaponWorldResponse
{
    NonBlocking,
    BlockingSlide
};


struct PhysicalContactWeaponDefinition
{
    bool enabled = false;
    bool alwaysActive = true;


    PhysicalWeaponShape shape =
        PhysicalWeaponShape::Sphere;


    PhysicalWeaponWorldResponse worldResponse =
        PhysicalWeaponWorldResponse::NonBlocking;


    float radius = 0.5f;


    // Used by capsule weapons.
    float capsuleLength = 0.0f;


    bool sweepBetweenTicks = true;
    bool damageEveryIntersectingTick = true;


    float minimumDamagePerTick = 5.0f;
    float relativeSpeedDamageScale = 1.0f;
    float angularSpeedDamageScale = 0.0f;
    float penetrationDamageScale = 0.0f;
    float maximumDamagePerTick = 100.0f;


    float knockbackScale = 1.0f;
    float maximumKnockbackPerTick = 100.0f;


    bool canDamageOwner = false;
    bool canDamageTeammates = true;
};
The exact field names may differ.
There must still be one configuration source and one implementation.
Do not hardcode Godball or Swordsword names inside the shared contact solver.
________________


3. Fixed-tick contact evaluation
Physical-contact weapons are evaluated at the fixed gameplay rate:
60 simulation ticks per second
For each weapon, store:
previous authoritative transform
current authoritative transform
previous predicted transform
current predicted transform
Each simulation tick performs:
1. Construct the weapon shape at the previous transform.
2. Construct the weapon shape at the current transform.
3. Build a conservative swept volume between them.
4. Broad-phase query nearby living player bodies.
5. Sweep against candidate body-part shapes.
6. Test current overlap at the final transform.
7. Deduplicate results for the same target body part and tick.
8. Calculate relative contact motion.
9. Produce one contact sample for each valid touched body part.
This handles both:
fast weapon movement that crosses a player between ticks
and:
a weapon that remains inside a player over several ticks
Do not rely only on the current-frame overlap.
That would allow tunneling.
Do not rely only on a sweep-entry event.
That would fail to apply continuous damage while the weapon remains intersecting.
________________


4. Contact episode
A continuous intersection between one weapon and one target is called a:
PhysicalContactEpisode
Example:
Godball starts intersecting Player 2 on tick 13.
It remains intersecting on ticks 14, 15, 16, and 17.
It stops intersecting before or during tick 18.
Represent the episode as:
start tick: 13
end tick: 18
damaging sample ticks: 13, 14, 15, 16, 17
Use a consistent half-open tick interval:
[startTick, endTick)
Therefore:
startTick = 13
endTick = 18
sampleCount = 5
This avoids ambiguity over whether the stopping tick itself dealt damage.
Conceptual identity:
struct PhysicalContactEpisodeKey
{
    EntityId weaponEntityId;
    EntityId ownerPlayerId;
    EntityId targetPlayerId;
    uint32_t targetSpawnGeneration;
    uint16_t targetTransformEpoch;
};
A body-part identifier may be stored inside episode samples rather than in the episode key, because one weapon may intersect several body parts during one continuous episode.
Each episode also has a stable server-created ID:
contactEpisodeId
This ID allows prediction, confirmation, deduplication, and correction.
________________


5. Contact sample per tick
The simulation still calculates the physical result every tick.
Conceptual sample:
struct PhysicalContactTickSample
{
    uint64_t simulationTick;


    BodyPartId bodyPart;


    glm::vec3 contactPoint;
    glm::vec3 contactNormal;


    glm::vec3 weaponPointVelocity;
    glm::vec3 targetPointVelocity;
    glm::vec3 relativeVelocity;


    float inwardSpeed;
    float tangentialSpeed;
    float angularContribution;
    float penetrationDepth;


    float calculatedDamage;
    glm::vec3 calculatedImpulse;
};
The server does not need to transmit every raw field.
These samples describe how the authoritative total was calculated.
________________


6. Relative force and damage
Damage is based on relative physical interaction, not merely on weapon ownership.
At the contact point:
relativeVelocity =
    weaponPointVelocity
    - targetPointVelocity;
The inward component is conceptually:
inwardSpeed =
    max(
        0.0f,
        dot(relativeVelocity, -contactNormal)
    );
For rotating weapons, the velocity at the contact point must include angular motion:
weaponPointVelocity =
    weaponLinearVelocity
    + cross(
        weaponAngularVelocity,
        contactPoint - weaponCenter
    );
Conceptual per-tick damage:
damage =
    minimumDamagePerTick
    + inwardSpeed * relativeSpeedDamageScale
    + angularContribution * angularSpeedDamageScale
    + penetrationDepth * penetrationDamageScale;
Then:
damage *= bodyPartMultiplier;
damage = clamp(
    damage,
    minimumDamagePerTick,
    maximumDamagePerTick
);
Exact values remain configurable.
Godball is intentionally extremely powerful.
It may have a minimum damage of approximately:
5–10 damage per intersecting tick
before additional force scaling.
Because players normally have approximately 100 health, sustained Godball intersection should kill very quickly.
That is intended.
________________


7. Continued overlap
A weapon may already be internally overlapping a target body part.
The solver must still calculate a useful contact direction.
Preferred evidence order:
1. Current overlap penetration normal.
2. Sweep contact normal from previous to current transform.
3. Weapon-center motion toward the body-part center.
4. Relative contact-point velocity.
5. Stable fallback from the previous valid episode normal.
Do not use a random normal.
Do not allow floating-point noise to reverse knockback direction every tick.
If relative motion is almost zero, the configured minimum damage may still apply.
This preserves the intended behavior:
holding Godball inside a player remains damaging every tick
Force-scaled damage and knockback may be smaller when there is little relative motion, but minimum damage still applies.
________________


8. Godball definition
Godball uses:
shape: sphere
world response: non-blocking
player response: overlap damage and knockback
always active: yes
damage every intersecting tick: yes
continuous sweep: yes
Godball is an engine-created sphere represented by:
center point
radius
previous center
current center
It is not required to use a visible mesh for collision.
World interaction
Godball does not collide with world geometry.
It passes through:
walls
floors
ceilings
map objects
World geometry does not stop, slide, bounce, or redirect Godball.
Player interaction
Players still collide with its damaging influence.
More precisely:
Godball itself is not physically blocked by players.
Godball detects player-body intersection.
Godball applies damage and force to the player.
The contacted player may be knocked away.
Godball continues on its existing path.
Fast motion uses a swept sphere from the previous center to the current center.
Current overlap uses a sphere-versus-body-part query.
________________


9. Swordsword definition
Swordsword uses:
shape: capsule along blade
world response: blocking slide
player response: overlap damage and knockback
always active: yes
damage every intersecting tick: yes
continuous sweep: yes
The capsule is defined from the actual blade transform.
Conceptually:
capsule point A = blade base
capsule point B = blade tip
capsule radius = configured blade thickness
Do not use:
distance from sword owner
distance from player root
temporary attack box
owner-centered radius
World interaction
Swordsword is a physical world object.
When the blade collides with a wall:
the blade cannot pass through the wall
the weapon stops at contact
remaining motion slides along the surface
the collision affects the wielder’s movement
The collision response must use sweep-and-slide or a semantically equivalent continuous collision method.
The sword is approximately twice the size of the player, so collision with map geometry is a major gameplay interaction rather than only a visual adjustment.
Player interaction
Swordsword is always damaging.
Damage may result from:
swinging the sword into someone
running into someone
falling onto someone
being knocked into someone
another player falling onto the blade
holding the blade inside someone
rotating while intersecting someone
There is no required attack-active window.
Attack input may control animation or weapon movement, but it does not enable or disable damage.
________________


10. Broad-phase performance
Do not compare every physical weapon against every body part of every player every tick.
Use a broad phase:
previous weapon shape
+
current weapon shape
↓
conservative swept AABB
↓
spatial query for nearby players
↓
detailed body-part checks only for candidates
Possible spatial structures:
uniform spatial grid
BVH
dynamic AABB tree
existing world/entity broad phase
For a small match, a simple bounded spatial grid is acceptable.
The broad phase must not alter gameplay results.
It only reduces the candidate set.
Candidate filtering
Before detailed tests, reject:
dead players
wrong lifecycle
disconnected players
owner when self-damage is disabled
teammates when friendly damage is disabled
players outside swept bounds
Detailed checks then operate against:
head
torso
arms
legs
other configured body-part shapes

________________
11. Client prediction
The local client predicts physical contact every 60 Hz using the same shared contact solver.
For every predicted damaging sample, the client may immediately show:
one hitmarker
one hit sound
one damage number
one impact effect
one brief target reaction
predicted knockback presentation
Therefore, a five-tick intersection may intentionally produce:
five very fast hitmarkers
five very fast hit sounds
five predicted impact effects
This is desired.
It should feel extremely rapid and satisfying.
The presentation system may apply safety limits to avoid audio clipping, but it must preserve the perception of one rapid hit per damaging tick.
Possible presentation handling:
allow every tick event
slightly vary pitch
slightly vary volume
limit only pathological duplicate playback
Do not collapse local predicted hit feedback into one slow hitmarker.
Prediction ownership
The local client may predict:
contact detection
per-tick damage number
per-tick hitmarker
per-tick hit sound
per-tick visual reaction
temporary target knockback presentation
The local client does not own:
confirmed health
confirmed death
confirmed score
authoritative remote-player movement
final damage total
final knockback total

________________
12. Server authority
The authoritative server evaluates the same physical-contact simulation at 60 Hz.
The server owns:
whether contact existed
episode start tick
episode end tick
body parts contacted
damage for each tick
total damage
knockback for each tick
total impulse
health
death
score
The client never sends:
I intersected Player 2 for five ticks
I dealt 100 damage
I killed Player 2
The client may report or replicate weapon transforms and control intent according to the generic network architecture.
The server reconstructs and validates physical contact from authoritative weapon and player state.
________________


13. Network batching
The server must not send one reliable confirmed-damage event for every intersecting tick.
The server still simulates and applies authoritative damage every tick.
Network confirmation is aggregated by contact episode.
Example:
started intersecting: tick 13
last damaging tick: tick 17
stopped intersecting: tick 18
The server sends one episode confirmation:
contact existed during [13, 18)
five authoritative damage samples
total confirmed damage
total confirmed impulse
Conceptual packet/event:
struct PhysicalContactEpisodeConfirmed
{
    uint64_t contactEpisodeId;


    EntityId weaponEntityId;
    EntityId ownerPlayerId;
    EntityId targetPlayerId;


    uint32_t targetSpawnGeneration;
    uint16_t targetTransformEpoch;


    uint64_t startTick;
    uint64_t endTickExclusive;


    uint16_t sampleCount;


    float totalDamage;
    glm::vec3 totalImpulse;


    uint32_t bodyPartMask;


    float minimumTickDamage;
    float maximumTickDamage;


    bool targetDied;
};
Exact serialization should remain compact.
The server may include compressed per-tick information when required for accurate reconciliation, but it must not send five separate reliable events for a five-tick episode.
________________


14. Open episode updates
Waiting until contact ends could delay confirmation during a long intersection.
Therefore, the server may send bounded cumulative episode updates.
Example:
episode starts at tick 13


server sends cumulative update at tick 16:
[13, 16)
3 samples
total damage so far


contact continues


server sends final update at tick 18:
[13, 18)
5 total samples
final total damage
episode closed
Updates use the same:
contactEpisodeId
Each update contains cumulative totals or a clearly defined non-overlapping tick range.
Do not accidentally apply earlier confirmed damage twice.
Preferred semantics:
cumulative totals
+
latest confirmed endTickExclusive
The client stores the last confirmed cumulative state and applies only the difference.
Possible update frequency:
10–20 Hz
while simulation remains:
60 Hz
This limits bandwidth without delaying long contacts until they end.
________________


15. Prediction reconciliation
The local client records predicted samples by:
predicted contact episode
target
body part
simulation tick
predicted damage
predicted impulse
When confirmation arrives, match by:
owner
weapon entity
target lifecycle
contact episode
tick range
Compare:
predicted start tick
authoritative start tick


predicted end tick
authoritative end tick


predicted sample count
authoritative sample count


predicted total damage
authoritative total damage


predicted total impulse
authoritative total impulse
Exact or near match
adopt confirmation
do not replay hitmarkers
do not replay hit sounds
update confirmed totals silently
Small disagreement
preserve predicted presentation
quietly correct damage total
quietly correct knockback
Meaningful disagreement
Show the existing server-correction/disagreement effect.
Examples:
client predicted five contact ticks
server confirmed three


client predicted torso contact
server confirmed arm contact


client predicted 80 damage
server confirmed 35


client predicted contact
server confirmed none
Do not play all confirmed hit effects again after already showing predicted effects.
Completely missing local prediction
For observers or missed prediction:
play confirmed effects based on the episode sample count
Presentation may reproduce a rapid burst representing the confirmed tick count.
________________


16. Episode lifecycle
An episode starts when:
no active episode existed for this weapon/target
and
a valid damaging sweep or overlap occurs
An episode continues when:
the same weapon and target remain in valid contact
on the next simulation tick
An episode ends when:
no valid damaging contact exists for that tick
the target dies
the target respawns
the weapon is unequipped
the weapon is destroyed
the owner disconnects
the lifecycle changes
an authoritative teleport invalidates the contact
A later intersection creates a new episode ID.
Do not reuse the prior episode merely because the same weapon hits the same player again later.
________________


17. Multiple body parts
One weapon may intersect more than one body part in one tick.
The system must avoid accidental duplicate full damage.
Choose a configurable policy.
Recommended initial policy:
calculate every body-part sample
select the highest-priority or highest-damage sample for base damage
use all valid contacts to calculate stable impulse direction
record a body-part mask for presentation
Alternative weapons may explicitly allow multi-part damage.
Do not silently multiply full damage because the same sphere overlaps:
torso
arm
head
during one tick unless the weapon definition intentionally enables that behavior.
Godball and Swordsword should initially apply at most one base damage sample per target per tick.
The selected body-part multiplier should come from the strongest valid contact for that tick.
________________


18. Knockback batching
Authoritative knockback is calculated each tick.
Each tick produces:
glm::vec3 tickImpulse;
The server applies the impulse to the target’s shared movement external-impulse state at the correct simulation phase.
The network episode accumulates:
totalImpulse += tickImpulse;
The confirmation event carries the accumulated impulse for reconciliation.
Do not wait until the episode ends to apply server-authoritative knockback.
The target must move physically during the contact episode.
Only the network confirmation is batched.
Simulation is not batched.
________________


19. Universal movement reset
Every valid Godball or Swordsword physical contact is also a generic movement contact.
It must feed:
MovementContactKind::Weapon
through the shared movement-contact reset system.
Therefore, touching either weapon restores:
air jump
dash
down dash
freeze availability
future touch-reset abilities
This contact reset must be deduplicated by lifecycle and contact episode/tick identity.
It must not erase the knockback impulse produced by the weapon.
________________


20. Hitscan clarification
Revolver and Shotgun both use the exact muzzle tip as the ray origin.
origin = current weapon muzzle-tip transform
direction = normalized camera-forward direction
The direction is parallel to camera forward.
It does not aim toward a far point.
It does not begin at the camera.
If the muzzle is inside or behind blocking world geometry:
the shot is blocked immediately
Every shotgun pellet begins from the same muzzle origin.
Every pellet:
has its own deterministic spread direction
traces independently
stops at the first world or player-body hit
uses the hit body-part multiplier
contributes its own damage
contributes its own knockback
does not pierce
A shotgun trigger press still produces one generic AttackRequest.
The deterministic seed reconstructs all pellet directions on the server.
For one trigger and one target, shotgun damage is one aggregate result per
fixed tick: sum every pellet that actually hit that target, then show exactly
one damage number. Per-pellet blood and impact effects are allowed; per-pellet
zero damage numbers are not.

Third-person parallax is intentional and must be preserved. The shot begins at
the actual weapon muzzle tip, not the camera. Keeping the ray parallel to camera
forward while offset to the muzzle means a target near a corner can be blocked
or missed by the gun itself. That is the desired emergent behavior, not a bug.
Do not move the hitscan origin to the camera or aim the ray at a far point.
________________


21. Networking rule
Do not add weapon-specific packet types such as:
GodballContactPacket
SwordTouchPacket
SwordDamagePacket
GodballDamageTickPacket
Use generic events:
AttackRequest
PhysicalContactEpisodeConfirmed
DamageConfirmed
KnockbackConfirmed
MovementContact
or an equivalent smaller generic vocabulary.
The server reads WeaponDefinition to determine:
sphere or capsule
blocking or non-blocking
minimum damage
force scaling
knockback scaling
always active
continuous tick damage
Godball and Swordsword are configurations, not network architectures.
________________


22. Required deterministic tests
Add tests for:
Godball tunneling
previous sphere is before target
current sphere is past target
neither endpoint overlaps
sweep crosses torso
contact sample exists
Godball continuous overlap
starts tick 13
continues ticks 14–17
ends tick 18
episode is [13, 18)
sample count is 5
Godball minimum damage
very low relative speed
valid overlap
minimum damage still applies
Godball world pass-through
sphere crosses wall
transform is not blocked
player behind wall may only be contacted according to the intended player/world occlusion rule
The initial intended rule should be documented explicitly.
Swordsword world collision
capsule sweeps into wall
blade stops at contact
remaining motion slides along wall
wielder receives the intended movement response
Swordsword player contact
no attack input
player runs blade into target
damage occurs
Player falls onto sword
sword almost stationary
target has relative velocity into blade
damage and knockback occur
Rotation
blade center barely translates
blade rotates quickly through target
angular contact velocity produces damage
Body-part selection
multiple parts overlap in one tick
one configured base-damage sample applies
correct strongest body-part multiplier selected
Episode batching
five server damage ticks
one final episode confirmation
sampleCount = 5
startTick = 13
endTickExclusive = 18
Cumulative updates
update one confirms [13, 16)
final confirms [13, 18)
client applies only newly confirmed difference
Predicted feedback
five predicted contact ticks
five local hitmarker events
five local hit-sound events
one network episode confirmation
no duplicated confirmed presentation
Server disagreement
client predicts five samples
server confirms three
health uses server total
correction feedback occurs
predicted hit effects are not replayed
Lifecycle
episode begins
target dies or respawns
episode closes
old episode update cannot affect new life
Movement contact
weapon contact applies knockback
weapon contact restores touch-reset abilities
reset does not erase applied impulse

________________
23. Main rule
Godball and Swordsword use the same continuous physical-contact simulation.
Their important differences are configuration:
Godball:
sphere
non-blocking world response
always damaging
passes through geometry
high minimum tick damage


Swordsword:
capsule along blade
blocking-slide world response
always damaging
collision affects wielder movement
The physical simulation runs every 60 Hz tick.
The local client predicts one satisfying feedback event per damaging tick.
The server applies authoritative damage and knockback every tick.
The server batches confirmation by contact episode rather than sending one reliable damage event per tick.
For an episode:
started at tick 13
stopped at tick 18
the server confirms:
contact interval [13, 18)
five damaging samples
full authoritative damage
full authoritative impulse
body-part information
death result if applicable
There is one shared system, one server-authoritative result, and no weapon-specific networking path.


Grenade fuse flow
The server stores the grenade spawn tick.
Example:
spawn tick = 1001
fuse duration = 180 ticks
At server tick 1181:
current tick - spawn tick >= fuse duration
The server creates an authoritative explosion event.
Explosions use the shared physical impact/damage owners rather than a separate
weapon-specific path. Actor damage and knockback are resolved by the shared
contact/damage resolver; world destruction is resolved by the single persistent
destructible-world entry point. See
`docs/specs/destructible-world/destructible-world.md` section 71.5 and
`## Shared world-impact and explosion profiles` below.
ExplosionEvent explosion =
    explosionSystem.createExplosion(
        projectile.position,
        projectile.ownerPlayerId,
        projectile.weaponDefinition.explosion);
The server then destroys the authoritative grenade.
________________


Explosion damage flow
The explosion system receives:
position
radius
maximum damage
maximum knockback
damage falloff rules
knockback falloff rules
owner player ID
It finds entities inside the radius.
std::vector<EntityId> targets =
    physicsWorld.querySphere(explosion.position, explosion.radius);
For every possible target, the server checks:
Is it damageable?
Is it alive?
How far is it from the explosion?
Is there blocking world geometry?
What is the damage falloff?
What is the knockback falloff?
Is this the firing player?
Does self-damage use a different multiplier?
For each valid target, the server creates damage and knockback commands.
DamageCommand:
source player
target player
weapon ID
projectile ID
damage amount
damage position
damage direction


KnockbackCommand:
target player
impulse direction
impulse strength
source position

________________
Example of damaging another player
The grenade explodes at:
X: 20
Y: 4
Z: 10
Player 2 is two meters from the explosion.
The explosion radius is six meters.
The server calculates:
distance fraction = 2 / 6
damage multiplier = approximately 0.67
Suppose maximum damage is 120.
damage = 120 × 0.67
damage = approximately 80
The server checks line of sight.
If the explosion is not blocked:
Player 2 health: 100 → 20
The server also calculates knockback:
direction =
normalize(player position - explosion position)


impulse =
direction × calculated knockback force
The server applies the authoritative knockback to Player 2.
The server sends an ExplosionConfirmed event to clients.
________________


ExplosionConfirmed
Conceptual packet:
struct ExplosionConfirmed
{
    uint32_t explosionId;
    uint32_t projectileId;


    EntityId ownerPlayerId;


    glm::vec3 position;


    uint64_t serverTick;


    std::vector<DamageResult> damageResults;
    std::vector<KnockbackResult> knockbackResults;
};
Clients use this event to:
play explosion visual
play explosion sound
remove the projectile
show confirmed hitmarkers
update confirmed health
apply or reconcile knockback
show death if the server confirmed death

________________
Predicted grenade explosion
The local client may predict the grenade fuse or impact so the explosion appears immediately.
The client may predict:
explosion particle
explosion sound
camera shake
temporary self-knockback
- later we will validate on server, and smooth quiet correction.
- which should be fine BECASUE SERVER AND CLIENT BOTH USE THE EXACT SAME FUNCTIONS
temporary hitmarker
But the client must mark this explosion as predicted.
In fact we should do the server-disagreement effect in some form to show that this is unconfirmed. But still do instant reactions
It does not permanently apply:
confirmed damage
confirmed death
confirmed score
confirmed projectile destruction
confirmed remote-player knockback
When the server confirmation arrives:
matching predicted explosion exists:
    adopt it
    avoid replaying duplicate effects
    correct damage and knockback


no matching prediction exists:
    spawn the confirmed explosion normally
If the server rejects the predicted explosion:
remove or fade incorrect predicted effects
restore predicted ammo
restore predicted cooldown if needed
correct projectile state
show server disagreement feedback when useful

________________
Attack rejection flow
The server may reject request 481 because:
no ammo
cooldown active
player dead
wrong weapon equipped
        - but if ur switcing weapons, like , u fired at tick 481, and u had gernade launcher equipped, but now at tick 501 u haev shotgun equipped, it doesnt reject just bc u haev shotgun equipped, it checks what uhad at that specific tick
duplicate request
        - todo , do this client, so we dont eat ammo and client shoots 15 times on their screen but sevrver only accpets 3 times, 
invalid direction
invalid muzzle position
request too old
The server sends:
struct AttackRejected
{
    uint32_t requestId;
    AttackRejectReason reason;


    int authoritativeAmmo;
    uint64_t authoritativeNextFireTick;
};
The client then:
finds predicted attack 481
removes or fades its predicted grenade
restores ammo to authoritative value
restores cooldown to authoritative value
corrects any predicted state
The client should not repeatedly subtract and refund ammo every few ticks.
One trigger press creates one unique request.
That request is either:
pending
confirmed
rejected
It must not be sent as a new shot every simulation tick while waiting for confirmation.
________________


Projectile snapshots
The server periodically sends projectile snapshots.
struct ProjectileSnapshot
{
    uint32_t projectileId;


    uint64_t serverTick;


    glm::vec3 position;
    glm::vec3 velocity;
    glm::vec3 angularVelocity;


    bool sleeping;
};
Clients compare their locally simulated projectile with the server snapshot.
For small errors:
smooth correction
For medium errors:
faster correction
For major errors:
snap or rebuild from authoritative state
Clients should not overwrite smooth projectile movement every render frame with raw network positions.
Network state is used as a correction target, not as the only source of visible movement. 7 18 2026 todo i dont understand this 
________________


Important IDs
Every attack needs a client-created request ID.
Every accepted projectile needs a server-created projectile ID.
Every explosion needs a server-created explosion ID.
Example:
attack request ID: 481
server projectile ID: 9821
server explosion ID: 15502
These IDs allow the game to match:
predicted attack
confirmed attack
predicted projectile
authoritative projectile
predicted explosion
authoritative explosion
Without IDs, the client cannot reliably determine whether a network event is:
a confirmation
a duplicate
a correction
a completely different shot

________________
System ownership
Client owns
raw attack input
camera response
instant recoil
instant muzzle flash
instant fire sound
predicted ammo display
predicted cooldown display
predicted projectile visuals
predicted local knockback
predicted explosion effects
Server owns
whether the attack was accepted
authoritative ammo
authoritative cooldown
authoritative projectile existence
authoritative projectile position
authoritative collision
authoritative fuse timing
authoritative explosion
authoritative damage
authoritative knockback
authoritative health
authoritative death
authoritative score
Both simulate
projectile movement
gravity
collision prediction
bounce
friction
fuse countdown
Both use the same simulation code.
The server result wins when they disagree.
Clientn predicts grenade is lower than the server predicts = small correction next tick to where it actually is according to server, linear smooth interpolation.


Client predicts grenade is on the other side of the map = snap correction to where it actually is according to server, linear again
________________


Main rule
A weapon definition never contains network-specific behavior such as:
grenade launcher sends packet X
rocket launcher sends packet Y
shotgun sends packet Z
All weapons send the same generic attack request.
The server reads the weapon definition and selects the correct reusable execution path.
switch (definition.fire.type)
{
case FireType::Hitscan:
    hitscanSystem.execute(...);
    break;


case FireType::Projectile:
    projectileSystem.spawn(...);
    break;


case FireType::Melee:
    meleeSystem.execute(...);
    break;
}
Optional behaviors are then applied from configuration.
if (definition.explosion.enabled)
    projectile.attachExplosion(definition.explosion);


if (definition.projectile.bounceEnabled)
    projectile.attachBounce(definition.projectile);


if (definition.knockback.enabled)
    impact.attachKnockback(definition.knockback);
There should be no grenade-launcher-specific networking path.
There should only be:
generic attack request
generic server validation
generic projectile creation
generic shared physics
generic impact event
generic explosion event
generic damage
generic knockback
generic replication
The grenade launcher is simply one configuration that activates those systems.

**Decision confirmed 2026-12-13:** this shared request contract applies to every
weapon and authored action, including melee swings, SwordSword lunge/move-set
actions, and NPC attacks selected by Luau. The weapon or move definition is
request data; it does not select a new packet or per-weapon server handler.
The server validates the equipped item identity and action tick, then routes
the request through the existing reusable execution component. Player input and
NPC Luau actions use the same route. A continuous-contact weapon may also send
contact samples through the common melee contact-batch path, which is separate
evidence for physical overlap and uses the shared referee/damage path; it does
not create a Chainsaw-, Mace-, or SwordSword-specific attack protocol. See
`docs/specs/networking/networking.md` §45 and
`docs/specs/weapons/melee/melee-weapons.md`.

# User-reported Godball and HAFS follow-up (2026-10-16)

## Weapon document map

- **Bloodtest projectile firearms:** shared ballistic and networking contract
  in [`projectile-firearms.md`](projectile/projectile-firearms.md), with
  individual specs for [AK-47](projectile/ak47.md),
  [M4A1](projectile/m4a1.md), [FAMAS](projectile/famas.md),
  [Desert Eagle](projectile/desert-eagle.md),
  [Judgment](projectile/judgement.md), [Glock 17](projectile/glock-17.md),
  [sawed-off double-barrel](projectile/sawed-off-double-barrel.md),
  [AA-12](projectile/aa12.md), and [Uzi](projectile/uzi.md).
- **Momentum-driven two-handed melee:** shared contract in
  [`momentum-two-handed.md`](melee/momentum-two-handed.md), with the proposed
  [bat](melee/bat.md) weapon contract.

- **Godball:** this file, §8 above. It is explicitly a sphere that passes
  through world geometry while sweeping and damaging overlapping player bodies.
- **SwordSword:** this file, §9 above, plus
  [`swordsword.md`](melee/swordsword.md) for its user-reported model, move-set,
  damage, and collision issues.
- **Spy Knife:** [`melee-weapons.md`](melee/melee-weapons.md), especially §§4–9 for
  behavior, damage, networking, and reported failures.
- **HAFS:** [`hafs.md`](melee/hafs.md), a new draft source audit because HAFS is a
  separate configured weapon and does not inherit Godball's rules.

The user reports that Godball and HAFS need further work. The current spec
already contains detailed physical-contact contracts for Godball and a shared
contact model for Godball/Swordsword; that does not prove the current build
meets them. `HAFS` is a separate configured weapon (`config/weapons.json`,
weapon ID `hafs`) and should be investigated through its own definition and
runtime path rather than assumed to inherit Godball behavior.

For each weapon, compare the exact current weapon definition, collision/attack
path, server-authoritative damage, movement/force, and visible presentation
with the existing requirements in this document. Capture concrete expected
versus actual behavior before changing values or sharing behavior. Do not
rewrite Godball's intentional world pass-through rule as part of generic
weapon collision work.

## Local primary-action readiness feedback (2026-10-26)

The local weapon attempt reports a distinct readiness rejection for empty
clip, reload, or weapon-owned cooldown. The shared HUD uses that result for
the dry-fire crosshair feedback specified in `docs/specs/gui/guiv2.md`.
Successful actions and wider gameplay/input gates do not report a weapon
readiness rejection. This is client presentation; it does not alter attack
requests or server authority.

## Contact and projectile shape roadmap (2026-10-29)

All weapons share the contact/damage contract in
`docs/specs/networking/contact-authority.md`.

Current geometry:

- hitscan: ray or swept beam vs body-part boxes/capsule
- projectile: swept sphere/capsule vs world triangles and actor capsules
- melee: capsule or authored OBB vs target body volume
- deathball: swept sphere with actor/world pass-through

Future geometry:

A projectile may become an arbitrary `.glb` mesh. The intended path is:

- `projectile_shape: "mesh"`
- transformed projectile triangles cached once per tick
- BVH broadphase against world and actor collision meshes
- swept triangle-vs-triangle narrowphase
- contact point/normal fed into the shared `ContactCandidate`
- no per-query allocations in the fixed 60 Hz path
- opt-in per weapon because mesh collision is expensive

Melee may use the same mesh-vs-mesh path later. Until then, authored boxes and
capsules are the supported melee damage geometry. Mesh collision must not create
a new damage formula or a second authority path.
## Initial spawn equip policy (2026-10-29)

A new game starts with empty hands. The server publishes an empty equipped
weapon id and native slot `0` on the initial spawn. The client also boots with
slot `0` instead of restoring the last saved hotbar slot.

Respawns may preserve the previous equipped item when it is still owned and
allowed, then fall back to the role's documented starting weapon. NPC loadouts
keep their own `startingWeapon` path.
## Explosion shockwave render configuration (2026-10-29)

The rocket/grenade explosion shockwave is configured per weapon in
`config/weapons/<weapon>/config.json` under `render.explosion`:

- `shockwaveModel`: authored model path used when no texture is configured.
- `shockwaveTexture`: custom relative PNG path. When non-empty, this PNG is
  rendered as a surface-aligned quad and takes precedence over the model.
- `shockwaveLifetimeSeconds`: effect lifetime.
- `shockwaveStartRotationDeg` / `shockwaveEndRotationDeg`: start/end rotation
  around the surface normal.
- `shockwaveStartScale` / `shockwaveEndScale`: start/end size.
- `shockwaveStartAlpha` / `shockwaveEndAlpha`: start/end opacity.
- `shockwaveRandomRotationMinDeg` / `shockwaveRandomRotationMaxDeg`: when the
  range is positive, each spawned shockwave gets an independent random start
  and end rotation within the range.

The legacy `shockwaveScale` value remains the fallback when start/end scale are
omitted. The renderer logs one `explosion.shockwave.spawn` event per spawned
shockwave with the resolved texture/model, rotation, scale, alpha, and lifetime.
## Per-weapon right-arm ragdoll melee mode (2026-10-30)

Melee weapons may opt into a right-arm-only physical mode under
`components.melee.arm_ragdoll` in `config/weapons/<weapon>/config.json`.
It is off by default and does not change other weapons.

When enabled:

- only the right arm is physically simulated; the other limbs keep their
  authored/procedural animation pose;
- LMB held drives the same shared ragdoll arm-extend motor used by ragdoll
  mode (`config/ragdoll.json` `arms`): the arm steers its actual
  shoulder-to-hand axis toward camera forward using `extend_strength` and
  `extend_max_speed`, and may telescope using `max_stretch` and
  `stretch_force`;
- LMB released keeps a weak camera-forward follow scaled by
  `weak_look_strength`; the weak motor falls off at high angular speed so
  follow-through is preserved;
- the right-arm rotation limits come from `config/ragdoll.json`
  `attachments.rightArm.rotation_limit_deg`, as in ragdoll mode. Limits are
  skipped while the arm is actively extending and applied after release;
- the fixed melee action animation and cooldown do not start; damage comes from
  the same continuous weapon-contact claim path used by physical melee;
- the weapon model, weapon collision capsule, and damage geometry follow the
  physical right-arm skeleton transform;
- chainsaw LMB hold also drives rev decay; release lets the rev multiplier
  decay using `revDecayTicks`.

Tunable fields use the same names and meanings as the ragdoll arm motor:

- `extend_strength`, `extend_max_speed`
- `max_stretch`, `stretch_force`
- `weak_look_strength`
- `angular_damping`, `gravity_scale`
- `world_collision`, `self_collision`
- `capsule_radius`, `capsule_half_height`, `capsule_offset`
- `aim_rotation_degrees` rotates the extend target direction

Saving any of these fields hot-reloads the per-weapon arm configuration and
re-applies it to the active right arm without a rebuild or respawn.

The right-arm pose is replicated with
`RAGDOLL_NET_ARM_RAGDOLL` so remote clients and the authoritative server use
the same limb pose for contact. Server damage remains owned by the shared
contact resolver; this mode does not add a second damage path.

## Shared world-impact and explosion profiles (2026-10-30)

**Current status (2026-10-31): map destruction is disabled by default**
(`config/destructible-world.json` `world.enabled: false`). These profiles remain
the re-enable contract for world geometry; weapon damage, knockback, and
projectile behavior continue to work normally. See
`docs/specs/destructible-world/destructible-world.md` section 72.

Every damaging weapon participates in world destruction through the single
persistent entry point in
`docs/specs/destructible-world/destructible-world.md` section 71. There is no
weapon-specific wall-damage path.

Physical values only:

```text
mass_kg
density_kg_m3
diameter_m / radius_m
speed_mps
penetration_m
shape
```

No arcade energy/radius multiplier is used. Extreme behavior comes from extreme
physical values. An apple-sized object with 100,000 times ordinary density has a
correspondingly enormous mass, and the ordinary physics produces the result.

The `cut_energy_scale` and `cut_radius_scale` fields are removed. They are
replaced by the physical profile.

### Inheritance

Shared defaults and named profiles live in
`config/weapons/masterlist/weapon-masterlist.json`:

```text
world_impact_defaults
world_impact_profiles
```

Resolution order:

```text
built-in source defaults
    < master world_impact_defaults
    < named world_impact_profile
    < weapon world_impact override
    < melee action world_impact override
```

A weapon references a profile and overrides only its unique values. This is the
scalable path for a very large community weapon library.

### Sources

- Hitscan resolves one physical impact per pellet.
- Projectile uses its configured mass/density/size/speed/penetration.
- Melee uses measured weapon-shape speed plus the weapon/action physical mass.
  A world-impact cooldown prevents a caught weapon from cutting every tick.
- Explosion uses explosive energy/mass plus a radial contribution with distance
  falloff, occlusion, and a bounded number of map solids per blast.

The actor damage/knockback rules remain the shared contact/damage resolver. The
physical profile drives world destruction; creators who want physically
consistent actor knockback should align the contact/knockback values with the
same mass and speed.

### Tuning examples

```text
weak knife        -> low mass, low speed, small radius, small penetration
revolver          -> small fast bullet, small hole
shotgun           -> many small pellets, many small holes
rocket            -> heavy fast projectile + large explosive energy + radial blast
mace              -> deliberately huge mass/density so it cuts easily
foundation floor  -> extreme material threshold/resistance
```

The only legitimate way to make a weapon "arcade heavy" is to author heavy
physical values. The only legitimate way to make a material tough is to author
tough material values.

## Seated actor weapon use (2026-11-03)

Weapons remain owned by the existing weapon, aim-body, muzzle, contact,
projectile, damage, and feedback systems while an actor is seated in a vehicle.

- Aim, fire, and reload stay available to a seated driver or passenger unless a
  mode or weapon explicitly disables them.
- The firing origin is the normal weapon muzzle and the trace uses the normal
  world/actor collision path. A vehicle does not gain a car-center or
  through-geometry firing exception.
- Recoil, hit feedback, ammo, cooldown, and damage confirmation use the same
  shared owners as on foot.
- Vehicle-mounted weapons are deferred. Do not add a vehicle-specific weapon
  owner for the first online car slice.
- Driving suppresses jump, dash, down-dash, freeze, crouch, and melee; it does
  not suppress weapon aim/fire/reload.

## Physical aim alignment with screen target (2026-12-05)

User report: `issue-7c963343e9bf` (`ctx-cee546a7d93a`). In physical weapon aim
mode, centering a target on screen must not require aiming substantially above
it to compensate for the held weapon pointing at the ground.

Physical mode remains barrel-driven: the final physical shot direction is the
actual held weapon barrel direction from the resolved muzzle. The shared pose
owner must orient the held weapon toward the camera center-screen target before
fire; the firing owner must not silently replace the barrel direction with a
camera ray. Weapon-specific socket/rest transforms must be included so all
weapons share the same target behavior without a universal pitch fudge.

Good evidence compares the camera target direction, final rendered barrel
direction, and submitted physical shot direction for each tested weapon. The
barrel and shot agree within the configured angular tolerance, and a centered
target receives authoritative hit/damage confirmation. Bad evidence includes
a centered target missed because the barrel aims into the floor, or a shot
direction that diverges from the visible barrel. Preserve the existing muzzle,
collision, server authority, and damage path; report source/build/runtime and
human visual acceptance separately.

## Inventory UI and grenade presentation direction — 2026-11-05

The user wants an `inventory_open` action/command to open an in-game inventory
view, with owned items visible and selection routed through the existing
server-authoritative equip request. GUI presentation should remain data-driven
and live-editable where its owner supports that. This is a product direction;
the input binding, command syntax, and GUI schema are not decided here.

The user also wants grenades to read more clearly in play, with distinct or
larger presentation and more noticeable bounce/travel. Keep the existing shared
throwable, physics, and per-weapon configuration owners; exact models, light,
and physics tuning remain open for a focused design review.

## Queued fire and tick-rate-independent cadence (2026-12-03)

Decision: an attack request is never silently eaten because the server tick
arrived early. The server queues it and fires it on the first legal tick.

- The client predicts immediately: muzzle flash and a placeholder projectile,
  rendered dark blue with a short `QUEUED: N ticks` countdown that updates each
  tick. The placeholder deals no damage and is presentation-only.
- The request carries a stable `request_id`, the client tick, the aim/origin at
  request time, and the weapon. The server stores at most **4** pending
  requests per player, with a maximum age of **250 ms**. Ammo is reserved at
  enqueue and refunded on reject/expire.
- The client owns the clip. The server's magazine counter is informational, so
  reservation means decrementing that counter at enqueue and refunding it on
  expire/reject; a queued request is never rejected for ammo. This keeps the
  existing client-authoritative ammo rule and still prevents a queued shot from
  being counted twice.
- The queue only absorbs normal jitter. A request that is **more than 250 ms**
  early is a real cadence violation, is not queued, and is rejected as
  `cooldown`; the client can never fire faster than the legal cadence.
- On the first legal tick the server fires the oldest queued request, using the
  captured aim (re-validated within a small tolerance) and reports
  `request_id`, `requested_tick`, `fired_tick`, and `waited_ticks` back.
- A released queued shot is validated against the pose at its **request-time**
  rewind tick, not the later drain tick, so moving targets are judged against
  what the shooter saw when the trigger was pulled.
- The client turns the blue placeholder into the confirmed shot when the
  `weapon.attack.result` arrives, and fades/removes it on reject.

Cadence is owned by time, not ticks: `last_fire_ms + cooldown_ms`. At 60 Hz the
first legal tick is the next tick; at 41 Hz the server may drain more than one
queued shot in one tick if the cadence allows it. This keeps damage per second
independent of the server tick rate and makes the network behavior invisible to
the player.

The gate uses **simulation milliseconds**, advanced once per server tick by the
measured tick delta, not raw per-packet time and not integer ticks. Integer
ticks would stretch the cadence whenever the server tick rate drops; raw
per-packet time adds jitter and is not replay-friendly. `requested_tick` and
`fired_tick` are still recorded for evidence.

All hitscan weapons share one impact-presentation owner. Damage remains
authoritative in `server.damage.applied` (one result per target). Presentation
is one batch with N impacts: one for the revolver, N for the shotgun. No
weapon-specific blood/impact path.

Events (all carry `request_id`): `weapon.attack.local_request`,
`weapon.attack.local_result`, `weapon.attack.queued`, `weapon.attack.fired`,
`weapon.attack.rejected` (reason, reason_code, delta ticks),
`weapon.shot.hit` (hit_entity, part, distance), `weapon.cooldown.blocked`, and
the 1 Hz `player.combat.window` summary. `weapon.attack.command` records a
terminal command that never reached the network request owner.

Reject only when the queue is full, the request is older than the age limit, or
ammo/legality fails; a full queue is a real failure and must be logged, never a
silent drop. Server authority is unchanged: the server decides the firing tick,
and the client can never fire faster than the legal cadence.

Acceptance: with a 30–45 Hz server tick, a held-fire player receives the same
shots per second as at 60 Hz with no lost requests in `player.combat.window`;
every local request has a matching queued/fired or rejected record.

### R-AIM-DIRECTION-01 — AI requested aim direction matches client trace and server result

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | `agent.aim` and hitscan aim modes | camera/weapon aim; `src/main-systems.cpp` (`agent.aim`), `src/combat/weapon-fire-raycast.cpp` (`computeAim`), `src/gamemode/gamemode-runtime-resolver.cpp` (`applyGameplayAimPolicy`), `src/network/server-attack.cpp` (`handleAttackRequest`) | - | 2027-01-01 |

`agent.aim <x> <y> <z>` validates finite coordinates and rejects a target at
the current camera position without changing camera/player aim state or aim
mode. An accepted command sets camera/player yaw and pitch through the shared
camera owner and records the normalized requested direction, camera position,
and camera front on `avatar.command.dispatch` and `agent.aim.applied`.
`computeAim` initializes a finite normalized direction for every aim mode;
CamForward MUST use the normalized camera forward from the muzzle so
`agent.shoot` fires parallel to the requested direction instead of an
uninitialized direction. Repeated match-state application MUST NOT clear or
replace the active `GameplayConfig` aim-mode override while the mode's authored
aim policy is unchanged; the mode policy is reapplied only when the mode or its
aim mode/origin policy changes or after `clearClient`, so the `agent.aim`
CamForward override stays effective for the following `agent.shoot`. For a zero-spread hitscan weapon the requested
direction, client `weapon.attack.command.fired_direction`, client
`weapon.attack.local_request.aim_dir`, server `weapon.attack.received.aim_dir`,
and server `weapon.attack.result.aim_dir` MUST agree within tolerance
(dot product >= 0.999999); the server result accepted flag, hit verdict and
`weapon.shot.hit` target/damage MUST agree with the client trace claim.

Numbers: none (the direction-match tolerance is a proof assertion; weapon spread
and server origin tolerance remain owned by `config/weapons/<id>/config.json`
and network policy configuration).

Good events: `avatar.command.dispatch` with command `agent.aim` and
`requested_direction`; `agent.aim.applied` with `requested_direction`,
`camera_front`, `camera_position`, `yaw`, `pitch`; `weapon.attack.command` with
`fired_direction` and `fired_camera_forward_dot`; `weapon.attack.local_request`
with `aim_origin` and `aim_dir`; `weapon.attack.received` with `aim_origin` and
`aim_dir`; `weapon.attack.result` with accepted, `hit_verdict`, `aim_origin`,
`aim_dir`; `weapon.shot.hit` and `server.damage.applied` for accepted hits;
`avatar.command.rejected` with reason `invalid_arguments` or
`target_at_camera_position` for invalid aim inputs.
Bad events: `weapon.attack.command` with `fired_direction` non-finite or
`fired_camera_forward_dot` below tolerance for a zero-spread revolver; requested
and client/server directions disagree; an invalid `agent.aim` emits an applied
event or mutates yaw/pitch/camera_front; a valid aim yields server reject
`aim_invalid`.

Falsifier: a valid `agent.aim` followed by `agent.shoot` whose requested
direction differs from client trace/server aim direction by more than the
tolerance, or an invalid argument changing the previous valid aim state.

### 2027-01-01 — AI aim direction parity Decision log

Decision: fix `computeAim` in the existing weapon aim owner by initializing a
valid normalized direction and explicitly using normalized camera forward for
CamForward; expose requested/client/server direction fields on the existing
aim and attack events, and reject invalid `agent.aim`/`agent.shoot` arguments
with `avatar.command.rejected` without mutating the previous aim state.
Rationale: `agent.aim` is the standard AI aim adapter and already routes
through the shared camera/player aim owner and `GameplayConfig` CamForward
override; a separate AI aim path or forced crosshair override would duplicate
the aim owner and hide the uninitialized direction defect. Evidence/context:
`issue-eb474eb43715`, context `ctx-ce23b4975590`, run `20270101_052613`
(negative evidence). Agreed by: mimita-continuation (owner).

Update 2027-01-01 (same decision, second cause found in proof run
`20270101_073606` on generation 1791): `agent.aim` set the CamForward override
and `agent.aim.applied` reported camforward, but repeated `DuelStatePacket`
application called `GamemodeRuntimeResolver::applyClient` several times per
second; `applyAimPolicy` cleared the aim-mode override each time, so the
following `agent.shoot` followed the base crosshair mode and
`fired_camera_forward_dot` was `0.999566` instead of 1. Added
`applyGameplayAimPolicy` change gating keyed by mode id and authored aim
mode/origin (reset by `clearClient`) so unchanged match-state packets do not
clobber an active agent aim override, while real mode/policy changes still
apply. Evidence: run `20270101_073606` client/server journals.
