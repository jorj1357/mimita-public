# issue-caa9d07795b2: C12 Governance and safety: granular permissions/identity for AI and remote principals, ownership and destructive approval requests, unified request inbox/queue, author-scoped collaborative undo/redo, script/asset/project sandbox security

## Human report (verbatim, immutable)

> An ordinary property edit should generally not require repeated human approval.


## Agent suggestion

### 2026-12-15T23:36:54.779Z — opencode-creative-platform-stage3-review

Stage 3 independent review update (verdict APPROVE_WITH_CORRECTIONS; see docs/investigations/2026-12-15-creative-platform-stage3-review-findings.md and updated investigation/ledger/spec).
Readiness: BLOCKED_BY_DEPENDENCIES. Corrected dependencies: issue-7fa82d2dcce5, issue-7c09f9f8bea1, issue-85403918c14e, issue-85aa7124fd13.
Workstream capability IDs (4): CAP-PERMISSIONS-EPHEMERAL, CAP-REQUEST-QUEUE-MISSING, CAP-UNDO-AUTHOR-MISSING, CAP-PERMISSIONS-CREATIVE-MISSING.
Effort/risk/reuse: L-XL (2-4 agent-weeks); risk: high security/authorization/approval/undo correctness; reuse: AuthSystem/accounts; host/admin grants; NotificationSystem; C01 op kernel; C11 collab.
Key events: creative.capability.denied, creative.operation.rejected, creative.request.created, creative.request.resolved, creative.request.expired, creative.request.revalidated, creative.operation.undone, creative.operation.redone
Key assertions: A-AUTH-01, A-AUTH-02, A-AUTH-03, A-AUTH-04, A-UNDO-01, A-UNDO-02, A-UNDO-03, A-REQ-01, A-REQ-02, A-REQ-03, A-REQ-04, A-PERM-01, A-PERM-02, A-PERM-03, A-PERM-04, A-PERM-05
Regression tests: T-AUTH-01, T-AUTH-02, T-REQ-01, T-UNDO-01, T-PERM-01, T-PERM-02, T-PERM-03
Mutation tests: M-AUTH-01, M-REQ-01, M-UNDO-01, M-PERM-01, M-PERM-02, M-PERM-03
Visible scenarios: V-MULTI-05, V-MULTI-08, V-MULTI-09, V-MULTI-10
Stage 3 corrections: Stage 3 corrections S3-004/010/013: include authenticated packet/principal spoof/tamper/replay tests A-PERM-05/A-NET-06/T-PERM-03/M-PERM-03 (coordinate C10); request schema_version/expires_at_utc/UTC aging/response_history fields in creative.request.* and A-REQ-01; concerns/locks policy with C11. Blocked by C01,C03,C11.
