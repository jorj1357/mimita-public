# Map editor Boolean geometry issue intake

- Owner: boolean-issue
- Session: session-20261223-205538
- Status: complete
- Scope: issue intake only

## Decision record

- Problem and evidence: user requested Boolean editing and traversable cuts in issue-20f3784f85bc. The collision architecture documents a static solid union pass.
- Options considered: an immediate implementation was rejected because the requested representation and editor workflow need investigation. A capability issue was chosen to preserve the request and define proof.
- Falsifiable check: issue-20f3784f85bc records the original report, proposed workflow, analytic and mesh options, and physical traversal acceptance.
- Rollback: append a correction to the issue if the proposal changes.

## Validation

The issue and its design discussion were created. No engine source or configuration was edited, and no build or runtime proof was performed.
