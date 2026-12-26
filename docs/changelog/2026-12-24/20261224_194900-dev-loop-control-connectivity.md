# Dev-loop control connectivity

- Session ID: session-5fe639501760
- Owner: dev-loop-connectivity
- Issue: issue-80dfb9ab9c5c
- Context: ctx-074a4ce5c1eb
- Status: control and launcher build verified, visual dashboard verification pending

# Decision record

- Problem and observed evidence: readiness used a full status response, and the old retry journal reported only endpoint unavailable. Health returned 549 bytes in 11.25 ms and status returned 57,969 bytes in 316.26 ms from the same PID 24232. The historical TCP timeout could not be reproduced.
- Options considered
  1. Increase timeouts - rejected because longer waits cannot distinguish connection and response failures.
  2. Start a second daemon - rejected because duplicate daemons would violate the single build authority.
  3. Use authenticated PID-matched health for readiness, chosen.
- Why this option: it reuses the existing health action and avoids requiring a full status response for readiness.
- Falsifiable check: health must match the state PID, unavailable endpoints must refuse duplicate startup, and an approved launcher request must complete once.
- Specification: docs/specs/dev-loop/dashboard.md, R-DASHBOARD-BUILD-REQUEST-01.

# Exact implementation changes

| File | Change |
|---|---|
| `devscripts/dev-loop.py` | Health readiness and phase diagnostics |
| `devscripts/dev_loop/control_retry.py` | Elapsed result seconds |
| `devscripts/dev_loop/gui.py` | Preserve terminal status and show elapsed duration |
| `devscripts/quality/test_control_retry.py` | Health PID and duration checks |
| `docs/specs/dev-loop/dashboard.md` | Readiness decision log |

## devscripts/dev-loop.py

At lines 10419–10464 and 10685–10736, the previous readiness calls included
`if request_daemon_status(current, timeout=DAEMON_READY_STATUS_TIMEOUT_SECONDS) is not None:`
and `ready = request_daemon_status(current, timeout=2.0)`.
The new calls are `if daemon_control_ready(current, timeout=DAEMON_READY_STATUS_TIMEOUT_SECONDS):`
and `if daemon_control_ready(current, timeout=2.0):`.
The new helper checks the authenticated health PID and records the failed phase.

## devscripts/dev_loop/control_retry.py

Lines 55–71 previously recorded `"status": status, "reason": str(reason)[:1000],`.
The result now also records `"elapsed_s": round(elapsed, 3) if elapsed is not None else None,`
using the UTC attempt timestamp for cross-process results.

## devscripts/dev_loop/gui.py

Lines 4622–4649 previously used `attempts[key].update(event)` and displayed
`({age:.1f}s since attempt)`. The new update is
`if status_rank.get(event.get("status"), 0) >= status_rank.get(previous.get("status"), 0):`
followed by `previous.update(event)`. The display uses
`duration = f"{elapsed:.1f}s" if elapsed is not None else "unknown"`.

## devscripts/quality/test_control_retry.py

Lines 78–103 add `test_daemon_result_records_elapsed_seconds` and
`test_health_requires_matching_pid`. There was no prior text for these tests.

## docs/specs/dev-loop/dashboard.md

Lines 1153–1162 add the decision beginning
`issue-80dfb9ab9c5c: Use the authenticated health action for readiness.`
There was no prior text for this decision.

# Validation

- Eight focused Python tests passed with `python -m unittest devscripts.quality.test_control_retry devscripts.quality.test_request_launcher_build`.
- The original request build-request-8ae0ba26814a was superseded with stale_no_update.
- The replacement build-request-7e13b03fc4d9 was approved through policy and succeeded in 100.294 seconds, exit 0. Its unused approved status was released through coordination after completion. The release records the artifact evidence.
- Artifact and result: .dev/launcher-builds/2026-12-24T19-44-37.146Z/MimitaLauncher.exe and result.json. SHA256 47677c04d96bd02430c9386cdd76be2120643f81525f927aa116329a13bf645c, 1,697,792 bytes.
- The watchdog handed off client 26312 from daemon 24232 to 24756. The first handoff was rejected because Python 3.14 lacked psutil. Installed psutil 7.2.2 in its user site using a binary wheel.
- The dashboard history formatter was executed against .dev/build-control-attempts.jsonl. It showed the UTC timestamp, attempt 1, 106.5s, completed status and artifact reason, and the earlier rejected attempt with its reason.
- The running GUI could not be visually verified because computer use detected user input. No claim of visual acceptance is made.

# Open items

- Historical process isolation remains unverified. Current authenticated probes succeed from the command environment and match the watchdog PID.
- The launcher branch left the approval in approved status after success. A follow-up was recorded in issue-0bff776475f1 for lifecycle updates. The approval was released to prevent replay.
