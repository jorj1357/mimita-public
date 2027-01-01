# Luau Settings GUI proof — R-GUI-LUAU-SETTINGS-01

Date: 2027-01-01 UTC. Issue `issue-abf78ac324d9`. Build evidence and runtime
evidence are separated.

## Source and build

- Published generation **1784**:
  - DLL: `build/game/generation-1784/game-g1784.dll`
  - SHA-256: `94777eebbe2ffc69a3e0a71e9f7eeb8cbd03397fb159ed72f179c34301ebf164`
  - Attempt: `game-dll-20270101T012909419917Z-dbd295`
  - Request: `build-request-67992ad7c968` (agent `creator-authoring`)
  - EXE artifact unchanged: `2026-12-31T07-40-12.041170Z`.
- Changed source/config/docs:
  - `scripts/apps/settings.luau`: shipped Luau Settings app (main menu and
    pause-menu Settings presentation; video/fullscreen/resolution; UI/text
    scale, body/small role sizes, font family; custom binds using
    `project.file_read`/`project.file_write` and `action.invoke`; open updater
    settings; Escape/SAVE & BACK close). Layout uses compact explicit font
    sizes and non-overlapping columns readable at 1024x768.
  - `src/luau/settings-ui-script.generated.h`: embedded copy of
    `scripts/apps/settings.luau`.
  - `src/luau/luau-script-host.cpp/.h`: `settings-ui-runtime` runtime,
    `settingsUiTick`, `openSettingsUi`/`closeSettingsUi`/`settingsUiOpen`/
    `settingsUiReady`, and capabilities `window.set_fullscreen`,
    `window.set_resolution`, `action.invoke`, `ui.settings_open`,
    `ui.close_settings`; `window.info` reports fullscreen/resolution/frame cap.
  - `src/engine/engine-tick.cpp`: calls `settingsUiTick(dt)`.
  - `src/gui/gui-main.cpp` + `src/gui/menus/pause-menu.cpp`: route Settings
    entry/return to the Luau app when ready; native JSON Settings remains the
    fallback until the script loads.
  - `config/luau/capabilities.json`, `config/luau/mimita-api.luau`,
    `docs/specs/mods/luau-api-reference.md`, `config/hot-reload/packet-ledger.json`:
    capability entries/ledger regenerated; `luau-api-docs.py --check` and
    `packet_registry_codegen.py --check` pass.
  - `docs/specs/gui/guiv2.md`: `R-GUI-LUAU-SETTINGS-01` with reuse map, events,
    falsifiable check and decision log.
- Build postmortem (`game-dll-20270101T012909419917Z-dbd295`): total 371.155s
  vs 120s expected because the shared builder was saturated by concurrent
  work (mean host CPU 93.7%, peak 100%, min free RAM 451.5 MB, worker capacity
  9 -> 6 -> 2 -> 1). 6 TUs compiled/800 skipped; `luau-script-host.cpp` waited
  284.5s in queue and compiled 58.1s; header fanout of
  `settings-ui-script.generated.h` = 1. Suggestion recorded on the issue:
  schedule small script-only builds off concurrent whole-game compile windows
  and slim top slow TUs (`map-editor.cpp`, `creative-authoring.cpp`).

## Runtime proof — generation 1784, run `20270101_013658`

Isolated dev-loop run, profile `tdm-validation`, launch mode 31, map
`dust2cyberiav4`, isolated runtime profile `MIMITA_PROFILE=luau-settings-proof`,
generation 1784. Evidence:
`docs/evidence/luau-settings/20270101-luau-settings-proof.json` (19/19
assertions PASS). Client journal:
`logs/2027-01-01/20270101_013658/client-01/events.jsonl`.

Steps exercised through real pointer and keyboard commands
(`agent.mouse_click`, `agent.gui_button`, `agent.input key ... tap`):

1. Main menu `settingsButton` at design (657, 657) -> 1024x768 window click
   (350, 467) opened the Luau Settings window. `luau.script.loaded` for
   `script_id=settings` world `settings-ui-runtime`; `gui.rendered` for
   `settings_fullscreen` and tracked widgets appeared.
2. Widget clicks with `gui.button.clicked`/`gui.window.*` events:
   - `settings_fullscreen` toggled twice; agent-windowed policy rejected
     exclusive fullscreen (`applied=false`, fullscreen stayed false) and emitted
     `gui.window.fullscreen` + `settings.fullscreen.toggled` each time.
   - `settings_resolution` cycled index 2 (1024x768) -> 3 (1280x720),
     `gui.window.resolution index=3`, `settings.resolution.cycled applied=true`;
     the window resized and subsequent widget clicks used updated tracked
     rectangles.
   - `settings_font_family` changed default -> droid-sans -> noto-serif-cjk
     (`ui.typography.family_changed`, `settings.font_family.changed`).
   - `settings_text_scale` slider center click changed text scale 1.0 -> 1.75
     (`ui.typography.changed`).
   - `settings_body_size` slider center click role `body` 16 -> 29 and
     `settings_small_size` role `small` 14 -> 21 (`ui.typography.role_changed`).
   - `settings_ui_scale` slider center click changed UI scale 1.0 -> 1.75
     (`ui.scale.changed`, `settings.ui_scale.changed`).
3. Custom bind: clicked `settings_bind_label` and typed `go` with per-key
   `agent.input key ... tap` (emitted `gui.text_input.changed` after each key),
   clicked `settings_bind_command` and typed `mapeditor status`, clicked
   `settings_bind_add`. `gui.rendered` for `settings_bind_2` appeared;
   `settings.bind.added {bind_label=go, command=mapeditor, arg_count=1}`.
   Clicking `settings_bind_2` emitted `action.invoked {command=mapeditor,
   args=["status"], ok=true}` and `settings.bind.invoked`; this invokes the
   same registered terminal handler as the console.
4. Live edit without rebuild: external `worldproject script-save` updated the
   `settings-ui-runtime` working script with a changed visible title
   (`SETTINGS - LIVE EDITED IN RUN`) and a one-shot
   `settings.live_edit.marker` log. Client observed `luau.script.reloaded` for
   `settings` (source hash `3f077987...c9c9c1`) and
   `settings.live_edit.marker {source=external_live_edit, revision=1}` at tick
   829; `gui.rendered` for `settings_title` re-emitted with the new title.
5. Invalid live edit: a second `worldproject script-save` appended invalid Luau.
   Client emitted `luau.script.failed {script_id=settings, reason=compile_error,
   error="scripts/settings.luau:296:1: Incomplete statement..."}`; the previous
   valid VM stayed alive and continued to respond (subsequent font-family click,
   bind addition/invocation, and UI scale change all worked; no crash).
6. Escape key `agent.input key ESCAPE tap` emitted
   `ui.settings.close_requested {script_id=settings}` and returned to the main
   menu; no `luau.api.denied`, `luau.script.event.rejected`, or `process.crash`
   in the run. `agent-windowed` fullscreen rejection was the only failed action
   and left state unchanged.

Visual evidence (1024x768 open, 1280x720 after resolution/scale changes, then
main menu):
- `logs/2027-01-01/20270101_013658/client-01/screenshots/0-settings_open.png`
  (sha256 `fd9f9bfd...d025ad95`): clean non-overlapping layout at 1024x768.
- `.../0-settings_fullscreen.png` (sha256 `4693f9d0...0f5651`).
- `.../0-settings_live_edited.png` (sha256 `33e7083f...bcb84de`): edited title
  visible after live reload.
- `.../0-settings_closed.png` (sha256 `8a3eb060...55bd5a`): main menu restored
  after Escape.

## Layout iteration and earlier proof

- Run `20270101_011250` on generation 1781 passed the same 19/19 functional
  assertions with the first layout, exposing overlapping text at 1024x768.
- Working-tree layout polish was live-loaded on gen 1781 with
  `worldproject script-save` in runs `20270101_011823` and `20270101_011924`
  (no rebuild; no errors) and verified visually before requesting gen 1784.
- Run `20270101_013658` is the final proof on the baked generation 1784.

## Limits and follow-ups

- Build evidence proves compilation/publish only; the runtime proof above is
  from the pinned gen 1784 DLL in an isolated run.
- Human visual acceptance is unclaimed; screenshots are sampled evidence, not
  a video clip, and only the client-01 Settings window was exercised (pause
  menu code path is wired but not separately pointer-proved in this run).
- `settingsUiTick` seeds `settings-ui-runtime` from the embedded script every
  process start, so a live edit is session-durable but overwritten on the next
  launch. Durable user customization needs a versioned seed/preserve decision
  on `issue-abf78ac324d9`; the embedded script currently ships the polished
  default.
- The full Luau GUI migration for every other screen remains separate work on
  `issue-abf78ac324d9`.
