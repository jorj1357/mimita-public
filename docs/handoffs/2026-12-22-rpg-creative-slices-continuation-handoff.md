# RPG creative authoring slices continuation handoff

## 1. Task and session identity

- Handoff author: `creative-slices-impl` (session `session-ac76172a4a77`)
- Handoff written: 2026-12-22 UTC
- Checkout/branch: `C:\mimita-v9`, `codex/creative-studio` (shared dirty checkout)
- Published generation at handoff: `1494`
- Build request: `build-request-36383e8cb06f`
- Build attempt: `game-dll-20261222T185346260114Z-bdf699`
- DLL: `build/game/generation-1494/game-g1494.dll`
- DLL SHA-256: `5e00578dd9959a9b775a1b0554401473d988816248e528c7600040d3facd5a68`
- Last verified isolated run: `20261222_185605` (stopped cleanly)
- Handoff written because the remaining slices are larger than the previous session's remaining context.

Read `AGENTS.md`, `docs/ROUTER.md`, this handoff, and the research/planning records in the existing issues (`issue-848a5ba01470`, `issue-1fde7fee00b1`, `issue-b7a20b157571`, `issue-5810e023e925`, `issue-1dda9a0f7b11`, `issue-0c4715a0004c`, `issue-d73c3dfb4d78`, `issue-201c8e510864`, `issue-aba1be512746`, `issue-00cc93774728`, `issue-f671d8d149fd`) before editing.

## 2. Current state

### Implemented and proven

| Slice | State | Evidence |
|---|---|---|
| 3 — Starter world | Implemented in source and runtime-probed | `src/mapeditor/map-editor-projects.cpp` `starterMapJson()` now writes one `50 x 50 x 1` floor at `[0,0,0.5]` with material `grass`, one spawn at `[0,0,10]`, and no hidden `starter_actor_zone`. Run `20261222_185605` emitted `world-project.created`; the working map at `C:\Users\guita\AppData\Local\Mimita\WorldProjects\slice3_starter_probe\working\map.json` confirms exact values. |

### Implemented in source, partial or unverified

| Slice | State | What was changed / what remains |
|---|---|---|
| 1 — Scroll/popup input | Pre-existing pending change retained, not proven | `src/game/game-input-module.cpp` already had the early return for hovered scroll regions before this activation. Preserved it. No new nested-scroll/popup implementation was completed; wheel/camera/Add Object/popup proof remains open. |
| 2 — Reload continuity | Partial | `src/mapeditor/map-editor-projects.cpp` recovers project id/working map/base path from resident `activeMapPathRef()` after module reload when `assets/maps/<project>.glb` has a working project, emitting `world-project.session-recovered`. Camera, explorer expansion/search, unsaved map draft, undo history, animation draft, and explicit reload semantics remain open. Runtime recovery was not exercised by a hot-reload run. |
| 4 — Render depth/occlusion | Partial | `src/render/render-world-mesh.cpp` separates opaque and transparent batches, sorts transparent batches back-to-front, disables depth writes for transparent batches, explicitly enables depth test/less/depth write for the world pass, and restores blend/depth state. `debug-visuals-lines.cpp` and `debug-visuals-tris.cpp` now depth-test overlays by default and support explicit X-ray via `overlay_xray`; they restore renderer state. No pinned visual proof of opaque/transparent occlusion or X-ray; per-object sorting within one transparent batch, live-transform/gizmo alignment, orthographic/view controls, and click cycling remain open. |
| 6 — Visibility overlays/fade/scale | Partial | Added `config/entity-visibility.json` and policy loader in `src/debug/entity-visibility.h/.cpp`: category enabled/depth_occlusion, selected/other fade groups, near/far metres, alpha range, curves (`linear`, `smoothstep`, `smootherstep`, `ease_in`, `ease_out`, `ease_in_out`), `overlay_xray`, and `gizmos.map_transform` screen/world sizing. `debug-visuals-scene.cpp` polls config and applies `other`-group distance fade to actor capsule, weapon hitbox, NPC and map-object overlays. `MapEditor::mapGizmoLength` uses the shared gizmo scale helper. Runtime events `entity_visibility.config.applied` and `overlay.xray.changed` were observed. Still open: selected/other group is parsed but consumers currently apply only `other`; `depth_occlusion` is parsed but not yet implemented per category (global `overlay_xray` is used); animation gizmo does not use the shared scale helper; material opacity invariant not visually verified. |
| Animation extra targets | Partial, inside slices 9/10 | `MapEditor::animationPartNames()` now includes `physicalBody.extraParts` as well as `physicalBody.parts`, so render-only rig extras can be selected/keyed. Not done: clip create/rename/duplicate/delete, reusable project animation assets, pause/resume/speed/step transport, visible key timeline/auto-key/key movement, rig authoring/joint hierarchy, compatibility checks, Luau playback assignment, general property keyframes. |

### Not implemented yet (open slices)

- **Slice 1:** nested/topmost scroll target routing, popup fit/clamping, outside-click dismissal, Add Object/environment/list scroll proof, camera suppression proof.
- **Slice 2:** full editor session state across hot reload, including unsaved edits/undo, camera, explorer, selection validation, animation draft, explicit reload distinction, failed-import rollback.
- **Slice 4:** visual/runtime proof of depth ordering and X-ray; transparent ordering inside multi-part batches; per-overlay depth policy; debug blend state verification; explicit world-pass events/diagnostics.
- **Slice 5:** live transforms for rendered geometry/selection/outlines/gizmos/physics, primitives/scale/collision, orthographic/XYZ view controls, click cycling, deliberate X-ray, save-current vs save-authored.
- **Slice 6:** apply selected-group fade, per-category depth occlusion, marker scaling consumers, animation gizmo scaling, screen-space label occlusion, invalid-reload live test, material-alpha independence proof.
- **Slice 7:** Object Explorer right-click empty-space Add Object, arbitrary nested folders/models/actors/GUI/triggers, world-preserving reparent/group, shared undo, real script attachment to object IDs.
- **Slice 8:** persisted Add Actor, avatar/body/behavior preset selection, editable origin/limb/cosmetic hierarchy, reusable in-game actor presets, arbitrary compatible preview body, live vs authored instance separation.
- **Slice 9:** Animation Editor A — clip lifecycle/transport/assignment/Luau playback.
- **Slice 10:** Animation Editor B — timeline ruler/keys/easing/auto-key/markers/arbitrary targets/live preview/undo.
- **Slice 11:** Animation Editor C — rig authoring, joint parenting, stable IDs, compatibility, preview bodies, optional skinning scope.
- **Slice 12:** Animation Editor D — general property keyframes via existing `MimitaCreative::PropertyTrack`/`TimelineDocument` (`src/creative/creative-property.*`, `creative-timeline.*`) for parts/GUI/opacity.
- **Slice 13:** persistent inspectable GUI objects, creator HUD (level/gold/health/round time), validated client-button→server request, project-scoped shop/items, full two-client encounter→reward→shop→purchase→inventory→HUD persistence/isolation proof.
- **Slice 14:** reusable item/interaction/inventory authoring and client-side cosmetic world-contact effects with color/lifetime bounds and no gameplay authority.

## 3. Evidence

### Build evidence

- Request `build-request-36383e8cb06f` approved via `agent-coord.py build request --auto` as `auto:peers_idle`.
- Attempt `game-dll-20261222T185346260114Z-bdf699` published generation 1494:
  - 12 compiled, 780 skipped, total `46.466 s` (compile `32.217 s`, link `2.546 s`), zero compile/link errors.
  - Timing/postmortem: `.dev/build-timings/game-dll-20261222T185346260114Z-bdf699.json`.
  - Postmortem resources: peak host CPU 100%, minimum available memory 1627.6 MB; suggestion was to keep concurrent work off the critical path. Header fanout for `src/debug/entity-visibility.h` measured 2 dependents.
- Note: immediately after the handoff query `dev-loop.py --status` reported `lifecycle=post_build_verification_failed` while `game-build status=published generation=1494`. The next agent should inspect the current dev-loop status/events before requesting a new build; the build request itself published successfully.

### Runtime evidence

- Pinned isolated run `20261222_185605`, profile `rpg-grasslands`, launch mode 82, generation 1494.
- Journal: `logs/2026-12-22/20261222_185605/client-01/events.jsonl`.
- Observed events:
  - `world-project.created` for `slice3_starter_probe` (working path above).
  - `entity_visibility.config.applied` with `path=config/entity-visibility.json`.
  - `overlay.xray.changed` `xray=true, depth_tested=false`, then `xray=false, depth_tested=true`.
  - `agent.screenshot.saved` for `slice3_starter.bmp`.
- Screenshot artifact: `logs/2026-12-22/20261222_185605/client-01/screenshots/slice3_starter.bmp`.
  - **Not valid visual proof**: when inspected, the capture showed another application covering the game window. Do not cite it as proof of the floor texture, spawn location, occlusion, or X-ray outlines.
- Run was stopped with `python devscripts/dev-loop.py --stop-test-run 20261222_185605`; no failures.
- The only other running game session observed is unrelated `20261222_160357` on `dust2cyberiav4` in `funcounterstrike`; do not stop it.

### Documentation/evidence written

- `docs/specs/visuals/visuals.md` — `R-OVERLAY-VISIBILITY-01` and 2026-12-22 decision.
- `docs/specs/graphics/graphics-presentation.md` — `R-RENDER-DEPTH-01`.
- `docs/specs/entity-editor/entity-editor.md` — `R-MAP-EDITOR-STARTER-01` and animation extra-part note.
- Changelog: `docs/changelog/2026-12-22/20261222-creative-authoring-slices-partial.md`; validation passed.
- Issue `issue-848a5ba01470` received an implementation/evidence suggestion; other focused issues still need their findings appended from the research plan.

## 4. Open items and ordered next steps

1. **Inspect current state** with `agent-coord.py sync`, board/leases, `dev-loop.py --status`, and `git diff` for the files below. Do not revert unrelated dirty files. Confirm whether a new build is active and why `post_build_verification_failed` appears in status.
2. **Finish and prove Slice 1 scroll/popups** (issue `issue-b7a20b157571`, linked `issue-1fde7fee00b1`): route wheel to an explicit topmost scroll target, nested frames, highlight, popup clamping, outside click, Add Object/environment lists, camera suppression; preserve 15-tick hover unless spec amended. Evidence: `ui.scroll.wheel`, no `map-editor.camera.zoom` while UI owns input.
3. **Finish Slice 2 reload continuity** (`issue-d73c3dfb4d78`): serialize/restore project identity, unsaved map/editor draft, undo where safe, camera, validated selection, explorer expansion/search, animation draft; reject oversized/bad state and keep last-generation module; exercise same-PID valid and invalid reload. Verify new `world-project.session-recovered` in a real reload run.
4. **Complete Slice 4 depth proof** (`issue-5810e023e925`, umbrella `issue-848a5ba01470`, new focused render-depth issue if created): inspect transparent sorting and per-batch limitations, add draw-pass diagnostics if needed, test opaque outer/inner objects, two transparent surfaces from multiple angles, normal vs X-ray outlines, and state isolation. Capture valid visual proof (uncovered window or framebuffer capture).
5. **Complete Slice 6 visibility policy** (`config/entity-visibility.json`, `EntityVisibility`): apply selected/other groups at actual selection consumers, implement per-category depth occlusion or explicitly document global X-ray interaction, bring animation/marker sizing onto shared helper, validate hot-reload failure retention and alpha-vs-material-opacity independence; add bounded sample events for fade/scale decisions.
6. **Slice 5** live transforms/primitives/viewport: one sampled live pose source by stable ID for renderer/picking/gizmo/collision, save-current vs authored, primitives under `issue-5810e023e925`, orthographic/XYZ view, click cycling, X-ray.
7. **Slice 7** hierarchy/scripts: generalize stable-ID parent/child tree, folder/model/actor/GUI/trigger support, right-click empty-space creation, world-preserving reparent, one undo transaction, scripts as project docs bound to object IDs.
8. **Slice 8** actors/rigs/presets: resolve schema from existing avatar/model/rig owners, Add Actor/preset create/reuse, preview body selection, authored vs live separation.
9. **Animation workstream (Slices 9–12)** under a focused animation-editor issue and existing `issue-aba1be512746`/`issue-00cc93774728`/`issue-f671d8d149fd`:
   - clip lifecycle/transport/assignment/Luau playback;
   - timeline/keyframe editing arbitrary parts and extraParts, interpolation/easing/markers/auto-key/undo/live preview;
   - rig authoring/joint parenting/stable IDs/compatibility (rigid multipart first; skinning explicitly scoped);
   - general property keyframes by adapting existing C04 property/timeline model, not a second keyframe system.
10. **Slice 13 RPG GUI/shop loop**: persistent GUI objects, HUD, button→server validation, project-scoped offers/items, encounter→reward→shop→purchase→inventory→HUD, reopen persistence and two-client isolation, insufficient funds/duplicate requests.
11. **Slice 14 effects/reusable content**: contact-event client cosmetic effects with color/lifetime bounds, no authority; reusable item/interaction/inventory definitions.
12. Write one final changelog with Decision record and run `python devscripts/changelog.py --validate <file>`.

## 5. File ownership

### Files changed by `creative-slices-impl`

- `src/mapeditor/map-editor-projects.cpp`
- `src/render/render-world-mesh.cpp`
- `src/debug/entity-visibility.h`
- `src/debug/entity-visibility.cpp`
- `src/debug/debug-visuals-config.cpp`
- `src/debug/debug-visuals-lines.cpp`
- `src/debug/debug-visuals-tris.cpp`
- `src/debug/debug-visuals-scene.cpp`
- `src/mapeditor/map-editor.cpp`
- `src/terminal/debug-commands.cpp`
- `config/entity-visibility.json` (new)
- `docs/specs/visuals/visuals.md`
- `docs/specs/graphics/graphics-presentation.md`
- `docs/specs/entity-editor/entity-editor.md`
- `docs/changelog/2026-12-22/20261222-creative-authoring-slices-partial.md` (new)

### Other dirty files to preserve

The checkout contains many pre-existing unrelated edits and untracked files from other agents, including `src/mapeditor/map-editor.h`, `src/game/game-input-module.cpp`, `src/gui/gui-main.cpp`, `src/luau/luau-script-host.cpp`, `src/entities/player-animation.cpp`, `src/entities/animation-*`, `src/ragdoll/*`, `config/luau/*`, `config/actor-presets/*`, and multiple specs/issues. Preserve them. `src/mapeditor/map-editor.cpp` already contained public-host and scroll-related changes before this session; our edits added the visibility/gizmo include, shared gizmo length, and animation extra-parts list only.

### Active agents/leases at handoff query

- Active leases: none (`leases=0` in board/DB query).
- Recent active/starting work sessions: `rpg_creator`, `rpg-creative-handoff` (planning), `luau-weapon-authoring` (received/planning), and other historical agents; `player-header-reduction` had ended just before handoff.
- Re-run `agent-coord.py sync`, `board`, and lease checks before editing shared files. Use `edit begin`/`edit commit` for leased files and preserve unrelated edits.

## 6. Build and run instructions

- Do not invoke a compiler or `build.py` directly. Use the root dev-loop only.
- Queue a build note before compiler-input saves:
  `python devscripts/build-note.py --changes "..." --why "..." --files "src/a.cpp,src/b.cpp" --expected-seconds N`
- Request one shared approved build:
  `python devscripts/agent-coord.py build request --auto --kind integration --why "..." --expected-seconds 240 --paths <paths...> --issue issue-848a5ba01470`
  then `python devscripts/dev-loop.py --request agent-build --build-request <request-id>`.
- Delegate waiting for a build to a background subagent; do not poll in the main activation. Read `game-generation.ready.postmortem` / `.dev/build-timings/<attempt>.json` after terminal state.
- Isolated runtime probe pattern used here:
  `python devscripts/dev-loop.py --start-test-run --test-profile rpg-grasslands --test-launch-mode 82 --test-game-generation 1494`
  then `--run-id <id> --client client-01 --command "<command>"`, inspect `logs/<date>/<run>/client-01/events.jsonl`, and stop only your own run with `--stop-test-run <id>`.
- No object-cache quarantine was performed. The generation-1494 build had no compile/link failure. If a stale-link symptom occurs later, follow the AGENTS.md build self-repair runbook (content edit/TU rebuild, then quarantine object cache only after two failures on different TUs, recording it).

## 7. Coordination state

- Coordination DB was reachable during handoff; at last query: no active leases, open issues ~1222, unproven ~324, stale ~166, decision `decision-aacfbeb4f313`.
- Issue `issue-848a5ba01470` has the implementation/evidence suggestion appended. Focused issues listed above still need final findings/acceptance updates.
- No unanswered question blocks the next activation. The main blocker is scope/time: slices 1–14 were not all implemented by the prior session.
- Preserve all other agents' processes; only isolated run `20261222_185605` was ours and it is stopped.

## 8. Known limits / do not claim

- Do not claim the full Animation Editor exists: only render-only extra-part selection was added; new clip creation, timeline editing, rig authoring, Luau playback assignment, and general property keyframes are open.
- Do not claim full session reload continuity: only project identity recovery was added; camera/explorer/unsaved/undo/animation draft and failure rollback proof remain open.
- Do not claim render depth or X-ray is visually verified. Source changes exist and X-ray config events were observed, but the screenshot was invalid and no valid visual capture was made.
- Do not claim selected/other visibility fading is fully implemented: schema/API exists, current consumers apply only the `other` group; depth occlusion per category is parsed but not applied.
- Do not claim `issue-b7a20b157571`, `issue-5810e023e925`, `issue-1dda9a0f7b11`, `issue-1fde7fee00b1`, `issue-201c8e510864`, `issue-aba1be512746`, or `issue-00cc93774728` complete.
- Human visual review remains required for floor texture/spawn, opaque/transparent ordering, X-ray/depth-tested outlines, and all later RPG editor/GUI work.
