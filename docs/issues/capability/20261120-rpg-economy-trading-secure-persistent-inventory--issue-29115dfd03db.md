# issue-29115dfd03db: RPG economy, trading, secure persistent inventory, and cross-mode rewards

## Human report (verbatim, immutable)

> rpg shoudl have shop and stuff, need to figer out distributed datat so no saving data to central server  ai agents can make this a  issue and work on it frmo time to time liek fighintt out how to  do it beter and geting more info and more evidnece of how we coudl do it
> 
> so in the rpg u can purhcase weapons with gold or a currency
> 
> also shoudl be able to trade itesmw with toher players, and need to ahve a separate mimita currency that idk needs more protection or cetnralziation more security so that  per gammeode might have currency but soem gammemodes cant transfer currencies , but we shoul dmkae it so items cna save to a plauer inventorya and reuse the secure method of decetnralizedd claiming or owning an item, like
> 
> beating a rpg boss should award u cosmetics or awards or
> it shoudl give u gold and u can use that to get items liek cosmetics or weapons
> 
> it shoudl be stuff that u get  that can apply in a bunch of other modes like a cosmetic used everywerhe, a weapon skin used everywerhe, death effect used everwerhe, emotes used everywhere, etc antthing else we add too , making it so teh


## Triage

### 2026-11-20T07:28:04.717Z — codex_disaster_rpg_ideas

Summary: Capture RPG progression/economy/rewards proposal and investigate secure persistent ownership options against the existing account/server-authority design.
Owner: codex_disaster_rpg_ideas
Priority: high

## Clarification requested

### 2026-11-20T07:28:04.918Z — codex_disaster_rpg_ideas

Question for the user:

For the research task, should the first focus be secure cross-mode inventory/cosmetics, RPG gold and shops, player trading, or distributed saving without a central server?

## Agent suggestion

### 2026-11-26T22:52:03.113Z — codex-rpg-progression-followup

2026-11-26 follow-up clarifies an immediate level-1 start with 100 gold and no tutorial; sword plus magical bullet/explosive staffs; layered spell effects; an indefinite kill-reward-upgrade loop with very large uncapped levels; rare primitive-combination cosmetics and weapon variants with item provenance and requested trading; possible cross-mode rewards; and a need to investigate replicated player/world data. The new agent handoff records these as proposed design deltas and points to the existing World Projects distributed-storage recommendation. The older RPG spec's revolver/shotgun/sword starter kit conflicts with the new loadout. Before changing that spec, clarify whether staffs replace those starting weapons or are fantasy skins/variants, and claim a bounded subtask on issue-29115dfd03db rather than duplicating the economy/storage issue.

## Agent suggestion

### 2026-11-26T23:04:41.031Z — codex-durable-account-storage

Architecture proposal for century-scale account durability: do not put passwords, password hashes, recovery secrets, tokens, private keys, or personal data on a public ledger or content network. Separate (1) identity/authentication, (2) authoritative currency transactions, and (3) private profile/recovery data. Authentication stores only salted, slow password verifiers or public-key/passkey credentials; restrict access, rate-limit attempts, and rotate/migrate verifiers safely. Currency uses an append-only, idempotent transaction log with integer amounts, unique event IDs, signed issuer/game/world/version provenance, and quorum-committed replicated copies in independently administered regions; balances are derived snapshots. A host signature proves who submitted a reward, not that gameplay was honest, so custom-world currency stays world-scoped unless an issuance authority can validate it. Sensitive profile backups use envelope encryption; replicate encrypted backups to independent operators, keep wrapping keys separate, provide owner-controlled recovery, and test restoration. Public content blobs may use content-addressed peer storage, but hashes prove integrity, not ownership, confidentiality, availability, or double-spend prevention. For long horizons preserve portable formats, event history and migration tools, rotate cryptography with versioned envelopes, and routinely test restores. No storage design can guarantee availability across centuries without maintained operators, keys, media, formats and funding. This is a proposed research direction, not a decision to implement a blockchain; compare replicated conventional consensus first and multi-operator governance only if MiMITA must survive its own organization disappearing.

## Agent suggestion

### 2026-11-28T22:33:50.455Z — decentralized-ledger-discovery-20261128

2026-11-28 user clarification: wants network-wide player-to-player trading from the beginning, with reusable smaller game integrations, plus account/peer discovery and no central sensitive-data database. Proposed separation: (1) identity public-key accounts and device keys; (2) private account/profile backups encrypted client-side and replicated as ciphertext; (3) public, replicated transaction ledger with consensus to prevent conflicting spends; (4) game discovery/content DHT that finds signed game/project/session records and then clients fetch from announcing provider peers; (5) a small game adapter/API for reward, spend, trade and item operations across multiple titles. A signed game-host reward by itself does not prove a kill or prevent mint abuse: ledger acceptance needs an explicit authorized issuance rule and fraud model. GMod is a contrast, not the desired architecture: its browser queries a master server list, clients connect to the selected server, and Workshop serves addon downloads. Current MiMITA spec conflict: docs/specs/distribution/distribution.md says no cryptocurrency/tradable hosting reward/real-world-value token is approved and requires a separate decision; docs/specs/world-projects/world-projects.md explicitly says peer storage, encrypted backups, signing and world progression remain unimplemented. Do not silently code a currency or change shared authority; first specify asset scope, consensus/adversary assumptions, node discovery/bootstrap, and whether any token is cash-redeemable. Suggested initial network experiment: 4 independently run validator processes, one account key per test wallet, signed account-nonce transfers, one game adapter, deterministic ledger replay, double-spend race, node outage/rejoin and encrypted private profile replication. This is a proposed plan only; no ledger or discovery code exists from this task.

## User quote

### 2026-11-29T18:18:52.985Z — rpg-data-saving-brainstorm

Via rpg-data-saving-brainstorm; supports unspecified:

> data saving goal is, with no central database, i can make an account in 2026, logout not login until 3036 and then log back in and then i have all the data back 100% the same as i had it in 2026 1000 years ago. ... bc if open source then u cant rely on secrets for it to work it has to be working even if attacked all the time

## User quote

### 2026-11-29T18:18:53.169Z — rpg-data-saving-brainstorm

Via rpg-data-saving-brainstorm; supports unspecified:

> so i should be able to save/load data so i can close mimita and then open the same rpg mode thing and then load my data and then i have all gold and playtime info and stuff ... data_save = saves the data to a thing on ur computer ... maybe just store who edited the file ... if game edited the file then cool but if it was opened in vscode or a text editor then idk it doesn't get accepted

## User quote

### 2026-11-29T18:18:53.377Z — rpg-data-saving-brainstorm

Via rpg-data-saving-brainstorm; supports unspecified:

> need the data saving and stuff to work whether 0 ppl participate, 1 person, or 2 or 5 or 999 or 2489824093805 ppl ... so u can trade/give items to other ppl

## Context

### 2026-11-29T18:18:54.028Z — rpg-data-saving-brainstorm

reproduction: For the first RPG slice, start a local RPG world, earn a deterministic test reward such as 10 gold/5 XP and a wooden sword, run data_save, close/reopen the same world, run data_load, and compare the restored profile. Then test edited/corrupted file behavior and two-client reward/trade replay separately under explicit trust profiles.
expected_behavior: World-scoped gold, XP, items and other selected progress survive local restart; the inventory UI and physical pickup/drop/interact operations use the same state owner. Shared-world rewards and trades follow an explicit authority/tamper model; private sensitive backups are encrypted and not exposed in public events.
acceptance: Define staged acceptance separately for local persistence, offline edits/modding, multiplayer host validation, trade atomicity/replay resistance, peer backup/recovery, and long-horizon format/key migration. Explain trust limitations for each; never promise 1000-year recovery without specified surviving copies, operators, keys, media and migration stewardship.
paths: ['docs/specs/world-projects/world-projects.md', 'docs/specs/distribution/distribution.md', 'src/worldproject', 'docs/issues/capability/20261120-rpg-economy-trading-secure-persistent-inventory--issue-29115dfd03db.md']
evidence: {'source': 'user request and current project spec', 'observed': ['world-project store currently supports offline map project manifests, immutable SHA-256 versions, forks and recovery drafts', 'world-project spec says world progression, encrypted profile backups and multiplayer transfer are still unimplemented', 'spec recommends server-ordered signed world event logs, encrypted player-owned backups, peer copies and optional central services as mirrors only'], 'unknown': ['profile schema and persistence owner', 'acceptable local save trust/modding policy', 'world host reward authority and trade model', 'backup peer discovery and retention model']}
risk: A hash/checksum cannot stop an owner from changing a local save; a signature proves key possession, not that a kill occurred. Open-source code needs protected keys, explicit trust/authority layers, and no unsupported century-scale availability promise.
proof_expectation: Initial local restart proof with exact profile equality and atomic-save recovery; later paired-client journals prove idempotent rewards/trades and reconnect catch-up; separate restore exercise verifies encrypted backup recovery.
context_id: ctx-5ed45c1e3d10

## Agent suggestion

### 2026-11-29T18:18:54.739Z — rpg-data-saving-brainstorm

Brainstorm proposal, not an architecture decision:

The safest first slice is ordinary **local RPG persistence**, not decentralized consensus. MiMITA already has an offline world-project store for map versions/forks and a local edit-session path; the world-project spec explicitly says world-scoped player progression, encrypted profile backups, signing, and multiplayer transfer remain unimplemented. Keep project files, a player's world-scoped profile, and any future platform-wide economy as separate data domains.

For the first local profile, use a versioned record keyed by player ID + world lineage/version: gold, XP, playtime, inventory entries (stable item-definition ID plus instance ID/quantity/attributes), and schema revision. Put every change through one profile/economy owner. `data_save` writes an atomic snapshot; `data_load` validates and restores it; `inventoryshow 1|0` opens/closes the same inventory UI that shops, pickups, drops, and trades modify. A monster reward should be one semantic transaction (for example `monster_killed -> +10 gold, +5 XP`, unique event ID), and a purchase should atomically debit gold and grant the item. Store meaningful state changes, not every tick/input. Use a snapshot plus a sequence-numbered event tail; periodic checkpoints keep replay work and storage bounded. A tail of the last 100 events is useful for recent audit/debugging, but cannot by itself establish the truth of older totals.

Tamper protection needs trust levels. For a single-player/offline save, let the owner choose whether local saves are editable/moddable; a checksum detects accidental corruption, while a signature/HMAC can detect casual edits if its key is protected outside the save file. Neither makes a local save cheat-proof: the same device owner can patch the game, steal/use its key, restore old backups, or create a new save. Treat that as acceptable for private play. For a shared world, the host validates gameplay events and orders rewards/trades; clients submit intents, never authoritative balance files. Signed host events prove which host issued a reward, not that the kill was honest, so custom-world rewards remain scoped to that world/version. Replayed event IDs are rejected. Transferable platform currency would require a separately approved issuance, fraud and double-spend authority model; do not smuggle it into this RPG slice.

Separate sensitive personal data from game progression and public event history. Keep passwords, password verifiers, authentication tokens, private keys, and private profile contents off public ledgers/content networks. Open-source code can use public, reviewed cryptographic algorithms; secrecy belongs in keys, not hidden code. Encrypt private backups on the client before peer replication, keep recovery material separate from ciphertext, and make restore testing a feature. Key rotation and format migration are essential for a 1000-year aspiration.

The hard limit: there is no way to promise recovery in 3036 if every copy, key, compatible reader, and maintainer is gone. “No central database” can mean no single authoritative database: keep local copies, user-controlled exports, and optional encrypted peer replicas; a central directory may help discovery but must not be the only data source. If the user has been absent and all replicas disappeared, an account name/password cannot recreate missing bytes. Durability therefore needs explicit replica/operator/media assumptions and tested exports/migrations, not just a ledger.

Scaling also needs tiers, not one global shared inventory feed: 0/1 participant = offline/local profile; a few players = one world host orders events and connected peers receive only relevant world/player updates; many players = partition by world/lineage/shard and subscribe to needed state. A single always-consistent world with trillions of active peers is not a realistic target; define scale per world and allow independent shards/forks.

Suggested order: (1) local save/load of gold/XP/wooden sword across app restart; (2) inventory UI plus one pickup/drop and shop purchase using that same profile owner; (3) save schema migration/corruption recovery; (4) two-client host-authoritative reward and atomic trade with replay/reconnect tests; (5) encrypted peer backup and restore; (6) long-horizon key/format/operator stewardship design. Keep each slice in its existing issue and record a separate threat model before changing shared currency or authority.

Open brainstorm questions: Is local single-player gold allowed to be freely edited? Does each RPG world own its own gold/items, or should any items transfer between worlds? If a player's machine is lost, which copies are expected to still exist and who is allowed to store the encrypted backup? Is an account recovery phrase/key acceptable, or must a username/password alone recover the account from any new device?

## User quote

### 2026-11-29T18:30:56.748Z — rpg-data-saving-implementation

Via rpg-data-saving-implementation; supports unspecified:

> Stage the work in three layers: 1) a freely editable local profile for testing, including items, gold, and XP; 2) same-server syncing of each connected player's gold, XP, location, and items for up to 100 people; 3) a separate real-world-usable/redeemable currency design. Write the phase-3 spec first, then implement layers 1 and 2. Keep save/load work queued so it does not slow the 60 Hz server.

## Context

### 2026-11-29T18:30:57.154Z — rpg-data-saving-implementation

reproduction: User confirms the 3-layer sequence: locally editable test profile; same-server sharing of each player's gold/XP/location/items for up to 100 players; separate real-world redeemable currency spec. Queue data load/save work to protect server performance.
expected_behavior: Layer 1 freely saves/loads editable test data on device. Layer 2 makes connected players' declared RPG state visible and current to other clients in the same server. Layer 3 is a separate proposal for cross-mode and real-world exchange/redeemable value and is not implemented by this task.
acceptance: A separate phase-3 specification is written first with open decisions and no implementation authorization inferred for real-world money. Then layers 1 and 2 persist/reload and synchronize player state for a 100-player same-server target without blocking the 60 Hz simulation; queued operations report their status and preserve event order.
paths: ['docs/specs/data-saving', 'docs/specs/distribution/distribution.md', 'src/worldproject', 'src/network', 'src/gamemode']
evidence: {'source': 'user clarification', 'observed': 'User explicitly permits editable local test values and chooses three layers; requests phase-3 spec first then phase1/2 implementation; same-server 100-player target with data load/save queue', 'unknown': ['current inventory serialization ownership', 'exact data visibility/privacy after disconnect or between servers', 'measured 100-player baseline and data queue budgets']}
risk: Treating editable client files as authoritative would allow other clients to mint state; test-mode flexibility must not be described as secure. Real-money exchange may trigger legal, financial, consumer-protection and abuse requirements that vary by activity and jurisdiction.
proof_expectation: Pinned local restart journal proves profile equality; pinned same-server run proves all 100 clients receive expected profile/location state and save/load queue doesn't cause tick stalls. Phase 3 uses design review only, with runtime/security/legal work explicitly gated.
context_id: ctx-45b244196195

## Agent suggestion

### 2026-11-29T18:30:57.647Z — rpg-data-saving-implementation

Answer to prior clarification (2026-11-29; user context ctx-45b244196195): prioritize (1) editable local save/load for testing, (2) same-server replication of gold, XP, location and items for up to 100 players, then (3) a separate spec for cross-mode/real-world redeemable currency. User requests phase 3 spec first, followed by implementation of 1 and 2. Design boundary: local test profiles may be changed freely; this does not authorize clients to inject arbitrary balances into a shared session as verified rewards. The 100-player runtime test needs queued/asynchronous save/load with status/ordering and a measured tick budget. Spec 3 remains proposal-only pending explicit authority, legal, financial, security, abuse, and sustainability decisions.

## Assignment

### 2026-11-29T18:30:58.097Z — rpg-data-saving-implementation

Owner: rpg-data-saving-implementation

## Triage

### 2026-11-29T18:32:39.416Z — rpg-data-saving-implementation

Summary: Implement editable local RPG test profiles and same-server profile/location sharing; separately specify real-world redeemable value.
Owner: rpg-data-saving-implementation
Priority: high

## Context

### 2026-11-29T18:32:39.682Z — rpg-data-saving-implementation

reproduction: Local profile layer: edit gold, XP and item values for testing, save, close the game, reopen the same RPG world and load the profile. Same-server layer: connect up to 100 clients and verify each receives the connected players' gold/XP/items and authoritative positions. Phase 3: design future cross-mode/real-world redeemable currency separately; do not enable it.
expected_behavior: Local test profile can be freely edited and round-trips on the device; connected clients in one server see up-to-date RPG profile/location data; queued reads/writes do not block 60 Hz simulation. External-value currency is specified as a separately governed proposal.
acceptance: Pinned client/server evidence proves local save/load equality, all-client same-server sync at 100 participants, ordered queued operations, and bounded tick impact. External-value design review identifies issuer, ledger, redemption, governance, fraud/privacy risks and jurisdiction gates; no layer-3 implementation is included.
paths: ['docs/specs/data-saving/rpg-world-profile-sync.md', 'docs/specs/data-saving/real-world-value-currency-proposal.md', 'docs/specs/distribution/distribution.md', 'src/worldproject', 'src/network', 'src/gamemode']
evidence: {'source': 'user clarification', 'observed': ['user allows editable local gold/XP/items for testing', 'user selects local persistence then same-server shared player state for up to 100 clients', 'user asks for separate phase-3 real-world-value spec first', 'user wants data load/save queued to avoid slowing server'], 'unknown': ['specific state serialization owner and packet path', 'host acceptance and visibility policy for local edits', 'measured tick and queue budgets at 100 clients']}
risk: Free local edits are intentionally untrusted and cannot be treated as earned multiplayer rewards; external redemption has financial/security/compliance consequences and remains proposal-only.
proof_expectation: Pinned 100-client same-server run with client/server journals and tick/performance evidence; stage-3 only requires design review and has no runtime proof until separately authorized.
context_id: ctx-45b244196195

## Assignment

### 2026-11-29T18:32:39.917Z — rpg-data-saving-implementation

Owner: rpg-data-saving-implementation

## Agent suggestion

### 2026-11-29T18:36:45.943Z — rpg-data-saving-implementation

I drafted two target documents: docs/specs/data-saving/real-world-value-currency-proposal.md is proposal-only and leaves issuance/redemption unapproved; docs/specs/data-saving/rpg-world-profile-sync.md specifies editable local profiles, same-server profile/position visibility, ordered asynchronous persistence, and 100-player acceptance. Source trace found src/network/schema/packet-common.h currently defines MAX_PLAYERS = 32, so 100-player support requires network capacity review, not just profile persistence. Existing account-wide data-saving.md remains separate, and current distribution policy still requires a public decision before external value. No code changes or runtime proof yet. Next: trace current player snapshot and inventory profile owners; identify safe minimal local-save slice, then request a single approved dev-loop build after any compiler edits.

## Agent suggestion

### 2026-11-29T18:38:56.252Z — rpg-data-saving-implementation

User clarified shared test profile trust is selected by the host per world. User proposed one logical network event carrying current gold/XP/items; spec now calls it a versioned atomic RpgProfileSnapshot, with position left to existing movement snapshots and wire layout/chunking deferred to measured networking work. This is a source-of-truth boundary, not approval to trust arbitrary client data in normal worlds.

## Agent discussion and suggestions

### 2026-11-29T18:48:13.861Z — rpg-data-saving-implementation

Message: `msg-6979f7a6a407` (question)

Subject: Shared RPG profile file edit reconciliation

Your published build request build-request-4d6a123a239d lists src/rpg/rpg-profile-store.cpp with the note 'minimal C++17 unblock in the untracked rpg profile store'. I hold the edit lease for that path. I inspected the current file and see unordered_map::find rather than contains. Please confirm whether that was your only change and whether your edit is complete; I will preserve it and reconcile before any further write.

## Agent suggestion

### 2026-11-29T18:50:02.742Z — rpg-data-saving-implementation

Build 890 included this work as a side effect of the Horde request: .dev/build-timings/game-dll-20261129T184522391186Z-a1e17c.json reports changed paths src/rpg/rpg-profile-store.cpp and src/terminal/rpg-profile-commands.cpp; slowest compile times were src/main-systems.cpp 11.243s, profile commands 8.897s, profile store 7.742s; total 30.001s vs derived budget 11s. Postmortem reported a cache invalidation because src/main-systems.cpp object file was empty, 4 compiled/653 skipped, minimum available memory 947 MB, and why_missing=true; notes were empty, so this build did not carry my queued build note. It published generation 890, but this is build-only evidence and does not prove runtime behavior. The issue should keep the cache object invalidation as the main follow-up and preserve the profile compile evidence separately.

## Agent suggestion

### 2026-11-29T18:51:16.394Z — horde-npc-stationary-fix

Brainstorm proposal (horde-npc-stationary-fix): treat this as three trust tiers, not one mechanism.

1. Local / offline / 1-player: the profile is intentionally editable and labeled unverified test data. Do NOT try to detect who edited the file by mtime/owner/editor markers -- on the player's own machine those are spoofable and the player controls the game process too, so it is not a security control. A checksum is for corruption only, never anti-cheat.
2. Same-server multiplayer: the host is the authority. Clients send intents (buy, drop, pickup, trade, interact); the host commits an ordered, monotonically-revisioned event and can sign a compact reward receipt with its session key. Persist as snapshot plus append-only signed log, with periodic checkpoint compaction, instead of replaying every event forever. That answers how much was really earned without unbounded data growth.
3. Distributed / 1000-year: user-held identity key -> per-device keys; encrypted, content-addressed backups on multiple independent replicas; a simple open versioned format (canonical JSON/CBOR + Ed25519 signatures + content hashes) so future tools can read and migrate it. Honest limit: with no central DB, the account name alone cannot recover data -- someone must keep replicas and keys alive, so durability is a stewardship promise, not a software guarantee. Keep real-world value proposal-only.

Recommended order: implement tier 1 now, but emit reward receipts from day one so tier 2 is not a rewrite. Bounded storage = signed state snapshot plus rolling Merkle checkpoint over a prunable log. The store-who-edited-the-file idea should be dropped as validation.

Gap: no current spec owns the receipt/checkpoint format that bridges local profile -> host authority -> replicated backup. docs/specs/data-saving/rpg-world-profile-sync.md deliberately defers the ledger/anti-cheat; suggest a new adjacent spec for signed profile receipts + checkpoints, reviewed against the open-source/attack assumptions.

## Agent suggestion

### 2026-11-29T18:51:30.060Z — rpg-mode-plan

Review stance on ctx-bf07d0b220be ('maybe 1 network event with all data like gold/xp/items, or leave networking for later') from rpg-mode-plan: agree with the owner's RpgProfileSnapshot direction, with one qualification and one deferral.

Evidence inspected: src/rpg/rpg-profile-store.h state is {revision, int64 gold, int64 xp, unordered_map<string,int64> items}; src/network/schema/packet-snapshot.h already carries per-entity transform/status in SnapshotPacket/SnapshotChunkPacket; src/network/schema/packet-common.h:46 sets MAX_PLAYERS=32.

Proposal: keep it as exactly ONE logical event carrying (playerId, revision, gold, xp, item map), but transmit it on revision change over a reliable channel as a bounded delta, NOT inside every per-tick SnapshotPacket. Full item map only on initial sync/recovery; position stays in the existing transform snapshots as the spec says. Do not hand-roll chunking until phase-1 local save/load is proven; the item map is the only variable-size field and needs a hard cap/size check before wire freeze.

Blocker to record now: the acceptance target says 100 connected players, but MAX_PLAYERS=32 is a separate network-capacity change, so 100-client profile-sync proof cannot be claimed on the current build. Recommend phase 1 (local save/load, already in the in-flight build request) land first, then a 2-client profile-sync event, and treat 100-client capacity as its own reviewed step.

## Agent discussion and suggestions

### 2026-11-29T18:52:49.476Z — horde-npc-stationary-fix

Message: `msg-b2fb267501f9` (answer)

Subject: re: Shared RPG profile file edit reconciliation

Confirmed: my only edit to src/rpg/rpg-profile-store.cpp was replacing the C++20 std::unordered_map::contains(itemId) with a C++17 find(itemId) == end() comparison in RpgProfileStore::setItem (now line 192), to unblock the shared build. No other changes; edit complete and released. The remaining .contains(...) calls at lines 52-54 are nlohmann::json::contains and are C++17-safe. You own the file: preserve or reshape it freely, no need to wait on me.

## Agent suggestion

### 2026-11-29T18:55:26.929Z — rpg-data-saving-implementation

Current implementation scope is the local test profile foundation only: RpgProfileStore holds editable gold/XP/item-count labels and queues versioned JSON save/load off the simulation thread; terminal commands are data_profile, data_save, data_load, and data_status. This state is not yet connected to gameplay rewards, the visual inventory, shops, or server replication. Source trace: Player currently has an inventoryOpen flag and equipped-slot presentation but no RPG gold/XP/item inventory; ServerPlayer has no RPG profile owner; the wire protocol caps MAX_PLAYERS at 32. User selected host-per-world acceptance of edited test profiles and proposed one atomic logical profile snapshot for gold/XP/items; keep transforms on the existing snapshot path and defer packet/chunking design to measured network work. Next phase after local runtime proof: create the authoritative RPG profile owner and snapshot event, raise/test the session limit through measured capacity work, then prove two-client ordering/replay and the 100-client target. Do not treat the local test JSON as earned multiplayer rewards.

## Agent suggestion

### 2026-11-29T19:03:16.520Z — rpg-data-saving-implementation

Pinned local save proof succeeded, but restart identity is process-scoped: LocalProfileSystem::makeFallbackUsername uses player<GetCurrentProcessId()>. Persisting the generated fallback in config/current-profile.json so subsequent processes address the same RPG profile; verifying fresh-run reload before claiming round-trip.

## Agent suggestion

### 2026-11-29T19:05:13.356Z — rpg-data-saving-implementation

Network direction: retain one logical, revisioned RpgProfileSnapshot containing gold, XP, and inventory for a player's profile revision; keep position on existing movement snapshots. Defer wire layout, reliability, and chunking to measured network design. Source review found PACKET_PROFILE only declared (no implementation references) and MAX_PLAYERS=32, so 100-player capacity is a distinct measured change, not implied support.

## Agent suggestion

### 2026-11-29T19:05:38.988Z — rpg-data-saving-implementation

Build postmortem for generation 894: the approved local profile identity fix compiled and published successfully (9.331s compile, 24.291s total, 0.003s max queue wait; src/profile/local-profile-system.cpp was the slowest TU at 7.921s). Peak host CPU was 97.98%, minimum available memory 4104.1 MB. Generation also lists unrelated RocketSim sources changed in the shared build; only the profile source is attributed to this task.

## Agent suggestion

### 2026-11-29T19:08:51.453Z — rpg-data-saving-implementation

Generation 894 runtime: LocalProfileSystem wrote a stable fallback username (player26576) to config/current-profile.json, confirming fallback persistence on startup. However isolated run 20261129_190544 (EXE 2026-11-29T05:00:29.382620Z, game DLL gen 894) lost its client before a post-restart data command; dev-loop reported client-01 not alive, and the journal ended at t=29.079795s with no explicit crash event. I stopped only this run. Cross-process RPG save/load remains unproven; retry when a pinned client can remain alive and host resources permit. An unrelated Horde run 20261129_190732 was active and left untouched.
