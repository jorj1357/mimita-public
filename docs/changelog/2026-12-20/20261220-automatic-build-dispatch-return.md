# Automatic build dispatch return

- Owner: codex-auto-build-recovery
- Issue: issue-2791810bc8df
- Status: source fix verified, live daemon upgrade pending

# Decision record

The CLI persisted an approved request but fell through when no control endpoint was present. The existing R-BUILD-DISPATCH-01 contract in docs/specs/dev-loop/agent-build-queue.md requires durable queue recovery.

1. Treating a missing notification as a failed submission was rejected because the durable request already exists.
2. Starting another daemon was rejected because a live owner may still hold the build authority.
3. Returning the queued result consistently was chosen. The root daemon reconciles on startup and during its loop.

The falsifiable check is a lost notification or missing endpoint returning queued, followed by one root dispatch per revision after a supported daemon upgrade.

# Verification

33 focused delivery, build coordinator and watcher tests pass. The live daemon still reports the old source hash and no handoff capability. Its queued gizmo build has no attempt or generation. Host-side upgrade and runtime proof remain open.
