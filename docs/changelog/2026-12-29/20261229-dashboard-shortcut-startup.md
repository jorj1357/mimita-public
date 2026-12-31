# Dashboard shortcut startup

## Changes

Handle missing stdout in devscripts/dev_loop/terminal.py. Clarify the windowless startup contract in docs/specs/dev-loop/dashboard.md.

## Decision record

Problem: pythonw can lack stdout. The terminal helper raised AttributeError before the dashboard session started. A redirected pythonw launch showed a responsive dashboard.

Options: Requiring a console defeats the windowless shortcut. Redirecting only the launcher leaves other windowless callers exposed.

Choice: Handle absent streams in the shared terminal helper. This covers all callers.

Falsifiable check: With sys.stdout set to None, title setting and terminal detection return without raising. A fresh shortcut launch should produce a visible dashboard and session journal.

Specification: docs/specs/dev-loop/dashboard.md, R-DASHBOARD-ICON-01.

## Verification

Python compilation and missing-stream checks passed. A redirected pythonw launch showed a responsive window. Fresh unredirected shortcut launch after the fix remains to be verified.
