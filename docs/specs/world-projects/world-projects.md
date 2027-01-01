<!--
Purpose: Define portable creator-owned world projects, versions, assets, and
world-scoped player data for MiMITA.
Audience: World, editor, networking, and persistence implementers.
Does not: Define RPG combat balance, a platform currency, or a cryptocurrency.
Status: Desired behavior and architecture recommendation. The local map
project CLI is an initial offline foundation; in-game integration and
multiplayer collaboration remain unimplemented.
-->

# MiMITA World Projects and Distributed Data

## 1. Goals

A world is a creator-owned, versioned project that can be opened, forked,
edited live, saved, exported, and played without requiring the original creator
or mimita.fun to be online. The same project model should later support other
creator tools, including music collaboration, without making those tools part
of the RPG editor's first slice.

Separate these data domains:

1. **Project source:** authored map, chunks, generation rules, NPC presets,
   interactions, world overrides, scripts when supported, and package metadata.
2. **Published version:** immutable project tree and dependency identities.
3. **Live edit session:** the host's authoritative working version and ordered
   edit operations.
4. **Player profile:** account identity, encrypted recovery data, and
   world-lineage-scoped progression records.
5. **Platform economy:** future shared items or currencies. It is not the same
   source of truth as a world's gold, XP, or custom currencies.

## 2. Project identity, versions, and forks

Every project has a stable project ID, owner account ID, parent project/version
when forked, a human-readable title, visibility, license metadata, and an
immutable version history. Every published version records its parent version,
content-tree hash, generator version, dependencies, license snapshot, author
and contribution lineage, and publication time.

The creator's working copy is mutable. A published version is immutable.
Opening an older version selects that exact version; updating is an explicit
operation that creates a new version. A fork keeps its parent lineage and
starts an independent history. A disconnected editor can continue from its
last confirmed state as a fork; it cannot silently write into the hosted
session.

Public is the default visibility and a public project is forkable. A project
may instead be private; private remains private until the owner changes it.
Public code defaults to MIT. Public media defaults to a reuse license requiring
creator attribution (CC BY 4.0 is the initial candidate). Each dependency keeps
its own license and provenance. A project may only redistribute an included
asset when that asset's license permits it. Record authorship and source
version through every fork and derived asset.

### Player fixes and hosted forks

2027-01-01 decision, player fix proposals and hosted forks (context
`codex-game-forks-player-requirement`). A player who joins a public game and
finds a bug can propose a change to its owner or fork the exact published
version, edit it, and host and play the fork independently. Preserve the
parent version, author attribution and change history. A proposal identifies
the base revision, changed values or scripts, reproduction and rationale.
The owner can review and accept it into a new version, decline it, or request
changes. Revalidate against the current version before acceptance. Forking
never changes the original game or its running sessions.

For example, a player with an unstable connection can fork a game whose
world-controlled disconnect timeout is five seconds, change it to 60 seconds,
and host that version for play. Expose the setting only where the world has
authority to configure it. The host validates supported bounds and applies
the selected value consistently to its session. Platform transport security,
resource limits and mandatory connection checks remain enforced. A world
timeout cannot override those checks. If a disconnect originates in the
platform transport, explain that limit to the player.

Reuse world project versions and fork lineage and the existing creative
request review model. A fork has its own host and history. Private assets
and permissions do not transfer without authorization. Exact timeout bounds,
proposal UI and merge conflict handling require design before implementation.

Acceptance for this desired behavior includes a proposal tied to its base
revision, an accepted change appearing only in a new parent version, and a
hosted fork retaining its parent identity while using its own timeout. Record
the effective timeout and disconnect reason in the host journal. Reject any
proof in which the parent changes during a fork or a platform timeout is
mistaken for a world setting. Runtime support remains to be verified.

## 3. Files, cache, and delivery

Project manifests describe files and dependencies; binary media is stored as
content-addressed blobs and referenced by stable IDs and hashes. The installed
game is the runtime: a world package is data and must not replace or execute an
arbitrary downloaded game executable. Packages are validated before use. A
future scripting package is a separate, sandboxed extension and is disabled
until its capability and network rules are implemented.

World selection pins one immutable version. Download the manifest and the
minimum assets required to enter and play the current area first. Fetch distant
chunks, optional variants, and source files on demand. Verify each blob against
its declared content hash before loading it. Keep cached blobs reusable across
projects and versions. Peers and community caches may serve public blobs when
the creator is offline; availability is independent from who can author or
validate the project's state.

The exact per-user folder must use MiMITA's shared data-path owner when one is
established. Until then, do not scatter project files into repository `config/`
or authentication-token paths. Preserve projects and recovery data across game
updates. Export must produce a self-contained manifest plus every dependency
the selected license permits the exporter to include, with an attribution
inventory and hash report.

## 4. Live editing and permissions

Owner decision, 2026-12-18, collaborative editor follow-up to `issue-848a5ba01470`. Each editor uses the shared project operation protocol. Multiple client instances may independently connect to multiple servers and projects, including several projects on one server. A local host uses the same authority path over loopback. Each connection binds an authenticated account and explicit project permissions. The same account may open multiple sessions. Bots and additional sessions do not acquire extra rights.

An editor with contribution rights can create and change their own objects within the allowed scope. Changing another author's existing objects requires explicit permission or a proposal for review. Project-wide deletion requires an owner-authorized request. The host enforces permissions on every operation. The host's local autosave and recoverable snapshots preserve prior revisions.

Live previews may be broadcast while a gesture is in progress, followed by one durable commit. Same-property edits retain their authors, base revisions, values and ordering. Authorized edits can advance the shared value in order, with recurring reversals surfaced as a dispute suggestion. The dashboard shows annotations, proposals, disputes and history. Users can accept a resolution or fork from a shared revision. Exact automatic resolution rules, reversal thresholds, permission escalation and dispute authority remain open. The server must expose the relevant events and preserve both proposals.

Undo affects the author's operation and preserves independent edits. If another author changed that same property, expose a new proposal or dispute with the current value and the requested inverse. Retain history and allow explicit forks. Annotation records identify the object/property and revision so comments survive renames.

New participants should be able to obtain full project history and all authorized assets. Verify content hashes and reuse cached bytes. Offer immediate, rate-limited and deferred transfers with bounded concurrency and visible progress. Offline changes can merge or become a fork at the author's choice. Private drafts and assets require authorization. Keep project identity and permissions separate for every connection.

These decisions apply across 2D, 3D, audio, video and code through the shared creative operation owner. Full-history retention and compaction, default transfer limits, preview cadence, deletion consensus and conflict thresholds require further design. Existing local edit support is described below. This decision does not establish runtime support.

One host server owns the authoritative edit-session state. Each client submits
an edit intent with an operation ID, author account ID, target project/version,
base revision, target object/property, and requested change. The host validates
identity, capability, target existence, value bounds, and base revision, then
orders accepted changes and broadcasts them. A client never writes directly
into the host's project files.

The owner starts with all editor capabilities and may grant named capabilities
to account IDs, including world geometry, chunks/generation rules, NPCs,
weapon overrides, interactions, undo, and publish. Revoke takes effect at the
next accepted operation boundary. Rejected requests return a stable reason and
the authoritative revision.

Edits to independent properties merge. Concurrent edits to the same property
are surfaced as a conflict; the author chooses whether to reapply their value
against the latest revision or discard it. The server serializes accepted
operations. Each editor may undo their own most recent accepted operation;
the owner may undo any operation. Undo is a new inverse operation in history,
not deletion of the earlier record.

Each accepted edit receives a monotonically increasing session sequence. Clients
acknowledge the latest sequence. A gap triggers ordered replay from the host's
bounded operation history; if the gap is no longer retained, the host sends a
validated full snapshot and its revision. Heartbeats indicate session
connectivity; they do not substitute for sequence acknowledgements or replay.

Each client keeps a rolling temporary recovery copy of the latest confirmed
world state and unconfirmed local edits. On disconnect, the client can resume
from the confirmed revision or continue on an independent fork. On clean host
shutdown, persist the live state as a recoverable draft and offer it as a new
immutable project version. Do not discard edits because a client or host
disconnected unexpectedly.

## 5. World-scoped player data

The MiMITA account ID identifies the player. A world lineage owns its own
progress schema, so a fork may explicitly preserve or reset inherited progress.
Joining a world loads that player's records for the selected lineage. World
records are separate from platform-wide account statistics and future shared
inventory.

World hosts may submit rewards produced by their published rules and
authoritative live session. A reward record identifies the player account,
world lineage, exact world version, host identity, event ID, and schema version.
Do not let a host replace or erase another player's prior world history. Reject
replayed event IDs. Corrections are explicit later records. Schema evolution is
additive: adding a field such as `diamonds` provides its declared default for
existing profiles while preserving existing fields and records. Breaking
migrations require a new schema version, a reversible migration plan, and
recovery coverage.

Encrypted account backups may be replicated to peers or community storage, but
only the account owner can decrypt them. Recovery credentials stay under the
player's control. Do not publish passwords, password hashes, authentication
tokens, or private keys to a public ledger or content network. The account ID
remains the user-facing identity; cryptographic keys prove control of records.

## 6. Distributed-storage recommendation

Evaluate the storage protocol separately from project semantics. Compare:

| Approach | Useful properties | Costs / limits |
|---|---|---|
| Blockchain consensus | Public ordered history and shared validation without trusting one host. | Requires a consensus and abuse-resistance model; every node must validate the same rules. It does not by itself store large assets, keep creators online, or make private profile data private. |
| Signed host event log | Simple authoritative ordering for one live world; identity, project version, operation IDs, and audit trail can be verified. | A host can submit dishonest rewards or stop serving data. Signatures prove authorship, not that gameplay was honest. |
| Content-addressed peer storage | Immutable blobs can be verified and copied by peers or caches without a central content origin. | A content hash proves bytes, not availability, permission, or authority. A peer/cache can disappear. |

**Recommendation for the first implementation:** use immutable content-addressed
project versions and dependencies, a server-ordered signed edit/reward log for
each live world session, and encrypted player-owned backups. Allow peer copies
and optional community caches to distribute public content. Keep optional
central services as convenience discovery/identity mirrors, never as the only
source of a project's bytes or its world-scoped save. Do not implement a new
blockchain or cryptocurrency for the editor slice. Revisit consensus only if a
specific platform-wide value transfer requires it.

This design is decentralized for storage and portable project history, but it
does not make a custom-world host trustless. A host may fabricate its own
world-scoped rewards. Label their world/version provenance and keep competitive
or platform-wide rewards outside this trust model until separately designed.

Content addressing separates data identity from location: the same project
version can be retrieved from a creator, peer, or cache and verified by hash.
Bitcoin-style consensus is designed to agree on a shared public transaction
history, not to serve world assets or private account backups. IPFS's own docs
also warn that public peer discovery exposes provider IDs and content IDs;
private account backups therefore require encryption before distribution.

## Whole-project history and collaborative asset transfer — 2026-12-14

The complete editable project is one versioned tree, including maps, scripts,
NPC/monster definitions, animations, weapons, effects, audio/video timelines,
source media references, and dependency/license records. Every file/resource
has a stable resource ID and content hash; display names and local paths are
metadata, not identity. A save creates an ordered operation/revision record;
undo is a new inverse operation; rollback moves the active revision pointer;
fork creates a new lineage that retains attribution and dependency provenance.
The system can restore a project and its referenced samples/media from any
verified available copy that has each required content hash.

The host validates upload/download requests, authorization, declared type,
size/resource quotas, hash, and project membership before publishing assets.
Other clients receive the new revision and fetch missing content by hash, with
visible progress, destination, and reason. Every transfer and revision event
uses a stable event ID and an RFC 3339 UTC timestamp with millisecond precision
(for example `2026-12-14T13:04:51.782Z`); local timezone is never embedded in
the canonical timestamp. Hashes establish byte identity, not safety, license,
permission, or availability. Validation results and license provenance remain
visible; imported files are never executed as native code.

Clients may configure a local recovery directory and maximum backup cadence.
When the interval elapses, create an atomic snapshot of the project manifest
and revision references, reusing immutable content-addressed blobs rather than
copying unchanged data. The default cadence is 60 seconds and is configurable
per client. Recovery does not depend on polling or one external service; peers
exchange new revision/content events, and snapshots are local recovery points.
A missing peer is reported as unavailable, never as durable backup proof.

Good events: `world-project.revision.saved`,
`world-project.asset.transfer.started/completed/rejected`, and
`world-project.snapshot.created` identify project/revision/resource IDs,
content hashes, author, event ID, timestamp, destination, and validation.
Bad events identify hash mismatch, unauthorized transfer, missing dependency,
or snapshot failure while preserving the last valid revision. Acceptance
restores a forked project on a second client from hashes alone, verifies
identical bytes and lineage/credit, and demonstrates that a failed/partial
transfer cannot replace the active project.

Decision log (2026-12-14, issue `issue-421c5be1669f`): treat maps and creator
media as one content-addressed, forkable project history with event-driven
transfer and configurable local snapshots. Rationale: the same revision,
provenance, and recovery rules must serve worlds, samples, scripts, and editor
projects without equating hashing with trust or persistence. Falsifier: a fork
loses attribution, equal hashes resolve to different bytes, or a partial
transfer becomes active.

## 7. Extensibility and scope boundaries

Future world scripts use a sandboxed Lua profile first, with capabilities for
named events/actions and shared behavior reusable by many objects. The editor
must not allow a world script to call arbitrary native functions, access files,
credentials, or unbounded networking. Define quotas, deterministic/server
authority rules, versioning, and failure behavior before adding a script editor.
Additional languages require the same host-defined capability interface.

The first world-editor implementation does not include a script editor, a
platform cryptocurrency, music collaboration, trustless competitive rewards,
or a scale guarantee for arbitrarily many players. C++ source inspection and
source-level forks are an advanced creator/developer workflow, separate from
loading public world content.

## 8. Acceptance requirements

- Forking and checking out a version preserves its project ID lineage, exact
  content hashes, creator credits, and dependency licenses.
- Public packages can be fetched from a peer/cache and every blob is verified;
  a missing blob is reported without silently substituting another version.
- Two clients connected to one host converge on the same accepted edit
  sequence, recover gaps, and keep their last confirmed local recovery copy.
- A client cannot write to the host project by changing local files or by
  submitting an unauthorized capability.
- World progress remains scoped to the selected lineage; replayed rewards are
  rejected, and additive schema changes preserve existing values.
- Encrypted account backups can be exported, restored, and read only by the
  account owner. No credentials appear in public records or logs.
- A private project remains private until its owner changes visibility. A
  public fork preserves typed licenses and author attribution.

## 9. Initial local implementation

`python devscripts/world-project.py` remains an offline importer/thin utility
for map-project JSON in the per-user `Mimita/WorldProjects` folder.

The native owner is now `src/worldproject/world-project-store.*`:

- format-2 manifests and immutable SHA-256 map versions;
- fork lineage, checkout with hash verification, dependency metadata, package
  export/import with per-file hash verification, and recovery drafts;
- format-1 migration that preserves the source manifest as
  `project-format1.json` instead of deleting it;
- `worldproject` terminal commands for create, open, save, fork, versions,
  export, import, drafts, recovery, and migration.

### Project templates (2026-12-10 review)

A template is a named, data-only starter project stored under
`config/world-projects/templates/<template-id>/` with a canonical manifest,
map, scripts, sound/asset references, and a template version. `creator create
<project-id> --template physics-playground` (and the `worldproject` equivalent)
writes a normal project through `WorldProjectStore`; the template id and version
are recorded in `world-project.created`. Templates never contain native code,
never overwrite an existing project, and are not re-applied when an existing
project is opened. The first template is `physics-playground` (flat arena,
spawn, target dummies, gravity-gun and heavy-block scripts); the full review is
in
[`docs/specs/moving-physical-objects/physics-playground-phase-review.md`](../moving-physical-objects/physics-playground-phase-review.md).

### Script document content (target contract; implementation path recorded)

World-project versions also contain creator-authored Luau source documents.
`WorldProjectStore` remains the only writer: the working copy, recovery drafts,
immutable versions, forks, and package import/export all preserve script IDs,
metadata, source bytes, and hashes. Each version contains a deterministic
script manifest with stable IDs, safe relative paths, byte lengths, SHA-256
hashes, script context/kind, API version, and declared capabilities; source is
UTF-8 text and never compiled bytecode or a native executable. Script entries
are sorted by ID for canonical hashing. The complete project tree identity
covers canonical map content, script manifest, and script source hashes.

The project manifest stays at format 2. Version metadata carries an independent
`version_schema`: schema 2 preserves current map-only version IDs and exact
`tree_sha256` behavior; schema 3 is used for new revisions containing scripts.
A schema-3 version ID and `tree_sha256` are the SHA-256 of canonical JSON with
`schema`, the canonical map SHA-256, sorted dependency records, and script
manifest entries sorted by stable script ID. Old schema-2 directories are never
renamed or rewritten, and both schemas remain readable. A project with no
scripts continues to produce schema-2 versions, preserving existing map-only
behavior.

Each script entry records `script_id`, canonical project-relative `.luau` path,
kind, context, API version, sorted unique capabilities, source byte length, and
source SHA-256. IDs are 1–64 ASCII letters, digits, `.`, `_`, or `-`; paths are
relative, contain no `.`/`..` or empty components, and are unique. Source is
valid UTF-8 text without NUL, at most 256 KiB per document, at most 64 documents
and 4 MiB aggregate. The store derives the hash and byte length from source; it
does not trust caller-supplied values. Source bytes live in the existing
content-addressed `blobs/sha256` store; working, draft, version, and package
manifests refer to those blobs by hash.

Working-copy writes place and verify all content-addressed blobs first, then
atomically replace the script manifest. A failed write leaves the old manifest
and all its blobs readable. Version creation stages and verifies map, script
manifest, metadata, and every blob before publishing the immutable version and
advancing `project.head`. Draft promotion uses the same transaction and keeps
the last good head on any error. Checkout and fork preserve script identity and
populate a working script manifest. Package export includes referenced script
blobs and file hashes; import validates every path, byte length, and hash before
publishing any project directory. No script bytecode, native executable, or
arbitrary filesystem path is project content.

Implementation path: use the version-schema split above because it preserves
every existing map-only ID and file while giving script-bearing content a
complete, deterministic identity. Review on the world-project owner issue
remains open for correction or dissent before broader sharing is enabled. The
question on `issue-2ecdfa48ec44` received no store-owner response in the initial
review window; the active Creator Studio implementation is proceeding under
the coordination liveness rule. See the companion [code editor
contract](../creator-tools/code-editor.md#open-decisions).

### 2026-12-04 — Creator scripts share project version ownership

Decision: project scripts are versioned text content owned by this store and
covered by the complete project tree hash, including in working copies,
recovery drafts, forks, and package import/export. Existing map-only revisions
remain schema 2 and retain their original IDs. Script-bearing revisions use
schema 3 and the complete tree hash as their ID; project manifest format stays
2. See the bounded manifest and size/path rules above.

Rationale: a place must reopen and export with the scripts that define its
behavior; a separate script writer would split project identity and recovery.

Evidence/context: user goal `issue-5534074d9309`; implementation-path review
`issue-2ecdfa48ec44`; companion spec
`docs/specs/creator-tools/code-editor.md`; current implementation in
`src/worldproject/world-project-store.cpp`.

`src/worldproject/world-edit-session.*` owns typed operations, per-property
revisions, capability checks, same-property conflicts, independent-property
merges, own/owner undo, acknowledgements, bounded replay, and snapshot
generation. `src/gamemode/map-edit-applier.*` applies accepted operations to
`MapConfigRegistry`, and the `worldedit` terminal command exercises the local
host path with journal events (`world-edit.accepted`, `conflict`, `rejected`,
`snapshot`). This is still **not** connected to the client/server packet
family: `worldedit` is a local host-session validation path, not multiplayer
authority.

The map model now parses and saves authored chunks and connectors, generation
zones, NPC presets, weapon overrides, and interaction definitions. Map-authored
interactions are translated into shared `InteractionSystem` targets by
`src/interaction/world-interaction-runtime.*`; action ids resolve through
`InteractionActionRegistry`, and hold mode advances on fixed simulation ticks.
`src/procedural/procedural-world.*` exposes a deterministic zone/chunk hash
that includes the generator version and dependency identity.

Still unimplemented from the full design: in-game project-browser panel,
client/server world-edit packets and snapshot transfer, OpenPGP/librnp identity
and signing, peer/community content distribution, encrypted profile backups,
and world-scoped progression. The SHA-256 map hash is not an account signature
or a complete project-tree hash.

## References

- [World edit command reference](world-edit-commands.md)
- [World generation mode JSON](worldgen-mode-format.md)
- [Live project layer](../../architecture/live-development/project-layer.md)
- [Live authored world](../../architecture/live-development/live-authored-world.md)
- [Map Entity Editor](../entity-editor/entity-editor.md)
- [Networking](../networking/networking.md)
- [Data saving](../data-saving/data-saving.md)
- [Procedural worlds](../procedural-infinite-world/procedural-infinite-world.md)
- [Bitcoin whitepaper](https://bitcoin.org/bitcoin.pdf)
- [IPFS content addressing](https://docs.ipfs.tech/concepts/content-addressing/)
- [IPFS privacy and encryption](https://docs.ipfs.tech/concepts/privacy-and-encryption/)
- [Creative Commons licensing](https://creativecommons.org/share-your-work/cclicenses/)
- [OWASP Password Storage Cheat Sheet](https://cheatsheetseries.owasp.org/cheatsheets/Password_Storage_Cheat_Sheet.html)
## Live save-as-fork command

While a creator project is active, `worldproject fork_live <new-id> [title]`
writes the current authored map as a new immutable source version, forks that
version into a new project with lineage, and leaves the active live project
unchanged. `world-project.live-forked` records source/fork project and version,
parent version, owner, contributor, title, visibility, root, and
`source_unchanged:true`. It is the first step toward host-ordered live edit
sessions; it does not by itself claim networked collaboration or trustless host
behavior.


## Creator Studio Luau document persistence (Phase 1)

A world-project working copy may contain up to 64 Luau source documents, each
at most 256 KiB and at most 4 MiB total. IDs are stable ASCII identifiers;
paths are unique project-relative `.luau` paths. The stored manifest records
kind, execution context, API version, sorted capabilities, byte length, and the
SHA-256 of UTF-8 source. Source is stored in the project root's content-addressed
`blobs/sha256` store. Invalid paths, duplicate IDs/paths, NUL or invalid UTF-8,
excess size, and invalid kind/context pairs reject the edit.

Map-only schema-2 revision IDs and files remain unchanged. A revision with
scripts uses schema 3 and hashes canonical JSON containing the schema number,
map hash, dependencies, and sorted script manifest. Checkout, fork, package
export/import, and recovery drafts retain source blobs and verify hashes before
making a revision current. Working manifests are written atomically after their
blobs; the project head changes only after the complete immutable revision is
read back and verified. Imported script blobs are placed in the same global
content-addressed store used by version reads.

`worldproject script-save <project-id> <script-id> <path> <source>` stores and
versions one server-context world script. `script-open <project-id>
<script-id>` loads the current working document into the existing in-game Luau
scratchpad. `script-save-buffer` saves that loaded document through the same
`WorldProjectStore` path, using the buffer's base source hash and project head
as optimistic concurrency checks. A stale buffer is rejected without replacing
the editor baseline or advancing the current project head. Re-saving an
unchanged document is a no-op and must not create a redundant version. Phase 1
persists source only: it does not parse or execute Luau and cannot yet change
live gameplay.

The working copy also materializes each script as readable UTF-8 text at
`working/scripts/<file>.luau`; `working/scripts.json` remains the manifest and
the content-addressed `blobs/sha256` store remains the immutable source. The
readable file is written by `WorldProjectStore` after the blob, so an external
editor and the in-game editor edit the same document. An external save is read
back through the store; it never bypasses path, hash, or size validation. A
failed validation or replacement leaves the prior store content and the prior
active script revision in place. Staged replacement files use a non-`.luau`
temporary name so the reconciliation scan never adopts them as scripts, and
replacement uses the shared atomic-replace owner (`MimitaPaths::writeTextAtomic`)
without deleting the destination first.

New `.luau` files added directly under `working/scripts/` are adopted into
`scripts.json` by the server reconciliation scan when they declare a non-empty
`-- @capabilities` header. A file the server previously observed and that is then
removed is deleted from the manifest, its script is stopped, and parts it owned
are removed. The readable file is the authoring surface; `scripts.json` and the
blobs remain canonical.

Decision log (2026-12-10, issue `issue-5534074d9309`): add readable
`working/scripts/*.luau` files while keeping the blob store and
`working/scripts.json` as the canonical revision data. Rationale: creators and
AI tools must inspect and edit real files without a second writer or a split
revision.

Decision log (2026-12-13, issue `issue-fc2dadbf5bd3`): the readable directory is
also an add/remove surface. A new file is adopted into the manifest only when it
declares `-- @capabilities`; a removal is propagated for a file the server
observed. Rationale: an external author (including an AI agent) cannot safely
edit the manifest, so the source header carries declared authority and the
reconciliation scan owns adoption. A manifest-only script is never removed just
because its readable mirror was not observed.

Decision log (2027-01-01, issue `issue-3eb6fc359e3d`, observed in
run `20270101_071108`): `WorldProjectStore` write replacement reuses
`MimitaPaths::writeTextAtomic` and stages with a non-`.luau` temporary name.
Previously the store staged `.write-<time>-<file>.luau` inside the watched
`working/scripts` directory, deleted the destination before renaming, and
ignored the delete error; the server reconciliation poll adopted the staged
file and a concurrent save failed with `Resource device`, leaving the readable
`tdm-client.luau` absent while `scripts.json` stayed baseline. Rationale:
there is already one atomic-replace owner with a bounded retry that
preserves the destination until `MoveFileExW(MOVEFILE_REPLACE_EXISTING)` succeeds;
reusing it removes the duplicate writer and the data-loss window. Check:
forced-lock save is rejected with the prior file bytes/hash intact, then a
later save succeeds after release; the TDM live edit reports no staged-file
adoption and reloads both clients.

Good evidence events: `code_editor.script.document.persisted` contains
`world_id`, `script_id`, revision, source hash, API version, capabilities,
project revision, and operation ID after a verified version is made current.
Bad evidence event: `code_editor.script.save_rejected` identifies read,
validation, stale-head conflict, or persistence failure; the prior working
manifest/head remain current and the editor buffer remains dirty. A successful
buffer save updates the editor's base source hash and project head only after
the verified version is current. Acceptance requires a pinned MiMITA EXE run
that edits and saves in the scratchpad, reopens and checks out the same script
with matching hashes, plus export/import and draft recovery round trips. No
runtime proof is claimed until those captures succeed.

Decision log (2026-12-04, issue `issue-2ecdfa48ec44`): preserve map-only schema-2
IDs and add schema 3 only for script-bearing revisions. This keeps existing
project IDs stable while allowing a complete-tree identity for scripts. The
owner review request had no response at implementation time; this is the
narrowest reversible implementation of the open storage decision. It does not
enable public sharing or script execution.

Decision log (2026-12-04, issue `issue-5534074d9309`): save project-backed
scratchpad edits through `WorldProjectStore`, with source-hash and project-head
conflict checks. Keep version creation and atomic working-copy writes in the
existing store; only advance the editor baseline after the store verifies the
new immutable revision. This closes the P0.2 open/run loop without introducing
a second script writer.

## Creator-facing editable workspace target (2026-12-07)

### R-WORLD-PROJECT-EXPLORER-01 — Open a project in the file manager

The user requests a right-click action for `.mproj` that opens the complete
editable project workspace in the operating system file manager. The editor's
Open Folder action and the file-manager action must resolve the same project
identity through WorldProjectStore. Show the map, manifest, assets and scripts.
Allow normal file copying and drag/drop into the workspace. Validate external
changes before applying them to the running preview and preserve the last valid
revision on failure.

The file association and context-menu installation mechanism remains an open
platform decision. Verify the resolved folder and external edit round trip with
`code_editor.workspace.folder_revealed` and `code_editor.external_change.applied`.
Decision log 2026-12-20, ctx-5fa470ed735e, issue-736d1583273a. Reuse the existing workspace
and version owner so external tools and the game share a single project tree.

### R-WORLD-PROJECT-WORKSPACE-01 — One discoverable editable project tree

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| draft | local creator-owned 3D world projects | `world-projects`; `WorldProjectStore` | - | 2026-12-07 |

The in-game editor and external editor work on the same project tree. Create,
Save, and Open Folder address that same stable project identity. Every external
change is validated and versioned through `WorldProjectStore` before it changes
the active preview or immutable project head. Invalid changes preserve the last
valid revision; migration preserves project IDs and verified content hashes.

Numbers: source size/count and content-hash limits are the existing project
schema limits in §Creator Studio Luau document persistence; path resolution
must remain under the selected workspace root.

Good events: `code_editor.workspace.opened`,
`code_editor.workspace.folder_revealed`, `code_editor.external_change.applied`,
and `world-project.version-saved` identify the project and validated revision.
Bad event: `code_editor.external_change.rejected` records the project-relative
path and leaves the last valid project head active.

Falsifier: the editor reveals a folder other than the active project, a valid
external edit cannot be reopened with the same hashes, or an invalid/malicious
path changes files outside the selected workspace.

On Windows, a newly created 3D world project has one discoverable working
folder under `%LOCALAPPDATA%\Mimita\Creations\3D\<project-id>\`. Its first
working layout is:

```text
<project-id>/
  map.json
  project.json       # project manifest and metadata
  assets/            # creator-owned source assets and dependencies
  scripts/           # creator-authored .luau files
```

`project.json` is the manifest; do not add a second `manifest.json` with
duplicated identity. `WorldProjectStore` remains the single validator and
version owner. A watched external save is imported as a bounded working-copy
operation, validated, hashed, and then made visible to the running editor. The
game does not execute arbitrary external paths. In-game Save creates or updates
the immutable project version from that validated workspace. An invalid or
conflicting external change keeps the last valid working revision and project
head. New project creation never overwrites a folder with an existing ID.

Migration preserves existing project IDs and content hashes, verifies copied
map/script/asset hashes before switching, and retains the old copy until
verification passes. `MIMITA_WORLD_PROJECTS` remains an explicit root override.

Acceptance: Create opens the new project in Map Editor; Open Folder reveals its
working path; an external editor can change `map.json` or a project script;
validation updates the same open preview; Save commits a version; close/reopen
preserves the verified project tree. A failed migration or external edit never
deletes or replaces the last known-good project.

Decision log (2026-12-07, user context `ctx-f83b660f8d0a`, issue
`issue-5534074d9309`): provide a human-visible Local AppData workspace with
`map.json`, `project.json`, `assets/`, and `scripts/`, while preserving
`WorldProjectStore` as the sole validator/version owner. Keep the current
`WorldProjects` root readable and migrate only after a hash-verified copy.
Rationale: VS Code and the in-game editor must edit the same understandable
files without splitting version history or risking existing creations. This
path is a desired contract and has not been implemented or runtime-proven.

## Map editor authoring cross-reference — 2026-12-18

The canonical consolidated Map Editor requirements ledger lives in
`docs/specs/entity-editor/entity-editor.md` (“Canonical Map Editor requirements
ledger — 2026-12-18”). World projects remain the sole persistence/version owner
for authored map appearance, hierarchy, visibility, deletion overrides and
folders; editor slices must preserve project revisions, stable IDs and world
transforms.

### Project Explorer entry and editable files

The project entry should offer **Open in File Explorer** from Creations and
from the active Map Editor. Resolve the folder through WorldProjectStore using
the active project ID. Do not derive a filesystem path from a display title.
Show the same folder when a user right-clicks a registered `.mproj` entry and
chooses Open in File Explorer.

The `.mproj` entry is a small project manifest pointing to its workspace.
The workspace contains the map, scripts and imported assets. Keep the
existing project ID and version history authoritative during migration.
Opening the folder must never overwrite or create a replacement project.
Windows file association registration belongs to the installer and should
remain optional for users who only open projects inside MiMITA.

External edits and dropped files enter the existing project validation path.
Keep the last valid preview if a file is incomplete or invalid. Import assets
into the project workspace, resolve name collisions without overwriting an
existing file, and show validation errors. Save commits a new version through
the store. A read-only or remote project must expose its access state.

Regression proof should cover folder resolution, a project path with spaces,
missing projects, external map and script edits, asset import, invalid files,
save and reopen, and the actual Windows context menu on an installed build.
Record project ID, working revision and validation outcome in events.
This remains proposed work under `issue-736d1583273a`.


### R-CREATION-HOST-01 — Host a selected creation publicly

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | My Creations map/game projects | My Creations GUI, MapEditor::playTest, existing server session policy and map snapshot owners | - | 2026-12-22 |

My Creations offers Host Public for the selected map/game. It starts the
existing authoritative server with public room registration, connects the
host client, and exposes the room code for other clients. The selected
project supplies its working map, mode and Luau scripts. Joining clients
receive the authoritative map and client presentation through the existing
snapshot paths. Play Local remains loopback-only. Hosting failure is visible
and releases the attempted session. Leaving the hosted play session releases
the room using the existing server lifecycle.

Good evidence includes map-editor.playtest.started with public_host=true,
network.room.registered or coordinator room publication, map.geometry.snapshot.applied
on a second client, and luau.script.loaded on the host. Bad evidence includes
a local-only room code for a public host or a join that loads a different map.
The falsifier is a second client joining the advertised room and seeing a
different project or missing the mode. Limits and room policy come from the
existing server session policy and snapshot budgets.

Decision log 2026-12-22, issue-9c242c68ef4b. Reuse the existing listen server
and room registration for the selected project so creators can host directly
from My Creations while retaining the normal client/server authority path.


## File-backed creation structure and live external editing

The creator can open a project in the OS file explorer, edit its files in VS Code,
rename an object file, and see the same open world update. In-game edits must
also appear in those files. This is the desired contract; the existing map.json
workspace contract above remains the migration input.

### Workspace layout

Use the shared per-user data-path owner to resolve Mimita/Creations on each OS.
On Windows show the resolved absolute path in Open in File Explorer and Copy
Path. Do not hardcode a username or assume the home directory equals LocalAppData.
The proposed logical layout is

```text
Mimita/
  Creations/
    rpg2012.mproj/
      project.json
      3d/
        objects/
          arena1_base_floor.json
          spawn_blue.json
          spawn_orange.json
        assets/
      2d/
      audio/
      video/
      code/
        server/
          main.luau
          monsterspawner.luau
  Versions/
    v2.0.6/
    v2.0.7/
```

The .mproj directory is the editable project. project.json owns the stable
project ID, display title and schema version. Object filenames are readable
names, with collision-safe suffixes when needed. Each object JSON contains
its stable ID, kind, name, transform and typed properties. For inherited GLB
nodes retain source asset/node identity and authored overrides, including
deletion and collision state. References use stable IDs across renames and moves.
A file rename updates the display name when unambiguous; reject conflicting
simultaneous name edits with a visible explanation. Keep scripts under code;
ServerScriptService may remain a logical editor view of server scripts.
Keep existing object kinds and hierarchy owners; avoid a second independent
object registry. Empty categories may be created on first use.

### Copy Path and deletion

Copy Path in Object Explorer copies the resolved absolute path to the selected
object file once file-backed storage exists. Offer Copy Object ID separately
for scripts and references. Until migration, show the existing canonical
locator explicitly as an object ID path. Percent encoding belongs to that
locator and has no effect on the filesystem name.

Deleting an imported GLB node saves a tombstone override with visibility and
collision disabled. Keep the original asset unchanged. A deleted row may be
shown in a filterable history view and restored by undo. Verify that render and
collision owners both honor the override after save and reload.

For a built-in GLB used by an open world project, these overrides belong to
the project's working map and saved versions. Editing or deleting a node never
rewrites the shared GLB or changes another project using it. Inherited spawn
deletions are disabled project-local manifest entries. Decision 2026-12-27,
issue-4199383d09ad, context ctx-5eab745bb7b9.

### Change propagation and history

Use one validation and persistence owner for GUI, scripts and external saves.
Watch project-relative paths, coalesce partial writes and rename pairs, validate
before applying to the live preview, and suppress echoes of the editor's own
writes. Preserve the last valid revision on malformed JSON, missing references,
or concurrent conflicting edits. Surface the error and affected path. In-game
edits write through the same owner using atomic replacement. Deleting a file
requests object deletion subject to the same reference checks and undo policy.
Never infer identity solely from a filename.

Show a brief notification after an accepted change with stable object ID,
previous and current values, UTC ISO 8601 timestamp and known actor. External
filesystem edits have unknown author unless authenticated provenance is
available. Record the change in a bounded project history accessible from the
editor. A server information dashboard should expose authorized session changes
when a server is hosting the project. Local edits remain viewable locally.
Multiplayer publication requires server authorization and validated revisions.

Good events should identify project ID, object ID, relative path, revision,
actor provenance and UTC time for accepted changes. Reject events identify the
path and reason and preserve the active revision. Verify external transform
edit, rename, delete, undo, in-game edit reflected on disk, invalid edit,
reload, and authorized multiplayer propagation in live journals.

### Versions and storage

Installed game versions may use Versions/v2.0.6 and subsequent version names.
Project revisions use UTC timestamps such as 2026-12-24T14:01:05.284Z plus
a content hash for identity. Encode unsafe filename characters for storage
without changing the recorded timestamp. Reuse unchanged content and assets
by hash across revisions; retain a manifest per revision. Define retention and
garbage collection before deleting unreferenced content. Preserve existing
projects and verify hashes before switching storage. Exact installed-version
retention and dashboard presentation remain open decisions.

### Decision log

2026-12-24 — User request for file-backed creations and external editing.
Adopt a discoverable per-project directory with readable object files, stable
IDs, shared validation and live updates. Preserve source assets and existing
project ownership. This makes external editing practical while keeping
references stable across renames. Implementation and runtime proof remain open.
