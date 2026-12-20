# Dashboard themes and client hosting

- Session ID: session-f362a89b6d17
- Owner: dashboard-themes-host
- Focus: R-DASHBOARD-THEMES-01, R-DASHBOARD-HOST-01
- Status: Source and Windows stand-in checks passed, live game verification pending
- Context: ctx-6ff16fd19df2, issue-f0b932e4c206

# Decision record

- Problem and evidence: The dashboard used a single palette and small text.
  Visible AI clients were placed on another display. The user requested
  selectable presets and interactive clients within the dashboard.
- Options considered
  1. Keep separate tool windows - rejected because separate windows do not provide the
     requested interactive view within the dashboard.
  2. Use the existing dashboard with a native child window - chosen.
- Why this option: It keeps the game process and its OpenGL context intact
  while exposing one selected verified AI client in the dashboard.
- Falsifiable check: A visible AI client renders and accepts deliberate input
  inside the dashboard without creating its own taskbar entry. Human launches
  remain separate and closing the dashboard leaves the client alive and hidden.
- Rollback: Revert only this session's changes after checking shared edits.

# Specification

The decision and acceptance contract are in
`docs/specs/dev-loop/dashboard.md`.

# Changed files

| File | Change |
|---|---|
| `config/dev-loop/dashboard-themes.json` | Black/red and dark-blue presets. |
| `devscripts/dev_loop/gui.py` | Theme menu, font scale, client view and lifecycle. |
| `devscripts/dev_loop/dashboard_host.py` | Windows child hosting and identity checks. |
| `devscripts/dev-loop.py` | Leave visible AI clients pending dashboard hosting. |
| `devscripts/dev_loop/parallel_test_runs.py` | Mark test clients pending and preserve identity evidence. |
| `devscripts/quality/test_dashboard_themes.py` | Preset, scale and ownership checks. |
| `docs/specs/dev-loop/dashboard.md` | Record requirements and decisions. |

# Validation

Seven focused tests passed. Python compilation and diff whitespace checks
passed. Hidden Tk startup completed without callback errors. A hidden
cross-process Win32 stand-in passed HWND attachment and detachment using
`.dev/dashboard-host-smoke.py`. This does not prove MiMITA OpenGL rendering,
input, focus, resize or taskbar appearance. Those need a live client check
after the dev-loop daemon and dashboard reload their sources.

