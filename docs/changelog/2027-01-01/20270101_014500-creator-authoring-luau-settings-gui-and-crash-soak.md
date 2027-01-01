# Creator authoring — Luau Settings GUI slice, final proof, and host crash soak

- Session ID: creator-authoring-20270101
- Owner: creator-authoring
- Issue: issue-abf78ac324d9 (Luau GUI migration); issue-55883d1dde58 (crash soak)
- Status: PARTIAL (Settings slice proven; full GUI migration and crash root cause remain open)
- Date: 2027-01-01 UTC
- Branch: codex/creative-studio
- Rule: R-GUI-LUAU-SETTINGS-01

## Task

Migrate the Settings screen toward a live-editable Luau GUI using the shared
`LuauAppUi` widget/input owner and existing settings/video/typography/action
owners, prove it with real pointer/keyboard input and a live external edit
without rebuilding, and run a stale-peer host crash soak for
`issue-55883d1dde58` on the latest published generation.

## Changes

- `scripts/apps/settings.luau`: shipped Luau Settings app authored with
  `app.register/navigate`, `gui.window/label/button/slider/text_input`,
  `ui.get/set_scale`, `ui.get/set_typography`, `ui.settings_open`,
  `ui.close_settings`, `window.info`, `window.set_fullscreen`,
  `window.set_resolution`, `action.invoke`, `project.file_read/write`,
  `update.request`, `input.key_pressed` and `log.event`. Final layout uses
  compact explicit font sizes and non-overlapping columns readable at
  1024x768; custom binds persist in `settings_binds.json`; Escape/SAVE & BACK
  closes; update-settings button opens the existing updater app.
- `src/luau/settings-ui-script.generated.h`: embedded copy of
  `scripts/apps/settings.luau` (rebuilt into gen 1784 from the polished
  working-tree source after live validation on gen 1781).
- `src/luau/luau-script-host.cpp`, `src/luau/luau-script-host.h`: new
  `settings-ui-runtime` runtime, `settingsUiTick`, open/close/status helpers,
  capability bindings `window.set_fullscreen`, `window.set_resolution`,
  `action.invoke`, `ui.settings_open`, `ui.close_settings`; `window.info`
  reports fullscreen/resolution/frame cap. `action.invoke` routes to the
  existing `Terminal::invokeRegisteredCommand` handler.
- `src/engine/engine-tick.cpp`: ticks the Settings runtime.
- `src/gui/gui-main.cpp`, `src/gui/menus/pause-menu.cpp`: main-menu and pause
  Settings entries route to the Luau app when ready and return when it closes;
  native JSON Settings stays as the fallback until the script loads.
- `config/luau/capabilities.json`, `config/luau/mimita-api.luau`,
  `docs/specs/mods/luau-api-reference.md`, `config/hot-reload/packet-ledger.json`:
  new capabilities documented/stubbed and packet ledger regenerated.
- `docs/specs/gui/guiv2.md`: `R-GUI-LUAU-SETTINGS-01` reuse map, good/bad
  events, falsifiable check and decision log.
- Evidence: `docs/evidence/luau-settings/20270101-luau-settings-proof.json`,
  `docs/evidence/luau-settings/20270101-luau-settings-proof.md`,
  `docs/evidence/crashes/20270101-012920-host-playtest-stale-soak.json`.

## Changed paths

| Path | Role |
| --- | --- |
| `scripts/apps/settings.luau` | live-editable Luau Settings presentation and interactions |
| `src/luau/settings-ui-script.generated.h` | embedded Settings app source |
| `src/luau/luau-script-host.cpp`, `src/luau/luau-script-host.h` | Settings runtime and new API bindings |
| `src/engine/engine-tick.cpp` | Settings runtime tick |
| `src/gui/gui-main.cpp`, `src/gui/menus/pause-menu.cpp` | Settings entry routing and fallback |
| `config/luau/capabilities.json`, `config/luau/mimita-api.luau`, `docs/specs/mods/luau-api-reference.md` | capability registry/docs/stub |
| `config/hot-reload/packet-ledger.json` | regenerated packet ledger |
| `docs/specs/gui/guiv2.md` | R-GUI-LUAU-SETTINGS-01 spec and decision log |
| `docs/evidence/luau-settings/`, `docs/evidence/crashes/` | proof JSON/markdown and soak evidence |

## Evidence

- Source/build evidence:
  - Initial slice published generation **1781** (`build-request-eba49b4dbfa9`,
    attempt `game-dll-20270101T005431334971Z-be94e3`, DLL
    `game-g1781.dll` sha256
    `f87179fbb2c6396399dddc740ccf828448c70f7ac028c13a8baceefaea50cac8`).
  - Layout polish + embedded header published generation **1784**
    (`build-request-67992ad7c968`, attempt
    `game-dll-20270101T012909419917Z-dbd295`, DLL
    `game-g1784.dll` sha256
    `94777eebbe2ffc69a3e0a71e9f7eeb8cbd03397fb159ed72f179c34301ebf164`).
    Postmortem total 371.155s vs 120s expected: compile 343.2s dominated by
    unrelated concurrent TUs (`map-editor.cpp` 258.4s), worker queue wait
    284.5s for `luau-script-host.cpp`, mean CPU 93.7%/peak 100%, min free RAM
    451.5 MB; suggestion recorded on the issue to schedule small script-only
    builds off saturated whole-game compile windows and slim top TUs.
  - Validation: `luau-api-docs.py --check` (242 entries), capability registry
    unit test 11/11, `packet_registry_codegen.py --check` ok.
- Runtime evidence (pinned gen 1784, isolated profile `luau-settings-proof`,
  run `20270101_013658`): **19/19 assertions PASS**. Real main-menu pointer
  click opened Luau Settings; `agent.gui_button` clicks produced
  `gui.window.fullscreen` x2 (agent-windowed policy rejected exclusive
  fullscreen with `applied=false`, state unchanged), `gui.window.resolution`
  index 3 (1280x720), `ui.typography.family_changed` x2,
  `ui.typography.changed` text 1.0->1.75, `ui.typography.role_changed` body
  16->29 and small 14->21, `ui.scale.changed` 1.0->1.75.
  `agent.input key ... tap` filled the custom bind label/command; clicking
  `settings_bind_2` emitted `action.invoked command=mapeditor args=["status"]
  ok=true`. Live `worldproject script-save` reloaded the running script
  (`luau.script.reloaded`, changed visible title, unique
  `settings.live_edit.marker` tick 829); a second invalid save emitted
  `luau.script.failed compile_error scripts/settings.luau:296:1` while the
  previous valid VM kept responding (later font/bind/scale actions still
  worked). Escape emitted `ui.settings.close_requested` returning to main
  menu; no `luau.api.denied` or `process.crash`.
  - Screenshots: `logs/2027-01-01/20270101_013658/client-01/screenshots/0-settings_{open,fullscreen,live_edited,closed}.png`.
  - Earlier gen 1781 run `20270101_011250` passed the same 19/19 functional
    assertions and exposed layout overlap; polished layout was live-validated
    on gen 1781 in runs `20270101_011823` and `20270101_011924` (no rebuild).
- Crash soak (`issue-55883d1dde58`, gen 1783 run `20270101_012920`, project
  `creator_item_beacon_proof_v3`, host pid 18104, client-02 pid 26660): host
  Play Test on port 1357; client-02 joined at player_id 2; 65s idle with host
  alive and no stale; client-02 externally `taskkill /T /F` at 01:32:01Z;
  host emitted `network.server.timeout.stale` (player 2, connection 2,
  `slot_state=held`) at 3.6s and hard timeout `stage=lost` at 11.3s; no
  `process.crash` and no crash artifacts; performance tick breakdown continued
  to t=234 (~63s after kill) through the 50s grace. Verdict
  **no_crash_observed**; issue remains open as timing-dependent.

# Decision record

- Problem and observed evidence: the Settings screen was rendered from native
  C++/JSON (`src/gui/menus/settings-menu.cpp`) and changing its layout or
  behavior required a rebuild, contrary to the Luau GUI migration request.
  The first Luau layout proof on gen 1781 passed behavior but overlapped text
  at 1024x768, and full/exclusive fullscreen is intentionally restricted in
  agent-windowed runs.
- Options considered:
  1. Keep native JSON Settings and add more C++ settings code — rejected
     because it does not migrate the screen to Luau and rebuilds are required
     for presentation changes.
  2. Fork or modify the updater app's `scripts/apps/update-settings.luau` /
     runtime — rejected because `updater-flow` owns that uncommitted surface
     and Settings should not duplicate update/launch authority or create a
     second widget/action store.
  3. Add a shipped Luau Settings app on existing shared owners with a native
     fallback and an embedded default — chosen.
- Chosen option: `scripts/apps/settings.luau` owns presentation through
  `LuauAppUi`; `UiScale`/`UiTypography` own scale/typography;
  `VideoSettings` owns fullscreen/resolution; `Terminal` owns shared action
  dispatch; `project.file_*` owns bind persistence; a small
  `settings-ui-runtime` in `luau-script-host` loads/reloads the script and
  routes main/pause Settings entries, with native Settings kept only as the
  pre-load fallback. Polish the layout in Luau and bake it into the embedded
  header via a normal approved build.
- Why this option: one owner per concept, no duplicate renderer/registry/store,
  live edits reload without a rebuild, and the native fallback preserves
  behavior if the script fails to load. Agent-windowed fullscreen rejection is
  shown as an explicit unchanged result rather than silently ignored.
- Falsifiable check: on gen 1784 run `20270101_013658`, every one of the 19
  assertions passes: Luau Settings renders, pointer/keyboard interactions emit
  video/typography/scale/action events with exact values, a live
  `worldproject script-save` changes visible UI and emits
  `luau.script.reloaded`, an invalid edit is rejected while the previous VM
  keeps responding, and Escape closes back to the main menu with no denied API
  or crash. Observed all true.

# Remaining

- Durable user customization: `settingsUiTick` overwrites the
  `settings-ui-runtime` working script from the embedded default each process
  start, so live edits are session-live only; a versioned seed/preserve decision
  is needed on `issue-abf78ac324d9` if edits must survive relaunch.
- Pause-menu Settings entry code path is wired but was not separately
  pointer-proved in this run (main-menu entry was).
- Full Luau GUI migration for the remaining screens and full integrated TDM
  acceptance (`issue-734b62c71cd1`) remain open.
- `issue-55883d1dde58` remains open: gen 1783 stale/hard-timeout soak
  (`20270101_012920`) did not reproduce the timing-dependent host crash.
