# Dashboard agent container

- Session ID: agent-container-policy
- Owner: agent-container-policy
- Focus: R-AGENT-WINDOW-01, R-DASHBOARD-HOST-01
- Status: Source updated, Windows visual proof pending
- Context: ctx-ba018026333c, issue-f0b932e4c206

## Decision record

- Problem and evidence: The previous source automatically presented AI clients on a separate display or minimized them on one display. The user wants them contained by the dashboard taskbar window.
- Options considered
  1. Keep separate windows - rejected because they can appear on the desktop.
  2. Keep clients hidden until hosted and show server output in the dashboard - chosen.
- Why this option: The existing native child host can present the selected verified AI client inside the dashboard. Server journals provide a console view without opening a console.
- Falsifiable check: Launch an AI run with a human game on the primary monitor. No AI window appears on the desktop. Clicking the dashboard taskbar button exposes client selection and server output. The dashboard flashes on a new verified AI server without taking focus.
- Rollback: Revert this session's changes after checking shared edits.

## Specification and review

`docs/specs/dev-loop/dashboard.md` records the updated decision. The review followed `docs/skills/spec-behavior-review-v1.md` and found the earlier automatic separate presentation disagreed with the user's clarification.

## Validation

Ten focused Python tests passed, Python syntax and diff checks passed, and the bounded server output reader read 66 lines from a live journal. Native window hosting, taskbar flashing and foreground preservation still need Windows visual proof. The previous native mode-0 change still requires a successful build. Reload the dashboard and dev-loop sources before testing, preserving existing game sessions.
