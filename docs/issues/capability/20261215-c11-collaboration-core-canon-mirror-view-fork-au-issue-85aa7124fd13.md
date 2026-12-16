# issue-85aa7124fd13: C11 Collaboration core: canon/mirror/view/fork, authoritative ordering and per-operation conflicts, per-project history/notes, presence/following, convergence

## Human report (verbatim, immutable)

> The server validates and authoritatively orders accepted operations within its current authority.


## Agent suggestion

### 2026-12-15T23:36:54.413Z — opencode-creative-platform-stage3-review

Stage 3 independent review update (verdict APPROVE_WITH_CORRECTIONS; see docs/investigations/2026-12-15-creative-platform-stage3-review-findings.md and updated investigation/ledger/spec).
Readiness: BLOCKED_BY_DEPENDENCIES. Corrected dependencies: issue-7fa82d2dcce5, issue-7c09f9f8bea1, issue-e60d14559ef0.
Workstream capability IDs (7): CAP-COLLAB-PROTOCOL-MISSING, CAP-LIVE-REVISION-SPEC-STALE, CAP-PRESENCE-MISSING, CAP-HISTORY-NOTES-MISSING, CAP-CONFLICT-LOCAL-PARTIAL, CAP-ORDER-CONCERNS-LOCKS-MISSING, CAP-CANON-BRANCH-COMPARE-MERGE-OPTIONAL.
Effort/risk/reuse: XL (3-6 agent-weeks); risk: high: distributed ordering/conflicts/convergence/history; reuse: C01 op/revision kernel; WorldEditSession local conflict model; live-revision-protocol concepts; existing snapshot/reliable transport; StructuredLogger.
Key events: creative.project.forked, creative.project.synchronized, creative.project.diverged, creative.operation.accepted, creative.operation.applied, creative.operation.replicated, creative.operation.conflict, creative.concern.created, creative.concern.resolved, creative.lock.acquired, creative.lock.released, creative.lock.expired
Key assertions: A-CANON-01, A-CANON-02, A-CANON-03, A-CANON-04, A-CANON-05, A-CANON-06, A-ORDER-01, A-ORDER-02, A-ORDER-03, A-ORDER-04, A-ORDER-05, A-ORDER-06, A-PRES-01, A-PRES-02, A-PRES-03
Regression tests: T-ORDER-01, T-ORDER-02, T-ORDER-03, T-CANON-04, T-CANON-05, T-PRES-01
Mutation tests: M-ORDER-01, M-ORDER-02, M-ORDER-03, M-CANON-03, M-CANON-04, M-PRES-01
Visible scenarios: V-MULTI-05, V-MULTI-08, V-MULTI-09, V-MULTI-10, V-MULTI-11, V-MULTI-06
Stage 3 corrections: Stage 3 corrections S3-010/011: add concerns/disputes on operations/objects and optional TTL advisory locks with events creative.concern.*/creative.lock.*, assertions A-ORDER-05/06, test T-ORDER-03, mutation M-ORDER-03; track optional longer-term branch compare/merge CAP-CANON-BRANCH-COMPARE-MERGE-OPTIONAL (A-CANON-06/T-CANON-05/M-CANON-04) with explicit deferral or merge proof. Blocked by C01,C10.
