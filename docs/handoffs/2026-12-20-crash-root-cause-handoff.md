# Automatic crash explanation handoff

Issue: issue-7508a39c4d54. User context: ctx-b8897aa79f21.
Checkout: C:/mimita-v9, shared current branch. Agent: crash-root-cause.
Native work handed to native_crash_capture. Coordinate all shared file edits.

## Evidence

The map editor run 20261220_055709, client-01 PID 28932, generation 1416
recorded 19,572 consecutive std::bad_alloc render failures before exit
0xCFFFFFFF. No dump was saved. Journal:
logs/2026-12-20/20261220_055709/client-01/events.jsonl
Exit report: .dev/exit-reports/client-28932-20261220T161232031037Z.json
The original allocation site and termination cause remain unknown.

## Completed in source

R-DASHBOARD-CRASH-01 adds a Crash details window and summary to the dashboard.
The display reads bounded incident evidence, including native fields when present.
Files: devscripts/dev_loop/gui.py, crash_display.py, incident_evidence.py,
devscripts/quality/test_crash_display.py, docs/specs/dev-loop/dashboard.md.
57 focused Python tests passed. GUI visual acceptance remains unverified.

## Remaining work

1. Native agent owns resident fault stack, memory, recent operation breadcrumbs,
   minidump outcomes and crash event fields. Agreed fields are stack,
   allocation_location when known, memory_working_set_bytes,
   memory_private_bytes, memory_available_bytes, recent_operations,
   exception_code/address, crash_report_path, minidump_path and written flags.
2. Capture allocation origin only where technically observable. An unwound
   std::bad_alloc catch cannot recover the throw-site stack. Keep unknowns honest.
3. Use the root dev-loop approved build protocol for native inputs. Prove a
   controlled crash in an isolated pinned run and verify the GUI visibly shows
   the report. Record generation, run ID, journal and dump paths.
4. Verify external termination, normal stop, missing dump, and bounded overhead.
   Keep the issue open until all five criteria and runtime proof pass.

No native build or live GUI verification was performed by crash-root-cause.
Preserve other agents' changes and use the shared checkout. Do not start a
second dev-loop or compile directly.

The report reader also falls back to matching crash text under .dev/crashes when the crash event is missing.
