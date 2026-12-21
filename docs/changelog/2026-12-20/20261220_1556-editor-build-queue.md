# Durable agent build dispatch

- Session `editor-build-queue`
- Issue `issue-2791810bc8df`
- Status source and focused tests complete, live daemon verification pending

# Decision record

- Problem and evidence. Request `build-request-0e75c6d12566` had no build attempt. The running daemon reported an older script hash. Its control endpoint was unreachable from this session and the watcher deferred source reload while a live run was recorded.
- Alternatives. Relying on the in-memory notification was rejected because notification loss leaves no durable dispatch. Starting another daemon was rejected because duplicate ownership risks the shared build slot and live clients.
- Chosen option. Persist approved agent submissions in the coordination database and reconcile queued requests in the root daemon.
- Why this option: The queue survives a missed notification and daemon restart while keeping the existing build authority.
- Falsifiable check: An approved request remains queued after notification loss, dispatches once on reconciliation and reaches a build attempt. Different revisions wait for the slot. A fresh heartbeat prevents duplicate daemon startup.
- Specification `docs/specs/dev-loop/agent-build-queue.md`, R-BUILD-DISPATCH-01.

# Changes

| Path | Change |
| --- | --- |
| `devscripts/dev-loop.py` | Persist explicit submissions, reconcile queued requests and guard duplicate startup. |
| `devscripts/quality/test_build_coordinator.py` | Cover durable submission, reconciliation, revision ordering and startup guard. |

# Verification

- `python -m unittest devscripts.quality.test_build_coordinator` passed 13 tests.
- Scoped diff whitespace check passed.
- The existing request is queued with `awaiting_root_dispatch`. The running daemon still reports the older source identity and has not started a new build. Live dispatch and runtime proof remain open.
- Sky UV and custom face proof steps are documented in the environment specification. Project Explorer integration remains proposed in the world project specification.
