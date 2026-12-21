# Crash explanation dashboard

## Decision record

Problem and evidence: The map editor exit had 19,572 render allocation failures
and no dump. Existing exit reports could not explain the cause.

Options considered: Show only the last event, which can hide the failure.
Show the complete raw journal, which is too large for the dashboard. Use the
existing bounded incident evidence with a readable details window.

Decision: Implement R-DASHBOARD-CRASH-01 in the dashboard, preserve native
evidence fields, and label observed symptoms as unconfirmed causes. The
specification is docs/specs/dev-loop/dashboard.md. Issue issue-7508a39c4d54
tracks the complete five-part goal.

Falsifiable check: A report containing a native crash displays its stack,
memory, operations and dump outcome. A caught failure remains labeled as an
observed symptom. Missing evidence is shown as unavailable.

## Evidence and handoff

57 focused Python tests passed. Native capture is handed to
native_crash_capture. The handoff is recorded in
docs/handoffs/2026-12-20-crash-root-cause-handoff.md.

The Windows dashboard and native crash path have not been visually or
runtime verified. The issue remains open pending all five criteria.

Added a bounded matching crash-text fallback when the journal crash event is missing.
