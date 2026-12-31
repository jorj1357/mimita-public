# Luau monster spawner

## Intent and owners

R-MONSTER-SPAWNER-01. A server world script controls monster spawning using the existing `actor.spawn`, `actor.get_state`, `trigger.add` and `trigger.on_touch` capabilities. Actor roles and NPC templates remain the owners of reusable native defaults. Luau tables select those defaults and may override supported spawn fields. The native monster-zone owner retains reward handling through `spawn_zone`.

## Behavior

Each authored spawner has a stable name, position, radius, monster definition and mode. In proximity mode, a player entering the volume activates the spawner once per script lifetime. In population mode, the spawner fills to its configured living count without requiring a nearby player. When an owned monster dies or disappears, its replacement becomes eligible after the configured number of server ticks, default 60. Spawn failures are retried at a bounded interval. Each spawner tracks its own actor IDs.

## Evidence and failure behavior

Existing `luau.trigger.add`, `luau.actor.spawn`, `luau.actor.spawn.rejected` and `server.npc.admitted` events identify the trigger and spawned actors. Proximity must produce no spawn before player entry. Population mode must reach the requested count without players and replace a dead actor no earlier than the configured delay. Invalid role or template IDs must be rejected by the existing spawn owner. The script does not spawn unbounded actors on failed requests.

## Decision log

2026-12-30 — Part-bound RPG encounter milestone, user context
`ctx-37557b68d9d1`. A creator should be able to put a server Script under an
anchored map part and use `script.parent` as its spawn center. The parent
snapshot exposes the authored block ID and world x/y/z at script startup.
Unparented scripts receive nil. Copying the part and script must use the new
parent position. Moving the part requires restarting the script.

Proximity mode checks living players every second. While any player is inside
the radius, it may spawn one NPC per configured interval, up to the number of
living actors owned by that spawner. Leaving stops new spawns. Population mode
continues independently of player proximity. Failed spawns must not consume
capacity. Existing NPC spawn and replication owners remain authoritative.

The script emits bounded `monster-spawner.status` changes and
`monster-spawner.spawned` results through `log.event`, including parent ID,
living count, limit, nearest distance and spawned ID. Proof uses a visible
isolated RPG playtest with the player outside, inside, at the cap, and outside
again. Journal entries must agree with actual `luau.actor.spawn` events. A
second player must share the same cap. A rejected spawn or script failure is
bad evidence. Human visual acceptance remains separate.

Each spawned actor carries the spawner ID in its name. On script reload the
script adopts matching living actors to avoid filling a second population.
Use one spawner Script per block and unique IDs for explicit project spawners.
The name is a tracking convention for this example. Renaming an actor prevents
recovery on reload.

Create the example with `creator_template <new-project-id> rpg-spawner-proof`,
then use `mapeditor play_local <new-project-id>`. The green floor ring marks
the radius. The attached Script holds the editable settings. The example's
source is embedded in the template map and should be kept in sync with
`scripts/creators/monsterspawner.luau`.

Run `python devscripts/spawner-proof.py logs/<date>/<run-id>` to summarize the
actual journal. Add `--out <file>` to save the report. The command checks
native spawn confirmations, the observed cap and reported limit violations.
Use `devscripts/scenarios/rpg_spawner_part_proof_v1.json` for the visible
isolated walkthrough. Multiplayer and human visual review remain separate.

2026-12-23, user request. Reuse the existing server Luau spawn and trigger APIs. Keep the policy and monster definitions editable in the world script so tuning does not require a native build. The existing `monsterspawner` is the proximity baseline. Runtime verification of the population policy remains open.

## RPG team and appearance correction

R-MONSTER-SPAWNER-01. An explicit `actor.spawn` team overrides the role's
default after spawn finalization. The RPG example selects team 1 for monsters
and the goblin role for the fixed goblin appearance. RPG players use team 0.
The existing damage policy remains unchanged. Spawn events must report
`role=goblin`, `avatar=goblin`, `team=1`, and a live interaction must show
authoritative health decreasing. A spawn reporting team 0 or a different
avatar is a failure. Existing worlds need their attached Script updated.

2026-12-30, RPG playtest report. Run `20261230_070742` reported team 0 for
the goblin role. The explicit team field was applied before the shared spawn
finalizer and then overwritten by the role. Preserve explicit overrides at
the final boundary and keep the role's appearance. Head-attached authored
BillboardGui remains a separate authoring capability. Existing world-space
GUI supports static and surface anchors, and the built-in healthbar uses the
actor head anchor. A future authored billboard should follow the actor's
posed head and read replicated health without owning gameplay health.
