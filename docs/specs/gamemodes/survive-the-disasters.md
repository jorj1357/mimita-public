# Survive the Disasters

**Status:** DRAFT — desired behavior. The repository currently contains a
milestone-1 prototype (random weapon, one life, last actor alive), not the mode
described here.
**Owner:** gamemode + mode-pack runtime. Companions:
[mode packs](mode-packs.md), [arena](survive-arena.md),
[mode points](../data-saving/mode-points-ledger.md),
[actor chat/emotion](../npc-behavior/actor-chat-and-emotion.md),
[celestial impact](disaster-celestial-impact.md),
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

Disasters are data files, one per disaster, under a catalog directory owned by
the mode-pack runtime. The exact schema is in
[mode packs](mode-packs.md) §Disaster catalog v2.

A disaster declares:

- stable `id`, `name`, `description`;
- `duration_seconds` (30–60 for this mode);
- `tags` (for selection, chat, music, and presentation);
- `hazards[]` (falling blocks, pursuer NPC, area damage, infection, celestial
  impact, etc.);
- `presentation` (banner, music, effects);
- `reward` (survival points per human survivor, default 100);
- `budget` (max hazards, NPCs, physical bodies, particles);
- `cleanup` (despawn, reset group, map reset).

The server executes only compiled hazard types. Unknown types reject the
disaster, not the whole catalog. A bad file is skipped with a diagnostic.

### Hazards

Initial hazard types:

| Type | Behavior |
|---|---|
| `falling_blocks` | spawn dynamic physical boxes above the arena; contact damage; lifetime; cleanup |
| `pursuer_npc` | spawn a hostile NPC with a role/behavior; target nearest actor; despawn |
| `area_damage` | periodic damage in a radius/volume (fire, acid, lightning) |
| `projectile_volley` | spawn/throw projectiles from an emitter/NPC |
| `infection` | on death, convert the actor into a hostile NPC; spread until round end |
| `moving_wall` | move authored geometry/safe area |
| `safe_zone` | damage outside an authored volume |
| `celestial_impact` | high-mass/high-speed body; natural damage; see the celestial spec |

Hazards must declare a budget and cleanup. A hazard that cannot clean up is a
failure, not an acceptable leftover.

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
- The first version may expose a simple "unlocked" message and the tool; the
  final shop UI is later.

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
threshold. This is deferred; it must not block the shop, points, or infinite
disaster loop. A dedicated spec is required before implementation.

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
- Result list too long: headline + chat/result fallback.

## Performance budgets

- 60 Hz fixed tick; no per-frame allocations in the hazard/reset hot path.
- 10 actors by default.
- Hazard budget per disaster: physical bodies, NPCs, particles, damage events
  capped by data and validated at load.
- No full collision mesh for a celestial body; use an analytic representation.
- Map reset is bounded and must not stall the tick; measure duration.
- Result/announcement is edge-driven, not per frame.
- NPC chat is rate-limited and opt-in.

## Acceptance

1. Join a server: 10 actors, 10-second intermission.
2. Run 10+ disasters without restart: no immediate repeat, counter increases,
   loop returns to intermission every time.
3. Falling lava blocks spawn, damage on contact, and are gone after reset.
4. Jason spawns, attacks the nearest actor, and is gone after reset.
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

- [ ] Read mode packs, arena, points ledger, actor chat, celestial impact, server
      notifications.
- [ ] Confirm the existing broadcast/chat paths are reused.
- [ ] Confirm no Lua is required for shop pads or core disasters.
- [ ] Confirm points never become spendable and never touch RPG gold.
- [ ] Confirm the actor rule (human == NPC) and zero-actor end.
- [ ] Confirm per-round reset and no orphan entities.
- [ ] Confirm result messages work for 0, 1, and 10 survivors.
- [ ] Confirm no mode-name branch.
- [ ] Confirm invalid content never stalls the loop.

## Migration phases

1. **M0 — specs and decisions.** This document and companions.
2. **M1 — core loop.** 10 actors, 10s intermission, no-repeat disaster,
   counter, zero-actor end, result message, points, shop-pad skeleton.
3. **M2 — real arena and two disasters.** Arena reset, falling blocks, Jason.
4. **M3 — shop and tools.** Touch pads, unlock thresholds, bot tools, food/toy
   actions.
5. **M4 — disaster catalog and composition.** One file per disaster, tags,
   weights, 20–50 handcrafted, then generator.
6. **M5 — actor chat/emotion.** NPC owner.
7. **M6 — celestial impact.** Generic high-energy body; moon instance.
8. **M7 — movement surfaces and ladders.**
9. **M8 — swimming.**
10. **M9 — weldable block house.**
11. **M10 — vehicles.**
12. **M11 — Luau, only after the sandbox gate.**

## Decision log

- 2026-12-03 — Infinite loop, 10 actors, 10-second intermission, no immediate
  repeat, per-server disaster number, non-spendable survival points, server
  tracked with local mirror, touch shop pads, per-round map reset, per-face flat
  surfaces, zero-actor early end, opt-in actor chat, JSON disasters now, Luau
  later. Context `ctx-6914372d2adf`.
- 2026-12-03 — The moon is a generic high-energy impact body, not a special
  wipe rule. Context `ctx-6914372d2adf`.
- Related existing issues: `issue-b80abf025211` (emergent physically grounded
  disasters), `issue-4df5f174932e` (composable disaster ingredients).
