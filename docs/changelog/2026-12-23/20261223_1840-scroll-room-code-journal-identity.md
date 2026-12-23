# Fix Object Explorer scroll ownership, creation-host room code HUD, and hot DLL journal identity

# Decision record

- **Problem and evidence.** Live PID `23592` run `20261223_033855` showed `ui.scroll.route` with `route=ui_scroll` inside the Object Explorer but zero `ui.scroll.wheel` events and `scroll_y=0.0`. The map-editor diagnostic label render pass (`player-architecture-labels`) called `uiBeginFrame`/`uiEndFrame` and overwrote `UiInputOwnership::mCommitted` before the interactive Map Editor pass, so `scrollAreaHovered()` queried an empty/non-interactive region set. The public creation host logged `room_code=N2D4TZ6` while `network.connection-state.changed` reported `hud_room_code=""`; `MapEditor::playTest` never transferred `listen->serverCode` into `MP_CONTEXT.currentRoomCode`. Hot-DLL `versioninfo`/`log_open` saw an empty bridge logger because `mEventsPath`/`mRunId` were never populated on the game-DLL `StructuredLogger` instance.
- **Options considered.**
  1. Rejected alternative: patch only the map-editor label call site to skip `uiBeginFrame`; rejected because rendering-only passes such as terminal and dev-overlay could still clobber the interactive pointer registry.
  2. Chosen option: make `UiInputOwnership::beginFrame`/`endFrame` interactive-only in `ui-system.cpp`, copy `listen->serverCode` into the HUD context at the creation-host start boundary, and populate the hot-DLL logger bridge identity from the launcher-exported journal environment.
  3. Rejected alternative: add a new hot-DLL host logging ABI to fetch identity; rejected because resident EXE ABI changes would require rebuilding the pinned host while the launcher already exports `MIMITA_EVENTS_FILE` and `MIMITA_RUN_ID` to the process.
- **Why this option:** It fixes the shared owner rather than one panel, reuses the existing room-code HUD context and `network.room-code.hud-source-updated` event, and makes the bridge report resident identity without opening a second journal sink.
- **Falsifiable check:** An isolated run on generation `1536` must show `ui.scroll.wheel` with non-zero `scroll_y` at 1024×768 and 1920-wide with no camera zoom over UI, visible top HUD room code on public host, and `versioninfo.executed` plus `log_open` resolving the active per-process journal and run ID.
- **Rollback.** Revert changes to `src/gui/ui-system.cpp`, `src/mapeditor/map-editor.cpp`, and `src/game/host-log-bridge-module.cpp`.

# Changes

| File | Change |
|---|---|
| `src/gui/ui-system.cpp` | Only interactive UI passes (`ownsHoverInput=true`) call `UiInputOwnership::beginFrame`/`endFrame`; rendering-only passes no longer overwrite committed pointer/scroll regions. |
| `src/mapeditor/map-editor.cpp` | Creation-host playtest copies `listen->serverCode` into `MP_CONTEXT.currentRoomCode`/server name after `mpInit`, emits `network.room-code.hud-source-updated`, and clears the HUD identity on return. |
| `src/game/host-log-bridge-module.cpp` | Bridge logger `init()` populates `mEventsPath`/`mRunId` from `MIMITA_EVENTS_FILE`/`MIMITA_RUN_ID` (derived fallback) so hot-DLL `log_open`/`versioninfo` report the resident journal identity. |

# Evidence

- **Build:** `build-request-1e5cd2729df5`, attempt `game-dll-20261223T182953309583Z-9033e1`, generation `1536`, published, no compile/link errors. Postmortem `.dev/build-timings/game-dll-20261223T182953309583Z-9033e1.json`; slowest TU `src/mapeditor/map-editor.cpp` 39.2s, max queue wait 52.1s under concurrent build/resource pressure. Post-build verifier failed externally on dashboard launch RPC JSON decoding, not DLL compilation/publish.
- **Runtime:** isolated run `20261223_183254` (test-headless, pinned gen 1536, stopped cleanly).
  - Scroll 1024×768: `ui.scroll.wheel` at `18:33:57.149Z`, area `[648,180,372,188]`, before `0.0` → after `160.0`, max `570`; next `map-editor.outliner_layout` `scroll_y=160.0`. No `map-editor.camera.zoom` over UI.
  - Scroll 1920×1067: `ui.scroll.route` at `18:35:16.338Z` (`route=ui_scroll`), `ui.scroll.wheel` area `[1544,180,372,487]` before `160.0` → after `271.0`, max `271`; layout `scroll_y=271.0`.
  - Camera positive control: wheel at `(400,500)` emitted `ui.scroll.route` `editor_camera` and `map-editor.camera.zoom` at `18:35:31.215Z`.
  - Public host: My Creations `hostPublicButton` accepted at `18:37:16.661Z`; `network.room-code.hud-source-updated` and `map-editor.playtest.started` reported `room_code=P5TH858`, `public_host=true` at `18:37:17.247Z`; `network.connection-state.changed` reported `hud_room_code=P5TH858`. Screenshot `logs/2026-12-23/20261223_183254/client-01/hud_room_code.png` shows `Room: P5TH858` at top center. Returned via `mapeditor return` at `18:37:57.625Z`; `hud_room_code_cleared.png` shows the code gone.
  - Journal identity: `versioninfo.executed` at `18:33:09.005Z` reported `run_id=20261223_183254`, `events_jsonl=C:\mimita-v9\logs\2026-12-23\20261223_183254\client-01\events.jsonl`; `log_open` and `versioninfo` completed; screenshot `log_open_versioninfo.png` shows log-open summary (`34706 records`) and matching `[VERSIONINFO]` output.
- **Not updated:** the user's live PID `23592` game was not stopped or controlled.
