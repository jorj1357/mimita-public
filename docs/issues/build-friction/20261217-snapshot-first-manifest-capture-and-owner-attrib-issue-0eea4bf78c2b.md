# issue-0eea4bf78c2b: Snapshot-first manifest capture and owner-attributed isolation for shared-tree build failures (sealed train + preview overlay)

## Human report (verbatim, immutable)

> Shared-tree integration causes 9 manifest retry failures, 4 changed-source-preflight failures in files the requester did not touch, 17/62 codegen failures with no packet path in request, and 23/32 recent attempts carrying other agents' changed paths (72 extra paths; 15 failed). Existing snapshot/overlay/train infrastructure must be used to freeze and isolate inputs instead of charging one agent for another's changes.


## Agent suggestion

### 2026-12-17T02:11:05.082Z — forensics-analysis

Implementation-ready plan (forensics 2026-12-16):

1. Snapshot-first manifest capture (fixes source_tree_changed_manifest 9):
- In devscripts/dev_loop/game_build.py:1706-1780 / source_manifest.py:887-1050 reorder or alter manifest build to hash immutable mirror/snapshot bytes instead of retrying live tree. Option: `_update_source_mirror`/create attempt snapshot from current file set using hardlink/copy before hashing, then build_manifest(root=snapshot_root) so concurrent saves after snapshot copy only affect next generation (same principle as live_source_drift fix 614d969bb). If a file mutates during copy, copy newest bytes atomically (read once into temp then replace hardlink) and record changed bytes; ignore directory-stamp/event watcher races that do not change file content; preserve manifest revision identity and `.dev`/`.tmp.driveupload` exclusions (source_manifest.py EXCLUDE_DIRS). If mirror creation itself races, emit `build.wait.source_unstable` event/requeue rather than failing after 3 retries; requirement: manifest always matches snapshot bytes exactly.
- Keep immutable snapshot marker/source-manifest sidecar written in snapshot (`_write_snapshot_manifest`) so downstream worker `verify_coherent(SOURCE_ROOT)` validates frozen snapshot not live tree.
2. Enforce sealed train manifest at build snapshot time (async integration):
- `agent-train.py` already records sealed manifest path->sha256/byte_length and dev-loop.py:3181-3220 verifies at queue time; extend to pass train_id/sealed manifest into game build metadata. In game_build.py snapshot creation use `_create_overlay_snapshot`/`_create_junction_overlay_snapshot` from `_base_snapshot_for_generation(base_generation)` + exactly sealed path hashes (or verify full-tree snapshot contains exact hashes for sealed paths and record unsealed paths excluded/sent to next train per R-BUILD-TRAIN-01). Reject mismatch with `train.snapshot.mismatch` event, retain train state, emit participant wake/events. One sealed train -> one integration build; edits after seal go next train/pending batch; clear stale batch_pending from authoritative requests.
3. Owner-attributed preflight isolation + preview default:
- In game_build_worker.py source_only_preflight (:3369-3410) and game_build.py changed-source preflight failure path, map failing path to manifest owner/issue/agent (resolver/manifest owners) and request path set. If failing path not in request paths, emit `build.failure.unrelated_owner` with path, owner, requesting agent; do not mark the requester's build notes consumed (fix _consume_build_notes separately issue-aa030/531c); return structured retry hint: build via existing preview overlay (`kind=preview`, `base_generation=<published>`, `overlay_paths=request.paths`) or wait for owner fix; do not publish candidate.
- Ensure preview overlay flow uses existing game_build.py `_create_overlay_snapshot` (:723-780) and dev-loop validation (:4058-4075), continues to reject preview as integration proof, and uses current base published generation. Consider making per-agent verification requests default to preview unless explicitly integration/train.
- For integration train, preflight failure names all failing owner paths in one failure/postmortem to every participant (R-BUILD-TRAIN-01) rather than one agent retrying unknown.
4. Tests: extend devscripts/quality/test_game_build_snapshot.py: test_manifest_snapshot_first_under_concurrent_changes, test_manifest_ignores_directory_stamp_only_churn, test_snapshot_marker_matches_manifest_hashes, test_train_snapshot_excludes_post_seal_edit, test_train_snapshot_rejects_mismatch, test_preview_overlay_isolated_from_broken_peer_file, test_unrelated_preflight_failure_names_owner_and_preserves_notes. Extend test_build_coordinator.py for train one-build/participant notification. Use temp root/mock watchers/threads; run existing suites.

Exact source refs: devscripts/source_manifest.py:1040-1046; devscripts/dev_loop/game_build.py:1706-1780, 1842-1974, 723-780; devscripts/game_build_worker.py:3369-3410; devscripts/dev-loop.py:3181-3220, 4058-4075; devscripts/agent-train.py; docs/specs/dev-loop/agent-build-queue.md R-BUILD-TRAIN-01. Report §5/§7/§10.2/§12.6.
