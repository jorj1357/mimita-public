# Gizmo direction and live GUI issue intake

- Session ID: work-a9a4f9714507
- Owner: codex-gizmo-intake
- Issue: issue-59e539d742ba
- Status: intake complete, implementation open

# Decision record

The user reported reversed gizmo motion and requested transform measurements and live GUI editing. Source inspection found module and host drag paths, plus a mix of JSON, Luau and native GUI presentation. The reported reversal has no pinned runtime reproduction yet.

1. A single unstructured note was rejected because it would leave proof and GUI coverage unclear.
2. Implementing a direction change immediately was rejected because the request is issue intake and the failing path has not been verified.
3. A focused issue with four acceptance tasks was chosen to preserve the report and enable a later implementation.

The falsifiable check is a real pointer gesture with signed transform evidence and regression coverage that fails on an inverted mapping.

# Changes

- Recorded the verbatim report and linked four tasks to the issue.
- Added source review findings and proposed runtime checks to the issue.

# Verification

- Issue creation reported readiness 10/10.
- No source or config changes, builds, or live behavior verification were performed.
