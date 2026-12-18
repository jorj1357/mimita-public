# issue-5ed6d01cc2c8: P1 human regression: shared responsive GUI layout for native and Lua

## Human report (verbatim, immutable)

> Increasing UI scale makes buttons larger and pushes interface elements off-screen. Scaling appears anchored to the top-left corner rather than adapting the layout to the available screen.


## Wave 2 verification update — 2026-12-17T19:45:00-05:00

Agent: `human-usability-wave`. Shared `UiLayout::resolveBox` anchors/min-max/viewport clamp and `wrapText` primitives added; Lua widgets parse anchor_x/anchor_y/min_width/max_width/min_height/max_height/wrap; viewport-fit remains active. My Creations label/row overlaps fixed and screenshot-inspected on gen1381. Full container/flex migration of video editor, row/column auto-size, scroll overflow and resizable panels remain open.
