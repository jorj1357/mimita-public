# Luau monster spawner

## Intent and owners

R-MONSTER-SPAWNER-01. A server world script controls monster spawning using the existing `actor.spawn`, `actor.get_state`, `trigger.add` and `trigger.on_touch` capabilities. Actor roles and NPC templates remain the owners of reusable native defaults. Luau tables select those defaults and may override supported spawn fields. The native monster-zone owner retains reward handling through `spawn_zone`.

## Behavior

Each authored spawner has a stable name, position, radius, monster definition and mode. In proximity mode, a player entering the volume activates the spawner once per script lifetime. In population mode, the spawner fills to its configured living count without requiring a nearby player. When an owned monster dies or disappears, its replacement becomes eligible after the configured number of server ticks, default 60. Spawn failures are retried at a bounded interval. Each spawner tracks its own actor IDs.

## Evidence and failure behavior

Existing `luau.trigger.add`, `luau.actor.spawn`, `luau.actor.spawn.rejected` and `server.npc.admitted` events identify the trigger and spawned actors. Proximity must produce no spawn before player entry. Population mode must reach the requested count without players and replace a dead actor no earlier than the configured delay. Invalid role or template IDs must be rejected by the existing spawn owner. The script does not spawn unbounded actors on failed requests.

## Decision log

2026-12-23, user request. Reuse the existing server Luau spawn and trigger APIs. Keep the policy and monster definitions editable in the world script so tuning does not require a native build. The existing `monsterspawner` is the proximity baseline. Runtime verification of the population policy remains open.
