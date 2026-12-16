# issue-ccb0a33b038f: Main menu legacy buttons are double-scaled at 1024x768; design hit rect misses rendered button

## Human report (verbatim, immutable)

> Editor click at Main Menu CREATE design coordinates (955,570) did not hit CREATE in isolated 1024x768 runtime run 20261216_080340; click at design (509,406) hit it.


## Agent suggestion

### 2026-12-16T19:14:35.358Z — opencode-creative-platform-agent1

Main Menu double-scaling fix implemented in src/gui/menus/main-menu.cpp: uiButton now receives layout design coordinates directly (removed extra fbW/1920 and fbH/1080 pre-scale) because GuiCoordinateSystem::designToScreen already applies screen scaling. Included in generations 1346-1351 and exercised by visible video_editor_slice_v1 run 20261216_190534 gen1351 PASS 320 steps/67 assertions (Main Menu -> CREATE -> VIDEO -> CREATE PROJECT -> editor launch). The scenario still clicks the original design coordinate (955,570) and legacy fallback (509,406); no visual/manual acceptance claim beyond passing visible flow. Offline scenario/test checks pass.
