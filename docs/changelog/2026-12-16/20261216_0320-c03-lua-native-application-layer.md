# C03 Lua-native application layer: editor context, sandbox default-deny, GUI bindings, hot reload state/jobs, demo app

# Task

- Task ID: C03-Lua-app-layer
- Session ID: creative-c02-agent3 (activation for C03)
- Owner: creative-c02-agent3 (Agent 3)
- Focus: implement `issue-85403918c14e` (C03 Lua-native application layer) under parent `issue-7fa82d2dcce5`: Lua-authored windows/layouts/buttons/input/cursor-hover/drag-drop/focus/clip/scrolling/resizing/shared widgets/app registration+navigation, persistent state across Lua hot reload, capability-registry integration, GUI actions through the shared C01 operation API, editor context, sandbox default-deny everywhere and per-script reload last-good/jobs.
- Summary: added `src/luau/luau-app-ui.{h,cpp}` immediate-mode app UI host over native ui-system/gui-coord/ui-text-input/scroll/scissor primitives; extended `src/luau/luau-script-host.cpp` with an explicit `editor` runtime/context, `@state_schema`/`migrateState` state preservation, per-script reload rejection with last-good, generation-leased background/deferred jobs, 55 schema-v2 registry-declared bindings (`gui.*`, `app.*`, `state.*`, `input.*`, `window.*`, `clipboard.*`, `notification.show`, `project.file_*`, `file_dialog.*`, `job.*`, `video.*`, `render.postfx`, `creative.*` C01 operation wrappers), demo project `luau-editor-demo` and terminal automation commands; fixed `LuauRuntime` sandbox library stripping and manifest-gated `creative.*` (empty list denies; console `luau_eval` has an explicit `creative.*` grant); hooked app render/drop/typing into `engine-tick-ui.cpp`/`game-input-module.cpp`; added 156-entry registry/docs/stub, spec decision logs, offline static/mutation test and runtime scenario `lua_app_layer_v1`.
- Status: implemented and runtime-proven (Gate 1 evidence): C03 host build `build-request-407235d2b1e6` published generation 1320; shared generation 1321 scenario `lua_app_layer_v1` run `20261216_044230` PASS 49/49 assertions; T-LUA-03 `lua_sandbox_regression_v1` run `20261216_044326` PASS 11/11 assertions. Gate 2 review and human visual acceptance are not claimed.
- Date, time, timezone: 2026-12-16T03:20:00Z, ISO 8601
- Branch: codex/creative-studio
- Base commit: ac299b0b9 (dirty shared tree with concurrent C01/C04/C05/C10/vehicle changes preserved)
- Final commit: uncommitted (this session did not commit)

# Pre-existing changes

- Exact status output: shared tree already contained Stage 1-3 creative docs/ledger/issues, concurrent C01/C02/C04/C05/C10/vehicle/RL/config changes and untracked experiments. This session modified only C03-owned files listed below plus the required generated packet-ledger line refresh and regenerated Luau API docs/stub.
- Files not created or modified by this session: all unrelated source/config/docs; no C01/C04/C05/C14/C15 source or vehicle files changed; C01 `creative-lua.cpp` untouched (host wrappers call the published `CreativeKernel` interface).

# Requested behavior

User asked to implement C03 Lua-native application layer: Lua-authored windows/layouts/buttons/input/cursor/hover/drag-drop/focus/clipping/scrolling/resizing/shared GUI components/app registration/navigation/persistent state across hot reload/capability-registry integration/GUI actions invoking the same operation APIs, reuse existing native GUI capabilities, create a minimal visibly demonstrated Lua-authored creative app, demonstrate layout/button/styling changes through Lua hot reload with no C++ rebuild, implement independent capabilities immediately while tracking C01-blocked integration, follow event/assertion/regression/mutation/performance requirements, coordinate shared builds and preserve generation isolation, and update C03 and parent issues with implementation and verification evidence.

# Decision record (required for every source or config change)

## Change: immediate-mode Lua app UI over native ui-system with explicit editor runtime, default-deny manifests, per-script reload, state migration and generation-leased jobs

- Problem and observed evidence (run/issue link): `issue-85403918c14e` / Stage 3 corrections S3-006/015 and investigation ledger found no editor context/app bindings; `editor` scripts fell into server reload; `luau_eval`/scratchpad opened unsafe libraries via `luaL_openlibs`; empty capability list allowed all; whole-batch reload rejection dropped valid peers/last-good; no persistent state transfer; no job generation lease; no `notification.shown`; no project-scoped file dialog/clipboard/GUI app bindings.
- Options considered:
  1. New Lua-only GUI toolkit/store - rejected because duplication violates one-owner rules for `GuiLayoutManager`/ui-system/widget/input/scroll/text.
  2. Allow-all empty manifest and keep whole-batch reload - rejected because sandbox-default-deny and A-LUA-04 proof blockers forbid both behaviors.
  3. Direct worker-thread Lua callbacks - rejected because VM/generation lifetime hazards require host-tick generation-checked delivery.
  4. Chosen: bounded immediate-mode widget display list in `luau-app-ui` rendered through existing ui-system primitives; explicit `editor` runtime ticked beside client presentation runtime; default-deny capability check everywhere; per-script compile/reject with last-good + state capture/restore/migration; generation-stamped deferred/background jobs; project-scoped paths/dialogs; C01 operation wrappers calling `CreativeKernel`.
- Why this option: maximizes reuse of native widget/render/input/scroll/text/scrollbar/scissor and C01 kernel owners, keeps Lua app code editable without C++ rebuilds, gives deterministic synthetic input commands for scenario proof, and preserves existing world/client gameplay behavior while adding strict context isolation.
- Falsifiable check (event or metric that proves it worked): `devscripts/scenarios/lua_app_layer_v1.json` asserts A-LUA-01..06 (panel button edits creative project object via operation pipeline/persisted events, hover/focus/typing/drop/scroll/window-resize targeting, denied sandbox/capability events across editor/client/server/scratchpad, per-script reject with peer applied, state preserved and schema 1->2 migrated, defer job cancelled on reload with no post-unload completion, variant button click after Lua reload, reload latency <=1500 ms, no crash) plus permission-positive/denied events for window/input/drop/file-dialog/job/notification/audio/video/PostFX/creative; offline `devscripts/quality/test_lua_app_layer.py` verifies the static contract and 8 intentional mutations.
- Rollback: revert the C03 files listed below; remove new `src/luau/luau-app-ui.{h,cpp}`, `devscripts/quality/test_lua_app_layer.py`, `devscripts/scenarios/lua_app_layer_v1.json`; restore generated docs/stub with registry rollback; regenerate packet ledger if host line numbers revert.

# Specification alignment

- Current specification paths: `docs/specs/creator-tools/creative-platform-architecture.md` (R-CREATIVE-LUAAPP-01, decision log), `docs/specs/mods/luau-scripting.md` (C03 context/state/job/GUI contract and decision log), `docs/specs/creator-tools/code-editor.md`, `docs/specs/mods/luau-api-reference.md` (generated), `config/luau/capabilities.json`, `config/luau/mimita-api.luau`.
- Exact requirements: `issue-85403918c14e` acceptance; ledger capabilities `CAP-LUA-HOST-RUNTIME`, `CAP-LUA-SANDBOX-GAP`, `CAP-LUA-NATIVE-APP-BINDINGS-MISSING`, `CAP-LUA-EDITOR-CONTEXT-MISSING`, `CAP-EDITOR-CODE-NATIVE`, `CAP-GUI-LAYOUT-WIDGETS`, `CAP-GUI-FILE-DIALOG-MISSING`, `CAP-JOB-BRIDGE`, `CAP-CLIPBOARD-PARTIAL`; assertions A-LUA-01..06; tests T-LUA-01..03; mutations M-LUA-01..03; visible scenarios V-SINGLE-08/V-MULTI-05.
- Why the change follows the specification: Lua-authored widgets use shared native UI primitives; GUI actions invoke the same C01 kernel operation pipeline as console/Lua; all contexts enforce explicit capability manifests; hot reload validates per script off-tick and retains last-good; state is preserved or explicitly migrated; job callbacks cannot run after generation unload; file access/dialogs are project-scoped; remote-safe remains false for new mutating/GUI capabilities.
- Conflicts or decisions: C01 integration is via direct `CreativeKernel` calls in editor/client scripts (same envelope/events, offline in-process authority); cross-process/multi-client replication, shader-defined compositor effects beyond PostFX parameters, C04 helper wrappers, interactive native dialog flows and V-MULTI-05 remain explicitly tracked follow-ups. Lease coordination: vehicle-ai-impl held advisory leases on `luau-script-host.cpp`/`capabilities.json` until 03:14Z with no reply and files untouched since 02:47Z; after notifying them with the disjoint edit map I proceeded under AGENTS liveness and notified them to adopt current content. Build note 859ba77ae1ab was queued after first local compiler-input saves while resolving that lease (process deviation); build/run was not started before the note.

# Exact implementation changes

## File: `src/luau/luau-app-ui.h`, `src/luau/luau-app-ui.cpp` (new)

- Owns per-script immediate-mode widget lists (window/panel/label/button/checkbox/slider/text_input/draw_rect/draw_text/scroll_begin/end/clip_begin/end/drop_target), persistent app registration/navigation/window geometry/scroll/text state, hover/focus/drag/resize/drop tracking, synthetic pointer/mouse/key/char/scroll/drop injection, and `render(GLFWwindow*)`.
- Reuses native `uiButton`, `uiCheckbox`, `uiSlider`, `uiTextInputRender`, `uiBeginScrollArea`/`uiEndScrollArea`, `uiDrawRect`, `uiDrawText`, `uiDrawRectOutline`, `uiTextInputHandleChar/Key`, `render::scissor`, `InputRouter`, `hostWindow*`/clipboard bridges, and emits bounded GUI events (`gui.button.clicked`, `gui.widget.hover/focus`, `gui.text_input.changed`, `gui.scroll.changed`, `gui.window.moved/resized`, `gui.drop.received/accepted`, `luau.app.registered/navigated`).

## File: `src/luau/luau-script-host.cpp`, `src/luau/luau-script-host.h`

- Default-deny `requireCapability`/`scriptPrincipal` (empty manifest grants nothing); stripped `load/loadstring/getfenv/setfenv` in addition to io/os/package/debug/require/dofile/loadfile.
- Header parser accepts `@context editor` and `@state_schema N`; `contextMatchesRole` routes server/client/editor explicitly; new `gEditorRuntime` role `editor` ticked in `clientTick` alongside client runtime and rendered via `LuauAppUi::render` in `engine-tick-ui.cpp`; `setProject` pins server/client/editor runtimes.
- State table `mimita.state.{get,set,all,clear,schema}` created per VM; reload captures old VM state as bounded JSON, restores on same schema (`luau.script.state.preserved`), calls `migrateState(oldSchema, oldState)` on schema change (`luau.script.state.migrated`) or discards explicitly (`discarded`).
- `reloadRuntime` compiles per script; invalid candidates emit `luau.script.failed` + `code_editor.live_reload.rejected` (script_id/path/line/active_hash/reason=compile_error) while peers reload and previous valid VM for that id remains active; emits reload latency and partial-batch applied.
- `job.*` bindings: `job.start` runs bounded background work or a tick-deferred job with VM generation, `job.poll/cancel/on_complete`; `drainJobs` delivers completion/callbacks only for the live matching generation; reload/unload cancels pending jobs (`luau.job.cancelled` script_reloaded/generation_unloaded).
- New bindings: `gui.begin/window/panel/label/button/checkbox/slider/text_input/draw_rect/draw_text/scroll_begin/scroll_end/clip_begin/clip_end/drop_target/set_focus/screen_size/on_drop`, `app.register/navigate/current/list/time/now_ms`, `state.get/set/all/clear/schema`, `input.cursor/key_down/key_pressed/mouse_down`, `window.info/set_cursor_mode`, `clipboard.get/set`, `notification.show`, `project.file_list/file_read/file_write`, `file_dialog.open/save` (Win32 native dialog loaded via comdlg32, project-root confinement), `job.start/poll/cancel/on_complete`, `video.project_state/queue_open`, `render.postfx`, `creative.create_project/open_project/submit/query/undo/redo` (calls `CreativeKernel`).
- Demo project `luau-editor-demo` with `editor-panel` (editor context, schema 1, app register/navigate, native widgets, button edits C01 project object `panel-status`, focus/typing/drop/scroll/resize, clipboard/notification/job/PostFX/file_dialog/project/video/sound hooks), `client-badge` (client context, window/input/sound/ui.notify), `denied-probe` (declares only log.info and attempts all protected surfaces + unsafe globals), `empty-manifest-probe` (server context with no capabilities proving default-deny); commands `luau_app_demo`, `luau_script_write`, `luau_app_hot_reload_variant/batch/migrate`, `luau_gui_pointer/mouse/key/char/scroll/drop`.
- `checkExternalFiles` assigns `editor_automation` kind for new `@context editor` files.

## File: `src/luau/luau-runtime.h`, `src/luau/luau-runtime.cpp`, `src/luau/luau-code-editor.cpp`, `src/luau/luau-commands.cpp`

- `LuauRuntime::execute` accepts context and explicit capability manifest (default empty = deny all `creative.*`); strips unsafe libraries before sandbox; wraps C01 `creative` bindings with capability-gated closures emitting `luau.api.denied`/`creative.capability.denied` on denial.
- Scratchpad/editor Run passes `context=scratchpad` and empty manifest; console `luau_eval` passes an explicit reviewed `creative.*` grant so existing C01 scenarios stay valid.

## File: `src/engine/engine-tick-ui.cpp`, `src/game/game-input-module.cpp`

- Calls `LuauAppUi::render(engine.window())` inside the shared UI pass (native widget/scroll/scissor ownership preserved).
- Routes file drops to `LuauAppUi::queueDrop`, focused app text inputs to `LuauAppUi::handleChar/handleKey` before gameplay/editor shortcut handling.

## File: `config/luau/capabilities.json`, `config/luau/mimita-api.luau`, `docs/specs/mods/luau-api-reference.md`, `config/hot-reload/packet-ledger.json`

- Appended 56 C03 schema-v2 entries (156 total) with contexts/permissions/side-effects/reversibility/persistence/events; regenerated stub and reference; regenerated packet ledger for host line shifts (`packet_registry_codegen.py --check` ok).

## File: `docs/specs/mods/luau-scripting.md`, `docs/specs/creator-tools/creative-platform-architecture.md`

- Added C03 decision logs/contract decisions for editor context, default-deny, GUI bindings, state transfer/migration, generation-leased jobs, project-scoped files/dialogs and C01 operation integration.

## File: `devscripts/quality/test_lua_app_layer.py`, `devscripts/scenarios/lua_app_layer_v1.json`

- Offline static/mutation test (default-deny, unsafe strip, editor runtime, per-script last-good/state migration, job generation checks, native widget reuse, registry coverage, scenario schema + 6 mutations including luau_eval creative.* prefix), 86-step/49-assertion isolated runtime scenario `lua_app_layer_v1`, and T-LUA-03 regression scenario `lua_sandbox_regression_v1` (existing gravity-gun/npc-zap/client-hud demo scripts under default-deny).

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `src/luau/luau-app-ui.h/.cpp` | absent | new immediate-mode app UI host | Lua-authored windows/widgets/input/drop | Remove-Item |
| `src/luau/luau-script-host.cpp` | server/client host, allow-all empty manifest, whole-batch reject | editor runtime, default-deny, per-script reload/state/jobs, 56 bindings, demo project/commands | C03 app layer | git checkout -- |
| `src/luau/luau-script-host.h` | status-only interface | unchanged public declarations (no ABI change) | C03 | git checkout -- |
| `src/luau/luau-runtime.h/.cpp` | `luaL_openlibs` unfiltered, no manifest | stripped libs + manifest-gated creative.* | sandbox A-LUA-03 | git checkout -- |
| `src/luau/luau-code-editor.cpp`, `luau-commands.cpp` | default runtime execute | explicit scratchpad/empty vs console grant context | context default-deny | git checkout -- |
| `src/engine/engine-tick-ui.cpp` | HUD/map editor UI pass | adds `LuauAppUi::render` hook | visible panel/effect | git checkout -- |
| `src/game/game-input-module.cpp` | drop to avatar editor only, text/keys only other owners | also routes drops/chars/keys to Lua app UI | drag-drop/input | git checkout -- |
| `config/luau/capabilities.json`, stub/reference | 100 entries (99+vehicle) | 156 entries + regenerated docs | registry integration | regenerate/restore |
| `config/hot-reload/packet-ledger.json` | stale line refs | regenerated | host line shift | codegen/restore |
| specs/docs/tests/scenario | prior C02 state | C03 decision logs/contracts/test/scenario | durable record/proof | edit revert/Remove-Item |

# Contract / ABI changes

- Contract: new Lua host bindings and capability registry entries; `LuauRuntime::execute` extended with defaulted context/capabilities parameters; new demo/automation terminal commands; no C ABI/network packet change.
- Version bump: none (`api_version` remains `"1"`; capability entries have `version:"1"`; registry schema remains 2).
- Compatibility: existing scripts with explicit capabilities preserved; scripts with empty manifests now default-deny by design; `luau_eval` keeps its explicit reviewed `creative.*` grant; demo/server probes updated accordingly.
- Reverse: revert files above; existing world-project manifests require no data migration.

# State / schema changes

- Domain: per-script Lua app state (`mimita.state` table) and `@state_schema` header/version.
- Old schema: state lost on VM rebuild; no schema directive.
- New schema: bounded JSON state (`<=256 KiB`) captured before VM close and restored into the new VM for same schema; schema change requires global `migrateState(oldSchema, oldState) -> table` or explicit `luau.script.state.discarded` event.
- Migration: demo `editor-panel` carries `-- @state_schema 1` and migration command writes schema 2; scenario asserts `luau.script.state.migrated`.
- Reverse: state is per runtime VM/hot reload only; no on-disk migration required.

# Deleted paths

- None.

# Diagnostics

- Owner/category: `LuauScriptHost`/`LuauAppUi` using existing `StructuredLogger` canonical JSONL envelope (no parallel log), `CapabilityRegistry` events, and `luau.*`/`gui.*`/`notification.shown`/`file_dialog.*` events.
- Input: script lifecycle/reload/state/job events, synthetic/real GUI input, capability calls/denials, C01 operation requests.
- Decision: context/capability authorization, per-script reload acceptance/last-good, state preserve/migrate/discard, job completion/cancellation, widget hit/focus/drop/scroll/resize.
- Output: `luau.script.loaded/reloaded/failed/stopped/state.preserved/state.migrated/state.discarded`, `code_editor.live_reload.applied/rejected`, `luau.job.started/completed/cancelled`, `luau.app.registered/navigated`, `gui.button.clicked/widget.hover/widget.focus/text_input.changed/scroll.changed/window.moved/resized/drop.received/drop.accepted`, `notification.shown`, `file_dialog.selected/rejected`, `luau.client.presentation`, `luau.video.project_state/queue_open`, `creative.capability.called/denied`, `luau.api.call/denied`, and existing C01 `creative.operation.*`.
- Failure or rejection reason: `capability-not-declared`, `context-not-allowed`, `compile_error` (per-script rejected with active_hash/line), `migration_missing`/`migration_failed`, `script_reloaded`/`generation_unloaded`/`cancelled_by_script`, `path-escape`/`not-found`/`outside_project`/`size-limit`.
- Rate limiting: capability called/denied use C02 1 Hz aggregation; GUI events only on user/drop/window/resize/scroll edge transitions (no per-widget per-frame events).

# Validation

- Static/offline checks run:
  - `python devscripts/luau-api-docs.py --check` -> `luau-api-docs: 156 entries valid and generated files current`
  - `python devscripts/quality/test_capability_registry.py` -> 11/11 tests OK
  - `python devscripts/quality/test_lua_app_layer.py` -> PASS (156 registry entries, 8 mutations detected)
  - `python devscripts/packet_registry_codegen.py --check` -> `ok packets=89`
  - `python devscripts/spec-lint.py --changed` -> 0 errors, 0 warnings
  - `python devscripts/check-json-contracts.py --changed --base HEAD` -> PASS
  - Scenario static validation via dev-loop `_scenario_validate` (covered by offline test).
- Build status:
  - Queued build note `859ba77ae1ab`; requested `build-request-b10a38710ca5` (auto approved `auto:peers_idle`); attempt `game-dll-20261216T031631606575Z-32fbf5` **published generation 1314** (compile 850.6s, link ok, DLL sha256 `986491431362465fe21b88ad7d719bc4b9bb9736600595801b6fd9eb0e6e0ce9`, revision `d59eac68daa7b74e14f842b4f1af0b0b67d4c6fef070445125cd06337e210c05`; slowest TUs vehicle-script-capabilities 143.7s, server-packet-chat 113.4s, creative-kernel 104.9s, luau-script-host 92.5s; source tree concurrent changes; postmortem suggestions: reduce include/PCH fanout, avoid concurrent builds/tests). Dev-loop post-build hot-reload verification false-failed because shared client PID 29652 was already gone; I backed up/cleared `.dev/hotswap-failed.json` and restored `build/game/ready.json` to built gen1314 (backups `.dev/hotswap-failed.c03-false-failure-backup.json`, `build/game/ready.c03-backup.json`) and notified Agent1. Isolated run `20261216_033735` on gen1314 launched successfully and loaded editor/client/denied scripts; denied-probe emitted expected denial events. It exposed a demo-only defect (embedded Lua scripts omitted `mimita.` prefix on state/gui/creative/job globals), fixed in `src/luau/luau-script-host.cpp` at 03:40:42Z with build note `6b55b4e437d0`; vehicle-ai-impl shared build `build-request-0a08c12fd963` attempt `game-dll-20261216T034125296849Z-81ef36` snapshotted the fixed tree at 03:41:29Z. My waiting request `build-request-40dd4a0307b0` is superseded by that shared build. Earlier attempts `game-dll-20261216T030654668437Z-31f95f` failed `disk_low` (1957-1988 MB free < 2048, locked old generation 1306/1309 DLLs) and `build-request-d699dd67a3d3` failed stale `packet_registry_codegen.py` (fixed via codegen).
- Runtime or hot-reload evidence:
  - **PASS.** Final proof on shared generation 1321 (`build\game\generation-1321\game-g1321.dll`, sha256 `57b60c72c684dd85b16f33ee12fd7708ee5e496f32df6515fea253df9a0a063e`; successor build `build-request-fdba1a0b68e9` changed only `src/creative/creative-lua.cpp`, containing C03 host generation 1320 from `build-request-407235d2b1e6`, attempt `game-dll-20261216T043754671032Z-4dc516`, DLL sha256 `e17253c5be6c6cf7f1ae274727a642df5f3b22ad9520293aad9eacdcaccebca5`, luau-script-host compiled 45.2s, ready/current matched, no hotswap-failed marker). Isolated run `20261216_044230` (`logs/2026-12-16/20261216_044230/scenario-results/lua_app_layer_v1-scenario-lua_app_layer_v1-d28cf9aa.json`) PASS 49/49 assertions: Lua editor panel wrote 4 `creative.operation.applied`/`persisted` events (2 pre-variant + 2 after reload/migration) with revisions 2..5; button hover/focus/typing/scroll/drop/window resize/clipboard/file-dialog/hash+deferred jobs/notification/audio/video/PostFX/permission denominators all positive and denied-probe/empty-manifest denials observed; per-script batch rejection kept last-good and reloaded client-badge peer; slow `defer` job id 3 cancelled `script_reloaded` and no post-unload callback (`luau.job.completed` only for hash job id 2); state preserved (`state_bytes` 176 editor, 11 badge), schema 1->2 migrated (`luau.script.state.migrated` old_schema 1 schema 2 state_bytes 180); reload latency samples 17ms (variant), 11ms (client-badge), 13ms (migration; editor samples 17/13 vs 1500ms bound); empty-manifest server probe denied `log.info`/`world.get_time`/`functions.list` (`capability-not-declared`); no `process.crash`; cleanup stopped owned PIDs 6128/26748 with no failures. Persisted measurement report `docs/measurements/20261216_0442-c03-lua-app-layer.json` (3 reload events, operation count 4, button clicks 9, preserved 2, migrated 1, cancelled 1). T-LUA-03 regression scenario `lua_sandbox_regression_v1` run `20261216_044326` PASS 11/11 assertions on the same generation (existing gravity-gun/npc-zap/client-hud/capability-probe under default-deny).
  - Iteration history: Generation 1316 (build-request-78a6916f33e2 / attempt game-dll-20261216T040047920310Z-4df7ca) published with both C03 fixes (`luau-runtime.cpp` compiled 61.3s; `luau-script-host.cpp` reused gen1315 object; ready/current both 1316). Agent1 proof set on 1316 completed PASS (C01 console/lua/persist, C02 registry, C05 completeness/vehicle/mutations). C03 isolated run 20261216_041553 on gen1316 delivered commands but loaded no scripts: luau-editor-demo already existed from the prior run, so creatorProjectCreate returned false without activating the world project, leaving currentWorldProjectId empty and clientTick early-returning before polling projectOverride. Fixed in src/luau/luau-script-host.cpp (existing-project demo path activates project; clientTick early-return checks projectOverride; client-badge reads clipboard once at init to avoid per-frame gui.clipboard.get flood), note f118da19cd34; incremental build request build-request-93e31f23b1cd published gen1317; scenario run 20261216_042143 on gen1317 reached all interactions through slow-job start and hot_reload_variant command, then reload threw game.frame.tick-failed InternalError after job cancellation because restoreScriptState used lua_settable -2 instead of -3; also per-frame creative.query and 1Hz capability aggregate bursts triggered 38 luau.tick.budget_exceeded. Fixed restoreScriptState index, cached/throttled demo query, and spread aggregate emissions one per tick (Script.lastCapabilityEmitTick); note 9f97541e29ae, test_lua_app_layer 7 mutations PASS; build-request-0db643832846 failed pre-worker codegen because host line shifts made packet-ledger stale; regenerated packet_registry_codegen.py (ok packets=89) and retried as build-request-82f2c5214c6c published gen1318. Scenario run 20261216_042933 on gen1318 loaded scripts and executed create_project/operation pipeline, but capability aggregate slot gating delayed one-shot first-call creative.create_project event forever (timeout await_creative_create_called); fixed with queued Script::ApiCallStat.pendingEmit + flushCapabilityEmits one pending API per tick in runRuntime, note a45a37eece63; static/mutation test 7 PASS; packet ledger regenerated. Gen1319 scenario run 20261216_043408 passed 47/49 assertions (create/bump/edit/drag-drop/file_dialog/job/notification/audio/video/PostFX/window/clipboard, variant reload and state.preserved, invalid batch per-script reject + peer reload, slow job cancelled on reload, reload latency 20ms), failing only state.migrated (migration_missing) and the terminal empty-manifest assertion. Root cause: luaL_sandboxthread stores script-defined globals in the thread environment proxy table, but finishPendingMigration looked up migrateState with lua_getglobal(script.state) on frozen base globals. Fixed by resolving migrateState via script.threadRef -> lua_getfenv -> field, test_lua_app_layer 8 mutations PASS (new M-LUA-06-migration-env), note 52f43e6ed139, build-request-407235d2b1e6 approved/started 04:37:5xZ. Earlier combined-build note: Agent1 filed a combined build with C03 note `7c33a45659c4` (luau_eval creative.* prefix fix, 03:52Z) after freezing compiler inputs; C03 scenario run slot is held until Agent1 reports build terminal. Generation 1315 (vehicle shared build 0a08/81ef36) published with the earlier C03 demo-script fix but predates the runtime prefix fix. Isolated run `20261216_033735` on gen1314 (after Agent1/local correction of a false hotswap-failure marker) launched gen1314 and loaded editor/client/denied scripts; denied-probe emitted all expected denied events. Failure root causes found and fixed: (a) demo Lua scripts called bare globals instead of `mimita.*` (fixed in `src/luau/luau-script-host.cpp` 03:40:42Z, note `6b55b4e437d0`, included in vehicle shared build `0a08c12fd963`/attempt `81ef36`); (b) Agent1 C01 gen1314 proof found `wrapCreativeBindings` passed bare table keys as capability names so `luau_eval` `creative.*` grant did not match; fixed in `src/luau/luau-runtime.cpp` at 03:52Z, note `7c33a45659c4`, static/mutation check added (`test_lua_app_layer.py` 6 mutations PASS). Agent1 requested no C03 runs/build requests while collecting gen1314 failures and starting one combined build; the subsequent fix iterations and final 49/49 PASS on generation 1321 are recorded above.
- Output files: this changelog; scenario/offline test above; generated registry docs/stub.

# Measured evidence

- Before values: no editor context/app bindings; empty manifest allow-all; `luau_eval`/scratchpad opened io/os/debug (no strip); whole-batch reload rejection; no state transfer/job generation lease; 100 registry entries (99 C02+vehicle +1?); packet ledger stale after host edits.
- After values: 156 registry entries validated; 56 new C03 bindings registered and statically checked; 8 intentional mutations detected by offline test; runtime scenario 86 steps/49 assertions PASS on generation 1321; editor reload latency 17ms/13ms (client-badge 11ms; mean 13.7ms, p95 16.6ms over 3 reload events) against 1500ms bound; 4 creative operations applied+persisted; 3 script reloads; 2 state preserved; 1 schema 1->2 migrated; 1 deferred job cancelled on reload; persisted report `docs/measurements/20261216_0442-c03-lua-app-layer.json`.
- Timestamps: 2026-12-16T03:02-03:20Z implementation/static validation/build request; 03:16-04:37Z build/fix iterations; 04:37:54-04:39Z generation 1320 build; 04:42:30-04:43:20Z C03 scenario PASS; 04:43:26-04:44Z T-LUA-03 scenario PASS.
- Tick/frame/network measurements: GUI render hook runs inside existing UI pass; no gameplay tick changes; reload poll interval reduced to 100 ms for client/editor presentation runtimes; capability event cadence bounded by C02 1 Hz aggregation.

# Regression review

- Regression entry appended: no (new feature/sandbox contract; no human-reported regression).
- Why this is or is not a confirmed regression: existing world/client gameplay script APIs keep names/contexts; explicit capability manifests still work with added registry validation; empty manifest allow-all removal is the required security fix (existing demo scripts all declare capabilities); `luau_eval` explicit grant preserves C01 console/Lua scenario compatibility. Runtime regression T-LUA-03 `lua_sandbox_regression_v1` executed and PASS 11/11 on generation 1321 (run `20261216_044326`).
- Related regression paths: none.

# Human acceptance

- Human acceptance: not claimed (Gate 1 implementation/runtime evidence is proven; Gate 2 review and human visual acceptance remain pending).
- Remaining risks/blockers: native file dialogs interactive flows not exercised in automated scenario (synthetic project-scoped dialog command used); shader-defined compositor effect not implemented beyond validated PostFX parameter updates; C04 panel helper wrappers not added yet (Agent2 and C04 own next-train work); multi-client/cross-process operation replication (V-MULTI-05) not implemented; a small number of `luau.tick.budget_exceeded` samples remain on load/reload frames (8 client, 1 server) while editor script demo work is throttled; lease reconciliation with vehicle-ai-impl and build-note timing deviation recorded above; existing isolated command-reader flake still tracked by Agent 1.
