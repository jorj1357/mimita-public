# Contain agent windows in dev loop

# Task

- Session ID: session-5cfe0ca32ccc
- Owner: process-container
- Date: 2026-12-19, Eastern time
- Branch: codex/creative-studio
- Base and final commit: 85e1976acd007242b6e249a7585b5019dbb6f24d
- Status: BLOCKED on native build and live verification
- Issue: issue-f0b932e4c206

# Pre-existing changes

The shared checkout already contained numerous modified and untracked files, including configuration, editor, rendering, networking, and documentation work. These were preserved. Only the files described below belong to this implementation.

# Requested behavior

Use the existing dev-loop dashboard as the management surface. Show who launched each verified process and why. Keep agent windows off the primary display by default, allow display selection, and avoid taking foreground focus.

# Decision record

## Dashboard and window placement

- Problem and observed evidence: run 20261219_153209 on generation 1392 reported input.window-focus focused_after=true in initializeWholeGameEntry. The placement attempt found no unique window. See issue-f0b932e4c206.
- A separate container executable was rejected because existing dashboard controls already own process discovery.
- Embedding game rendering in Tk was rejected because it would introduce a second window and graphics ownership boundary.
- Chosen option: keep the dashboard as the taskbar surface and present agent windows as non-activating tool windows on a selected display.
- Why this option: it reuses the existing launcher, run manifests and dashboard.
- Falsifiable check: a new agent run records dev-loop.agent-window.placement and input.window-focus with focus_suppressed=true and focused_after=false. No agent client gains foreground focus.
- Rollback: reverse only the changes listed below, preserving other shared edits.

# Specification alignment

R-DASHBOARD-CONTAINER-01 in docs/specs/dev-loop/dashboard.md records the decision and evidence contract. Physical display selection is implemented in source. Virtual desktop placement and updater integration remain outside this change.

# Exact implementation changes

- devscripts/dev_loop/agent_windows.py adds display enumeration, persisted selection and no-activate window placement.
- devscripts/dev_loop/gui.py adds the display selector, owner and placement details, and Watch control.
- devscripts/dev_loop/parallel_test_runs.py records agent purpose and placement, matches process identities and preserves second-client visibility policy.
- devscripts/dev-loop.py routes managed agent clients through the same placement path and records launch ownership.
- src/engine/whole-game-entry.cpp previously called hostFocusWindow whenever unfocused. It now honors the existing focus-suppression and headless environment settings.
- devscripts/quality/test_agent_windows.py checks display selection and identity matching.
- docs/specs/dev-loop/dashboard.md records the target and proof requirements.

| File | Change |
|---|---|
| `devscripts/dev_loop/agent_windows.py` | Display selection and non-activating placement |
| `devscripts/dev_loop/gui.py` | Process ownership and display controls |
| `devscripts/dev_loop/parallel_test_runs.py` | Run attribution and placement |
| `devscripts/dev-loop.py` | Managed launch policy and watch control |
| `src/engine/whole-game-entry.cpp` | Respect focus suppression |
| `devscripts/quality/test_agent_windows.py` | Focused policy tests |

# Validation

- Python compilation passed for the changed dev-loop modules.
- Two focused unit tests passed. Scoped git diff --check passed.
- Live baseline 20261219_153209 used generation 1392 and was stopped through the test-run control. Its client journal recorded the unwanted focus. The placement event reported no unique GLFW window.
- Build request a58c5b03c354 was approved but never consumed. The daemon disappeared after health failures. The request was released as superseded. No new generation or postmortem exists.
- Native compilation, actual display placement, foreground behavior and dashboard visual acceptance remain unverified. Restore a healthy daemon, request an approved build and repeat the live run before closing the issue.

# Focused review

docs/skills/spec-behavior-review-v1.md was applied. Source review found a focus-policy bypass and missing process attribution. Runtime proof and human review remain open.
