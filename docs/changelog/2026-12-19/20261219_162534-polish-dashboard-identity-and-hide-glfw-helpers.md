# Polish dashboard identity and hide GLFW helpers

- Session ID: session-24489a46ce8e
- Owner: dashboard-icons
- Focus: R-DASHBOARD-ICON-01
- Status: Source and focused tests verified, Windows visual verification pending
- Date: 2026-12-19
- Branch: codex/creative-studio
- Commit: 85e1976acd007242b6e249a7585b5019dbb6f24

# Decision record

- Problem and observed evidence: The supplied taskbar screenshot shows two GLFW message windows. The visibility handler accepted titled windows, including GLFW's helper. Issue issue-f0b932e4c206.
- Options considered
  1. Hide every process window - rejected because legitimate game windows must remain visible on request.
  2. Filter game windows and register a dedicated icon - chosen.
- Why this option: The existing presentation owner can exclude helper windows without changing GLFW or input methods. A multi-size icon gives the dashboard its own identity.
- Falsifiable check: A fresh Windows dashboard shows the M icon and showing a client never exposes GLFW message window in the taskbar.
- Rollback: Revert only the changes for R-DASHBOARD-ICON-01 after checking shared edits.

# Specification

Decision and acceptance are recorded in docs/specs/dev-loop/dashboard.md under R-DASHBOARD-ICON-01.

# Changed files

| File | Change |
|---|---|
| `devscripts/dev-loop.py` | Filter helper windows during visibility and main-window selection. |
| `devscripts/dev_loop/agent_windows.py` | Share the game-window predicate. |
| `devscripts/dev_loop/gui.py` | Set dashboard icon and dark palette, show without activation. |
| `devscripts/create-dev-loop-icon.py` | Generate the icon assets. |
| `devscripts/dev_loop/assets/dev-loop.ico` | Windows multi-size icon. |
| `devscripts/dev_loop/assets/dev-loop.png` | PNG icon fallback. |
| `devscripts/quality/test_agent_windows.py` | Check helper exclusion. |
| `docs/specs/dev-loop/dashboard.md` | Record behavior and decision. |

# Validation

Python compilation and three focused window tests passed. ICO sizes verified from 16 to 256 pixels. Git diff check passed. No game was running during discovery. The Windows taskbar appearance and runtime visibility require a controlled dashboard and daemon reload followed by a game launch. Existing unrelated edits were preserved.

