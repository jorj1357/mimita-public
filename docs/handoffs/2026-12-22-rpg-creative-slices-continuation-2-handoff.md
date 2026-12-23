# RPG creative authoring slices continuation handoff 2

## 1. Task and session identity

- Handoff author: `rpg-creative-cont` (session `session-1447df4216e9`)
- Handoff written: 2026-12-22 UTC
- Checkout/branch: `C:\mimita-v9`, `codex/creative-studio` (shared dirty checkout)
- Published generation at handoff: `1497`
- Build request: `build-request-b904fe2f804c`
- Build attempt: `game-dll-20261222T192051834238Z-7c4212`
- DLL: `build/game/generation-1497/game-g1497.dll`
- DLL SHA-256: `6a883f3dc73c872ab21a9928a9d437cc270c22ef38e03be1d8f6b61830d4416a`
- Last verified isolated run: `20261222_192208` (stopped cleanly)
- Predecessor handoff: `docs/handoffs/2026-12-22-rpg-creative-slices-continuation-handoff.md`
- Final changelog: `docs/changelog/2026-12-22/20261222_1925-rpg-creative-slices-scroll-popups-visibility.md` (validated)

Read `AGENTS.md`, `docs/ROUTER.md`, this handoff, and the existing issues (`issue-848a5ba01470`, `issue-b7a20b157571`, `issue-1fde7fee00b1`, `issue-d73c3dfb4d78`, `issue-5810e023e925`, `issue-1dda9a0f7b11`, `issue-0c4715a0004c`, `issue-201c8e510864`, `issue-aba1be512746`, `issue-00cc93774728`, `issue-f671d8d149fd`) before editing.

## 2. Current state

### Proven in pinned runtime (this activation)

- **Slice 1 (popup scroll/fit/dismiss/wheel ownership):** context menu + Add Object popup share one clamped screen-rect helper; Add Object list is a shared `UiInputOwnership` scroll region; buttons use screen-to-design conversion; outside click dismisses the popup; wheel over any registered topmost UI owner suppresses editor camera zoom. Environment panel and outliner scrolling remain intact.
- **Slice 6 partial (overlay fade policy):** `selected` fade group applies to local controlled actor capsule and weapon hitbox; remote/NPC/map use `other`; bounded `entity_visibility.fade.sample` events prove live valid config reload updates values; invalid config emits `entity_visibility.config.rejected` and retains prior policy; manual `entity_visibility on` master survives reloads (`master_default` applied only on first load). Map transform gizmo hover/pick/draw/drag, cursor diagnostics, and animation part gizmo picking share `EntityVisibility::gizmoWorldLength`.

### Previously proven (preserved)

- Slice 3 starter world (floor 50x50x1 grass, single spawn z=10, no hidden starter zone) from prior run `20261222_185605` / generation 1494.

### Still open (not completed)

- **Slice 1 follow-up:** human visual review of label/control alignment and non-1024x768 viewport checks; Add Object script child under glb returns existing `parent_not_found`.
- **Slice 2 reload continuity:** full editor session state across game-generation hot reload (unsaved draft/undo/camera/explorer/search/animation draft), failure rollback, same-PID proof. Project identity recovery exists from prior activation; `master` reload bug found/fixed here was only visibility policy state.
- **Slice 4:** visual proof of opaque/transparent ordering, X-ray vs depth-tested outlines, draw-pass diagnostics, transparent intra-batch ordering.
- **Slice 5:** live transforms alignment, primitives/scale/collision shapes (issue-5810e023e925), orthographic/XYZ view controls, click cycling.
- **Slice 6 remaining:** per-object selection fade, per-category `depth_occlusion`, marker scaling consumers, screen-space label occlusion, material-alpha independence visual proof.
- **Slice 7:** Object Explorer right-click empty-space Add Object, arbitrary nested folders/models/actors/GUI/triggers, world-preserving reparent/group, shared undo, scripts bound to object IDs.
- **Slice 8:** Add Actor, avatar/body/behavior preset selection, editable origin/limb/cosmetic hierarchy, reusable actor presets, live vs authored separation.
- **Slices 9–12 animation:** clip lifecycle/rename/duplicate/delete, reusable project clips, transport pause/resume/speed/step, visible timeline/key editing/auto-key/undo, rig authoring/joints/stable IDs/compatibility, general property keyframes via existing `MimitaCreative::PropertyTrack`/`TimelineDocument`.
- **Slice 13:** persistent inspectable GUI objects, creator HUD (level/gold/health/round time), validated client-button→server request, project-scoped shop/items, full encounter→reward→shop→purchase→inventory→HUD proof with persistence and two-client isolation.
- **Slice 14:** reusable item/interaction/inventory authoring; client-side cosmetic world-contact effects with color/lifetime bounds and no gameplay authority.

## 3. Evidence

### Builds this activation

- Gen 1495: `build-request-6be04e28ac26`, attempt `game-dll-20261222T191002600148Z-f14ce3`, 84.491 s (compile 51.712 s, link 9.011 s), 20 compiled/772 skipped, no errors. Postmortem `.dev/build-timings/game-dll-20261222T191002600148Z-f14ce3.json`: peak CPU 100%, min free RAM 4.6 MB, slowest TU `src/mapeditor/map-editor.cpp` 49.0 s.
- Gen 1496: `build-request-e635120f5445`, attempt `game-dll-20261222T191628020737Z-ed1176`, 20.035 s (compile 7.633 s, link 3.118 s), 3 compiled/789 skipped, no errors. Peak CPU 79.49%, min free RAM 3716.7 MB.
- Gen 1497: `build-request-b904fe2f804c`, attempt `game-dll-20261222T192051834238Z-7c4212`, 20.166 s (compile 7.441 s, link 3.160 s), 2 compiled/790 skipped, no errors. Mean CPU 51.67%, peak 79.49%, min free RAM 3716.7 MB. `.dev/build-timings/game-dll-20261222T192051834238Z-7c4212.json`.

### Runtime runs (all stopped cleanly; only own runs stopped)

- `20261222_191234` gen 1495 journal `logs/2026-12-22/20261222_191234/client-01/events.jsonl`:
  - outliner `ui.scroll.wheel` area `[648,180,372,188]` 0→128 max 128; environment area `[16,204,480,544]` 0→80 max 515.
  - `map-editor.context_menu` on `node:0`; `map-editor.add_object.opened` causes `click` and `hover hover_ticks=15`; Add Object wheel area `[504,312,292,342]` 0→134 max 134; scrolled Script click `map-editor.add_object.result` `scroll_y=134` (rejected `parent_not_found` existing glb-parent gap); outside click `map-editor.context_menu.dismissed` `cause=outside_click` cursor `[200,500]`; no `map-editor.camera.zoom`.
- `20261222_191847` gen 1496 journal `logs/2026-12-22/20261222_191847/client-01/events.jsonl`:
  - wheel at (300,100) over registered UI panel: no `map-editor.camera.zoom`; wheel at (200,450) viewport: `map-editor.camera.zoom` `wheel_delta=-1` (positive control).
  - `entity_visibility on`, valid live config edit: `config.applied`; samples selected actor alpha 0.9 vs other map_objects alpha 0.2 smoothstep far_m 50; invalid JSON: `config.rejected`, prior policy retained; config restored exact (hash `8C60AEAA036BD8DECF19A7431DE80E3545BF6F1688FBCDD81229A7ED4CD3F562`).
  - Defect discovered: valid reload reset live master false; fixed in gen 1497.
- `20261222_192208` gen 1497 journal `logs/2026-12-22/20261222_192208/client-01/events.jsonl`:
  - `entity_visibility on`; valid config edit emitted `config.applied` t=22.084 then fade samples t=22.124 **without re-enabling master**: actor_capsules selected 0.9, weapon_hitboxes selected 0.3467, map_objects other 0.2 smoothstep far_m 50. Config restored exact.

### Human visual review remains required

Popup/scroll alignment and labels at multiple viewport sizes; depth/X-ray occlusion ordering; overlay alpha vs material opacity; all later editor/GUI/animation slices.

## 4. Open items and ordered next steps

1. Run `agent-coord.py sync`, board/leases, dev-loop status; inspect `git diff` for files below; do not revert unrelated dirty files.
2. Finish Slice 1 visual checks at another viewport size; consider Add Object child creation for glb/map objects or document supported parent kinds.
3. Slice 2 full session continuity across game-generation hot reload: trace resident state/reload path; preserve unsaved draft/undo/camera/explorer/search/animation draft; reject bad/oversized state; prove same-PID valid and invalid reload rollback.
4. Slice 4 visual/runtime depth proof; Slice 5 live transforms/primitives/view controls under issue-5810e023e925.
5. Finish Slice 6 per-object selection fade, per-category depth behavior, marker scaling, material-alpha visual proof.
6. Slice 7 hierarchy/scripts, Slice 8 actors/rigs/presets.
7. Slices 9–12 animation editor (clip lifecycle/transport/assignment/Luau, timeline/keys/undo, rig authoring, general property keyframes).
8. Slice 13 RPG GUI/HUD/shop/inventory two-client proof; Slice 14 reusable items/interactions/cosmetic contact effects.

## 5. File ownership

### Changed by `rpg-creative-cont` this activation

- `src/mapeditor/map-editor.cpp`
- `src/mapeditor/map-editor.h`
- `src/game/game-input-module.cpp` (preserved `rpg_creator`'s early scroll return; appended UI-owner check; message sent to `rpg_creator`, issue-b7a20b157571)
- `src/debug/debug-visuals-scene.cpp`
- `src/debug/entity-visibility.cpp`
- `docs/specs/gui/guiv2.md`
- `docs/specs/visuals/visuals.md`
- `docs/changelog/2026-12-22/20261222_1925-rpg-creative-slices-scroll-popups-visibility.md` (new)
- `docs/handoffs/2026-12-22-rpg-creative-slices-continuation-2-handoff.md` (new)

### Prior `creative-slices-impl` files retained

- `src/mapeditor/map-editor-projects.cpp`, `src/render/render-world-mesh.cpp`, `src/debug/entity-visibility.h`, `src/debug/debug-visuals-config.cpp`, `src/debug/debug-visuals-lines.cpp`, `src/debug/debug-visuals-tris.cpp`, `src/terminal/debug-commands.cpp`, `config/entity-visibility.json` (restored exact original hash; local-only sample policy).
- Prior specs `docs/specs/graphics/graphics-presentation.md`, `docs/specs/entity-editor/entity-editor.md`, partial changelog `docs/changelog/2026-12-22/20261222-creative-authoring-slices-partial.md`.

### Other dirty files to preserve

Preserve all unrelated dirty/untracked files from `git status` (other agents' `config/luau/*`, `src/luau/*`, `src/entities/*`, `src/ragdoll/*`, docs/specs/issues, scenarios, aimtrainer assets, etc.). Check leases before editing any shared file.

## 6. Build and run instructions

- Never invoke a compiler/`build.py` directly; use root dev-loop only.
- Queue build note for every compiler-input change before build request:
  `python devscripts/build-note.py --agent <name> --changes "..." --why "..." --files <path> --expected-seconds N`
- Request one shared approved build:
  `python devscripts/agent-coord.py --agent <name> build request --auto --kind integration --why "..." --expected-seconds N --paths <paths...> --issue issue-848a5ba01470`
  then `python devscripts/dev-loop.py --request agent-build --build-request <id>`.
- **Never wait in main agent:** spawn a background subagent to observe request until terminal; read postmortem `.dev/build-timings/<attempt>.json` after; append measured cause/suggestion to issue. No object-cache quarantine was performed; all builds succeeded with no errors.
- Pinned isolated run:
  `python devscripts/dev-loop.py --start-test-run --test-profile rpg-grasslands --test-launch-mode 82 --test-game-generation <gen>`
  then `--run-id <id> --client client-01 --command "..."`, inspect `logs/2026-12-22/<run>/client-01/events.jsonl`, stop own run with `--stop-test-run <run>`.
- Window in mode 82 is 1024x768; map editor outliner list at x=648,y=180,w=372,h=188; project rows (8 for starter project) precede object rows; scroll outliner with mouse scroll before right-clicking rows; environment panel area at x=16,y=204,w=480,h=544; context/Add Object popup geometry is clamped per viewport.
- To test visibility policy without leaving changes: backup `config/entity-visibility.json`, enable `entity_visibility on`, edit valid/invalid JSON while editor active, inspect `console`/events `entity_visibility.config.*` and `entity_visibility.fade.sample`, then restore exact backup and verify hash.

## 7. Coordination state

- No active leases held by this agent at handoff (all committed); `src/debug/debug-visuals-scene.cpp` was edited without a lease earlier in this activation (lease begin was not issued before it; note for next agent).
- Message sent to `rpg_creator` about preserving/extending `game-input-module.cpp`; appended to issue-b7a20b157571. No blockers/questions currently waiting.
- Other running game session `20261222_160357` (`dust2cyberiav4`, `funcounterstrike`) is unrelated; do not stop it. Only own runs `191234`, `191847`, `192208` were started and stopped cleanly.
- Evidence/implementation notes appended to issue-848a5ba01470 and issue-b7a20b157571; other focused issues still need updates as work proceeds.

## 8. Known limits / do not claim

- Do not claim slices 2, 4, 5, 7, 8, 9–12, 13, 14 complete; only Slice 1 scroll/popup/wheel and partial Slice 6 fade policy are runtime-proven here.
- Do not claim full reload continuity; only master reload preservation (visibility policy) was fixed/proven, not editor session/undo/camera/explorer/animation state across game-generation hot reload.
- Do not claim visual proof of popup layout at other resolutions, depth/X-ray ordering, material-alpha independence, or human acceptance. Binary build success = compile/link only.
- Config sample file `config/entity-visibility.json` was restored to exact original hash `8C60AEAA036BD8DECF19A7431DE80E3545BF6F1688FBCDD81229A7ED4CD3F562`; do not commit temporary test policy.
