# RPG creative authoring slices: scrollable popups, UI wheel ownership, visibility fade policy

- Task ID: rpg-creative-cont
- Session ID: session-1447df4216e9
- Owner: rpg-creative-cont
- Issues: issue-848a5ba01470, issue-b7a20b157571, issue-d73c3dfb4d78, issue-5810e023e925
- Status: Slice 1 popup/scroll and wheel ownership runtime-proven; Slice 6 fade policy partially runtime-proven; remaining slices open.
- Skill review: `docs/skills/spec-behavior-review-v1.md` — Findings: (1) context menu and Add Object buttons passed screen rectangles to design-space `uiButton`, misaligning controls at non-1080p framebuffers; (2) Add Object list had no scroll region so lower entries were clipped; (3) popup hover/render geometry could leave the screen and outside clicks did not dismiss the popup; (4) wheel over registered non-scroll UI still reached `MapEditor::handleScroll`; (5) a valid entity-visibility config reload reset a manually enabled master to `master_default=false`. All five were fixed in this session. Unresolved warnings: per-object selection fade, per-category `depth_occlusion`, material-alpha independence visual proof, and non-1024x768 visual review remain open.

## Summary

- Context menu and Add Object popup share one clamped screen-rect helper for hover, render, and outside-click hit testing.
- Add Object submenu renders its entries inside a shared screen-space scroll region (`UiInputOwnership`), resets scroll on open/search change, and converts button rectangles from screen to design coordinates.
- Open popups consume the press; a left click outside emits `map-editor.context_menu.dismissed` with `cause=outside_click` and no world action; Escape/key paths clear all popup state.
- `handleGameInputScroll` suppresses editor wheel camera when the pointer is over any registered topmost UI owner, not only a scroll region; outside UI the editor wheel still zooms.
- `EntityVisibility` applies the `selected` fade group to local controlled actor/weapon overlays and `other` for remote/NPC/map overlays; emits bounded `entity_visibility.fade.sample` events (at most one per category/group per 2 s).
- `master_default` now applies only on first config load; a live `entity_visibility on` master survives valid and invalid fade-policy reloads.
- Map transform gizmo pick/hover/render/drag math, map cursor diagnostics, and animation part gizmo picking resolve through one `EntityVisibility::gizmoWorldLength` helper.

# Decision record

- Problem and evidence: Run `20261222_191234` on generation 1495 showed popup list scrolling and outside-click dismissal now work, but source review and run `20261222_191847` showed wheel over a registered UI panel at (300,100) still reached `MapEditor::handleScroll`, and a valid fade-policy reload cleared `gMaster` so live fade updates were hidden. Add Object buttons previously passed raw screen pixels into design-space `uiButton`.
- Options considered: (a) Keep a second popup coordinate/layout path in render and input — rejected because hit testing would drift from drawing. (b) Suppress camera wheel only for scroll regions — rejected because R-GUI-SCROLL-OWNERSHIP-01 says scrolling over UI must not move the camera. (c) Reset the entity-visibility master on every config reload — rejected because `master_default` is a startup default and live policy edits should not disable the user's active overlays.
- Chosen option: One clamped screen-rect helper per popup shared by input/render; existing shared UI scroll region for the Add Object list; screen-to-design conversion for `uiButton`; gate editor wheel on the topmost UI owner; apply `master_default` only on first load; add rate-limited fade samples.
- Why this option: It reuses existing shared owners (`UiInputOwnership`, `EntityVisibility`, `GuiCoordinateSystem`), keeps changes local to map-editor/UI/visibility code, and preserves unrelated agent edits including `rpg_creator`'s early scroll return in `src/game/game-input-module.cpp`.
- Falsifiable check: On a pinned run, wheel inside Add Object list emits `ui.scroll.wheel` for its area and a scrolled lower entry still fires `map-editor.add_object.result` with matching `scroll_y`; outside click emits `map-editor.context_menu.dismissed` with `cause=outside_click`; wheel over UI emits no `map-editor.camera.zoom` while wheel over viewport does; valid config edit updates fade samples with a different `selected` vs `other` policy while the enabled master stays on; malformed config emits `entity_visibility.config.rejected` and keeps the prior sample policy.
- Decision log: Updated `docs/specs/gui/guiv2.md` (`R-GUI-SCROLL-OWNERSHIP-01`) and `docs/specs/visuals/visuals.md` (`R-OVERLAY-VISIBILITY-01`) with 2026-12-22 decision entries.

## Changes

| Path | Change |
|---|---|
| `src/mapeditor/map-editor.cpp` | Clamped popup geometry helper; Add Object scroll region and design-space button rects; popup outside-click dismissal and cleanup; shared gizmo length in gizmo pick/drag/cursor diagnostics and animation gizmo pick; animation extra-parts list was already retained. |
| `src/mapeditor/map-editor.h` | Added `mAddObjectScroll` scroll state. |
| `src/game/game-input-module.cpp` | Preserved existing scroll hover early return; suppress editor camera wheel over any topmost registered UI owner. |
| `src/debug/debug-visuals-scene.cpp` | Applied `selected` fade group to local controlled actor capsule and weapon hitboxes; remote/NPC/map remain `other`. |
| `src/debug/entity-visibility.cpp` | Added bounded `entity_visibility.fade.sample`; `master_default` applies only on initial config load so manual master survives reloads. |
| `docs/specs/gui/guiv2.md` | Popup fit/dismiss and UI-owner wheel suppression decision record. |
| `docs/specs/visuals/visuals.md` | Selected/other fade group scope, shared gizmo helper, fade sample event, and master-reload fix decision record. |

## Evidence (separate claims)

### Source evidence

- `src/mapeditor/map-editor.cpp`: `contextMenuScreenRect`, `addObjectMenuScreenRect`, `screenPointInRect`; Add Object wrapped in `uiBeginScreenScrollArea`/`uiEndScreenScrollArea`; outside-click path in `MapEditor::updateInput`; `mapGizmoLength` used by handle pick, drag delta, cursor diagnostics, and animation gizmo pick.
- `src/game/game-input-module.cpp`: `handleGameInputScroll` now reads `UiInputOwnership::pointerOwner` and returns before `MapEditor::handleScroll` while hovering registered UI.
- `src/debug/entity-visibility.cpp`: `applyFade` logs rate-limited samples; `loadConfig` sets `gMaster` only when `!gLoaded`.

### Build evidence

- Generation 1495: request `build-request-6be04e28ac26`, attempt `game-dll-20261222T191002600148Z-f14ce3`, published, 84.491 s (compile 51.712 s, link 9.011 s), 20 compiled / 772 skipped, no errors, DLL `build/game/generation-1495/game-g1495.dll` SHA-256 `7172db4146068c5d380d88b4bf775f4d82131905f8b68f73ef3b6b1deaa51ad2`. Postmortem: host pressure peak CPU 100%, min free RAM 4.6 MB, slowest TU `src/mapeditor/map-editor.cpp` 49.0 s; suggestion to move concurrent work off the critical path.
- Generation 1496: request `build-request-e635120f5445`, attempt `game-dll-20261222T191628020737Z-ed1176`, published, 20.035 s (compile 7.633 s, link 3.118 s), 3 compiled / 789 skipped, no errors, DLL `build/game/generation-1496/game-g1496.dll` SHA-256 `fff5c05733c507c08cb0a23f53487c3e6885e8c9f571cc017402d5c0616b2556`. Postmortem: no dominant phase; peak CPU 79.49%, min free RAM 3716.7 MB.
- Generation 1497: request `build-request-b904fe2f804c`, attempt `game-dll-20261222T192051834238Z-7c4212`, published, 20.166 s (compile 7.441 s, link 3.160 s), 2 compiled / 790 skipped, no errors, DLL `build/game/generation-1497/game-g1497.dll` SHA-256 `6A883F3DC73C872AB21A9928A9D437CC270C22EF38E03BE1D8F6B61830D4416A`. Postmortem: no dominant phase; mean CPU 51.67%, peak CPU 79.49%, min free RAM 3716.7 MB.

### Runtime evidence (pinned isolated runs, all stopped cleanly)

- Run `20261222_191234` (generation 1495, profile `rpg-grasslands`, mode 82), journal `logs/2026-12-22/20261222_191234/client-01/events.jsonl`:
  - Outliner wheel `ui.scroll.wheel` area `[648,180,372,188]` before 0 → after 128 max 128.
  - Context menu opened on `node:0`; Add Object opened by `cause=click` and `cause=hover hover_ticks=15`.
  - Add Object list wheel `ui.scroll.wheel` area `[504,312,292,342]` before 0 → after 134 max 134.
  - Clicking the scrolled Script entry emitted `map-editor.add_object.result` with `scroll_y=134` (hit testing followed scroll; creation returned existing `parent_not_found` for glb parent).
  - Outside click emitted `map-editor.context_menu.dismissed` `cause=outside_click`, cursor `[200,500]`.
  - Environment panel wheel `ui.scroll.wheel` area `[16,204,480,544]` after 80 max 515.
  - No `map-editor.camera.zoom` occurred in the run.
- Run `20261222_191847` (generation 1496), journal `logs/2026-12-22/20261222_191847/client-01/events.jsonl`:
  - Wheel at (300,100) over map panel produced no `map-editor.camera.zoom`; wheel at (200,450) over viewport produced `map-editor.camera.zoom` `wheel_delta=-1` (positive control).
  - `entity_visibility on`; live valid config edit emitted `entity_visibility.config.applied` and samples: `actor_capsules` selected alpha 0.9 (selected far_alpha 1), `map_objects` other alpha 0.2 curve `smoothstep` far_m 50.
  - Malformed JSON emitted `entity_visibility.config.rejected`; subsequent samples retained previous policy (`map_objects` alpha 0.2, smoothstep, far_m 50).
  - Defect found: valid reload reset live master to false; fixed in generation 1497.
  - Config restored to exact original SHA-256 `8C60AEAA036BD8DECF19A7431DE80E3545BF6F1688FBCDD81229A7ED4CD3F562`.
- Run `20261222_192208` (generation 1497), journal `logs/2026-12-22/20261222_192208/client-01/events.jsonl`:
  - `entity_visibility on`; live valid config edit emitted `entity_visibility.config.applied` at t=22.084 and fade samples at t=22.124 **without re-enabling master**: `actor_capsules` selected alpha 0.9, `weapon_hitboxes` selected alpha 0.3467, `map_objects` other alpha 0.2 smoothstep far_m 50.
  - Config restored to exact original hash.

### Human review still required

- Visual check of popup/scrollbar alignment, text overlap, and non-1024x768 viewports.
- Visual proof of depth/X-ray ordering, visibility overlay alpha vs material opacity independence, and all later slices (reload continuity, live transforms, hierarchy/scripts, actors/rigs, animation editor slices 9–12, RPG GUI/shop loop, reusable items/contact effects).
