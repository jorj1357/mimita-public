# Network session lifecycle and reliable spawn contract

Status: proposed 2026-12-03. Owner: session/transport. Consumers: combat,
gamemodes, dev-loop, proof.

This specification closes the gap that produced the 2026-12-03 live failure:
a client connected, moved, and rendered, but a respawn spawn packet was dropped
without an ACK, so the server never marked the player Active and every attack
was rejected `spawn_invalid`.

## Decision

One session state machine owns join, map, spawn, death, respawn, equip
identity, and reconnect. A live client MUST reach `Active` on every life or
emit one terminal reason. No subsystem may infer "active" from a connected
socket, a received snapshot, or a locally reconciled position.

```text
Connecting
  -> Joined
  -> MapReady
  -> SpawnPublished
  -> SpawnAcked / Active
  -> Playing
  -> Dead
  -> Respawning
  -> SpawnPublished (new generation)
```

## Channels

- **Reliable ordered:** join acceptance, map change, spawn, death, respawn,
  inventory, equipped identity, match-state transitions. These carry a session
  ID and a monotonic event ID. They must arrive, in order, before the next life
  becomes eligible.
- **Reliable event-deduplicated:** damage results, explosions, effects,
  projectile destruction. Duplicates are ignored; ordering is not required.
- **Unreliable sequenced:** snapshots, projectile correction, transforms.

Spawn, death, respawn, and equip MUST NOT be delivered only through the
event-deduplicated channel.

## Session identity

- The server owns the session ID for a player connection. It is stable for the
  connection and changes only on a new join or an explicit reconnect.
- A session change MUST be announced in a packet the client already processes
  (Welcome, JoinAccept, or ReconnectAccept).
- The client MUST adopt the announced session before accepting later reliable
  events.
- If the client receives a session-control packet (spawn, respawn, reconnect
  accept, welcome) with a different session, it MUST adopt the new session,
  discard stale processed-event bookkeeping, and ACK the packet.
- A session mismatch on an ordinary event may be dropped, but MUST be logged
  once as `network.reliable.session-mismatch` with both IDs.

### R-NET-SESSION-DAMAGE-01 — Session teardown discards queued presentation

On leave, connection replacement, rejection, or terminal teardown, discard
client-side confirmed-damage presentation entries belonging to the ending
session, including the local-victim queue and process-global remote-victim
queue. Emit `network.client.damage.queue.cleared` with the teardown reason and
separate discarded-entry counts. The queue is presentation timing only, not
authoritative health. Never flush an old queue after a new join; the new
server's snapshot supplies authoritative health for the new session.

## Spawn handshake

1. The server publishes the spawn: generation, transform epoch, health,
   loadout, equipped identity, session ID, event ID. It sets
   `spawnState = AwaitingSpawnAck` and records `spawnPublishedTick`.
2. The client applies the spawn, sends `SPAWN_ACK` with generation and epoch,
   and sends the reliable-event ACK.
3. The server validates the ACK (generation, epoch, session). On success it
   sets `spawnState = Active`, records `client.attack.eligible`, and only then
   accepts attacks.
4. If no valid ACK arrives within `spawn_ack_timeout_ticks`:
   - re-publish the spawn with a fresh event ID and the current session,
   - increment `spawn_retry`,
   - after `spawn_retry_max`, either force `Active` with a loud
     `server.spawn.ack_timeout.forced` record or emit a terminal reason.
5. A client that sees a newer spawn generation in an authoritative snapshot
   may send a bounded `SPAWN_ACK` for that generation/epoch, so a lost spawn
   packet cannot deadlock the life.

A player in `AwaitingSpawnAck` is not a legal attack source. A player in
`Active` must never be rejected for `spawn_invalid`.

## Per-life equipped identity

- On respawn, the server preserves the previously equipped item when it is
  still owned and allowed by the new loadout; otherwise it selects the
  documented default.
- The authoritative equipped identity and equip revision are published before
  attacks from that life are eligible.
- The client may predict the visual switch and fire after its local switch,
  but a request for an owned weapon with the current spawn generation is legal
  during the equip round-trip. The server MUST accept it, adopt the requested
  identity if needed, and record `weapon.attack.equip_adopted`; it MUST NOT
  reject a legal post-respawn shot with `weapon_not_equipped`.
- Requests from an earlier spawn generation are rejected as stale.

## Required events

Good events:

- `server.spawn.published{generation, epoch, session, event_id}`
- `client.spawn.adopted{session}`
- `client.spawn.acked{generation, epoch}`
- `server.spawn.activated{generation, epoch}`
- `client.attack.eligible{generation}`
- `weapon.attack.fired{request_id, requested_tick, fired_tick}`

Bad events (loud):

- `server.spawn.ack_timeout{generation, retry}`
- `server.spawn.ack_timeout.forced{generation}`
- `network.reliable.session-mismatch{expected, actual, packet_type}`
- `weapon.attack.rejected{reason="spawn_invalid"}` while the server's
  `spawnState == Active`
- `weapon.attack.rejected{reason="weapon_not_equipped"}` for an owned weapon
  in the current generation during the equip grace

## Acceptance

One pinned run with a real player:

- Room code is populated at launch.
- `network.mode.active` is observed.
- `spawn.activated` is observed for three consecutive lives.
- One accepted attack is observed on every life.
- The rocket launcher fires on life 2 or later without a manual re-equip.
- No `spawn_invalid` rejection while the server is Active.
- No `weapon_not_equipped` rejection for an owned, current-generation weapon.
- A lost spawn ACK recovers within the timeout and produces exactly one
  `server.spawn.ack_timeout` record.

## Failure modes and recovery

- Lost ACK: timeout re-publish, then force Active with a loud record.
- Session rotation: adopt on session-control packets; announce the new ID.
- Reconnect to a different server: reset spawn, session, and processed-event
  state; start a fresh handshake.
- Client connected but never spawned: the dev-loop launch is not ready; report
  `client_spawn_timeout` (see `launch-feedback.md`).

## Open decisions

- Whether the reliable ordered channel is a new transport facility or a
  sequencing layer over the existing reliable-event envelope. The contract is
  the same; the implementation may reuse the existing ACK path.
- Whether the server forces Active after the retry budget or reports a
  terminal failure. Default: force Active for a local/listen server and report
  a terminal reason for a remote server.

## Spec-first history

- 2026-07-18 networking notes: reliable ordered must cover spawn/death/respawn;
  "works first life, breaks second life" is not acceptable.
- 2026-10-16 journal: 26 post-respawn `weapon_not_equipped` rejections,
  including rocket launcher; no generation field to prove causation.
- 2026-12-03 live run `20261203_193622_01`: 52 attacks, 44 `spawn_invalid`, 0
  fired; server spawn generations 1->8, only generation 1 ACKed; reliable
  event sessions rotated and pending events grew to 19.
