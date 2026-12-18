# Main menu avatar inspection

## Task

- Session: codex-avatar-menu
- Date: 2026-12-17
- Issue: issue-b901e7815787
- Status: Source implemented, runtime verification pending

## Changes

R-GUI-AVATAR-PREVIEW-01 adds horizontal drag rotation, zoom in, zoom out
and reset controls. The menu layout owns the button presentation. The preview
uses the viewport dimensions for the player projection and restores the scene
dimensions after drawing. The main menu turntable keeps the camera fixed for
vertical-axis rotation. The avatar editor retains its existing camera behavior.

## Decision record

- Problem: The player renderer used the scene aspect for a narrow preview
  viewport, which can distort proportions. The preview had no direct drag or
  zoom controls.
- Options considered: Scaling the mesh was rejected because the distortion
  occurs in projection and varies with viewport size. Changing the global scene
  projection was rejected because it would affect other rendering.
- Chosen option: Match projection dimensions to the preview during its draw
  pass and use the existing GUI layout and pointer ownership.
- Falsifiable check: Resizing the window preserves avatar proportions, a drag
  changes yaw, zoom stays within configured bounds, and reset restores defaults.
- Specification decision: docs/specs/gui/guiv2.md, R-GUI-AVATAR-PREVIEW-01.

## Verification

Source review, JSON parsing, scenario explanation and git diff --check passed.
The repeatable scenario is devscripts/scenarios/menu_avatar_preview_v1.json
and assumes a 1024x768 window for the drag. The shared build request
build-request-60b17b813f26 remains proposed while game-dll-20261217T192643253677Z-be3439
is compiling. The source changed after the request, so refresh the request
for the final source snapshot when the build slot is available.
Compilation and live visual behavior remain unverified. Required journal events
are gui.avatar_preview.viewport, gui.avatar_preview.drag and
gui.avatar_preview.view.
