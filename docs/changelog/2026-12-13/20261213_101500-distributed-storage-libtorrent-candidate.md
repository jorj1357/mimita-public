# Record libtorrent candidate for distributed storage

- Date: 2026-12-13
- Owner: distributed-storage-libtorrent
- Issue: `issue-2ecdfa48ec44`
- Status: Proposal recorded; research pending

## Change

Added the user's libtorrent suggestion to the existing decentralized durable
world-sharing and creator-lineage issue as an evaluation task. The note frames
libtorrent as a candidate transfer/swarming component and calls for assessing
fit with current transfer owners, encrypted backups, metadata privacy, peer
availability, build integration, and alternatives. No implementation or
dependency decision was made.

## Decision

- Problem: distributed storage needs a transfer/distribution design, and a
  mature C++ library may cover useful file-transfer mechanics.
- Options: design a custom protocol immediately; adopt libtorrent now; or
  evaluate libtorrent against payload needs and existing project/package paths.
- Chosen: evaluate first. Immediate custom design or dependency adoption would
  precede evidence about scope, platform integration, and security boundaries.
- Falsifiable check: produce a sourced fit/gap comparison and dependency
  feasibility result before recommending adoption; confirm whether encrypted
  replicas remain restorable when the original peer is unavailable.

## Evidence and limits

- The existing issue contains the proposal and next investigation step.
- No code, build, dependency integration, or runtime behavior was changed or
  verified.
