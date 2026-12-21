# Add Select all to MiMITA processes

- Session ID: work-957aadad21a4
- Owner: codex-process-select-all
- Focus: R-DASHBOARD-PROCESS-SELECT-01
- Status: Source and Tk interaction verified, dashboard reopened
- Date: 2026-12-20

# Decision record

- Problem and observed evidence: The process panel requires checking each row individually. Stop selected already consumes the row checkboxes. User context ctx-c6ffdbbc438d.
- Options considered: A persistent select-all setting would also select future processes without an explicit action. A one-time button reuses existing checkboxes and was chosen.
- Why: Selection stays separate from process control and retains the existing identity checks.
- Falsifiable check: With two displayed rows, invoking Select all checks both and sends zero control requests.
- Rollback: Remove the button and callback for this rule while preserving existing row selection.

# Specification

Decision and acceptance are recorded in docs/specs/dev-loop/dashboard.md under R-DASHBOARD-PROCESS-SELECT-01.

# Changed files

- devscripts/dev_loop/gui.py adds the button, callback and selection event.
- devscripts/quality/check_dashboard_process_select_all.py exercises real Tk widgets with isolated process fixtures.
- docs/specs/dev-loop/dashboard.md records the behavior.

# Validation

Python compilation and git diff check passed. The Tk interaction test checked two rows, changed both from unchecked to checked, and sent zero process-control requests. Its result is in .dev/select-all-proof/result.json and its console event dashboard.processes.select_all reports displayed_count=2 and checked_count=2. This diagnostic event is not persisted in the dashboard journal.

The old dashboard was closed and the dev-loop ensure-dashboard path started a fresh dashboard. The existing daemon (PID 9292) and client (PID 28932) remained running. A click on the live shared dashboard was not verified. The Tk test used isolated fixtures.
