# MiMITA — Universal Creative Collaboration

Created: 2026-12-14
Specification: Universal Creative Collaboration Engine

## 1. Purpose

MiMITA is a universal environment for creating, playing, editing, sharing, and collaborating on anything.

Every editor, game, application, project, human, AI agent, and server operates through a shared set of fundamental capabilities.

There are no independent networking, history, saving, replication, permission, or versioning implementations for individual editors.

All editors are different interfaces for observing and manipulating the same underlying universe of objects, relationships, rules, events, and state.

The system supports:

- Single-player and multiplayer experiences.
- Local and remote servers.
- Real-time creative collaboration.
- Persistent, reversible history.
- Independent and shared realities.
- Decentralized user identities.
- User-created editors and applications.
- Human and AI collaboration.
- Extensible Lua-defined behavior.
- Desktop, mobile, VR, and future interfaces.
- Long-term preservation of projects and their relationships.

New capabilities are constructed by combining existing capabilities whenever possible.

---

## 2. Fundamental Primitives

### 2.1 Identity

An identity represents an entity capable of owning resources, receiving permissions, and requesting operations.

Identities include:

- Humans.
- AI agents.
- Servers.
- Authorized applications.
- Autonomous Lua systems.
- Organizations.
- Devices.

### 2.2 Object

An object is something that exists and has properties.

Examples:

- A piano roll note.
- A cube.
- A vertex.
- An NPC.
- An NPC's arm.
- An animation keyframe.
- A code document.
- A video clip.
- A texture.
- A GUI button.
- A cursor.
- A project.
- An editor.

### 2.3 Relationship

A relationship describes how objects are connected.

Examples:

- A vertex belongs to a mesh.
- A mesh belongs to an NPC.
- A piano note references an audio sample.
- A video clip references a recording.
- A Lua script controls a door.
- A project references another project.
- A user owns a project.
- An animation affects an NPC's arm.

Relationships use stable identifiers rather than fragile file paths or display names wherever possible.

### 2.4 Event

An event represents something that happened.

Examples:

- An object was created.
- A property was changed.
- A transaction was reversed.
- A client switched editors.
- A conflict occurred.
- A project was replicated.
- A server migrated.
- A project was saved.

### 2.5 Rule

A rule defines what can happen and under which conditions.

Examples:

- A door opens when the appropriate key is used.
- A user can edit a project only with appropriate permissions.
- A piano note cannot have a negative duration.
- An NPC responds to damage.
- A Lua script cannot access unauthorized resources.

### 2.6 State

State represents the current result of objects, relationships, rules, and accepted events.

State can be:

- Observed.
- Replicated.
- Predicted.
- Saved.
- Reconstructed.
- Compared.
- Forked.
- Merged.
- Replayed.

---

## 3. Creative Dashboard

### 3.1 Command

```text
creativedashboard 1
creativedashboard 0
```

- `1`: Display the Creative Dashboard.
- `0`: Close the Creative Dashboard and return to the previous game or editor state.

Opening the dashboard does not destroy, restart, or reset the current experience.

The dashboard is accessible from any MiMITA server, including local single-user servers.

### 3.2 Dashboard Example

```text
CREATIVE DASHBOARD
--------------------------------------------------

You are: admin
User ID: 82fba89c...

Server: Admin's Creative Server
Server ID: 48ca829b...
Server authority: admin
Server address: 127.0.0.1

Server simulation: 60.00 Hz
Server tick: 2284918
Server uptime: 12h 18m 43s

Latest event: #192294204
Last processed event: #192294192
Pending events: 12

--------------------------------------------------
YOUR PROJECTS
--------------------------------------------------

CODE

    sick physics experiment.lua

        Visibility: Private
        Replication: Not replicated

        [Open]
        [Replicate]
        [History]
        [Permissions]


3D

    zombie.glb

        Visibility: Private
        Replication: Not replicated


2D

    mimita thumbnail.png

        Visibility: Private
        Replication: Not replicated

    super creepy face.mproj

        Project type: 2D
        Generation: 82
        Replication: Not replicated


VIDEO

    epic killcam.mproj

        Project type: Video
        Canonical generation: 1212
        Local generation: 1212

        Replicated fully at:
            Event #138942224422
            2026-12-14T17:17:49.839Z
            Server tick 818792

        Replicated to:
            sha256id1
            sha256id2
            sha256id3

        [View replication details]


AUDIO

    world lampshade snarecore.mproj

        Project type: Audio
        Replication: Not replicated

--------------------------------------------------
CONNECTED CLIENTS: 5
--------------------------------------------------

admin (you)
    Creative Dashboard

supercooldude123
    Video Editor

Jeff_the_smoker
    Map Editor

bunsbunsbuns
    Code Editor

Nooooooooo
    Audio Editor

--------------------------------------------------
WORK QUEUE
--------------------------------------------------

Gameplay events:           0 pending
Creative transactions:    12 pending
Asset transfers:           3 pending
Save operations:           1 pending
Export jobs:               2 active
Unresolved conflicts:      1

Oldest pending request: 0.083 seconds ago

Simulation performance:
    Target: 60 Hz
    Actual: 60 Hz
    Last tick: 3.12 ms
    Tick budget: 16.667 ms

--------------------------------------------------
HISTORY OF EDITS
--------------------------------------------------

Event #192294204

    2026-12-14T17:09:06.714Z
    Server tick 198585

    admin added piano roll note #82489333.

    Pitch: C#
    Length: 1/16
    Sample: goyard snare.mp3


Event #1399484943

    Jeff_the_smoker changed the BPM of
    "My cool ass beat".

    Previous BPM: 192
    New BPM: 212


Event #138944438

    supercooldude123 requested a video export.

    Project: Sick ass freakin clip i got
    Resolution: 1024x768
    Frame rate: 60 FPS
    Bitrate: 5,000 kb/s

    Export generation: 1782
    Canonical generation: 1785


--------------------------------------------------

Last updated:
    UTC: ISO 8601 timestamp
    Local time: Client's timezone
    Age: N server ticks / N seconds ago
```

### 3.3 Dashboard Capabilities

The dashboard provides access to:

- Local projects.
- Shared projects.
- Project ownership.
- Connected clients.
- Client activity.
- Active editors.
- Active AI agents.
- Project generations.
- Branches and forks.
- Replication progress.
- Asset availability.
- Event history.
- Pending requests.
- Accepted and rejected requests.
- Conflict history.
- Permissions.
- Server authority.
- Save status.
- Export status.
- Network performance.
- Server performance.
- CPU and memory consumption.
- Work queue performance.
- Errors and diagnostics.

Every displayed object, event, user, project, or operation can be inspected.

Clicking an event can navigate to its associated project, affected object, generation, user, and editor.

Private information is displayed only to identities authorized to access it.

---

## 4. Universal Project Format

### 4.1 Project Files

MiMITA supports a universal `.mproj` project format.

A project contains a manifest describing its identity, contents, ownership, relationships, permissions, and version information.

Example:

```json
{
    "project_id": "project_fingerprint",
    "name": "World Lampshade Snarecore",
    "type": "audio",
    "owner_id": "user_public_key_fingerprint",
    "generation": 1785,
    "schema_version": 1,
    "visibility": "private",
    "editors": [
        "audio",
        "code",
        "2d",
        "3d",
        "video"
    ]
}
```

### 4.2 Project Types

Supported project types include, but are not limited to:

- Audio.
- Video.
- 2D.
- 3D.
- Code.
- Game.
- Animation.
- Mixed media.
- Simulation.
- User-defined types.

A project's type is descriptive rather than restrictive.

An audio project can contain Lua scripts, 3D models, videos, textures, animations, or entirely new types of objects.

### 4.3 Mixed Projects

Example:

```text
Cool RPG.mproj

    World
        Terrain
        Buildings
        Doors
        NPCs

    Audio
        Music
        Sound effects
        Mixing
        Piano roll

    3D
        Characters
        Models
        Animations
        Geometry

    2D
        Textures
        Thumbnails
        User interfaces

    Video
        Cinematics
        Trailers
        Recordings

    Code
        NPC behavior
        Gamemode rules
        Door behavior
        Custom editors

    History
    Permissions
    Branches
    Conflicts
    Relationships
```

All these contents exist within the same universal project system.

### 4.4 Project References

Projects can reference:

- Other projects.
- Individual objects.
- Specific generations.
- Specific branches.
- Immutable assets.
- External resources.
- Nested projects.
- User-created resources.

There is no arbitrary design-level limit on reference depth or quantity.

Runtime resource budgets prevent references from exhausting memory, storage, processing power, or network capacity.

Circular references are detected and handled safely.

References remain resolvable as long as their required data is preserved and available.

---

## 5. Universal Networking

### 5.1 One Execution Path

All operations follow the same logical path.

```text
Human / AI / Lua
        |
        v
Client prediction
        |
        v
Request
        |
        v
Authoritative server
        |
        v
Validation
        |
        v
Accepted or rejected
        |
        v
Replication
        |
        v
Client reconciliation
```

There is no separate authoritative editing implementation for offline mode.

### 5.2 Local Servers

When a user creates a private local project, MiMITA runs a local authoritative server.

```text
127.0.0.1
```

The local client sends requests through the same networking and validation architecture used by remote clients.

Local servers are private by default.

Other users cannot discover their projects or contents unless explicitly authorized.

### 5.3 Remote Servers

Remote servers use the same request, validation, event, and replication systems as local servers.

A user can transition from working alone to collaborating with other users without changing the fundamental project architecture.

### 5.4 Universal Protocol

Networking uses an extensible message protocol rather than requiring a separate hardcoded packet architecture for every editor.

A message can contain:

```text
Protocol version
Message type
Sender identity
Session identity
Sequence information
Reliability requirements
Payload
```

Lua can define additional message schemas and behaviors using the engine's shared networking capabilities.

C++ manages:

- Transport.
- Serialization.
- Authentication.
- Validation.
- Resource limits.
- Reliability.
- Ordering.
- Fragmentation.
- Congestion control.
- Encryption.
- Connection management.

A new editor does not need a new networking implementation.

---

## 6. Requests, Events, and Streams

### 6.1 Requests

A request represents an intention to perform an operation.

Examples:

```text
Move object
Delete object
Add piano note
Switch editor
Save project
Export video
Change permissions
Resolve conflict
```

Requests are validated against:

- User identity.
- Project permissions.
- Object existence.
- Current state.
- Base generation.
- Applicable rules.
- Resource budgets.
- Conflicting operations.

A request can be:

```text
Pending
Accepted
Rejected
Conflicting
Cancelled
Completed
```

Requests have unique identifiers so retransmission cannot accidentally apply the same operation twice.

### 6.2 Events

An authoritative event represents an accepted operation or recorded occurrence.

Meaningful state changes are recorded in permanent history.

An authoritative mutation is not considered durably committed until its required recovery information has been persisted.

### 6.3 Event Identity

Events use an ordered identifier containing:

```text
Server identity
Ascension number
Event sequence number
```

Example:

```text
server_82fba89c:0:192294204
```

The event sequence increments for every authoritative event.

```text
1
2
3
4
...
192294204
192294205
```

The sequence persists across server restarts.

When a sequence reaches its supported numerical limit, an ascension occurs.

```text
Ascension 0, Event 18446744073709551615
Ascension 1, Event 1
Ascension 1, Event 2
```

Ascension events preserve the historical information surrounding the transition.

Event identifiers are globally distinguishable across different servers.

Numerical identifiers are serialized without losing integer precision.

### 6.4 Event Information

An event contains applicable information including:

```json
{
    "event_id": {
        "server_id": "server_fingerprint",
        "ascension": 0,
        "sequence": "192294204"
    },
    "timestamp": "2026-12-14T17:09:06.714Z",
    "server_tick": 198585,
    "actor_id": "user_fingerprint",
    "project_id": "project_fingerprint",
    "branch_id": "main",
    "transaction_id": "transaction_identifier",
    "object_id": "note_82489333",
    "operation": "property.set",
    "property": "pitch",
    "before": "C4",
    "after": "C#4",
    "base_generation": 1784,
    "result_generation": 1785
}
```

Events can reference:

- Parent events.
- Causal dependencies.
- Conflicts.
- Previous object states.
- Resulting object states.
- Related transactions.
- AI agent identities.
- Referenced assets.

Server event ordering is authoritative within that server's history.

Wall-clock timestamps are descriptive and are not relied upon as the sole means of establishing event ordering.

### 6.5 Temporary Streams

Not all network data needs permanent history.

Temporary streams include:

- Cursor positions.
- Camera movement.
- Mouse movement.
- Live object dragging.
- Selection previews.
- Voice communication.
- Live playback position.
- Temporary visual effects.

Temporary streams can be unreliable, replaceable, rate-limited, and selectively subscribed to.

Lost cursor updates do not need retransmission when newer positions are available.

### 6.6 Reliable Temporary State

Some information must arrive reliably but does not require permanent project history.

Examples:

- Starting to type.
- Stopping typing.
- Opening an editor.
- Closing an editor.
- Starting playback.
- Stopping playback.
- Joining a collaboration session.

These changes can be transmitted reliably without treating every occurrence as a permanent project mutation.

---

## 7. Network Update Rates

The system does not continuously send information that has not changed.

Example:

```text
Player not moving:
    No redundant position updates.

Cursor not moving:
    No redundant cursor updates.

Camera not rotating:
    No redundant camera rotation updates.

User not in audio editor:
    No audio editor presence updates.
```

Periodic synchronization or heartbeat messages can still be used when necessary to detect disconnections and recover missing state.

Update rates are configurable.

```text
Cursor:
    60 Hz maximum

Camera:
    60 Hz maximum

Typing preview:
    60 Hz maximum

Low-priority presence:
    Adaptive

Gameplay:
    According to simulation requirements
```

Rates adapt to:

- Bandwidth.
- Latency.
- Packet loss.
- Device performance.
- Client preferences.
- Server workload.
- Subscription relevance.

The user can inspect actual network transmission rates through the Creative Dashboard.

---

## 8. Client Prediction and Reconciliation

Every interactive editor responds immediately to local input.

A user does not wait for a network round trip before seeing a piano note, moving a vertex, typing code, or manipulating a video clip.

Each client can maintain:

### Canonical State

The latest authoritative state accepted by the server.

### Mirrored State

The canonical state currently available on the client.

### Predicted State

The client's immediate local representation, including pending requests.

Example:

```text
Server canonical generation: 1785
Client mirrored generation: 1783
Client pending transactions: 3
```

The client reconciles predicted state when authoritative responses arrive.

If a request is rejected, the client can:

- Restore the accepted state.
- Display the reason.
- Preserve the rejected changes as a proposal.
- Allow the user to retry.
- Create a local branch containing the changes.

Work is not silently discarded.

Audio editing, musical performance, and local playback remain immediately responsive regardless of network latency.

---

## 9. Universal Object System

### 9.1 Object Identity

Objects requiring independent editing, references, history, or replication have stable identifiers.

Identifiers survive:

- Renaming.
- Moving.
- Saving.
- Loading.
- Replication.
- Compatible schema migrations.

Examples:

```text
project_123
object_82489333
vertex_129382
note_48192
keyframe_12838
```

Logical identity does not require every small object to occupy its own expensive database record.

Objects can be stored in compact collections, chunks, arrays, or other representations.

### 9.2 Object Properties

Objects can contain:

- Numbers.
- Strings.
- Boolean values.
- Vectors.
- Colors.
- Transforms.
- Collections.
- Binary references.
- References to other objects.
- User-defined structured data.

### 9.3 Universal Lua API

Conceptual API:

```lua
object.create(type, properties)

object.get(id)

object.set(id, property, value)

object.delete(id)

object.find(query)

object.findByTag(tag)

object.getHistory(id)

object.getRelationships(id)

object.getPermissions(id)

object.getConflicts(id)

object.replicate(id, recipients)

object.fork(id)
```

Operations affecting authoritative state pass through the shared request and validation path.

Lua cannot bypass permissions or directly mutate authoritative state without authorization.

### 9.4 Relationships and Tags

Objects can be connected through persistent relationships, identifiers, and tags.

Example:

```lua
door = object.findByTag("kingdom_1_door")

key = object.findByTag("kingdom_1_key")
```

Renaming the door does not break the relationship.

Different doors can use the same behavioral script while referencing different keys.

---

## 10. Transactions and Generations

### 10.1 Transactions

A transaction represents one meaningful, potentially reversible operation.

A transaction can contain many individual object changes.

Example:

```text
Transaction #1001

    Delete vertex 1
    Delete vertex 2
    ...
    Delete vertex 19
```

Undoing this transaction restores all 19 vertices together.

Transactions affecting multiple objects are committed atomically where required.

### 10.2 Continuous Interactions

Dragging an object can produce many temporary updates.

```text
Drag begins.

    Temporary position update 1
    Temporary position update 2
    Temporary position update 3
    ...
    Temporary position update 120

Drag ends.

    Commit final transaction.
```

Other users can observe the continuous movement without requiring 120 permanent generations.

### 10.3 Generations

A generation represents a committed revision of a project or branch.

```text
Generation 1785
    |
    v
Commit transaction
    |
    v
Generation 1786
```

Examples:

```text
Move one cube:
    One committed transaction.

Delete nineteen selected vertices:
    One committed transaction.

Complete one brush stroke:
    One committed transaction.

Change project BPM:
    One committed transaction.
```

Generation boundaries are determined by meaningful committed operations.

### 10.4 Saving

Saving creates or updates a persistent checkpoint.

Saving an unchanged project does not need to create a new content generation.

---

## 11. History, Undo, and Redo

### 11.1 Permanent History

Project history preserves meaningful accepted changes.

Users can inspect:

- Who made a change.
- When it occurred.
- Its server tick.
- Its event identifier.
- The affected objects.
- Previous values.
- Resulting values.
- Related transactions.
- Associated conflicts.
- Related AI agents.

### 11.2 Undo

Ctrl+Z reverses the user's own previous eligible transaction.

Undo is itself a new authoritative transaction.

Original history is preserved.

```text
Event 100:
    Admin creates cube.

Event 101:
    Admin moves cube.

Event 102:
    Admin reverses event 101.
```

### 11.3 Redo

Redo reapplies an eligible reversed transaction through the same validation system.

### 11.4 Collaborative Undo

Undo must not silently destroy unrelated work performed by another user.

If reversing an operation conflicts with subsequent changes, the system exposes the conflict.

The user can:

- Resolve the conflict.
- Request an alternative inverse operation.
- Restore the object into a separate branch.
- Create an object-level variant.
- Fork the project.

### 11.5 Deleted Objects

Deleted objects remain recoverable through retained history and asset data.

The history system preserves sufficient information to reconstruct:

- Deleted vertices.
- Deleted notes.
- Deleted models.
- Deleted NPCs.
- Deleted relationships.
- Deleted code.
- Deleted project contents.

Retention policies explicitly identify when historical content will become unavailable.

---

## 12. Branches, Forks, and Multiple Realities

### 12.1 Branches

A project can contain multiple independent histories.

```text
Generation 100
       |
       +-- Main branch
       |       Generation 101
       |       Generation 102
       |
       +-- Admin branch
               Generation 101A
               Generation 102A
```

Users can:

- Inspect previous generations.
- Restore previous states.
- Create branches.
- Fork projects.
- Compare versions.
- Merge compatible changes.
- Resolve incompatible changes.
- Continue editing independently.
- Rejoin shared development.

### 12.2 Object-Level Realities

Users can maintain alternative versions of particular objects or properties while continuing to collaborate on other parts of a project.

Example:

```text
Shared project:

    Terrain: Shared
    Music: Shared
    NPCs: Shared
    Lighting: Shared

    Cube:
        Reality A: X = 10
        Reality B: X = 20
        Reality C: Deleted
```

Admin uses Reality A.

Jeff uses Reality B.

Both continue collaborating on the remaining shared project.

Changes to shared objects propagate to both realities.

Dependencies involving divergent objects are validated against each reality.

Incompatible dependencies become visible conflicts rather than producing silently corrupted state.

### 12.3 Historical Navigation

Users can inspect project state at a selected historical generation.

Historical views do not modify the canonical project unless an authorized restore or merge operation is committed.

---

## 13. Conflict Resolution

### 13.1 Conflict Detection

Conflicts occur when incompatible requests affect shared state.

Example:

```text
Original cube position:
    X = 0

Admin requests:
    X = 10

Jeff requests:
    X = 20
```

The system preserves both proposed changes.

Compatible independent operations can merge automatically.

Incompatible changes require a resolution policy or authorized decision.

### 13.2 Conflict Interface

```text
Conflict #849242

Object: Cube #183
Property: position.x

Original value:
    0

Version A:
    admin → 10

Version B:
    Jeff_the_smoker → 20

Available resolutions:

    [Version A]
    [Version B]
    [Original]
    [Custom combined version]
    [Create independent variants]
    [Fork project]
```

### 13.3 Collaborative Resolution

Affected users receive conflict notifications.

Users can:

- Discuss the conflict.
- Vote.
- Propose additional versions.
- Combine compatible changes.
- Reject both proposals.
- Create alternative realities.

Project owners and authorized moderators can resolve canonical conflicts according to project permissions.

If agreement is not reached, alternative versions can remain available.

### 13.4 Conflict History

Conflict history records:

- Original state.
- Conflicting requests.
- Participating identities.
- Timestamp.
- Server tick.
- Event identifiers.
- Proposed resolutions.
- Votes.
- Final decision.
- Resulting branches or variants.

Future users can inspect why a conflict occurred and how it was resolved.

---

## 14. Replication

### 14.1 Private Projects

Projects are private by default.

A private project exists within the user's local environment.

Unauthorized users cannot discover:

- Its name.
- Its contents.
- Its metadata.
- Its history.
- Its existence.

### 14.2 Sharing

A user can explicitly share a project through:

- Direct identity invitations.
- Room codes.
- Authorized servers.
- Trusted devices.
- Public project listings.
- Other user-defined sharing mechanisms.

### 14.3 Selective Replication

Users can replicate projects to specific recipients.

Recipients can independently configure which data they receive.

```text
Replicate metadata:
    Enabled

Replicate object state:
    Enabled

Replicate project history:
    Enabled

Replicate large video assets:
    Ask first

Replicate audio samples:
    On demand
```

### 14.4 Canonical Mirroring

Users can enable or disable automatic canonical mirroring.

When enabled, accepted project changes are automatically synchronized.

When disabled, the user can retain a particular generation or branch.

### 14.5 Replication Status

Example:

```text
Project: Epic Killcam.mproj

Canonical generation: 1785

admin:
    Mirrored generation: 1785
    Required assets: 100%
    Auto mirror: Enabled

Jeff:
    Mirrored generation: 1785
    Required assets: 32%
    Auto mirror: Enabled

Nooooooooo:
    Mirrored generation: 1782
    Auto mirror: Disabled
```

A client is marked fully replicated only when its required state and assets have been received and verified.

### 14.6 Asset Transfers

Large assets are transferred independently from interactive editing operations.

Transfers support:

- Queuing.
- Pausing.
- Resuming.
- Cancellation.
- Progress inspection.
- Bandwidth limits.
- Integrity verification.
- Prioritization.
- On-demand retrieval.

Users do not need to download every asset merely to join a server.

---

## 15. Storage

### 15.1 Storage Architecture

The universal storage system supports:

```text
Event log
Project snapshots
Object state
Content-addressed assets
Relationships
Branches
Permissions
Conflict records
```

### 15.2 Content-Addressed Storage

Immutable binary content is identified by cryptographic hashes.

Examples:

- Audio samples.
- Video recordings.
- Textures.
- Models.
- Project snapshots.
- Code revisions.
- Animation data.

Unchanged content can be shared between versions and projects.

Example:

```text
Five projects reference the same 100 MB asset.

Without deduplication:
    500 MB

With deduplication:
    Approximately 100 MB plus reference metadata
```

### 15.3 Incremental History

Changing one property does not require duplicating an entire project.

The storage system retains the changed information and any content necessary to reconstruct historical states.

Snapshots allow reconstruction without replaying every event from the beginning of history.

### 15.4 Preservation

Project formats are documented and versioned.

The system supports:

- Schema migration.
- Integrity verification.
- Backup creation.
- Backup restoration.
- Cryptographic algorithm migration.
- Data export.
- Historical reconstruction.
- Replication between trusted storage providers.

The design does not impose an arbitrary expiration date on project history.

Long-term recoverability depends on maintaining accessible copies of the required data.

---

## 16. Saving, Loading, and Shutdown

### 16.1 Saving

Authorized users can request a save operation.

```text
project.save(project_id)
```

The request passes through the authoritative system.

### 16.2 Autosaving

Autosaving applies to all project types.

Autosave frequency is configurable.

The dashboard displays:

```text
Last autosave timestamp
Last autosave server tick
Last saved generation
Unsaved transactions
Save operation status
```

### 16.3 Shutdown

A graceful server shutdown initiates a shutdown event.

The system:

1. Stops accepting new mutations.
2. Completes or safely records accepted transactions.
3. Persists required event history.
4. Creates required checkpoints.
5. Verifies persistent state.
6. Notifies connected clients.
7. Closes the server.

### 16.4 Shutdown Interface

```text
SERVER SHUTDOWN

Connected clients: 5
Unsaved transactions: 12
Active exports: 2
Pending transfers: 3

Last autosave:
    ISO 8601 timestamp
    N server ticks ago
    N seconds ago

[Save now]
[Save and shut down]
[Shut down without additional checkpoint]
[Force shutdown]
[Cancel]
```

Operations that risk losing uncommitted work display an appropriate warning.

### 16.5 Crash Recovery

The system does not depend exclusively on graceful shutdown.

Following an unexpected interruption, committed transactions and available recovery information are used to reconstruct project state.

Incomplete operations are detected rather than silently interpreted as successful.

---

## 17. User Identity

### 17.1 Decentralized Identity

User identities are based on cryptographic authentication.

An identity contains:

```text
Public key
Private key
Stable identity identifier
Display username
Authorized devices
```

A username is a human-readable representation of an identity.

Changing a username does not change project ownership.

Authentication supports cryptographic algorithm migration and standardized post-quantum security mechanisms.

A public-key fingerprint alone is not treated as proof of identity.

### 17.2 Device Independence

Users can authenticate from different devices using authorized identity credentials.

Authentication does not require a single central username database.

Optional discovery services can improve usability without becoming the exclusive source of identity.

### 17.3 Data Recovery

Identity and data availability are independent.

A user can authenticate successfully even if some of their projects are unavailable on the current device.

Projects can be recovered through:

- Original devices.
- Trusted replicas.
- Encrypted backups.
- Authorized storage nodes.
- Other available copies.

### 17.4 Identity Recovery

The system supports secure recovery and key rotation mechanisms.

Private credentials are protected from unauthorized access.

Ownership continuity is verifiable when credentials are legitimately migrated.

---

## 18. Ownership and Permissions

### 18.1 Project Ownership

The initial creator becomes the initial project owner.

Project ownership is independent of server ownership.

Example:

```text
Project owner:
    admin

Server host:
    Jeff_the_smoker
```

Jeff does not automatically obtain editing permissions over admin's project.

### 18.2 Permissions

Permissions can be assigned to specific identities.

Supported capabilities include:

```text
Discover
View
Edit
Create objects
Delete objects
Replicate
Export
Fork
Merge
Execute scripts
Resolve conflicts
Moderate
Grant permissions
Transfer ownership
```

Permissions can apply to:

- Projects.
- Branches.
- Objects.
- Properties.
- Relationships.
- Editor capabilities.
- Server capabilities.
- Shared playback.
- AI agents.

### 18.3 Delegation

An owner can authorize another identity to grant specified permissions.

Delegated identities cannot grant capabilities beyond their authorized scope.

### 18.4 Server Administration

Server administrators control server resources and server-level moderation.

They can refuse to host particular projects or operations.

They cannot legitimately manufacture authorization to modify another user's protected project.

### 18.5 Revocation

Permissions can be revoked.

Future unauthorized access is rejected.

Previously downloaded data cannot be guaranteed to disappear from another device merely because permission was revoked.

---

## 19. Client Presence

Every connected client can advertise its authorized activity state.

Example:

```json
{
    "user_id": "user_fingerprint",
    "username": "admin",
    "active_editor": "audio",
    "project_id": "project_123",
    "branch_id": "main",
    "tool": "piano_roll",
    "selected_objects": [
        "note_123"
    ],
    "typing": false,
    "playing": true,
    "playhead_seconds": 42.5
}
```

Presence can include:

- Active editor.
- Current project.
- Current branch.
- Cursor.
- Camera.
- Selected objects.
- Active tool.
- Typing state.
- Playback state.
- Voice communication.
- Activity information.
- VR tracking information.

Presence sharing respects permissions and privacy settings.

### 19.1 Editor State Changes

Changing editors produces a reliable state update.

Clients do not need to continuously resend unchanged editor state.

### 19.2 Typing

Starting to type produces a typing-state update.

```text
typing = true
```

While typing, live text changes can be transmitted through the appropriate synchronization system.

After a configurable inactivity interval, such as five seconds:

```text
typing = false
```

Committed code changes participate in normal transaction and history systems.

Concurrent text editing preserves compatible contributions.

---

## 20. Cursors and Social Interaction

Cursors are visible representations of connected participants.

Users can observe:

- Other cursors.
- Other selections.
- Active editing operations.
- Names.
- Colors.
- Tools.
- Shared viewport information.

Cursor updates are configurable and can use unreliable transmission.

Cursors can also be represented as universal objects when interactive behavior is desired.

Lua-defined experiences can combine cursor information with:

- Hitboxes.
- Physics.
- Sounds.
- Visual effects.
- Interaction rules.
- User-defined games.

For example, users can construct an experience where a cursor reacts to a projectile.

This emerges from existing object, input, physics, networking, and Lua capabilities rather than requiring a special hardcoded cursor game system.

---

## 21. Spectating and Joining Users

Clicking a connected user's name exposes authorized actions.

```text
[View activity]
[Watch viewport]
[Follow camera]
[Join editor]
[Join project]
[Request permission]
[Collaborate]
[Communicate]
```

Users can observe another user's work without necessarily receiving editing permissions.

Multiple users can collaboratively edit different objects within the same project.

Users can transition between spectating, independent editing, and shared editing.

---

## 22. Shared Playback and Performance

Audio and video editors support independent and synchronized playback.

### Playback Modes

```text
Independent
    Each client controls its own playback.

Follow user
    Follow a selected user's playback.

Synchronized
    Authorized clients share a playback timeline.

Director
    An authorized identity controls shared playback.

Spectator
    Observe without modifying playback.
```

An authorized director can request:

```text
Play from time T.
Pause.
Seek to time T.
Loop section.
Follow my playhead.
Follow my cursor.
```

Clients can request independent playback or propose changes.

Local sound production and interactive musical input are not blocked by network round trips.

Shared playback uses synchronized timing information, buffering, and appropriate drift correction.

---

## 23. Work Queue

### 23.1 Purpose

Creative collaboration must coexist with gameplay.

Players, NPCs, physics, editors, asset transfers, and AI agents can operate within the same server without allowing expensive creative operations to monopolize simulation resources.

### 23.2 Scheduling

The server targets a 60 Hz simulation rate.

```text
60 Hz = 16.667 ms per simulation tick
```

Work is scheduled according to priority, resource requirements, causal dependencies, fairness, and deadlines.

Example work categories:

```text
Gameplay simulation
Player input
Authoritative gameplay operations
Interactive editor transactions
Presence updates
Asset replication
Background saves
Project processing
Exports
```

### 23.3 Resource Management

Expensive operations can be:

- Budgeted.
- Queued.
- Paused.
- Resumed.
- Cancelled.
- Distributed.
- Moved to worker threads.
- Executed on authorized remote workers.
- Executed locally on requesting clients.

Background work does not block the simulation thread unnecessarily.

If simulation performance degrades, nonessential work is reduced or suspended according to its resource policy.

The scheduler prevents low-priority work from being permanently starved.

### 23.4 Queue Observability

The dashboard displays:

```text
Latest received request
Latest accepted event
Latest durably committed event
Pending operation count
Oldest pending operation
Average processing time
Queue processing rate
Failed operations
Active workers
Worker utilization
Memory consumption
Network consumption
Simulation tick duration
Server Hz
```

Queue progress reflects actual pending operations rather than relying exclusively on the numerical difference between event identifiers.

---

## 24. Exporting

Exports reference an exact immutable project generation.

Example:

```text
Project: Sick ass freakin clip i got

Export generation: 1782
Canonical generation: 1785

Resolution: 1024x768
Frame rate: 60 FPS
Bitrate: 5,000 kb/s
```

Future project edits do not change an already requested export.

Exports execute on the requesting client's device by default.

The client retrieves any missing authorized content necessary to complete the export.

Users can optionally delegate export work to:

- A server.
- Another authorized device.
- A dedicated worker.
- A distributed processing system.

Exporting a project does not automatically distribute the exported result to every connected client.

Users choose whether and where to share the output.

Export history records the source generation, settings, requesting identity, execution status, and resulting asset reference where applicable.

---

## 25. Server Authority Migration

Server authority is transferable.

Example:

```text
Before migration:

    admin = Server authority
    Jeff = Client


After migration:

    admin = Client
    Jeff = Server authority
```

Migration preserves:

- Authoritative project state.
- Event sequencing.
- Project generations.
- Permissions.
- Connected identities.
- Required assets.
- Pending transactions.
- Conflict information.
- Relevant simulation state.

Authority transitions are authenticated and recorded.

The system prevents competing authorities from silently committing incompatible canonical histories.

If connectivity prevents safe authority agreement, the system exposes the divergence or suspends affected authoritative operations until resolution.

Server authority migration belongs to the universal networking system.

It is not independently implemented by each editor.

---

## 26. Lua and Universal Extensibility

### 26.1 C++ Foundation

C++ provides fundamental engine capabilities.

These include:

- Object storage.
- Networking.
- Rendering.
- Audio processing.
- Input.
- Physics.
- Cryptography.
- Permissions.
- Transactions.
- Persistence.
- Scheduling.
- Resource management.
- Lua execution.

### 26.2 Lua Composition

Lua combines foundational capabilities into:

- Editors.
- Games.
- NPC behavior.
- Musical tools.
- Video tools.
- Animation tools.
- Interfaces.
- Simulations.
- Interaction rules.
- Custom object types.
- Networking schemas.
- User-defined applications.

A new Lua-defined object type inherits universal capabilities where applicable.

It does not require a separate C++ implementation for saving, replication, permissions, versioning, or history.

### 26.3 Live Editing

Authorized Lua code can be edited while the relevant environment is running.

Changes are validated, versioned, and applied through the shared project architecture.

If a replacement script fails validation or initialization, the system preserves a recoverable working version.

---

## 27. Lua Security

Received code is not automatically trusted.

Lua executes within controlled environments.

Security capabilities include:

- Restricted filesystem access.
- Restricted network access.
- Restricted process execution.
- Restricted engine capabilities.
- Memory budgets.
- Execution budgets.
- Object permissions.
- Message validation.
- Optional process isolation.
- Explicit capability grants.

Example:

```lua
permissions = {
    read_project = true,
    modify_project = true,
    read_filesystem = false,
    write_filesystem = false,
    network_access = false,
    execute_programs = false,
    memory_limit_mb = 32,
    execution_budget_ms = 5
}
```

### 27.1 Code Inspection

Users can inspect received Lua code before granting execution permissions.

### 27.2 Automated Analysis

Local or authorized remote AI systems can inspect scripts for suspicious behavior.

Suspicious scripts can be flagged, quarantined, or blocked according to security policy.

AI analysis does not replace enforced sandbox restrictions.

### 27.3 Security Testing

The sandbox is continuously tested against:

- Unauthorized object access.
- Permission escalation.
- Filesystem access.
- Resource exhaustion.
- Infinite loops.
- Invalid network messages.
- Unauthorized execution.
- Malformed project data.
- Sandbox escapes.

Discovered vulnerabilities are corrected and receive regression tests.

---

## 28. AI Agents

AI agents participate through the same fundamental capabilities as humans.

An AI agent can:

- Own authorized resources.
- Observe projects.
- Request operations.
- Edit objects.
- Write Lua.
- Create music.
- Build maps.
- Create videos.
- Communicate.
- Participate in games.
- Collaborate with humans.
- Collaborate with other agents.

### 28.1 Agents Within Clients

A client can host multiple AI agents.

Each agent's operations remain individually attributable.

```text
admin

    Agent: Map builder
    Agent: Audio assistant
    Agent: Lua programmer
    Agent: Physics researcher
```

### 28.2 Independent AI Clients

An AI agent can operate its own MiMITA client and identity.

Agents can maintain persistent personalities, projects, relationships, and authorized histories.

### 28.3 Agent Permissions

AI agents receive explicit capabilities.

An agent does not automatically inherit unrestricted authority merely because it operates through a user's client.

Agent actions pass through normal validation, transaction, permission, and history systems.

---

## 29. Universal Editors

All editors are interfaces for manipulating universal objects and relationships.

### 29.1 3D Editor / Map Editor

Supports:

- Worlds.
- Geometry.
- Vertices.
- Edges.
- Faces.
- Materials.
- Models.
- NPCs.
- Animation.
- Lighting.
- Physics.
- Cameras.
- Object relationships.
- Tags.
- Properties.
- Lua-defined tools.

Users can collaboratively edit geometry, animate characters, construct environments, and modify game behavior.

### 29.2 2D Editor

Supports:

- Images.
- Textures.
- Layers.
- Brush strokes.
- Vector objects.
- Pixel data.
- Animation frames.
- Masks.
- Effects.
- User-defined tools.

All meaningful changes inherit universal transaction, history, and replication capabilities.

### 29.3 Code Editor

Supports:

- Code documents.
- Live collaborative editing.
- Syntax highlighting.
- User-defined languages.
- Lua execution.
- Live reload.
- References.
- Version comparison.
- Branching.
- Conflict resolution.
- AI-assisted development.

Code is editable through the same universal object architecture.

### 29.4 Audio Editor

Supports:

- Piano roll.
- Notes.
- Samples.
- Instruments.
- Mixing.
- Effects.
- Automation.
- BPM.
- Time signatures.
- Playheads.
- Recording.
- Shared musical sessions.
- User-defined audio tools.

Local musical interaction remains immediately responsive.

Users can create and perform together while independently or synchronously controlling playback.

### 29.5 Video Editor

Supports:

- Video clips.
- Audio clips.
- Images.
- Timelines.
- Keyframes.
- Effects.
- Transitions.
- Cameras.
- Captions.
- Playback.
- Exporting.
- Lua-defined processing.

Collaborative editing, versioning, and exporting use the universal project architecture.

### 29.6 Animation Editor

Supports:

- Object transforms.
- Skeletal animation.
- Vertex animation.
- Keyframes.
- Interpolation.
- Animation clips.
- Relationships.
- User-defined animation systems.

Animation can be applied to any compatible object type.

### 29.7 User-Created Editors

Users can construct entirely new editor types using Lua and the shared foundational capabilities.

A user-created editor can define:

```text
Object types
Object properties
Relationships
Rules
Visual representations
Input behavior
Editing tools
Transactions
Custom networking messages
```

It automatically inherits applicable universal capabilities.

There is no arbitrary limit on the number of editor types that can exist.

---

## 30. Virtual Reality and Alternative Interfaces

VR is another interface into the same underlying architecture.

VR users can:

- Edit 3D environments.
- Manipulate objects.
- Write code.
- Perform music.
- Play virtual instruments.
- Paint.
- Animate.
- Collaborate.
- Interact with humans and AI agents.

Desktop and VR users can participate in the same project.

Additional interfaces use the same objects, events, permissions, and replication architecture.

The project does not become incompatible merely because its users interact through different devices.

---

## 31. Emergent Capabilities

The engine favors composable capabilities over isolated hardcoded features.

Examples:

```text
Object
+ Position
+ Input
+ Rendering
= Interactive cursor
```

```text
Object
+ Geometry
+ Transform
+ Physics
+ Lua rules
= Interactive game entity
```

```text
Objects
+ Relationships
+ Time
+ Audio rendering
= Musical composition
```

```text
Objects
+ Relationships
+ Time
+ Visual rendering
= Video composition
```

```text
Objects
+ Properties
+ Interface
+ Transactions
= Editor
```

```text
Editor
+ Networking
+ Identity
+ Permissions
+ Replication
= Collaborative editor
```

Capabilities combine recursively.

New systems can be composed from previously created systems.

The architecture remains extensible without requiring every future application to be anticipated by the original engine developers.

---

## 32. Universal Verification Standard

Every fundamental capability has executable verification.

Tests exercise the same authoritative paths used by real users.

No editor is considered compliant merely because its interface visually appears functional.

### Required Verification

| Capability | Verification |
|---|---|
| Object creation | Authorized creation produces correct state |
| Object editing | Requested changes produce correct properties |
| Replication | Authorized clients converge on expected state |
| Prediction | Local interactions do not wait for remote responses |
| Reconciliation | Predictions converge after acceptance or rejection |
| Transactions | Grouped operations commit correctly |
| Undo | Entire eligible transaction is reversed |
| Redo | Eligible transaction is reapplied |
| History | Historical operations remain inspectable |
| Saving | Persistent state matches expected state |
| Loading | Saved state is reconstructed correctly |
| Crash recovery | Durable committed state survives interruption |
| Forking | Independent changes do not modify the original branch |
| Merging | Compatible changes are preserved |
| Conflict resolution | Incompatible proposals remain recoverable |
| Permissions | Unauthorized operations are rejected |
| Privacy | Unauthorized identities cannot discover private projects |
| Replication recovery | Interrupted transfers resume correctly |
| Authority migration | Canonical state and authority remain consistent |
| Lua sandboxing | Unauthorized capabilities remain inaccessible |
| AI participation | Agent operations remain attributable and validated |
| Exporting | Export uses the requested immutable generation |
| Performance | Gameplay maintains target simulation performance within defined workloads |

### Cross-Editor Verification

The same capability tests execute against:

```text
3D cube
Mesh vertex
Piano roll note
Video clip
Animation keyframe
Code document
2D object
Lua-defined custom object
```

Each applicable capability is provided by the shared architecture rather than duplicated editor implementations.

### Extensibility Verification

A new object type and editor are defined entirely through Lua using existing engine primitives.

They inherit:

```text
Identity
Creation
Editing
Deletion
Transactions
Undo
Redo
History
Saving
Loading
Replication
Permissions
Forking
Merging
Conflict handling
```

The test verifies that introducing a new creative application does not require independently rebuilding these capabilities.

### Performance Verification

The system measures:

```text
Client frame time
Client input response
Server tick duration
Server Hz
Network throughput
Replication latency
Queue latency
CPU utilization
Memory consumption
Storage consumption
Transaction processing rate
```

Creative workloads are tested concurrently with active gameplay, physics, NPCs, connected users, and AI agents.

Performance regressions are observable and receive regression tests.

---

## 33. Fundamental Architectural Rules

1. All editors share the universal object system.

2. All authoritative mutations use the shared request and validation architecture.

3. Local and remote servers use the same logical execution path.

4. Interactive editing uses immediate local prediction.

5. Meaningful accepted changes are recoverable through history.

6. Undo and redo operate on transactions.

7. Private projects remain private unless explicitly shared.

8. Project ownership is independent of server ownership.

9. Conflicting work is not silently discarded.

10. Users can maintain alternative realities while continuing compatible collaboration.

11. Large assets do not unnecessarily block interactive operations.

12. Creative workloads coexist with gameplay through resource scheduling.

13. Lua defines extensible behaviors using controlled engine capabilities.

14. Humans and AI agents use the same fundamental operation system.

15. New editors inherit existing capabilities rather than reimplementing them.

16. Every fundamental capability is observable, testable, and verifiable.

17. Arbitrary design restrictions are avoided while explicit resource and security budgets are enforced.

18. The architecture supports capabilities that were not anticipated when the engine was originally created.

---

## 34. Final Intended State

MiMITA is a persistent, collaborative, extensible creative universe.

A human or AI can enter a server, inspect its state, create objects, define relationships, establish rules, and construct new experiences.

They can work alone, invite others, collaborate in real time, preserve alternative realities, inspect previous generations, and recover historical work.

They can create music, games, videos, images, simulations, applications, editors, and new forms of interaction from shared foundational capabilities.

Every meaningful operation belongs to an observable system of identity, objects, relationships, rules, events, and state.

The Creative Dashboard provides a window into this universe.

Lua provides the ability to extend it.

The engine provides the foundation that allows it to exist.