# Agent database lock diagnosis

## Findings

The checkout uses `.dev/agent-coord/brain.db` for coordination. A read-only
SQLite connection succeeded, and a `BEGIN IMMEDIATE` writer reservation
succeeded immediately and was rolled back without changing data. A subsequent
coordination context write and sync also succeeded. No process was stopped and
no database or WAL files were removed.

SQLite WAL permits concurrent readers and one writer. The coordination store
also runs schema initialization and writes on connection. Contention can cause
`database is locked`; the holder of the earlier lock was not identified.
The session-end command also returned `database is locked` once, then
succeeded on retry. A second writer probe succeeded immediately.

## Decision record

The reported lock was absent during the writer probe. Force-stopping processes
or deleting WAL files could disrupt other agents or lose data. We left the
database intact and verified normal access. A future recurrence can be checked
with a short writer-reservation probe and process-level diagnostics.

## Validation

Read-only query, rolled-back writer reservation, coordination context write and
sync succeeded. No build or runtime was started.
