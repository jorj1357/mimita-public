# Map editor Lua auto reload

- Session ID: editor-luau-auto-reload
- Issue: issue-addd4fee479e
- Rule: R-EDITOR-SCRIPT-FILE-01
- Status: implemented and live journal verified
- Spec: [Script file actions](../../specs/creator-tools/script-file-actions.md)

# Changes

The map editor settings toggle checks the open project script on the existing
config scheduler, at most once per second. The editor updates its buffer and
shows the existing hot reload tip. The existing script host handles runtime
validation and activation independently. The setting is session-only and
defaults to off.

The following excerpts identify this session's changes. Other changes already
present in shared files are preserved.

## Source and specification edits

| File | Change |
|---|---|
| `src/mapeditor/map-editor.cpp` | Settings button |
| `src/luau/luau-code-editor.h` | Shared setting and poll declarations |
| `src/luau/luau-code-editor.cpp` | Open buffer refresh and diagnostics |
| `src/engine/engine-tick-setup.cpp` | Shared polling cadence |
| `src/luau/luau-commands.cpp` | Live control through existing command |
| `docs/specs/creator-tools/script-file-actions.md` | Behavior and proof contract |

- `src/mapeditor/map-editor.cpp:18363-18368`
  - Before: no Lua auto reload button at this location.
  - After:
    ```cpp
    if (uiButton(window, LuauCodeEditor::luaAutoReloadEnabled()
                     ? "Lua auto reload: ON" : "Lua auto reload: OFF",
                 {620.0f, 318.0f, 190.0f, 28.0f}, actionColor,
                 "map-lua-auto-reload", nullptr, nullptr, nullptr, nullptr, 0.24f).clicked)
        LuauCodeEditor::setLuaAutoReloadEnabled(
            !LuauCodeEditor::luaAutoReloadEnabled());
    ```
- `src/luau/luau-code-editor.h:49-52`
  - Before: no declarations for this setting or poll.
  - After:
    ```cpp
    // R-EDITOR-SCRIPT-FILE-01: shared config-poll cadence drives the open file.
    bool luaAutoReloadEnabled();
    void setLuaAutoReloadEnabled(bool enabled);
    void pollOpenProjectScript();
    ```
- `src/luau/luau-code-editor.cpp:50-52,757-895,1570-1576`
  - Before: no editor auto-reload setting, polling routine or refresh/render events.
  - After, new text includes `bool gLuaAutoReload = false;`,
    `void pollOpenProjectScript()`, and
    `emit("code_editor.script.external_buffer.refreshed", "external_save",`.
    The routine reads only the selected working file, validates text, retains
    undo history, protects unsaved edits and shows the existing hot reload tip.
    It emits the rendered event after submitting the updated buffer for drawing.
- `src/engine/engine-tick-setup.cpp:55,136-154`
  - Before: `const bool shouldPoll = sHotReloadEnabled && pendingPollGroups == 0 &&`
    followed by `hotReloadNow >= nextHotReloadPoll;`.
  - After: `const bool pollDue = pendingPollGroups == 0 && hotReloadNow >= nextHotReloadPoll;`
    and `nextScriptPoll = hotReloadNow + std::chrono::seconds(1);` followed by
    `LuauCodeEditor::pollOpenProjectScript();`.
- `src/luau/luau-commands.cpp:13-30,50`
  - Before: `"code_editor [open|close|run]"`.
  - After: `"code_editor [open|close|run|auto_reload on|off]"` and
    `LuauCodeEditor::setLuaAutoReloadEnabled(args[1] == "on");`.
- `docs/specs/creator-tools/script-file-actions.md:59-113`
  - Before: no Lua auto reload section.
  - After: `## R-EDITOR-SCRIPT-FILE-01 — Lua auto reload in the map editor`
    with the event contract and decisions. Existing document content is retained.

# Decision record

- Problem and evidence. The open editor buffer needs to follow external saves
  before Play Test. The existing runtime watcher owns activation and does not
  supply the editor's visible buffer refresh.
- A separate filesystem watcher was rejected because additional polling adds another
  owner and lifecycle.
- Scanning every project script from the editor was rejected because only the
  open document needs a refresh.
- Chosen option. Reuse the config scheduler and the existing script host.
- Why this option: It limits editor work to one file per second and preserves
  the existing runtime validation boundary.
- Falsifiable check: An external save must produce matching refreshed and
  rendered hashes within the next eligible poll, and a running world must
  activate the matching valid hash through the existing script host.

# Evidence

- Build game-dll-20261227T161913887866Z-7ee81c published generation 1645.
  Total 538.291 s, compile 513.418 s, link 3.484 s, 137 compiled and 660 skipped.
  Postmortem [.dev/build-timings](../../../.dev/build-timings/game-dll-20261227T161913887866Z-7ee81c.json).
- Run 20261227_162851, client journal
  [events](../../../logs/2026-12-27/20261227_162851/client-01/events.jsonl).
  One external save reached the rendered buffer in 575 ms. Off suppressed
  editor refresh for 2.5 s and on resumed it. Runtime reload matched the
  changed hash at tick 2059. Invalid syntax produced a rejection retaining the
  previous active hash.
- Coordinator integration evidence evidence-a898604d9e00 verified the required
  journal events against generation 1645.
- The command and button use the same setter. The command was exercised live.
  Physical button interaction and pixel appearance remain unverified because
  the dashboard rejected the client process identity. Dirty-buffer conflict
  handling was source-reviewed and remains untested live.
- Control and reference coverage checks and git diff whitespace checks passed.
- The isolated test run was stopped. Its journal and test project were retained.
