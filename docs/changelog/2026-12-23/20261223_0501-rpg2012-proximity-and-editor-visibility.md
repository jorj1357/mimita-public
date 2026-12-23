# RPG proximity spawning and editor visibility

Task rpg-live-visibility, issue-848a5ba01470. Rules R-OVERLAY-VISIBILITY-01 and R-LUAU-EDIT-01.

- Added server Luau spawn_zone binding to the existing monster-zone reward owner. Installed monsterspawner in the rpg2012 working project and disabled automatic spawning for its reward zone.
- Disabled camera proximity fade and camera occlusion for world meshes while editing. Gameplay camera behavior is unchanged.
- Set block_wire_alpha and block_alpha from 0.5 and 0.55 to 1.0. Changed editor block and GLB overlay fade distance from center to nearest oriented bounds.
- Gen1525 compiled and published. Isolated run 20261223_045612 loaded monsterspawner and emitted player trigger touch, one luau.actor.spawn and server.npc.admitted. The reward payout was not exercised in this run.
- Run 20261223_050130 showed the nearby-surface/center-distance mismatch. Gen1526 corrected the fade sample, but framebuffer inspection still showed no lines.
- Gen1527 run 20261223_050537 showed editor outlines after bypassing the legacy debug gate and flushing editor submissions. A controlled opaque front/rear pair exposed missing scene depth after PostFX unbind. Gen1528 moved the editor 3D pass before unbind and deferred labels until after postprocessing.
- Gen1529 added bounded camera-directed depth bias for editor lines. Controlled run 20261223_051139 showed the front outline with X-ray off and the rear outline only with X-ray on. Framebuffer files front_depth_tested.png and front_depth_xray.png are retained in the run's client-01 directory.
- Saved rpg2012 version 420aa4b20348e8ab8a1d1b3231b01d262a767f984713e3e9911601a8360d7139. Reopened and tested in run 20261223_051451 on gen1529. The player touch produced exactly one aggressive Camp Goblin and one server NPC admission. The 10-gold payout was not exercised.
- Temporary project rpg_visibility_probe_20261223_0506 remains in the local project list. The cleanup command was blocked by the execution policy. All owned test processes were stopped.

- Final gen1530 published successfully after adding source rule headers. Run 20261223_051809 confirmed the saved script loaded and spawned exactly one aggressive goblin on player proximity. Test stopped cleanly. Final gen1530 visual run 20261223_051921 confirmed the front edge is visible with X-ray off and the rear edge appears only with X-ray on. The rear crop contained 0 cyan pixels with depth testing and 778 with X-ray.
- Build attempt game-dll-20261223T051603218618Z-50c5fb took 109.754 s. Postmortem .dev/build-timings/game-dll-20261223T051603218618Z-50c5fb.json reports 89.138 s changed-source preflight, 1.349 s compile phase, 3.815 s link, 5 compiled and 787 skipped. No header fanout. Resource sampling found 295.4 MiB available at 05:17:31 UTC.
 
## Changed paths

| Path | Change |
|---|---|
| `src/luau/luau-script-host.cpp` | Optional validated spawn_zone association for existing reward handling |
| `src/render/render-world-mesh.cpp` | Editor-only camera fade and occlusion bypass |
| `src/mapeditor/map-editor.cpp` | Bounds fade, ungated editor submissions and scene-pass flush |
| `src/engine/engine-tick-render.cpp` | Move editor 3D rendering before PostFX unbind |
| `config/mapeditor.json` | block_wire_alpha 0.5 → 1.0; block_alpha 0.55 → 1.0 |
| `config/hot-reload/packet-ledger.json` | Regenerated source reference locations |
| `docs/specs/visuals/visuals.md` | Record editor overlay and depth decisions |
| `docs/specs/mods/luau-scripting.md` | Record spawn-zone binding decision |

## Source trace

- `src/luau/luau-script-host.cpp:2346` added `const std::string spawnZone = fieldString(L, 1, "spawn_zone", "").substr(0, 128);`. Previously no zone association was read. At line 2493 the new assignment is `admitted->second.spawnZoneId = spawnZone;`.
- `src/render/render-world-mesh.cpp:364` added `const bool editorView = MapEditor::instance().active();`. At line 435, proximity blending now uses `!editorView && proximityConfig.proximityFadeEnabled`.
- `src/mapeditor/map-editor.cpp:439` added `drawEditorLine` with a 0.002 to 0.05 m camera-directed bias. At line 13991, `fadeMapBounds` samples the nearest point of oriented bounds. The editor submits diagnostic lines and calls `DebugVis::flushTris(camera);` at line 14465.
- `src/engine/engine-tick-render.cpp:1236` moved `MapEditor::instance().renderWorld(camera);` from the postprocessing output to the scene pass. At line 1339, `drawDebugLabels(camera);` runs after postprocessing.
- `config/mapeditor.json:18,20` changed `"block_wire_alpha": 0.5` and `"block_alpha": 0.55` to `"block_wire_alpha": 1.0` and `"block_alpha": 1.0`.
- Both specification files gained dated decision entries. The generated packet ledger was refreshed by `packet_registry_codegen.py` and passes `--check`. Source headers gained the rule IDs without changing behavior.

# Decision record

- Problem and observed evidence: A large selected rpg2012 block had zero overlay alpha with a camera near its surface. Camera fade can also reveal rear geometry through opaque surfaces in the editor. The script needed to preserve the existing zone reward.
- Center-only fading was rejected because nearby large surfaces disappear. Globally disabling camera fade was rejected because it changes gameplay. Duplicating reward logic in Luau was rejected because the existing server owner already calculates rewards.
- Chosen option: bounds distance for editor bounds, editor-only camera fade bypass, and a validated reference to the existing reward zone.
- Why this option: It keeps existing material, gameplay, and reward authorities intact and changes only the editor presentation and spawn association.
- Falsifiable check: a nearby surface on a large block yields nonzero map_objects fade, an opaque front block hides a rear block, and entering the camp produces one scripted NPC with the zone's reward association.
