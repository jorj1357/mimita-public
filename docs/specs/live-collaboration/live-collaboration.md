# Live collaboration and revisions

Status: v2.1.0 implementation foundation

MiMITA uses one shared model for live code, JSON, models, animations, sounds,
textures, and future editor resources:

```text
resource -> revision -> operation -> server decision -> active revision
```

The server chooses the active revision. Client drafts are never silently
deleted. A rollback changes the active pointer and preserves every revision.

The same `ResourceRevisionV1` and `LiveOperationV1` concepts apply to every
resource kind. The implementation foundation is in
`src/live-code/resource-revision.*`, `src/live-code/live-operation.*`, and
`src/live-code/live-operation-queue.*`.

Hot C++ behavior remains governed by the existing hot-reload generation system.
The running executable is not replaced. JSON and binary resources use the
existing content-addressed artifact cache and resource publication path.

The server-side revision foundation is in
`src/network/server-live-collaboration.*`. Network packets are versioned in
`src/network/packets.h`; transport handlers must activate only verified bytes.

## Live editor presence and cursors — 2026-12-14

Every collaboration session exposes event-driven participant presence: client
ID, display name/color, active editor or mode, current project/resource/revision,
and whether the participant is viewing, navigating, editing, or resolving a
conflict. Presence updates occur when state changes; no periodic polling is
required. A user may show a visible cursor at 60 updates per second for a
smooth shared-editing view, or configure a lower rate down to 1 update per
second. Cursor packets are unreliable, sequenced, rate-limited, and carry the
project/session ID, author ID, editor surface, position in that surface's
coordinate system, visibility settings, and sequence number. They are
ephemeral presence, never project edits or proof of a committed revision.
Receivers interpolate bounded samples and expire stale cursors. Users and
hosts can independently hide cursors, names, or both; disabling presence stops
sending those fields.

The shared status view identifies who is editing each resource and the active
revision. A same-property conflict identifies both authors, their base and
proposed revisions, and the affected property. Both authors can compare and
choose to reapply, discard, or fork; a host/admin with project permission can
select the active revision, while both drafts remain recoverable. Independent
property edits continue to merge according to the revision protocol. No
participant's draft is silently overwritten.

Good events: `collab.presence.changed`, `collab.cursor.sampled`,
`collab.cursor.expired`, `collab.conflict.opened`, and
`collab.conflict.resolved` include session, client, resource, revision, and
sequence IDs. Bad events include stale cursor display after expiry, cursor data
applied as a project mutation, unauthorized admin resolution, or a conflict
resolution that deletes either draft. Acceptance verifies 60-Hz and 1-Hz
cursor settings, interpolation after dropped packets, hide controls, presence
updates on editor transitions, and two-client conflict resolution by reapply,
discard, fork, and permitted host choice.

Scale target and open architecture decision: a shared creator project should
eventually support up to 1,000,000 participants without broadcasting every
cursor, asset, or edit operation to every participant. Define subscriptions by
project/resource/track/region and separate durable operations, transient
presence, and bulk content transfer. Before claiming this capacity, measure
fanout, host CPU/memory/bandwidth, per-client bandwidth, recovery, abuse
controls, and end-to-end revision convergence at named cohort sizes. The
current single-host-PC topology is not evidence that this scale is supported;
the host/relay topology and resource budget remain open decisions and belong in
the scale-readiness issue.

Decision log (2026-12-14, issue `issue-421c5be1669f`): include opt-in live
cursors and editor presence in the shared collaboration layer, with durable
revision operations separate from lossy cursor samples. Rationale:
collaborators should see where people are working without making high-rate
ephemeral data part of durable project history. Falsifier: a cursor packet
changes project state, a dropped cursor packet blocks edits, or resolving a
conflict removes a participant's draft.
