# RPG editor scroll ownership

Agent rpg_creator, 2026-12-22.

## Decision record

The reported wheel failure has a source-level cause: the input handler sets the UI wheel offset, then sends the same input to the map camera and clears the offset. Considered changing individual panels, which would leave the shared input path unchanged. Chose to return when the shared scroll region owns the wheel, following R-GUI-SCROLL-OWNERSHIP-01 in docs/specs/gui/guiv2.md. Verify ui.scroll.wheel changes the panel offset without map-editor.camera.zoom while hovering, and camera zoom still works outside UI. Revert the added return if live proof shows a regression.

## Exact change

src/game/game-input-module.cpp:187

Before: `if (UiInputOwnership::instance().pointerCaptured(window)) return;`

After: same line followed by `if (UiInputOwnership::instance().scrollRegionHovered(window)) return;`

Build note 4143a64a005a. Approved build request build-request-c03bc37c0e7d queued through root dev-loop. Runtime proof pending. Issue issue-b7a20b157571.
