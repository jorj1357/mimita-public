// 2026-11-29
/* purpose
* define world-scoped RPG profile persistence and same-server profile visibility
* make offline test edits explicit while keeping multiplayer authority server-owned
* this file DOES NOT define platform-wide identity or global PvP statistics
* this file DOES NOT approve real-world-value currency or peer-to-peer money
*/

# RPG world profiles and same-server synchronization

**Status:** Desired behavior contract.

## Audience and authority

This specification applies to RPG profile, inventory, persistence, and same-server networking owners. It supplements [persistent player data](data-saving.md) for world-scoped RPG progression. The older account-wide statistics and central database path remain separate. The world-project store owns maps and world versions, not player profiles. Networking owns session transport and authoritative player transforms. One RPG profile owner owns gold, XP, and item state; UI, shops, pickups, drops, and commands must use that owner.

The local test profile is intentionally editable. A local file is not proof that a multiplayer reward was earned. The server owns shared-session state and decides what is accepted from a client. Real-world-value currency is outside this specification.

Each world selects whether it accepts locally edited test profiles into a
shared session. The host's per-world setting is explicit and visible at join.
When enabled, the replicated profile is labeled test data for that session;
when disabled, the server loads its own accepted profile revision. Neither
setting creates globally verified rewards.

## Model

A profile is scoped to a player identity and RPG world lineage. Use the stable project ID and fork lineage defined by [world projects](../world-projects/world-projects.md) for the durable world key; the map ID remains a prototype fallback only. Different RPG worlds stay isolated by default. Cross-world progression sharing requires an explicit shared progression group, and a host's decision to accept local test data applies only to that world. Do not infer sharing from equal map names or equal game-mode names. Its versioned state includes gold, XP, playtime, and inventory. Inventory entries use stable item-definition IDs, instance IDs where needed, quantity, and item attributes. The profile revision increases on each committed change.

Profiles live under the per-user world-project root, never inside the source checkout:
`%LOCALAPPDATA%/Mimita/WorldProjects/<project>/profiles/<account>.json`. The project
directory is the world lineage (for example the map or world id). When no world is
active, the `offline` project directory is used. A fresh clone therefore cannot carry,
overwrite, or delete local progress.

A session snapshot is a server-authored view of each connected player's current transform and RPG profile. One logical, versioned `RpgProfileSnapshot` event carries that player's complete current gold, XP, playtime, and item inventory at one profile revision, plus whether the state is test or server-accepted data. Send it on initial join, recovery, and after an accepted profile change. A client that commits a local test-profile edit or successfully applies a local profile load MUST publish one complete revision through the existing profile-snapshot owner when connected; the server still decides whether that test revision is accepted for the world. Do not send separate gold, XP, and inventory events. Position continues to use the existing authoritative movement and snapshot owners. A client receives only state needed for the current world session.

The client MUST scope a received profile snapshot to the world identity recorded
by its accepted join/map-change context (`requiredMapId` in the current network
owner). The server-only gamemode state is not a client world-identity source.
If no accepted world identity is available, reject/defer the snapshot with an
explicit diagnostic; never store a multiplayer snapshot under `offline`.

The logical profile event has one event ID and revision. Transport MAY split it into bounded datagrams; every fragment identifies the same logical event and revision and has its own transport-delivery identity when required by the reliable-event owner. The receiver validates the complete set, rejects conflicting or expired fragments, and applies the profile only after reassembly succeeds. Duplicate fragments and retransmissions are idempotent. An incomplete event MUST NOT expose partial balances or inventory. Initial roster delivery and recovery MUST be paced and bounded by each peer's reliable queue; a saturated queue leaves the roster item pending for retry and emits backpressure evidence. Profile state MUST NOT be bundled into per-tick position snapshots.

Save/load requests are ordered operations. Each has an operation ID, profile revision, enqueue tick, state, and result. States are `queued`, `running`, `applied`, `failed`, or `superseded`. A queued response is not a completed save. Applying a saved profile's values is a new local commit: its revision MUST exceed both the current in-memory revision and the revision stored in the file, so the restored complete snapshot can safely replace a newer shared test revision.

## Invariants

- Local RPG gold, XP, and inventory MUST be freely editable by the local owner in the local test profile.
- Local edits MUST persist across application restart when a save completes successfully.
- Multiplayer clients MUST NOT make their local profile file authoritative by submitting balances or inventory as facts.
- The server MUST validate and order shared-session profile changes and MUST reject duplicate event IDs.
- The host MUST choose the shared test-profile policy per world; a client MUST NOT silently override it.
- Gold, XP, and inventory MUST be applied from one atomic profile revision, not independent fields that can arrive out of order.
- A fragmented profile revision MUST be reassembled and validated completely before any field becomes visible; fragment loss, duplication, or reordering MUST NOT produce partial state.
- Same-server player state MUST be visible to all authorized clients in that session, subject to explicit privacy settings.
- Every received shared profile MUST remain scoped to the accepted session world; missing identity MUST NOT fall back to the offline profile.
- A player's position MUST come from the existing server-authoritative movement state, never from a profile file.
- Profile I/O MUST NOT block the fixed 60 Hz simulation tick or render/input loops.
- Queue overload MUST remain observable and bounded; it MUST NOT silently drop an accepted state change.
- Saves MUST use an atomic replacement or recoverable journal/checkpoint protocol so interruption cannot destroy the last known-good profile.
- Public diagnostics MUST NOT include passwords, tokens, private keys, or secret profile contents.
- A local checksum MAY detect accidental corruption but MUST NOT be described as anti-cheat or proof of earned rewards.

## Behavior

### Local test profile

The game loads the matching world-scoped profile asynchronously. A missing profile creates an empty profile with the selected RPG starter state. An unsupported schema or invalid record is quarantined with its path and reason; the previous file is preserved and the game reports that no profile was applied. The user can edit test values through an explicit test command or the same profile owner used by gameplay. Save writes a new revision and confirms only after durable completion. Load applies one complete revision at a tick boundary; partial state is never visible.

The current prototype stores this editable test profile at
`%LOCALAPPDATA%/Mimita/WorldProjects/<world-id>/profiles/<player-id>.json`. The current
file format is small and intentionally inspectable:

```json
{
  "schema_version": 1,
  "revision": 3,
  "gold": 12345,
  "xp": 678,
  "playtime_ticks": 987654,
  "items": {
    "wooden_sword": 1
  }
}
```

The server-owned accepted profile uses a separate namespace,
`<project>/profiles-server/<account>.json` under the same per-user world-project root,
so editing a test file cannot silently replace accepted progression. Implemented
2026-12-10 (Slice 1, `issue-f671d8d149fd`): `RpgProfileStore::enqueueSessionSave` /
`enqueueSessionLoad` queue atomic saves/loads on the existing worker, driven by the
Luau `profile.save` / `profile.load` capabilities (see
[luau-rpg-capability-gap.md](../mods/luau-rpg-capability-gap.md)). The account key is
`account-<accountId>` when the server has an authenticated account, otherwise the
sanitized persistent player name; a temporary session player ID MUST NOT be used as a
persistent filename, and an unbound identity is rejected loudly.
The current prototype uses the map ID as `<world-id>`; authored RPG worlds need
a stable world ID before profiles can be safely shared across maps or modes.

Single-player uses the same server-owned profile owner and save path as a
multiplayer session. A local client request reaches that owner through the
session command path, including for a loopback server. The editable test file
is an explicit test import, never an alternate source of accepted balances.
Host admin changes use the existing session admin grant system; they do not
depend on a hardcoded password or the developer-only `adminadmin` command.

The local owner may edit gold, XP, and item records directly for testing. The game does not infer legitimacy from file timestamps or from whether a text editor touched the file. Local edits are treated as modded test data and are not portable multiplayer rewards.

### Same-server profile visibility

On join, the server assigns the session player identity, queues profile lookup, and continues connection setup without waiting on disk I/O. Until the profile is ready, the client receives an explicit loading/default state and cannot spend or trade missing items. On completion, the server applies the whole profile revision and broadcasts a bounded snapshot or delta to session members. Initial roster delivery is paced per peer and resumes after backpressure; it MUST NOT enqueue an unbounded roster burst. Position remains in the existing transform snapshot stream.

During play, rewards, purchases, item grants, drops, and trades are atomic profile-owner transactions. The server orders each transaction, assigns a unique event ID, updates the profile revision, and queues durable storage. Retransmission with the same event ID is idempotent. Clients may display predicted UI but reconcile to the server revision.

A disconnected player stops receiving session updates. Their last completed server-owned profile revision is retained by that world's profile store; reconnect reads it before accepting new profile transactions. A local edited file cannot overwrite a newer accepted server revision.

### Queue behavior

Disk reads and writes run on bounded worker capacity, not in the 60 Hz simulation callback. The simulation enqueues compact immutable operations and applies completed results at a tick boundary. Each operation records enqueue tick, completion tick, queue depth, duration, result, and profile revision. Operations for one player preserve revision order; unrelated players may progress independently. Backpressure is reported to callers. The system coalesces redundant full snapshots only when it can prove that no committed event is lost.

The 999-player target is per session. It does not imply one globally shared world or unbounded broadcast. Profile loading is staggered and batched; active updates are delta-based and rate-bounded. When bandwidth or storage pressure rises, the system reduces redundant updates and defers noncritical persistence while preserving the server's accepted in-memory state and explicit pending status.

## Events and commands

The user-facing command surface includes `data_info`, `data_save`, and `data_load`; exact aliases are owned by the terminal command system. A request reports operation ID, profile scope, queued/applied/failed state, revision, and a useful error. `inventoryshow 1|0` is specified by the inventory UI issue and must display the same profile owner state.

Structured events include `rpg.profile.load.queued`, `.loaded`, `.failed`, `rpg.profile.save.queued`, `.saved`, `.failed`, `rpg.profile.apply`, `rpg.profile.sync.sent`, `.received`, `.applied`, `.rejected`, and `rpg.profile.queue.pressure`. Events include run/session/player IDs, world lineage, profile revision, operation/event ID, tick, queue depth, bytes, and duration. They exclude private inventory attributes unless a diagnostic explicitly needs a safe item count.

## Performance and resource rules

- Fixed simulation remains 60 Hz; persistence work MUST NOT execute file I/O on that thread.
- The acceptance target is 100 connected players in one session with profile synchronization enabled.
- Profile load completion, save queue delay, operation duration, queue depth, bytes per second, server tick duration, and missed ticks MUST be measured over a pinned run.
- Profile snapshots MUST be bounded by session membership and sent on initial synchronization, recovery, or a committed profile change, never on every movement tick. Pending unsent snapshots MAY be coalesced to the latest complete revision for that player, while preserving separately acknowledged transactions. A later transport optimization may encode a delta, but the logical event remains one complete atomic profile revision. Fragment and roster queues MUST have explicit byte, count, and age bounds and report saturation or expiry.
- Queue capacity and latency budgets are selected from measured 999-player load. Until measured, the implementation MUST expose queue depth and backpressure rather than claim a numeric latency guarantee.

## Profile upload identity

Every profile upload MUST bind to the server's existing authenticated session
identity. ICE and relay transports use their authenticated transport-to-player
binding. Direct UDP MUST resolve the claimed session player ID to the transport
connection identity already bound when that player joined, using the datagram's
source endpoint or an equivalent source-bound connection handle. The sender's
packet header alone MUST NOT authenticate a profile owner. The profile owner
ID and packet header player ID MUST both match the resolved session player;
otherwise the server rejects the upload before parsing or applying its
contents. The same authorization applies whether world test-profile sharing is
enabled or disabled.

`rpg.profile.sync.received`, `.applied`, and `.rejected` MUST include the
transport, authenticated session player ID (or zero when none resolved),
claimed owner ID, identity source, world, revision, and a stable reason code.
This makes endpoint-binding failures distinguishable from a disabled world
policy or malformed snapshot without logging profile contents.

**`R-PROFILE-SYNC-01` — no silent revision loss** (server session profile store)
- An upload that parses but is not accepted because its revision is older than
  or equal-but-different from the accepted session revision MUST emit
  `rpg.profile.sync.rejected` with `reason_code=stale_or_conflicting_revision`,
  the client revision, and the server revision. It MUST NOT be dropped silently.
- Good: the rejection event names both revisions so the client edit that lost
  the race is visible.
- Bad: an upload returns with no event, leaving a local test edit and the
  server session profile disagreeing with no evidence.
- Evidence: run `20261209_054929` — a client `data_profile item` edit at the
  same revision as the server's accepted purchase revision was ignored with no
  journal event; the next edit at a higher revision applied.

## Implementation queue

The RPG tracker `issue-f671d8d149fd` owns current implementation order, task
dependencies, source paths, and proof state. The profile target is world/player
scoping, autosave/load, same-server revision synchronization, and correct
operation through 999 concurrent players. Any lower configured limit is a
current implementation gap, not the target. Existing profile formats remain
readable or receive a recoverable migration.
## Acceptance

- A local test profile with selected gold, XP, and items saves, the process closes, and the same world reloads identical values at a new monotonic revision; paired journals identify the operation and file path.
- Editing the local test profile changes the next local load and is explicitly labeled unverified test data.
- Two clients in one server receive each other's server-authored profile revision and authoritative position; a replayed profile event is applied once.
- Pinned runs at 1, 2, 10, 100, and 999 clients prove the expected profile/position state. The run records server/client IDs, build identity, map/mode, bytes, queue depth, tick frequency, tick duration distribution, and missed ticks.
- During every population test, a queued save/load operation does not block the simulation thread; journaled queue and tick measurements demonstrate the result.
- Corrupt or interrupted writes preserve the last known-good profile and produce an explicit failure event.

## History and decision log

- Tried and did not work: on generation 916, run `20261129_234512`, the host
  enabled sharing and client 02 sent a valid one-chunk profile snapshot. The
  server emitted `rpg.profile.sync.rejected` with claimed owner 2 but resolved
  `player_id=0`; sharing was already enabled. This showed that the direct UDP
  packet path did not supply the authenticated-player pointer required by the
  new profile handler. A host terminal toggle alone does not prove profile
  synchronization.
- Currently working: generation 916 includes the host-controlled
  `rpg_profile_sharing <0|1>` terminal command, and runtime event
  `rpg.profile.sharing.changed` proves that host policy can be enabled. Local
  profile save/load is runtime-proven on generation 913. The shared profile
  upload identity and broadcast acceptance remain open under `issue-29115dfd03db`.
- Regression context: `issue-29115dfd03db`; session player IDs are temporary
  and MUST NOT be used as durable profile filenames.
- Decision (2026-11-29, `issue-29115dfd03db`): profile upload authorization
  MUST resolve identity from the transport's existing session binding. For
  direct UDP, match the claimed player to its join-bound source endpoint or
  equivalent connection identity; do not treat a client-supplied header ID as
  authentication. This was chosen after the generation-916 rejection event
  exposed a null authenticated-player pointer on the local UDP path.
- Verified on generation 919, run `20261130_001110`: sharing was enabled for
  `atdm`; client 02's revision 3 (gold 42, XP 7, `sync_sword` x2) was accepted
  by the server and applied by both clients under world `atdm`. The prior
  client-side world lookup used server-only gamemode state and incorrectly
  labeled snapshots `offline`; the client now uses accepted `requiredMapId`
  and rejects snapshots when that identity is missing. The 100-player runtime
  load, tick/memory/fanout capacity, and position-sync acceptance remain open.
- `MAX_PLAYERS` is already 100 in `src/network/schema/packet-common.h`; this
  configuration/source limit is not proof of a 100-client session.
- Runtime finding, generation 922/run `20261130_023903`: a late client was
  accepted but did not apply a roster profile. Its repeated initial join was
  treated as a rejoin and marked spawned before map-ready; the map-ready branch
  only seeded profiles while transitioning an unspawned player. Preserve the
  existing spawn gate across duplicate join requests so the accepted map-ready
  event remains the one-time roster-seed point. Already-spawned reconnects keep
  their existing spawned state.
- Verified on generation 922/run `20261130_023903`: client 02's local gold, XP,
  and item edits emitted complete revisions 1–3 without manual sync; the server
  accepted all three for `atdm`, and client 01 applied each revision. Client 03
  late-join catch-up failed before the above spawn-gate correction. Rebuild and
  repeat late-join proof before claiming that path fixed.
- Verified on generation 923/run `20261130_025418`: saved profile revision 3
  (gold 42, XP 7, `sync_sword` x2), edited gold to 999 at revision 4, and loaded
  the saved values locally. The loader applied revision 3 and auto-published
  it, but the server retained revision 4 and a late joiner received revision 4.
  This exposed the need for a load to commit restored values at a fresh higher
  revision; follow-up implementation and runtime proof remain pending.
- Decision (2026-11-30, `issue-29115dfd03db`): local committed profile edits
  publish one complete revisioned snapshot over the existing profile event;
  balances and inventory are not separate network updates. The transport may
  fragment this logical snapshot within its existing bounds.

## Verified follow-up (2026-11-30)

- Generation 924/run `20261130_030053` verified the complete revisioned snapshot flow and late-join catch-up. With host-controlled sharing enabled for `atdm`, client 02 automatically published gold 42, XP 7, and `sync_sword` x2. After saving revision 3, changing gold to 999, and loading, the restored values committed at revision 5. The server accepted revision 5; the existing client and a late joiner each applied player 2's revision 5 in `atdm`. This resolves the revision-3-on-load issue observed on generation 923 and confirms the join gate correction.
- Generation 924/run `20261130_030312` verified explicit local save/load across process restart. After the prior clients/server stopped, a fresh RPG Goblin process ran `data_load`; the journal reported `applied=true`, revision 4, and inspect showed gold 42, XP 7, and one item type. The saved JSON remained revision 3 with gold 42, XP 7, and `sync_sword` x2. This does not prove automatic startup loading.
- The selected event shape remains one full revisioned profile snapshot for gold, XP, playtime, and items. Existing bounded chunks are a transport detail. Profiles remain world-scoped unless the host explicitly enables cross-mode sharing for that world.
- The 100-client proof remains open. `MAX_PLAYERS = 100` is a configured limit, not measured capacity. No 100-client run or tick/fanout/memory measurements were performed.

## Non-goals

This specification does not define cross-world transferable balances, account-wide PvP rewards, anti-cheat for a locally owned device, encrypted peer backup, a decentralized ledger, or value redeemable outside MiMITA. Those require separate specifications and authority decisions.

## Decision log

- 2026-12-08 — A new local RPG profile starts with 100 XP, 100 gold, and the
  wooden sword. Autosave/load and `data_info`, `data_save`, and `data_load`
  operate on the world/player profile; the default death/respawn loop keeps all
  XP, gold, items, weapons, and upgrades. Hardcore percentage loss is an
  opt-in world rule. Context `ctx-1e88c5f7b76c`, issue
  `issue-f671d8d149fd`.
- 2026-12-08 — Purchases become server-accepted transactions. The server owns
  the accepted profile revision, validates offer/revision/gold/ownership, applies
  one purchase per request id, queues a durable
  `profiles-server` save, and broadcasts the accepted revision; the client only
  requests and renders. Join seeding uses an explicit per-world accepted-test-data
  policy so the server has an initial revision; it is not a global default.
  Rationale: the previous client-only purchase plus `world_sharing_disabled`
  upload rejection left the server blind to owned upgrades and made the purchase
  path a crash risk. Context `ctx-85f3a299ec15`, issue `issue-f671d8d149fd`.
- 2026-12-10 — The server accepted profile is the multiplayer source and uses
  `profiles-server/<account>`; the local `profiles/<account>` file stays
  editable test data and never silently replaces accepted progression. Every
  reward carries its kill → damage-share → reward → profile-revision chain; an
  audit failure holds/denies the reward and broadcasts the server-owned
  `DISAGREEMENT_SUSPICIOUS_REWARD` alert. The alert is visibility for possible
  cheating, not a ban or cryptographic proof. A local checksum is corruption
  detection only. Contexts `ctx-92ce7638086f`, `ctx-ef2ae940da0e`, issue
  `issue-f671d8d149fd`; capability map
  `../mods/luau-rpg-capability-gap.md`.

