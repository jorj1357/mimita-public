# Dashboard startup regression coverage

## Changes

Add a Windows CI test for missing console streams and a live dashboard startup
checker. The checker requires a visible window and a matching session journal.
It preserves startup exceptions and leaves existing dashboards alone.

## Decision record

Problem: The desktop shortcut failed before the dashboard appeared when stdout
was absent. The earlier manual check could not prevent recurrence.

Options: Testing game launch through the dashboard covers a different path.
A helper-only test catches the stream error but cannot prove a window appeared.

Choice: Run the missing-stream regression in Windows CI and provide a separate
live startup check using the existing dashboard session event and window owner.

Falsifiable check: The old terminal helper fails the missing-stream test.
A live startup passes only with a visible matching window and fresh journal.

Specification: docs/specs/dev-loop/dashboard.md, R-DASHBOARD-ICON-01.

## Verification

Three focused tests passed. The previous helper failed the missing-stream
probe as expected. The live checker skipped because dashboard PID 7724 was
already open. Its fresh-window path remains unverified in this activation.
