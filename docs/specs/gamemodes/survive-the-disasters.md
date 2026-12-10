2026 12 05 1202 jorj disaster ideas

combining adjectives + verb + object 

### adjectives
fiery
icey
cold
hot
angry
poisonous
treacherous
mundane
multiplicative
insnae
crazy
ginormous
giant
huge
smal
tiny
miniscule
annoying

### object
duck
bomb
car
house
rubber ball
slenderman
ben drowned
jason
freddy krueger
mr greed
god
the moon
saturn
jupiter
the sun
earth
a clone of a player
knife
shuriken
katana
gun
LMG
swords
sword
semi truck 
dimension
apple
pear
white van 
jail cell
prison
elevator
escalator
an entire mall
the boiled one
the locust
drnowhere
jeff the killer
jane the killer
bloody mary

### verb
running
jumping
throwing 
biting
chasing
attacking 
crushing
feeding
infecting
enchanting 
curing
cursing
casting
ripping
cutting
slicing
eating
drinking
spitting
erupting
burning
firing
punishing
penetrating
punishing
exploding
killing
duplicating
dimension shifting

### actual disaster ideas 2026 12 06 1808 jorj

#### survive jason: 
30 sec
jason enemy spawns
hes suepr fast and has low friciton
so u can juke him but hes super fast and deadlt

#### survivve jeff the killer
30 sec 
jeff the killer seems like faster and lower friction but
like 1.2x speed of a plauer
but a plauer can outrun matbe?
idk
and do fog too

#### survive a giant
a huge giant
with
accurate hitboxes
and 
stepping round
around
and then wakls up to u and steps on u and it does damage to u bc the actual phsical part
hits u
not a fake animations
or antthing like that
its an actual the part actual tocuhes u 
we cna do capsule vs capsule collisiosn matbe
just approxiamte matbe?
but
part hit me = actual damage 
not jsut made up

#### paintball?

60 sec
get 
nubmer of actors * 2
spawn that much paintball guns
all ov er the map
pick them up
it does liek 1 dmg and like 1 knockback
but the fire dela is like 0.001ms
like
nothing
so just spam click at the 
anuone that is there
and jsut fire at them ove and over
and its fun 
999 ammo i n each one
and it paints the world the color of the paintball

#### the moon

prob unsurvivable ?
its
the actual mooon
the actual moon size like 1.8k km across
vs

a map that is like 100x100 meters
1k meters = 1 km

?
i think?

how big the moon is idk
but 
get realistic phsics ehre
and 
actual simualte it
idc if it takes forever or slow
or
idk
we will figuer it out 

#### the sun
even better
idk how big the sun is but it seems prett big
and hot
so
get it to be accuraet in teh eing
engine
like actual size
of the sun in the engine

#### raining knives
again 
phsical entity system
we need an actual survive the disasters map
and like
destructibel world

#### exploding raining ducks 
30 sec
just spawn duck .glb
and
need to get hte phsics supergood hre, working on rocket elague phsics should make the phsical object phsics better
but
bouncy duck and it does damage if u hti it
based on what hits, e.g. flat face = weak, edg e= stronger, corner = strngest 
so a small object going utlra fast = more dmg than a big object going slow
or a big but dense object more dmg than a small but fast bojcet

#### survive the lava
lava starts to raise
just a big damage volume with effects like make it loko liek lava 


2026 12 06 1316 jorj more  disasters ideas

ummmmm

#### giant gun
fires like 1 per sec
huge bulleth
huge sound
go ahrd on presenaton here

we coudl do like madness combat mega grunt
like super big  and somewhat slow and heavy
but makes craters in the world and shake when it walks i think

giant revovler that shoots a giant projectile and its super utlra fast and destros the world like it should mkae liek a crater in the world when it hits the worl dtht aoul b e weosme

#### math 
idk
a popip that works for mobile  console pc  etc kbm
wahteverinput
that is liek baldis basics
s 

teleport all to a roomm adn put a math problem on teh sceren 
or a board in the game
like  21 * 2
A B C D answers

it just get more and more difficult over time liek more and more like ok how am i even supposed to  do this idk 

#### giant controllers falling from the sky
bounce and proving phsicsl entit sstem is good


#### crates fall from teh sky
like gmod
crates fall and splinter and break

more damage based on 
corner hitting = most dmg bc the sharp point
edge hittin g= more dmg but not max
face hitting = some dmg

and ranges between each thing too

#### flood
put water that rises that u can swim in but it has like pirhanas or squids or sharks in it
we could o a lot morew ater based modes taht woudlb e fun 

#### squid survive
a giant squid or
multiple giant squids are attacking actors and u ahve to  like swim awa from them and  juke them smoeohow 
but suqids are super quick adn fast and stuff
andu cant reallt even see 

voic chat shoulb e like radio filtered bc u are ogna be  underwarer 


# 2026 12 08 2016 jorj  writie like 100 disaster ideas

1. raining crates
2. raining tacocs
3. musical chairs
4. gladiator, spawn and random melee spawns like sword, chainsaw, need more weapons 
5. slenderman, if u look at him for too long like 120 ticks then u rscreen turns static , teleport ppl to forest 
6. 



# Survive the Disasters

**Status:** DRAFT — desired behavior. The repository currently contains a
milestone-1 prototype (random weapon, one life, last actor alive), not the mode
described here.
**Owner:** gamemode + mode-pack runtime. Companions:
[mode packs](mode-packs.md), [arena](survive-arena.md),
[disaster primitives](disaster-primitives.md),
[disaster packages](disaster-packages.md),
[celestial impact](disaster-celestial-impact.md),
[decals/beams](../effects/decals-and-beams.md),
[weldable blocks](../destructible-world/weldable-block-structures.md),
[mode points](../data-saving/mode-points-ledger.md),
[actor chat/emotion](../npc-behavior/actor-chat-and-emotion.md),
[server notifications](../networking/server-notifications.md).
**Does not:** require Luau in the first version, enable the global destructible
world, or make survival points spendable.

## Purpose

Survive the Disasters is an endless social minigame loop:

```text
join -> intermission -> random disaster -> survive -> result -> intermission
```

A server keeps running. Actors are humans and NPCs. A disaster is a short,
bounded, data-defined event. The mode is easy to expand by adding disaster
files, not by adding mode-name branches.

### Social tone

This is a casual social hangout mode, not a competitive PvP mode.

- Player-vs-player damage is off by default.
- Hazards and hostile disaster NPCs are the threat.
- Human and NPC actors survive together.
- Chat, emotes, music, and future voice are social features.
- A disaster can be silly, scary, or spectacular without turning the server into
  a deathmatch.

### First playable

The first real version is deliberately small:

- one 100 m arena blockout
- 10 actors: one human plus nine bots when alone
- 10-second intermission
- two disasters:
  - **Avalanche** — physical spheres with mass/speed/contact damage/knockback
  - **Jason + fog** — Jason hunts the nearest actor; black fog limits vision
- 45-second round
- zero actors → early end
- survivor message + survival points
- one simple shop pad that unlocks an existing weapon by lifetime points
- repeat forever with no immediate disaster repeat

Not in the first playable: BMX, skateboard, car, full inventory, duck fuse,
laser, custom decals, destructible house, live asset download, NPC chat, voice,
moon. Those are separate slices listed below.

## Scope / does not

This spec owns:

- the endless match/round loop;
- the 10-actor roster and bot fill;
- disaster selection, no-repeat policy, and disaster number;
- survivor evaluation and result messages;
- survival point awards (the ledger owner is the points spec);
- shop-pad unlock checks;
- the per-round reset contract (the arena spec owns the map details);
- mode opt-in for actor chat, tools, and music.

It does not own:

- hazard physics, damage, NPC AI, or projectile behavior;
- the points ledger schema or currency taxonomy;
- actor chat/emotion implementation;
- map editor authoring or destructible welds;
- vehicles.

## Evidence contract

### Good events

| Event | When | Fields | Proves |
|---|---|---|---|
| `survive.intermission.begin` | intermission starts | `server_id`, `disaster_number`, `actors`, `humans`, `bots`, `duration_ticks` | the loop is ready |
| `survive.disaster.selected` | next disaster chosen | `number`, `disaster_id`, `seed`, `duration_seconds`, `tags`, `reason` | selection is explicit |
| `survive.countdown.begin` | 3-2-1 begins | `number`, `disaster_id`, `tick` | countdown is separate |
| `survive.disaster.begin` | GO | `number`, `disaster_id`, `actors`, `humans`, `bots`, `hazard_count` | the disaster is active |
| `survive.hazard.spawn` | sampled/aggregate | `disaster_id`, `type`, `count`, `entity_ids` | hazards exist |
| `survive.actor.eliminated` | actor leaves play | `actor`, `controller`, `cause`, `tick` | actor rule is shared |
| `survive.round.end` | round resolves | `number`, `reason`, `survivors`, `human_survivors`, `bot_survivors`, `duration_ticks` | the round is authoritative |
| `survive.result.announce` | message sent | `number`, `headline`, `list`, `recipients` | every client is informed |
| `survive.points.awarded` | human survivor award | `award_id`, `player`, `amount`, `total`, `round` | points are server-owned |
| `survive.tool.unlock` | shop pad accepted | `player`, `tool`, `required`, `total`, `result` | unlock is idempotent |
| `survive.map.reset` | reset completes | `number`, `groups`, `blocks`, `entities_removed`, `orphans`, `ms` | the map is back to baseline |
| `survive.counter.loaded` | server start | `server_id`, `disaster_number` | the counter is durable |
| `survive.counter.saved` | counter write | `server_id`, `disaster_number`, `path` | the counter is persisted |

### Bad events

| Event | When | Fields | Means |
|---|---|---|---|
| `survive.disaster.invalid` | file/entry invalid | `path`, `id`, `reason` | the entry is skipped safely |
| `survive.disaster.repeat` | would repeat last | `last`, `candidate` | no-repeat policy failed |
| `survive.hazard.orphan` | object survives reset | `round`, `kind`, `id` | cleanup failed |
| `survive.round.stall` | no transition for >N ticks | `phase`, `number`, `ticks` | lifecycle is wedged |
| `survive.points.duplicate` | duplicate award | `award_id`, `round`, `player` | idempotency held |
| `survive.counter.corrupt` | ledger unreadable | `path`, `reason` | reset to a safe value, report |
| `survive.roster.overflow` | more than 10 actors | `count` | capacity policy failed |
| `survive.result.truncated` | list exceeds the field | `requested`, `capacity` | use the chat/result fallback |
| `survive.budget.exceeded` | hazard count/size over budget | `disaster_id`, `budget` | content was rejected |

### Accuracy indicators

- Exactly 10 actors at GO when at least one human is present.
- Intermission is 10 seconds ± 1 fixed tick.
- Disaster duration is the configured 30–60 seconds ± 1 fixed tick.
- The last disaster id is never selected twice in a row.
- The round ends early only when zero actors are alive.
- 100 survival points per human survivor, exactly once.
- Zero runtime hazards/NPCs after reset.
- No mode-name branch in the loop or selection path.
- Every result message reaches every active client once.

## Current state (facts)

- `config/mode-packs/survive_disasters.json` declares one disaster,
  `random_weapon_last_alive`, and requires a non-empty `weapon_pool`.
- `src/gamemode/disaster-runtime.*` selects a disaster and assigns weapons; it
  has no hazards, NPC spawns, shop, or points.
- `src/network/server-gamemode.cpp` configures the disaster once per match, uses
  `win_condition: last_actor_alive`, ends the match on last alive or timeout,
  and returns to intermission.
- `matchSeed` is set at match start; the same disaster repeats across rounds.
- `config/gamemodes/survive_disasters.json` has no teams, no 10-actor capacity,
  and a 15-second intermission.
- `ActionGraph` is built but not queried; declared hazard capabilities do not
  execute.
- There is no survival point store, no shop, no map reset, and no server
  disaster counter.
- The existing server-to-all message path is
  `broadcastCommunityNotification()` in `src/network/server-gamemode.cpp`.
- NPC chat/emotion does not exist.
- The mode is not the requested game yet.

## Terms

- **Actor:** a human-controlled or NPC-controlled participant.
- **Human:** a connected player.
- **Bot:** an NPC actor that fills the roster.
- **Disaster:** one bounded event with hazards, presentation, and tags.
- **Disaster number:** the server's monotonically increasing completed/started
  disaster index.
- **Survivor:** an actor alive when the round ends.
- **Reset group:** authored map content restored after each disaster.
- **Shop pad:** authored touch volume linked to a tool unlock.

## Design

### Endless loop

```text
WAITING
  -> first human joins
INTERMISSION 10s
  -> fill to 10 actors
  -> select disaster
COUNTDOWN 3-2-1
GO
ACTIVE 30-60s
  -> hazards, deaths, survival
RESULTS 3-5s
  -> list survivors, award points, announce
INTERMISSION
  -> per-round map reset
  -> repeat forever
```

- Intermission is 10 seconds by default.
- The first human join starts intermission; do not start an empty round.
- The disaster is announced during intermission and/or countdown.
- The round ends at the configured duration or when **zero actors are alive**.
- If one actor is alive, the round continues, even if that actor is a bot.
- The next intermission starts after results.
- The loop never needs a manual rematch.

### Roster

Target: 10 actors.

- Humans take slots first.
- Bots fill the remaining slots.
- A late human replaces a bot at the next safe boundary.
- A human leaving frees a slot for a bot.
- Humans and bots share the actor registry, damage, death, chat, and tool
  systems.
- Bots use tools from their actor preset/role, not the human points ledger.
- A dead actor spectates for the rest of the disaster; it does not end the round.

### Disaster selection

- One disaster per round.
- `disaster_number` increments per round and is replicated.
- Never select the same disaster id as the previous round.
- Prefer a shuffle bag over the enabled catalog so the same disaster does not
  recur until the bag is exhausted.
- Selection is deterministic from `(server_id, disaster_number, seed)`.
- Invalid or over-budget entries are skipped with `survive.disaster.invalid`;
  the loop must never stall.
- If no valid disaster remains, use a built-in safe fallback (for example a
  short `nothing_happens`/`random_weapon` event) and report it.
- A new server starts at 1. An old server continues from its persisted number.

### Disaster catalog

Disasters are packages, one per disaster, under a catalog directory owned by
the mode-pack runtime. A package is either a folder with
`config.json` + `manifest.json` + assets, or a single JSON file when it has no
assets. The exact schema is in [mode packs](mode-packs.md) §Disaster catalog v2;
asset identity/versioning is in
[disaster packages](disaster-packages.md).

A disaster declares:

- stable `id`, `name`, `description`;
- `duration_seconds` (30–60 for this mode);
- `tags` (for selection, chat, music, and presentation);
- `primitives[]` (spawn body/NPC, timed fuse, contact, area damage, fog, beam,
  decal, etc.; `hazards[]` is a legacy alias);
- `environment`/`presentation` (banner, music, fog, sky, effects);
- `reward` (survival points per human survivor, default 100);
- `budget` (max primitives, NPCs, physical bodies, particles);
- `cleanup` (despawn, reset group, map reset).

The server executes only compiled primitive types. Unknown types reject the
disaster, not the whole catalog. A bad package is skipped with a diagnostic.
Primitive parameters and execution are owned by
[`disaster-primitives.md`](disaster-primitives.md); package identity/assets are
owned by [`disaster-packages.md`](disaster-packages.md).

### Hazards

Initial hazard/primitive examples:

| Type | Behavior |
|---|---|
| `falling_blocks` | spawn dynamic physical boxes above the arena; contact damage; lifetime; cleanup |
| `spawn_model + timed_fuse` | GLB falls/rolls, ticks faster near zero, explodes |
| `beam` | laser/beam from an authored face; damage/knockback; decals/shockwaves |
| `fog` | per-disaster black/foggy environment for all clients |
| `decal` | surface mark at an impact/beam point |
| `shockwave` | reusable shockwave model at impact points |
| `pursuer_npc` | spawn a hostile NPC with a role/behavior; target nearest actor; despawn |
| `area_damage` | periodic damage in a radius/volume (fire, acid, lightning) |
| `projectile_volley` | spawn/throw projectiles from an emitter/NPC |
| `infection` | on death, convert the actor into a hostile NPC; spread until round end |
| `moving_wall` | move authored geometry/safe area |
| `safe_zone` | damage outside an authored volume |
| `celestial_impact` | high-mass/high-speed body; natural damage; see the celestial spec |

Hazards must declare a budget and cleanup. A hazard that cannot clean up is a
failure, not an acceptable leftover.

The full primitive vocabulary is
[`disaster-primitives.md`](disaster-primitives.md). A disaster is a list of
primitives, not a new C++ class.

### First two disasters

**Avalanche**

- spawn physical spheres above the arena
- each has mass, density, friction, restitution
- contact damage is based on mass × relative speed × contact factor
- flat face gives less damage/knockback; edge/corner gives more
- visible impact effect on every accepted contact
- despawn at round end

**Jason + fog**

- spawn `vs_jason_jason` with `vs_jason_chase`
- target the nearest actor, human or NPC
- black fog: roughly 2 m start, 10 m end, all clients
- players can hear Jason's attacks
- despawn Jason and restore fog at round end

These two prove the physical-contact primitive, NPC spawn/targeting, per-disaster
environment, damage/knockback, and cleanup.

### Survival points

- 100 points per human survivor per disaster, default configurable.
- Points are non-spendable, lifetime, monotonic.
- The server owns the award; the local file is a mirror.
- Bots do not earn survival points.
- Points unlock tools at thresholds; unlocking never subtracts.
- The ledger and duplicate rules are owned by
  [mode points](../data-saving/mode-points-ledger.md).

### Shop pads

- The shop is authored touch pads in the arena.
- Touch → server checks survival points → unlock/equip or return the exact
  remainder.
- No point subtraction.
- No Lua required.
- Bots do not use shop pads.
- The first version may expose a simple "unlocked" message and grant an
  **existing weapon** through the normal hotbar; the full inventory/shop UI is
  later.
- Tool behavior and pickup/drop are owned by
  [`tools.md`](../tools/tools.md); the shop pad only performs the unlock check.
- The first shop pad is a proof of points → tool, not the final catalog.

### Result message

Use the existing server-to-all path. Headline examples:

```text
Nobody survived!
```

```text
Survivors: Alice (+100), Bob (+100), Bot 3.
```

Rules:

- If zero actors are alive: `Nobody survived!`.
- If at least one actor survives: list every survivor; mark bots; show the
  human point award.
- A human who died gets no points and is not listed as a survivor.
- The headline uses `broadcastCommunityNotification()`; the full list may use
  `broadcastServerChatMessage()` if it does not fit the 192-byte field.
- Do not add a per-mode result renderer. The notification owner is shared.
- `match_skipresults` (name open) is a host/console command that ends the
  current round through the normal result path. It does not invent survivors.

### Per-round reset

- Every disaster ends with a reset before the next intermission.
- Despawn hazards and disaster NPCs.
- Restore reset-group blocks, constraints, materials, health, visibility, and
  interactions.
- Clear decals, particles, and transient lights.
- Reset water/lava/safe-zone state.
- Broadcast the reset state.
- The arena spec owns the details.

### Music, chat, tools

- Music: modes may opt into a server-selected playlist. The server picks the
  track and replicates it; clients may locally override personal music.
- Actor chat/emotion: modes opt in. The phrase data and emotion owner is
  [actor chat/emotion](../npc-behavior/actor-chat-and-emotion.md).
- Tools/food: reuse the shared equipable action/weapon path. No second item
  system. Non-damaging food uses animation + effect + sound.
- Vehicles: later. Do not block the loop on skateboard/BMX/car integration.

### Future: weldable block house

The long-term house is built from authored blocks with welds/anchors. A strong
impulse breaks a weld, converts the block to a dynamic body, and throws it in the
force direction. Material profiles own density, bounce, friction, and break
threshold. This is deferred; it must not block the shop, points, or infinite disaster
loop. The contract is
[`weldable-block-structures.md`](../destructible-world/weldable-block-structures.md).

### Existing owners (use these, do not duplicate)

| Need | Existing owner |
|---|---|
| Server-to-all message | `broadcastCommunityNotification()` in `src/network/server-gamemode.cpp`; `ServerNotificationPacket`; client handler in `src/network/multiplayer-tick.cpp`; `NotificationSystem::push` |
| Chat line | `broadcastServerChatMessage()` in `src/network/server-packet-chat.cpp`; `ChatMessageEventPacket` |
| Chat bubble | `ActorChatState` / `addChatMessage` / `renderChatBubbles` in `src/gui/hud/chat-bubble.*` |
| Map interactions | `AuthoredInteraction` in `src/gamemode/map-config.h`; `InteractionSystem` |
| Physical hazards | `PhysicalEntitySystem` in `src/physics/physical-entity.*`; replication in `src/network/*physical-entity*` |
| NPC roster | `reconcileTeamRosterNpc()` and `ServerNpc` in `src/network/server-gamemode.*` / `server-npcs.cpp` |
| NPC chase behavior | `vs_jason_chase` in `config/behavior-profiles.json` |
| Mode pack / disaster state | `src/gamemode/mode-pack*`, `disaster-runtime.*`, `DisasterStatePacket` |
| Music | `MusicManager`; mode track fields currently named `ztMusic*` in `DuelStatePacket` |
| Map reset | `MapConfigRegistry`, `PhysicalEntitySystem`, reset groups; destructible reset is separate |

## Ordering / authority / ownership

| Concern | Owner |
|---|---|
| Loop, roster, selection, result | gamemode server runtime |
| Disaster file validation | mode-pack registry |
| Hazard behavior | hazard-specific shared owners (physics, NPC, damage) |
| Damage/death | combat/damage owner |
| Points | mode points ledger |
| Shop pads | interaction owner + points ledger |
| Map reset | arena/reset owner |
| NPC chat/emotion | NPC + chat owner |
| Movement surfaces/ladders/swimming | movement/collision owner |
| Music | audio owner |
| Lua | scripting owner, separately gated |

The server is authoritative. Clients display replicated state and never decide
survivors, points, unlocks, hazard damage, or round end.

## Failure modes

- Missing/invalid disaster: skip, report, choose fallback; never stall.
- Missing map region: reject the arena and keep the last valid map.
- Counter corrupt: start at 1, report the path; do not block.
- Points duplicate: reject, do not add.
- Hazard cleanup failure: remove by owner id, report orphan; do not leave it.
- All actors dead: end round early, announce `Nobody survived!`.
- One actor alive: continue to timer.
- No active humans: no round start; wait in intermission.
- Shop pad spam: edge trigger + cooldown.
- Disaster package hash mismatch: keep the previous valid version; use fallback
  assets; never block the round.
- Pickup/drop duplicate or stale revision: reject, keep authority; do not create
  a second item.
- Result list too long: headline + chat/result fallback.

## Performance budgets

- 60 Hz fixed tick; no per-frame allocations in the hazard/reset hot path.
- 10 actors by default.
- Hazard budget per disaster: physical bodies, NPCs, particles, damage events
  capped by data and validated at load.
- No full collision mesh for a celestial body; use an analytic representation.
- Beams use bounded ray/sphere/box queries; no per-frame allocation.
- Disaster package transfer/hash validation runs off the fixed tick.
- Inventory/tool actions are edge transactions, not per-frame payloads.
- Map reset is bounded and must not stall the tick; measure duration.
- Result/announcement is edge-driven, not per frame.
- NPC chat is rate-limited and opt-in.

## Requirement traceability

Every requested feature maps to one owner spec. If a feature is missing here, it
is missing from the plan.

| Request | Owner spec |
|---|---|
| Open game, host server, join Survive | this spec, acceptance 1 |
| Non-hostile social mode / friendly fire off | this spec, social tone |
| 10-second intermission | this spec, endless loop |
| Disaster name on screen | this spec + HUD tokens + `server-notifications.md` |
| 10 actors, bots fill, human == NPC | this spec, roster |
| Infinite rounds | this spec, endless loop |
| No immediate disaster repeat | this spec + `mode-packs.md` selection |
| Per-server disaster number | this spec |
| Zero actors ends early; one actor continues | this spec |
| Survivor list / `Nobody survived!` | this spec + `server-notifications.md` |
| 100 non-spendable survival points | `mode-points-ledger.md` |
| Server tracked + local mirror | `mode-points-ledger.md` |
| Shop pads unlock by points | `survive-arena.md` + `tools.md` |
| Easy JSON disaster expansion | `mode-packs.md` + `disaster-packages.md` |
| Disaster folder + config + assets | `disaster-packages.md` |
| Simple GLB visual/mesh editing for disasters | `creators/model-and-texture-editor.md` + `entity-editor.md` |
| Manifest/SHA-256/version/backup | `disaster-packages.md` |
| Live add a disaster | `mode-packs.md` + `disaster-packages.md` |
| Primitive composition | `disaster-primitives.md` |
| Giant exploding ducks + accelerating tick | `disaster-primitives.md` (`spawn_model`, `timed_fuse`) |
| Jason + fog | `disaster-primitives.md` + this spec |
| Avalanche spheres, mass/speed/bounce | `disaster-primitives.md` |
| Visible shared touch event | `disaster-primitives.md` (`contact_damage`) |
| Edge/corner vs flat-face damage | `disaster-primitives.md` + `weldable-block-structures.md` |
| Giant laser | `disaster-primitives.md` + `decals-and-beams.md` |
| Laser client alpha/color/rotation/size jitter | `decals-and-beams.md` |
| Custom decals / face texture | `decals-and-beams.md` + `disaster-packages.md` |
| Custom data on join | `disaster-packages.md` |
| Free skateboards dropped in map | `vehicles-skateboard.md` + `tools.md` |
| Skateboard physical when unridden | `vehicles-skateboard.md` |
| Inventory infinite storage | `inventory.md` v2 |
| Hotbar 1–0 | `inventory.md` v2 |
| Drag/drop + swap | `inventory.md` v2 |
| Search + green prefix + no-results text | `inventory.md` v2 |
| Walk-over / interact / click pickup | `tools.md` + `inventory.md` v2 |
| Backspace drop, one held tool | `tools.md` + `inventory.md` v2 |
| Per-mode interaction methods | `tools.md` |
| Skateboard controls/physics | `vehicles-skateboard.md` |
| BMX GTA-like controls/physics | `vehicles-bmx.md` |
| Food/toy tools | `tools.md` |
| House made of blocks | `survive-arena.md` + `weldable-block-structures.md` |
| Destruction modes 0/1/2 | `destructible-world.md` + `weldable-block-structures.md` |
| Weld break, force direction, chain propagation | `weldable-block-structures.md` |
| Block damage/knockback by surface area | `weldable-block-structures.md` + `disaster-primitives.md` |
| Gravity-gun reuse of unanchored blocks | `weldable-block-structures.md` |
| Strong physical entity dependency | `weldable-block-structures.md` + `disaster-primitives.md` |
| Bots chat/emotion | `actor-chat-and-emotion.md` |
| Voice/social later | this spec, social tone |
| Skip-to-results optional | this spec |
| Luau later | `luau-scripting.md` |

## Acceptance

1. Join a server: 10 actors, 10-second intermission.
2. Run 10+ disasters without restart: no immediate repeat, counter increases,
   loop returns to intermission every time.
3. Avalanche spheres spawn with mass/speed/bounce, damage/knockback on contact,
   show a visible touch effect, and are gone after reset.
4. Jason spawns, attacks the nearest actor, fog applies to every client, and
   both are gone/restored after reset.
5. Zero actors alive: round ends early with `Nobody survived!`.
6. One bot alive and all humans dead: round continues to the timer.
7. Human survivors get exactly 100 points once; dead humans and bots get none.
8. Shop pad unlocks at the threshold and never subtracts points.
9. Per-round reset restores the house/shop/decor; no orphan entities.
10. Invalid disaster file is skipped; the loop continues.
11. The result message appears on every active client via the existing broadcast.
12. No mode-name branch exists in the loop, selection, or result path.
13. A generic celestial impact with moon-scale mass/speed kills all actors
    through the normal damage path (later milestone).
14. Actor chat, tools, music, ladders, swimming, and weldable destruction are
    opt-in/later and do not block 1–12.
15. A GLB duck with a timed fuse ticks faster and explodes once; a laser beam
    fires with decals/shockwaves and bounded client jitter.
16. A disaster package with manifest/hash/version loads live and a client missing
    an asset uses a fallback or verified fetch.
17. Inventory/hotbar/drag/drop/search/pickup/drop work as specified.
18. Skateboard/BMX/RL vehicle tools use the shared tool/vehicle path.
19. Destruction mode `2` breaks welds, propagates force, and resets blocks.

## Open decisions

- The authoritative server ledger location and player identity for survival
  points.
- Whether casual tool unlocks accept a local claimed total.
- Exact `match_skipresults` command name.
- Moon damage coefficient and visual representation.
- Weldable house material and break thresholds.
- Actor chat rate limits and mode opt-in details.
- Flat-surface semantics for very steep faces.
- Ladder/swim first slice ordering.
- Vehicle integration timing.

## Review checklist

- [ ] Read mode packs, disaster primitives, disaster packages, arena, points
      ledger, actor chat, celestial impact, decals/beams, server notifications.
- [ ] Confirm the existing broadcast/chat paths are reused.
- [ ] Confirm no Lua is required for shop pads or core disasters.
- [ ] Confirm points never become spendable and never touch RPG gold.
- [ ] Confirm the actor rule (human == NPC) and zero-actor end.
- [ ] Confirm per-round reset and no orphan entities.
- [ ] Confirm result messages work for 0, 1, and 10 survivors.
- [ ] Confirm every requested feature has a traceability row and owner.
- [ ] Confirm disaster packages validate manifest/hash/version and never stall.
- [ ] Confirm inventory/tool pickup/drop is server-authoritative and idempotent.
- [ ] Confirm weldable destruction is opt-in and does not block first playable.
- [ ] Confirm no mode-name branch.
- [ ] Confirm invalid content never stalls the loop.
- [ ] Confirm the first playable excludes vehicles/inventory/destruction.

## Implementation split (non-normative)

For the first playable, use two agents:

| Agent | Owns |
|---|---|
| Core mode agent | loop, roster, selection, counter, result, points, minimal shop pad, mode data |
| Disaster primitives agent | contact event, spawn body/NPC, fuse, damage/force, fog, effects, cleanup, Avalanche + Jason |

Do not assign BMX/skateboard as the second agent for the first playable. Vehicles
are a separate workstream and would put unrelated physics on the critical path.

Later/parallel:

| Workstream | Owner |
|---|---|
| Skateboard/BMX/RL vehicles | vehicle physics agent |
| Inventory/hotbar/tools | inventory/tool agent |
| NPC chat/emotion | NPC/chat agent (`issue-216e509afae2`) |
| Map/reset/weldable destruction | map/destruction agent |
| Disaster packages/asset sync | distribution/world-project agent |
| Celestial impact | physics/disaster agent |
| Luau | scripting agent after sandbox approval |

## Migration phases

1. **M0 — specs and decisions.** This document and companions.
2. **M1 — core loop.** 10 actors, 10s intermission, no-repeat disaster,
   counter, zero-actor end, result message, points, shop-pad skeleton, dummy
   disaster. Prove the loop before hazards.
3. **M2 — arena + first two disasters.** Arena reset, avalanche spheres,
   Jason + fog, contact effect, cleanup. This is the first fun playable.
4. **M3 — minimal shop + points proof.** Shop pad unlocks an existing weapon by
   lifetime points; no spending; no full inventory.
5. **M4 — disaster packages + catalog.** Folder layout, manifest/hash/version,
   live addition, hot reload, 20–50 handcrafted disasters.
6. **M5 — duck fuse + laser/decals.** Timed fuse, area damage, beam, decals,
   shockwaves, client jitter.
7. **M6 — inventory/hotbar/tools.** Infinite storage, drag/drop, search,
   pickup/drop, food/toys.
8. **M7 — actor chat/emotion.** NPC owner.
9. **M8 — celestial impact.** Generic high-energy body; moon instance.
10. **M9 — movement surfaces and ladders.**
11. **M10 — swimming.**
12. **M11 — skateboard/BMX/RL vehicles.** Separate vehicle agent.
13. **M12 — weldable block house.** Destruction mode 2.
14. **M13 — Luau, only after the sandbox gate.**

## Decision log

- 2026-12-03 — Infinite loop, 10 actors, 10-second intermission, no immediate
  repeat, per-server disaster number, non-spendable survival points, server
  tracked with local mirror, touch shop pads, per-round map reset, per-face flat
  surfaces, zero-actor early end, opt-in actor chat, JSON disasters now, Luau
  later. Context `ctx-6914372d2adf`.
- 2026-12-03 — The moon is a generic high-energy impact body, not a special
  wipe rule. Context `ctx-6914372d2adf`.
- 2026-12-03 — First playable is the core loop + Avalanche + Jason/fog + points
  + minimal shop pad. Vehicles, inventory, destruction, custom assets, duck/laser
  are later slices. Context `ctx-6914372d2adf`.
- 2026-12-03 — Disaster content uses per-disaster packages with manifest/hash/
  version and compiled primitives; no Lua required for core content. Context
  `ctx-6914372d2adf`.
- 2026-12-03 — Tools use the shared inventory/hotbar/pickup/drop path; one held
  tool at a time; three pickup methods; no second item system. Context
  `ctx-6914372d2adf`.
- 2026-12-03 — Destruction modes are 0 static, 1 holes, 2 welded blocks. Mode 2
  uses anchors/welds, force thresholds, chain propagation, and surface-area
  block damage. Context `ctx-6914372d2adf`.
- Related existing issues: `issue-b80abf025211` (emergent physically grounded
  disasters), `issue-4df5f174932e` (composable disaster ingredients),
  `issue-216e509afae2` (NPC dialogue/emotions per actor preset).
- 2026-12-03 — Core first-playable decisions recorded for `issue-397c6c6d0e90`:
  the generic win condition is named `survive_duration`; the per-server counter
  and the points ledger live under the per-user data root
  (`%LOCALAPPDATA%/Mimita/ServerState/`) with a generated stable `server_id`
  and a `MIMITA_MODE_STATE_ROOT` override for isolated runs; guests use a
  normalized name plus a short hash as identity; the first shop pad records a
  lifetime unlock and announces it, but does not equip a weapon until the
  per-player hotbar/inventory owner exists; the M1 catalog uses two built-in
  no-op placeholder disasters (`nothing_happens`, `random_weapons`) until the
  primitive lane provides Avalanche/Jason; the client points mirror packet is
  deferred (the server ledger and notification totals are authoritative).
- 2026-12-03 — The zero-actor early end is exercised with a generic host-only
  `damageall <hp>` diagnostic through the shared damage owner, not a
  mode-specific kill command.
- 2026-12-03 — First shop pad threshold is 100 lifetime survival points (one
  survived round) on the `shotgun`, so the points→unlock proof is reachable in a
  short run. The 500-point example in the arena spec remains a later catalog
  value; unlocking still never subtracts.
