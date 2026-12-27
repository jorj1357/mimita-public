# Quests, collectibles and achievements

**Status:** DRAFT — for review. No implementation or deployment is authorized by this document.

## Purpose

Give players clear goals during ordinary play, keep progress across devices,
and unlock each account achievement once. Examples include eliminating 100 NPCs
and completing 10 Payload matches. Support collections, challenges and optional
daily rewards without requiring the MiMITA VPS database to store their records.

## Existing owners and current evidence

| Concern | Existing owner and observed state |
|---|---|
| Identity | MiMITA account and authenticated join membership in `website/server/progression-routes.js` |
| Gameplay events | `src/persistence/persistence-emit.cpp` builds kill events; the server owns their origin |
| Account statistics | `src/persistence/persistence-queue.cpp` counts NPC and PvP kills separately, tracks revisions and requests periodic saves |
| Current durable store | `website/server/progression-routes.js` and migration 005 use PostgreSQL session membership, cumulative counters and processed batch receipts |
| Match results | `PersistenceMatchEvent` exists, but `enqueueMatchResult` currently only requests a save. A qualifying Payload completion and participant event need a traced producer |
| Website achievements | `users.achievements` and profile rendering exist. The inspected paths do not establish a verified award pipeline |
| World and mode progress | `rpg-world-profile-sync.md` and `mode-points-ledger.md` have separate scopes. Neither owns global achievements |
| Distributed content | `../world-projects/world-projects.md` discusses signed host logs and content-addressed blobs. Blob hashes do not establish reward eligibility |

The existing account-statistics pipeline remains intact. Its backend accepts
authenticated community-host submissions, checks membership and idempotently
applies cumulative differences. The approved policy allows a dishonest host to
fabricate gameplay. Source inspection does not establish production health or
runtime proof. No production data was read or migrated for this design.

## Scope and terms

- **Achievement** — a permanent account unlock with a stable ID, such as
  `npc_eliminations_100`. It can be granted once per account.
- **Quest** — an objective with progress and an optional reward. A quest
  definition specifies whether it is once-only or repeats.
- **Challenge** — an objective with explicit eligibility and optional start/end
  times. A challenge instance has its own stable ID.
- **Collectible** — an account-owned item identified by a catalog ID. A
  non-stackable collectible has one ownership record per account and item.
- **Daily reward** — an optional claim for a UTC date. Missing a day carries
  no penalty in the proposed default.
- **Confirmed** — the trusted storage service committed the record. A local
  cache and a popup are never proof of ownership.

This design excludes tradeable items, cash, paid rewards, competitive ranking,
cross-world RPG inventory and changes to existing account gold or XP. Reward
amounts and collectible art remain product decisions.

## Proposed storage and authority

Use a separate managed transactional store behind a small authenticated
serverless API. Keep account identity on the existing account service. The
service verifies a short-lived account credential or a scoped host session
credential. Do not ship database credentials to the game. Select a provider,
region, budget and credential issuer before deployment.

Partition records by stable account ID. Store progress per objective and
period, unlocks per achievement, ownership per collectible, and durable
operation receipts. The storage backend must support conditional writes and
atomic transactions across the affected records. A cache can accelerate
reads, but eviction must never erase ownership.

The proposed trust model accepts the existing community-host policy for
ordinary, nontradeable goals. A player editing their local JSON cannot
write a confirmed unlock. A host owner can still modify their host and invent
events. Signatures prove the sender, not honest simulation. Restricted,
competitive or valuable rewards require separately trusted simulation or
independent verification and a separate policy decision.

An account service signs short-lived, audience-scoped credentials after
checking host ownership and player join membership. Reject expired,
wrong-audience, foreign-account and unregistered-session requests. Scope host
permissions to eligible modes and event types. The client may read its own
progress and request an eligible daily claim. It cannot submit progress
amounts or set unlock flags. Public profile reads expose only approved fields.

No provider has been selected. The existing VPS database is not a fallback
for new reward records. Fully peer-to-peer storage alone cannot guarantee
one global unlock during partitions. Peer replicas may carry encrypted backups
or public catalog assets, while a trusted consistent service arbitrates claims.

## Rules

### R-PROGRESSION-UNLOCK-01 — One confirmed unlock

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | account achievements and collectibles | proposed progression service; existing gameplay event owner | - | 2026-12-24 |

For each account and achievement ID, at most one durable unlock and one
associated reward grant may exist. Commit unlock, ownership and reward receipt
atomically. Concurrent requests return the existing result after a conditional
write conflict. Duplicate delivery and lost acknowledgements must not grant
again. Local changes cannot establish a confirmed unlock.

Numbers: one unlock per account and achievement ID. Proposed retry and request
limits must be configured before implementation.

Good events: `progression.unlock.committed` with account, achievement,
operation ID and revision. `progression.unlock.duplicate` with the same
achievement and original receipt.

Bad events: `progression.unlock.rejected` with a bounded reason.
`progression.unlock.invariant_failed` if duplicate ownership or a mismatched
receipt is detected. Never emit success before commit.

Falsifier: two grants for the same account and achievement, or a local edit
that produces a confirmed unlock.

### R-PROGRESSION-OBJECTIVE-01 — Count eligible play

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | quests and challenges | proposed progression evaluator; existing server event owner | - | 2026-12-24 |

Count only server-confirmed, eligible events for authenticated participants.
NPC elimination uses the confirmed death owner and credited human attacker.
Payload completion requires a finished eligible match, one count per
participating account per match. Joining, spectating, aborted matches and
duplicate delivery do not count. Specify participation criteria in the
versioned catalog. Freeze the definition version for each active instance.

Numbers: example thresholds are 100 NPC eliminations and 10 completed Payload
matches. Cap displayed progress at the threshold.

Good events: `progression.objective.applied` with objective, event ID,
account, previous and new progress. `progression.objective.completed` with
the committed revision.

Bad events: `progression.objective.rejected` with duplicate, ineligible,
unknown definition or invalid scope reason.

Falsifier: a duplicate death or match increments progress twice, or a spectator
receives completion credit.

### R-PROGRESSION-DAILY-01 — Daily claim

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | optional daily rewards | proposed progression service | - | 2026-12-24 |

Use service UTC time to derive the claim date. Atomically create the
account/date claim and its reward receipt. Repeated claims return the same
receipt. The next UTC date opens a new claim. Do not trust device time.

Numbers: one claim per account per UTC date. Reward contents remain undecided.

Good events: `progression.daily.claimed` and `progression.daily.duplicate`
with date and receipt ID.

Bad events: `progression.daily.rejected` with reason. Never include secrets
in diagnostics.

Falsifier: changing the device clock grants an extra claim for the same UTC date.

## Ordering and retries

The host assigns a stable event identity for each confirmed death or finished
match, scoped to a unique host session and the relevant life or match
generation. Reuse the existing persistence event producers where possible.
Inspect NPC identity reuse and match generation before defining final IDs.
Never use client timestamps as identity.

Batch events off the simulation thread. Persist a receipt keyed by account
and event identity with a payload fingerprint. In one transaction validate
eligibility, deduplicate, update applicable progress, grant any completed
unlock, and record the response. Replaying an identical event returns the
original result. Reusing an ID with a different payload is rejected.
Receipts must survive retries and restores. A bounded retention policy requires
a durable replay watermark or equivalent rejection of expired events.

On a failed request retain the immutable batch and retry with backoff. New
events remain pending until their own acknowledgement. A crash may lose
unconfirmed in-memory events unless a durable host outbox is implemented.
Show pending and confirmed progress distinctly. Refresh the full authoritative
snapshot on sign-in or revision gaps. Local cache edits never upload as facts.

## Player experience

The game shows a goals panel with current count, target, completion and
claim status. Show a completion popup only after confirmation and suppress
repeat popups on reconnect. The collection view lists owned items from the
confirmed snapshot. Show the UTC reset time for daily rewards. The website
may display public achievements through the same read API with pagination.

## Failure, cost and privacy

Use bounded batches and rate limits, exponential retry with jitter and
backpressure. Do no network or storage I/O on the 60 Hz simulation thread.
Measure write operations per completed objective, latency, batch size and
queue depth in an isolated load run before choosing production limits.
Return explicit unavailable or pending states on outages. Never treat an
unavailable store as an empty account. Back up and restore progress,
receipts and ownership consistently. Account deletion and retention must
cover the separate store and its backups. Do not log credentials.

## Acceptance and rollout

1. Review identity, trust policy, provider cost and event semantics with owners.
2. Implement the separate service and conditional transaction in isolation.
   Prove concurrent duplicate requests, conflicting payloads, restart,
   expired credentials, tampered local files and UTC midnight transitions.
3. Connect one NPC goal and one Payload goal to the existing server owners.
   Exercise real runs and inspect pinned journals and committed receipts.
4. Add the game goals and collection UI, then optional daily claims.
   Verify restart, reconnect, offline display and one-time notifications.
5. Review measured cost, recovery and deletion before deployment. No existing
   statistics or RPG data are migrated without a separate reviewed plan.

## Open decisions

- Which managed store, region, spending limit and operational owner to use.
- Whether community-host trust is acceptable for each reward category.
- Minimum participation and anti-farming rules for Payload and NPC goals.
- Reward catalog, daily claim contents, visibility and retention periods.
- Whether a durable host outbox is required for unconfirmed progress recovery.

## Evidence and review

Source inspection only. No runtime or deployment proof exists for this design.
No previous implementation attempt is claimed. Review the current account
progression contract, mode ledger, world profiles and distributed world design
before implementation. Track work in `issue-73e7221e5ac4`.

## Decision log

### 2026-12-24 — Separate progression storage

Decision: propose a separate transactional service for new goals and ownership,
with the existing account identity and server-confirmed gameplay events.
Rationale: the user wants portable progress and one-time grants without storing
the new records on the MiMITA database server. Local files and peer caches
cannot enforce global uniqueness.
Evidence/context: `ctx-29ebe02884e3`, `issue-73e7221e5ac4`.
Agreement: draft proposal, pending owner review and provider selection.

### 2026-12-27 — Map Editor collectibles and Lua modes first

Decision: prioritize Lua-authored modes before the Map Editor progression
integration. Creators should eventually be able to place a sign or text object
for instructions and a collectible that grants an achievement when collected.
The confirmed achievement should appear on the player's public MiMITA profile,
subject to profile visibility settings. Link progression with levels and consider
rankings as follow-up design work.

Rationale: creators need a reusable way to reward exploration across worlds.
Use the account unlock contract above for permanent ownership; world-local RPG
items remain scoped to their world. The exact editor controls, reward eligibility
for creator worlds, XP/level mapping and ranking categories remain open. A sign
alone does not grant a reward. This decision does not authorize deployment or
change the existing Lua implementation queue.

Context `ctx-6372635deda0`; related draft `issue-73e7221e5ac4`.
