# Build request investigation prompt

Investigate and fix issue-2791810bc8df in the shared MiMITA checkout. Any
eligible agent must be able to request a build through the root dev-loop using
the same approval and resource policy. Read AGENTS.md, docs/ROUTER.md and the
routes for agent build queues, build observability and build authority first.

Trace durable request submission, notification, reconciliation, worker start,
generation publication and terminal request updates. Verify lost notifications,
daemon restart, two agent identities, same-revision coalescing, distinct revisions,
resource waits, failures and supersession. Preserve the single-worker gate and
do not invoke compilers or a second dev-loop directly.

Historical evidence from December 20

- build-request-4c01c58e456a appeared building with empty attempt ID and
  generation 0. The timing stream for game-dll-20261220T165644009961Z-795185
  linked that request to generation 1417.
- At 17:29Z, generation 1417 reported 615/789 completed and 19 compiled.
  The last recorded compile completion was 17:00:19Z while heartbeats advanced.
  Investigate result collection, output handling and worker liveness. The cause
  was not established.
- At the later check, generation 1431 was published and the old request was
  superseded with stale_no_update. Verify what happened to 1417 and whether
  the request's terminal state reflects the actual outcome.

Check current state before acting. Preserve unrelated processes and edits.
The dashboard source now shows stale snapshots and separates completion age
from heartbeat time. Verify the running GUI after a GUI-only reload when safe.
Run focused tests, obtain an approved root build when required, and record the
real attempt, terminal result, postmortem and remaining gaps in the issue.
