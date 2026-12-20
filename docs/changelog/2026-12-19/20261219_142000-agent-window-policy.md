# Agent window policy

- Session ID: session-8d26f905119b
- Owner: ai-launch-focus
- Focus: R-AGENT-WINDOW-01
- Status: Source updated, native build and runtime proof pending
- Context: ctx-dcaf141920c9, issue-f0b932e4c206

## Decision record

- Problem and evidence: Saved video settings can apply fullscreen during an agent launch. Suppressed focus alone does not prevent an early visible window or background cursor capture.
- Options considered
  1. Change the saved video profile - rejected because it changes the human's settings.
  2. Use a process-local policy and dev-loop placement - chosen.
- Why this option: The resident renderer enforces windowed mode and the launcher controls when and where a window is shown.
- Falsifiable check: With a saved fullscreen profile, an agent run reports applied mode 0 and preserves the user's foreground HWND. A secondary display receives the visible window without activation; one display shows a minimized taskbar button and flashes it.
- Rollback: Revert this session's changes after checking shared edits.

## Specification

`docs/specs/dev-loop/dashboard.md` defines R-AGENT-WINDOW-01. The behavior review used `docs/skills/spec-behavior-review-v1.md`. It found an existing no-focus rule and a missing fullscreen override.

## Changes

The dev-loop routes agent launches into isolated runs to preserve the primary session and applies the policy after launch-mode environment overrides. The renderer forces mode 0, the video settings avoid saving agent preferences, and the host prevents background focus and cursor capture. Window presentation uses non-activating placement or minimized taskbar presentation.

## Validation

Four focused Python tests, Python syntax checks and diff whitespace checks passed. These checks do not establish native behavior.

Build request `build-request-c90db5b5a55a` remains proposed because another agent's build request is queued. No new native artifact or live proof is available. Verify the video policy event, foreground HWND and presentation on the next approved build. Explicit Watch or user interaction remains available.
