# Map editor wheel routing diagnostics

- Session: work-00c32d7fb58d
- Owner: codex-map-editor-diagnostics
- Status: partial
- Issue: issue-b7a20b157571
- Collision issue: issue-e922aa742fc6
- Inherited spawn controls: issue-2c04d341647e

# Requested behavior

Identify inherited spawn markers, explain how to prevent their use, provide
wheel evidence and locate invisible collision in the map editor.

# Decision record

## Change: Log editor wheel routing

- Problem and evidence: Run 20261223_033855 client-02 loaded rpg2012. Wheel
  input reached the editor camera without a scroll-offset event.
- Options considered
  1. Change scroll ownership blindly. Rejected because the journal did not
     establish that the pointer was over the explorer.
  2. Log routing at the input owner. Chosen.
- Why this option: It records the pointer owner and route for each wheel input.
- Falsifiable check: Hovering a scrollable list produces ui.scroll.route with
  route=ui_scroll followed by ui.scroll.wheel with a changed offset when there
  is room to scroll. No camera zoom occurs over the list.
- Rollback: Remove the added route event block and restore the prior inline
  scroll-hover query while preserving other agents' changes.

# Specification alignment

R-GUI-SCROLL-OWNERSHIP-01 in docs/specs/gui/guiv2.md defines shared scroll
ownership. The decision log now describes the routing evidence.

# Implementation

src/game/game-input-module.cpp records ui.scroll.route for non-Ctrl wheel
input in the editor. docs/specs/gui/guiv2.md documents the event.

# Evidence

- Build request build-request-3f70e87b001f published game generation 1531.
- Report .dev/build-timings/game-dll-20261223T172610287659Z-96029b.json
  records 2 compiled, 790 skipped, no invalidations and 53.536 seconds
  against a 45-second budget.
- Run 20261223_033855 client-02 has 37 route events and 37 camera zooms.
  The cursor was recorded at (0,124), with no owner and focus previously false.
  These events do not prove explorer hover.
- Isolated runs 20261223_172815 and 20261223_172844 were stopped. The dev-loop
  rejected client commands as not alive despite the online manifests.
  Scroll behavior and visual acceptance remain unverified.
- The rpg2012 working map uses arena1.glb, containing spawn_blue and
  spawn_orange empty nodes. The project has an enabled spawn_player entity.
  RPG selection prefers valid authored spawnpoints. Other modes can use GLB
  points. No user map or shared asset was changed.
- The invisible collision source is unconfirmed. The working map has a deleted
  base-floor override and 11 authored blocks. Issue e922aa742fc6 tracks contact
  identification and source resolution.
