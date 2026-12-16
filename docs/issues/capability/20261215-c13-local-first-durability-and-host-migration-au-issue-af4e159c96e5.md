# issue-af4e159c96e5: C13 Local-first durability and host migration: autosave/crash recovery, reconnect/offline fork, authority epoch/fencing, stale-host rejection, partition guarantees, host shutdown/crash migration

## Human report (verbatim, immutable)

> Every participant's authorized project state should be durably mirrored to their own device according to synchronization policy.


## Agent suggestion

### 2026-12-15T23:36:55.137Z — opencode-creative-platform-stage3-review

Stage 3 independent review update (verdict APPROVE_WITH_CORRECTIONS; see docs/investigations/2026-12-15-creative-platform-stage3-review-findings.md and updated investigation/ledger/spec).
Readiness: BLOCKED_BY_DEPENDENCIES. Corrected dependencies: issue-7fa82d2dcce5, issue-e60d14559ef0, issue-85aa7124fd13.
Workstream capability IDs (4): CAP-AUTOSAVE-FRAGMENTED, CAP-CRASH-HANDLER, CAP-DURABILITY-MIRROR-MISSING, CAP-HOST-MIGRATION-MISSING.
Effort/risk/reuse: L-XL (2-4 agent-weeks; automatic migration separately staged); risk: high: crash consistency/partition/fencing guarantees; reuse: WorldProjectStore drafts/atomic saves; VideoProjectStore revisions; crash handler; badconn/fault tests; C10/C11.
Key events: creative.operation.persisted, creative.project.restored, creative.project.synchronized, creative.client.reconnected, creative.host.authority_changed, creative.host.stale_rejected, creative.asset.transfer_completed
Key assertions: A-DUR-01, A-DUR-02, A-DUR-03, A-DUR-04, A-DUR-05, A-CANON-01, A-CANON-02, A-ASSET-02
Regression tests: T-DUR-01, T-DUR-02, T-FAULT-01, T-FAULT-02
Mutation tests: M-DUR-01, M-DUR-02, M-DUR-03
Visible scenarios: V-MULTI-01, V-MULTI-05, V-MULTI-10, V-MULTI-11
Stage 3 corrections: Stage 3 corrections S3-003/004: fault testing should reuse existing badconn latency/loss/reorder/blackout presets plus minimal duplicate/bandwidth/crash/partition/migration orchestration; packet auth/encryption impacts trusted host/mirror sync (coordinate C10/C12). Blocked by C10,C11.
