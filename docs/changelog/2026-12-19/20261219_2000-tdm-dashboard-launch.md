# Keep isolated TDM clients inside the dashboard

## Date

2026-12-19

## Agent

tdm-container-launch-fix

## Session

tdm-container-launch-fix

## Summary

Fixed the unnamed scenario launch bypass under R-AGENT-WINDOW-01. Run
`20261219_194217` recorded a visible TDM client without an agent name or
placement result. The isolated launcher now creates test clients hidden,
records dashboard placement intent and retains unknown ownership when needed.
The dashboard hosts verified clients and starts minimized on automatic launch.
New managed processes request taskbar attention without activation.

## Decision record

Problem. Unnamed scenario callers bypassed the presentation policy and opened
standalone clients. The runtime manifest is the evidence.

Options considered. Inferring the caller from a process name risks incorrect
ownership. Moving windows after showing them permits a focus interruption.
Applying the isolated-run policy at launch avoids both problems.

Chosen approach. Apply the dashboard policy to all isolated runs, preserving
process identity checks and explicit human launches. See the decision in
`docs/specs/dev-loop/dashboard.md` under R-AGENT-WINDOW-01 and
`issue-f0b932e4c206`.

Falsifiable check. A new unnamed visible scenario must record
`dashboard_pending`, create a hidden client and never activate it before
explicit dashboard selection.

## Verification

- `python -m unittest devscripts.quality.test_agent_windows devscripts.quality.test_dashboard_themes` passed 12 tests.
- Python compilation and targeted `git diff --check` passed.
- An existing dashboard session (PID 12216) predates these changes. Its
  window could not be enumerated from this environment, so a safe live reload
  and foreground/hosting proof remain unverified. No game sessions were stopped.
- Restart the dashboard GUI before checking a fresh scenario. Verify its
  session start and placement journal, foreground HWND and hosted client.
