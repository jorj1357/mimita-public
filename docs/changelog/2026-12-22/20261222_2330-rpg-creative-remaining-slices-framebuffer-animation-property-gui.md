# RPG creative authoring continuation 6: framebuffer visual proof, animation markers/rig nodes, property tracks, script attachments, Luau HUD proof

- Task ID: rpg-creative-cont
- Session ID: session-edb28cf8b8ec
- Owner: rpg-creative-cont
- Issues: issue-848a5ba01470, issue-1198a47be544, issue-aba1be512746, issue-1dda9a0f7b11
- Status: continuation slices implemented and pinned-runtime-proven on gen1514 for framebuffer capture, animation markers/per-key/arbitrary rig nodes, generalized rig sockets, view/xray controls, property tracks, executable script attachments, and a Luau client HUD/effect spawn; remaining editor/render/RPG-loop/effect-visual slices stay open.

## Summary

- Replaced the legacy desktop BitBlt `agent.screenshot` with framebuffer-backed capture through `capturePendingScreenshotAtRender` (PNG/BMP plus sidecar, `backend=framebuffer`), removing `captureAgentWindowBmp` from `src/main-systems.cpp`; verified actual game/UI images from a pinned isolated run.
- Completed Animation Editor timeline markers (add/rename/retime/delete persisted in override JSON), per-key selection/move/easing/delete, and arbitrary named skeleton-node targets with overlay pose application to non-part rig nodes; verified on gen1514 with saved/reloaded override hash and markers/tracks.
- Generalized rig socket editing (`rig_editor_select/move/save/reset`) from five canonical parts to any named skeleton node; persisted entries apply on load and restore on reset.
- Added general property animation via the shared `MimitaCreative::PropertyTrack` owner: `PropertyTrack` map attachments created by `mapeditor prop_track`, keyed by `mapeditor prop_key`, evaluated at the fixed simulation tick and applied to block/entity/authored actor fields with bounded `map-editor.property.*` events.
- Added view presets (`mapeditor view front|back|left|right|top|bottom|iso` -> `map-editor.view.changed`), global overlay X-ray toggle (`mapeditor xray <0|1>` -> `overlay.xray.changed`), and repeated-click overlapping-object cycling (`pickAllAtCursor` -> `map-editor.pick.cycled`).
- Made Script map attachments executable in the shared Luau world runtime (`appendAttachmentScripts`, `map-editor.script.attachment.loaded` + existing `luau.script.loaded/reloaded/print`); proved capability-gated execution and success.
- Proven existing Luau client GUI (`gui.begin/panel/label/button`) and client cosmetic `effect.spawn` with a client-context Script attachment in an isolated playtest; framebuffer screenshot shows the authored HUD over the game.
- Pruned 49 stale `.dev/hotswap-rollback` DLL copies (~18 GB) after a `disk_low` build failure; recorded the friction evidence in `issue-1198a47be544`.

# Decision record

- **Problem and observed evidence:**
  - Prior runs (`20261222_222703`, `20261222_222427`) produced unusable screenshots because `agent.screenshot` copied the desktop foreground application (REAPER) via GDI `BitBlt`; the existing `screenshot_at_tick` framebuffer path worked but the legacy command remained a trap.
  - Animation Editor had transport/key add-delete/nudge/easing/auto-key, but no persisted timeline markers, no explicit per-key selection/move/easing target, and `animationPartNames()` only listed physical/render parts so arbitrary rig nodes were not keyable; rig sockets accepted only five canonical parts.
  - General property keyframes existed in the `MimitaCreative` kernel but were not attached to map editor objects or evaluated live on the map scene.
  - Map objects could carry generic `Script` children but they never executed; `gui.*`/`effect.spawn`/shop/profile APIs existed without a client GUI/HUD proof.
  - Build request `build-request-af1cfdd66728` failed in 0.574 s with `disk_low: 1014 MB free, need 2048 MB after auto-prune` while C: had 0 bytes free because `.dev/hotswap-rollback` held 51 old DLL copies (~16 GB).
- **Options considered:**
  - (a) Keeping GDI desktop capture and only documenting it was rejected because desktop/window-copy capture still produces unrelated images for a covered or hidden game window; the spec already requires framebuffer capture. Rewriting `agent.screenshot` to queue the existing framebuffer path is smaller than adding a second capture backend.
  - (b) Adding a separate marker/keyframe file or new property-animation store was rejected; `AnimationClipOverride` already owns the clip override JSON and `MimitaCreative::PropertyTrack` already owns typed keyframe evaluation/serialization. Reusing `MapAttachment` (`type=PropertyTrack`, `value` = canonical track JSON) persists through the existing map project pipeline without touching wide `map-config.h` (fanout ~84).
  - (c) Applying property animation only to a preview overlay was rejected because it would not drive rendered map objects; writing through the existing map-config object fields and `markChanged()` reuses the live scene owner. The base/animated value split remains an explicit open gap.
  - (d) Creating a second script loader for attachments was rejected; appending attachment docs to the existing `WorldProjectStore` working-script list reuses the Luau runtime, capability checks, reload, and event owners.
  - (e) Adding new bone/mesh creation in this pass was rejected as a separate model-rig ownership problem; extending existing socket selection/persistence to arbitrary named nodes is a bounded, testable slice.
  - (f) Deleting all rollback DLLs or touching unrelated caches was rejected; only the oldest 49 of 51 generated rollback copies were removed, keeping the newest two and all build artifacts.
- **Chosen option:** Framebuffer-only proof capture; override-persisted markers/keys with explicit selection and rig-node targets; generalized rig sockets; `PropertyTrack` attachments evaluated in `MapEditor::tick`; `Script` attachments appended to the existing Luau project script docs; view/xray/cycling commands wired to existing camera/overlay/pick owners; prune oldest rollback DLLs to unblock the approved build.
- **Why this option:** It reuses existing owners (`AnimationOverrideRegistry`, `WorldProjectStore`/Luau runtime, `MimitaCreative::PropertyTrack`, `EntityVisibility`, shared pick path, camera), avoids new wire/config schema and high-fanout headers, keeps simulation/collision authority unchanged, and yields bounded events plus framebuffer images that can be verified independently.
- **Falsifiable check:** On gen1514 pinned isolated runs: `agent.screenshot` event has `backend=framebuffer`, non-black pixels > 0, and the PNG visibly shows the game/map editor rather than the desktop; animation commands produce marker/key events and saved JSON/hash with markers and `plrOrigin` track; rig commands accept `plrOrigin` and save/reset; `prop_track`/`prop_key` produce persisted attachments and live interpolated `map-editor.property.applied` values; view/xray emit `map-editor.view.changed`/`overlay.xray.changed`; a Script attachment loads, prints `attach_probe_ok` when granted capabilities (denied when not); a client Script attachment produces gui API calls, `luau.effect.spawn`, and a screenshot visibly showing the HUD label/button. All observed; any failed check would falsify that slice.

## Changes

| Path | Change |
|---|---|
| `src/engine/screenshot-at-tick.h` | Declare `requestScreenshotToPath` for explicit PNG/BMP framebuffer targets. |
| `src/engine/engine-tick.cpp` | Explicit-path request validation, BMP writer, PNG/BMP dispatch, `image` sidecar field. |
| `src/main-systems.cpp` | Rewrote `agent.screenshot` to queue framebuffer capture; removed GDI `captureAgentWindowBmp`. |
| `src/entities/animation-overrides.h/.cpp` | Added persisted `AnimTimelineMarker` list to `AnimationClipOverride` parse/save. |
| `src/mapeditor/map-editor.h/.cpp` | Marker/key selection/move/interp APIs and UI, arbitrary node part list, overlay application to leftover skeleton nodes, view presets, `pickAllAtCursor`/cycling, property animation evaluation, Script attachment type/parent acceptance. |
| `src/entities/player-animation.cpp` | Apply authored overlay tracks to named non-part skeleton nodes in the shared pose skeleton. |
| `src/entities/player-loader.cpp` | Arbitrary named-node `rig_editor_select`, saved socket application for all entries, reset/save selected joint. |
| `src/entities/aim-commands.cpp` | Registered `anim_marker`, `anim_key_select`, `anim_key_move`, `anim_key_interp` commands. |
| `src/mapeditor/map-editor-commands.cpp` | Registered `mapeditor view`, `xray`, `prop_track`, `prop_key`. |
| `src/luau/luau-script-host.cpp` | Append map `Script` attachments as project script docs (`attach_<id>`) with capability header parsing and `map-editor.script.attachment.loaded`. |
| `docs/specs/dev-loop/visual-proof-screenshots.md` | Recorded framebuffer `agent.screenshot` contract and removal of GDI capture. |
| `docs/specs/animations/animation-editor.md` | Recorded markers, per-key selection/easing/move, arbitrary rig node targets, decision log. |
| `docs/specs/avatar/avatar-editor.md` | Recorded arbitrary named rig-joint socket editing/persistence and open gaps. |
| `docs/specs/entity-editor/entity-editor.md` | Recorded property animation, view presets/xray, click cycling, script attachments, rig joints and open gaps. |
| `docs/specs/visuals/visuals.md` | Recorded runtime xray command and framebuffer proof mechanism; remaining visual gaps. |
| `docs/handoffs/2026-12-22-rpg-creative-slices-continuation-6-handoff.md` | Detailed continuation handoff with IDs, evidence, and gaps. |
| `docs/changelog/2026-12-22/20261222_2330-rpg-creative-remaining-slices-framebuffer-animation-property-gui.md` | This changelog. |

## Evidence (separate claims)

### Build evidence (root dev-loop approved publishes only)

- Failed disk gate (not a compile failure): request `build-request-af1cfdd66728`, attempt `game-dll-20261222T224753259243Z-15e341`, terminal 0.574 s, `disk_low: 1014 MB free, need 2048 MB after auto-prune`. Pruned 49 oldest `.dev/hotswap-rollback` DLLs, kept `generation-1505-before-1506.dll` and `generation-1502-before-1503.dll`, freed ~18 GB; friction evidence appended to `issue-1198a47be544`.
- Gen1514: request `build-request-0c81ecbf0132`, attempt `game-dll-20261222T230812846642Z-e72a42`, published 95.331 s total (compile 68.396 s, link 4.911 s, object_scan 7.711 s, publish 0.412 s, validation 0.156 s; 26 compiled; no errors), DLL `build/game/generation-1514/game-g1514.dll` SHA-256 `7c1c628361a894f0facaf6bcd9e87643e80e7923b86dada836504d17857006a`. Postmortem read and appended to `issue-848a5ba01470`: slowest TUs map-editor.cpp 62.705 s, luau-script-host.cpp 52.744 s, player-animation.cpp 30.424 s, player-loader.cpp 28.541 s, main-systems.cpp 27.672 s; peak host CPU 100%, min free RAM 467 MB, max queue wait 53.719 s; suggestion keep work out of heavy TUs/split helpers.

### Runtime evidence (gen1514 pinned isolated runs; own runs stopped cleanly)

- **Run `20261222_231029`** (server PID 5500, client PID 16036; journal `logs/2026-12-22/20261222_231029/client-01/events.jsonl`; stopped cleanly):
  - Framebuffer capture: `agent.screenshot logs/2026-12-22/20261222_231029/client-01/fb_agent.png` emitted queued/captured events (`backend=framebuffer`, tick 325, non_black_pixels 369233, width 1024 height 768, png SHA-256 `e35e4293e3138f63d8f1a36979c65144d6384b00ee0df13062202e55626bc2e0`); `read` of PNG visibly showed the real MAP EDITOR `rpgcont_proof` UI. `anim_editor_proof.png` (tick 5734, non_black 618650, SHA `c1746b24c8db30f2237516a5d6fe3850f1ae96580af44429ed481eff2c62bccf`) visibly showed the real Animation Editor panel for target `local_player` avatar `abusivegirl3`.
  - Animation: `anim_new proof_clip 60 1` -> clip.created (content_hash `cc4875e1fa5eac1fe568acfb739f0eed0b4b5bc9dcef36fa32ec5eaa85094c95`); `anim_part plrOrigin` accepted arbitrary node; scrub 10/nudge rotation z 15 -> part.selected part plrOrigin tick 10 delta 15; key_select 10 exists true; key_interp smooth key_updated true; key_move 10->12; marker add windup@5, active@20, move active@25, rename windup->windup2, delete windup2, add hit@15; override.saved content_hash `191a7832290de4e213c16b4bd13ce3646513d3a8571dd5d56d7a8ed1fc38834c` matching file SHA-256 `191A7832290DE4E213C16B4BD13CE3646513D3A8571DD5D56D7A8ED1FC38834C`; reloaded found=true standalone=true. Saved JSON contained markers hit@15/active@25 and plrOrigin rotation key tick12 smooth. Test override/dir removed after proof.
  - Rig: `rig_editor_select plrOrigin` accepted; move emitted `rig.socket.edited` part plrOrigin offset `[0.05,0,0]`; save emitted `rig.socket.saved` key abusivegirl3 parts 6 section avatars; reset restored; `config/rig-sockets.json` restored LF SHA-256 `FBB4CC9187E8AA23A9E575C56E20C5F7079B47290D8E917DE4102FF16C5E4A61` and git clean.
  - View/xray: `map-editor.view.changed` preset front yaw -90 pitch 0, iso yaw -45 pitch 25; `overlay.xray.changed` true/false with map_depth_tested false/true.
  - Property animation: block `rpgcont_block` created; `PropertyTrack` attachments `child_a8701ace418d1792be42d188de38ebd5` (position vector3) and `child_35234725bd1a9cb0dcda95cabc3afe06` (opacity scalar); `prop_key` events; live `map-editor.property.applied` showed changing interpolated values (position x 11.1577 -> 11.1248 -> 11.091 -> 11.075; opacity 0.408 -> 0.4115 -> 0.415 -> 0.428); `mapeditor save` persisted both attachments/keyframes in `working/map.json`.
  - Script attachment: `child_77999325ae4536e8f37ab61511468ba2` loaded (`map-editor.script.attachment.loaded`, `luau.script.loaded` path `scripts/attach_child_77999325ae4536e8f37ab61511468ba2.luau`); without header `luau.api.call log.info denied=1`; with `-- @capabilities log.info` after fixture edit/reload/playtest: loaded/reloaded source hash `3a534f1b...`, started, `creative.capability.called log.info result=ok`, `luau.api.call calls=1 denied=0`, `luau.script.print message=attach_probe_ok`.
- **Run `20261222_231702`** (server PID 5096, client PID 27188; journal `logs/2026-12-22/20261222_231702/client-01/events.jsonl`; stopped cleanly):
  - Client Script attachment with `-- @context client` and capabilities `gui.begin, gui.panel, gui.label, gui.button, effect.spawn, log.info`: `luau.api.call` gui.begin calls 338 denied 0, gui.panel 375 denied 0, gui.label 382 denied 0, gui.button 382 denied 0; `luau.effect.spawn` label ui_proof_fx lifetime 2.0 position [0,0,2]; `luau.script.print` message ui_proof_ready context client.
  - `ui_effect_proof.png` (tick 1116, non_black_pixels 378099, SHA-256 `baf0d47fdeacb4c648d59ecb6d239db7def61a55ecf062541c76e7d231328e59`) visibly shows the Luau-authored HUD panel (`Level 1   Gold 100   HP 100`) and `Buy Potion` button over the game world. Effect visual not captured (2 s lifetime elapsed before the screenshot); only the spawn event is proven.
- Fixtures outside the repo (`WorldProjects/rpgcont_proof`, `WorldProjects/rpgcont_ui_proof`) were removed after proof; own runs stopped; unrelated processes untouched.

### Remaining limitations / not claimed

- Human visual acceptance is not claimed for any slice; framebuffer images are verified programmatically and by inspecting the saved PNGs.
- Animation Editor: vertex-deformation tracks, custom rig joint creation/skinning, per-phase attack UI/hitbox visual proof, and visible arbitrary-node pose screenshots remain open. `anim.override.applied` was not re-proven for the new local preview clip in this run (preview.started/scrubbed/key events were).
- Viewport/render: per-object fade for blocks/gizmo overlays, orthographic projection, label occlusion visual, material-opacity visual proof, click-cycling runtime proof, and live-transform collision agreement remain open.
- Property animation: saving during playback can bake evaluated values into authored fields (no base/animated overlay split); chunk/GLB/material property coverage, keyframe/curve UI, and runtime timing check remain open.
- Script attachments: terminal `child_add` single-token value limitation means newline capability headers require editor UI/JSON value; object-bound callback surface and copy/paste of child trees/folders remain open.
- RPG GUI/HUD/shop/inventory: complete encounter → gold → shop purchase (insufficient funds, duplicate request) → inventory grant → HUD update → profile save/reopen → two-client isolation loop is unproven; project-authored persistent GUI objects in Explorer remain open.
- Cosmetic effects: visible rendered effect and world-contact-triggered reusable authoring remain unproven beyond the successful client `effect.spawn` event.
- Full Creative Authoring plan is not complete; only the items proven above are claimed.
