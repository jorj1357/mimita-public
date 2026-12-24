# Quest and achievement storage design

- Task ID: work-46948b5d0438
- Session ID: session-9026bf7bc549
- Owner: codex-progression
- Issue: issue-73e7221e5ac4
- Context: ctx-29ebe02884e3
- Date: 2026-12-24

# Decision record

## Change: Draft the progression storage contract

- Problem and evidence: The current host persistence queue counts NPC kills and
  batches revisions into the PostgreSQL progression API. Match results currently
  request a save without recording objective progress. The user wants goals and
  one-time unlocks stored separately from the MiMITA database server.
- Options considered
  1. Local JSON ownership flags. Rejected because players can edit them.
  2. Peer-only replicated records. Rejected as the sole authority because
     concurrent claims and network partitions can produce conflicting grants.
  3. A separate transactional managed store behind an authenticated API.
     Proposed because conditional writes and receipts can enforce uniqueness
     without putting new reward records on the VPS database.
- Why this option: It preserves account identity and existing statistics while
  making one-time grants, replay handling and recovery explicit. Community
  hosts remain a trust limitation.
- Falsifiable check: Concurrent duplicate claims must result in one grant;
  local file edits must never produce a confirmed grant; restart must restore
  the committed record. Real NPC and Payload runs must credit eligible players
  once each.
- Decision log: [Draft progression specification](../../specs/data-saving/quests-and-achievements.md).
- Rollback: Remove this draft specification and its changelog. No runtime or
  production state was changed.

## Evidence

Inspected the persistence event emitter, queue, progression API and migration,
account persistence specification, mode ledger, and world storage design.
Created issue `issue-73e7221e5ac4` and linked the user request. The proposed
store, credential policy and reward catalog remain open for review. No game
build, runtime test, cloud provisioning or deployment was performed.
