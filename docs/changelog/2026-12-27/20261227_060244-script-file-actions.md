# Expose editable script files in the project explorer

- Session ID: script-path-tools-20261227
- Owner: script-path-tools
- Status: built and external reload verified, visual button interaction unverified

## Requested behavior

Reveal the real script file and copy its absolute path so it can be edited in VS Code and saved into the running game.

## Decision record

- Problem and evidence: project scripts exposed a relative path, and only server scripts appeared in the project explorer. Attached scripts had Copy Source but no reveal action.
- Considered copying the object locator. Rejected because it cannot be opened in VS Code. Considered a second script directory. Rejected because it would create competing sources.
- Chosen: use WorldProjectStore working files, the shared reveal helper and the existing Luau reload path. This preserves one editable source.
- Falsifiable check: an atomic external save changes the source hash and the running animation consumes that hash.
- Design: docs/specs/creator-tools/script-file-actions.md, R-EDITOR-SCRIPT-FILE-01, user context script-path-tools-20261227:1.

## Validation

- Build request build-request-85c001c9db3a published generation 1632, SHA cd5cd78471f16f50c6f53ccd294fdbcd23595fa14d8f7e433f91ef7096c8b770. The source snapshot matches the edited map-editor.cpp.
- Postmortem .dev/build-timings/game-dll-20261227T055730185126Z-1bda42.json records 70.5 s compile, 68.0 s maximum TU queue wait, peak CPU 100%, minimum free RAM 244 MB.
- Isolated run 20261227_055936 used generation 1632. In logs/2026-12-27/20261227_055936/client-01/events.jsonl, an atomic edit to the temporary fork changed animation hash ad3782102f173854af7362a3c599dfef3259a282bba00ed32711cae0633b88a1 to e42d9ec041b10130cb8d312cbfc520caf168ecbfa12f6b44448892be2f31efb8. luau.script.reloaded reported 47 ms at tick 3890, followed by anim.script.pose_applied and anim.script.render_consumed with the new hash.
- Invalid source was rejected before the corrected revision activated. The isolated run was stopped and its temporary fork removed. The user's running game and project were preserved.
- The new GUI buttons were compiled but were not clicked during this run. Their Explorer launch and clipboard behavior remain unverified.

## Changed lines

The diff below excludes pre-existing shared changes. Hunk headers give before and after line numbers. New files had no prior text.

### src/mapeditor/map-editor.cpp

```diff
--- a/src/mapeditor/map-editor.cpp
+++ b/src/mapeditor/map-editor.cpp
@@ -56,0 +57,8 @@
+
+#if defined(_WIN32)
+#ifndef NOMINMAX
+#define NOMINMAX
+#endif
+#include <windows.h>
+#include <shellapi.h>
+#endif
@@ -225,0 +234,15 @@
+// R-EDITOR-SCRIPT-FILE-01: select the editable file in the OS file manager.
+bool revealScriptFile(const std::filesystem::path& file)
+{
+    std::error_code ec;
+    if (!std::filesystem::is_regular_file(file, ec)) return false;
+#if defined(_WIN32)
+    const std::wstring args = L"/select,\"" + file.wstring() + L"\"";
+    const HINSTANCE result = ShellExecuteW(nullptr, L"open", L"explorer.exe",
+                                          args.c_str(), nullptr, SW_SHOWNORMAL);
+    return reinterpret_cast<INT_PTR>(result) > 32;
+#else
+    return false;
+#endif
+}
+
@@ -264,2 +287,10 @@
-    for (const char* section : {"2D", "Audio", "Code", "Video", "3D"})
-        rows.push_back({ProjectRowKind::Section, section, section, 1, std::string(section) == "3D"});
+    for (const char* section : {"2D", "Audio", "Code", "Video", "3D"}) {
+        const std::string key = section;
+        rows.push_back({ProjectRowKind::Section, section, section, 1,
+                        key == "3D" || key == "Code"});
+        if (key == "Code" && explorerIsOpen("Code"))
+            for (const auto& script : explorerScripts)
+                if (script.context != "server")
+                    rows.push_back({ProjectRowKind::Script, script.scriptId,
+                                    script.scriptId + " (" + script.context + ")", 2, false});
+    }
@@ -18769,0 +18801,47 @@
+                const bool reveal = uiButton(window, "Open in File Explorer",
+                    {px + 10.0f, propY + 136.0f, 168.0f, 22.0f},
+                    {0.16f, 0.28f, 0.40f, 0.95f}, "mapeditor_reveal_script_file").clicked;
+                const bool copy = uiButton(window, "Copy Path",
+                    {px + 10.0f, propY + 164.0f, 110.0f, 22.0f},
+                    {0.16f, 0.28f, 0.40f, 0.95f}, "mapeditor_copy_script_file").clicked;
+                if (reveal || copy) {
+                    // R-EDITOR-SCRIPT-FILE-01: use the store's readable working file.
+                    namespace fs = std::filesystem;
+                    const std::string projectId = explorerProjectId();
+                    const fs::path name = fs::path(script.path).filename();
+                    std::error_code ec;
+                    fs::path file;
+                    std::string absolutePath;
+                    bool ok = false;
+                    std::string reason;
+                    if (!MimitaWorldProject::WorldProjectStore::validProjectId(projectId)
+                        || name.empty() || name.extension() != ".luau") {
+                        reason = "invalid_script_path";
+                    } else {
+                        file = fs::absolute(fs::path(
+                            MimitaWorldProject::WorldProjectStore::instance().root())
+                            / projectId / "working" / "scripts" / name, ec);
+                        const auto utf8 = file.u8string();
+                        absolutePath.assign(utf8.begin(), utf8.end());
+                        if (ec || !fs::is_regular_file(file, ec)) {
+                            reason = "file_missing";
+                        } else if (copy) {
+                            ok = mimita::game::hostClipboardSet(absolutePath);
+                            if (!ok) reason = "clipboard_failed";
+                        } else {
+                            ok = revealScriptFile(file);
+                            if (!ok) reason = "explorer_failed";
+                        }
+                    }
+                    StructuredLogger::instance().writeEvent(
+                        StructuredCategory::World, StructuredLevel::Important,
+                        ok ? (copy ? "code_editor.script_file.path_copied"
+                                   : "code_editor.script_file.revealed")
+                           : "code_editor.script_file.action_failed",
+                        script.scriptId, ok ? "script file action completed" : reason, 0,
+                        {{"world_id", projectId}, {"script_id", script.scriptId},
+                         {"absolute_path", absolutePath}, {"reason", reason}},
+                        __FILE__, __LINE__, __func__);
+                    notify(ok ? (copy ? "Copied script path" : "Opened script in File Explorer")
+                              : "Script file action failed: " + reason);
+                }
@@ -19156,0 +19235,17 @@
+            uiButton(window, "Explorer",
+                     {px + pw - 296.0f, propY + 5.0f, 76.0f, 22.0f},
+                     bgOf("map-editor.property-button", {0.16f, 0.28f, 0.40f, 0.95f}),
+                     "mapeditor_script_reveal_source", nullptr, nullptr, nullptr,
+                     nullptr, 0.22f).clicked) {
+            std::string sourcePath;
+            const bool ok = prepareWorldProjectAttachmentScript(ref.id, sourcePath)
+                && revealScriptFile(std::filesystem::path(sourcePath));
+            StructuredLogger::instance().writeEvent(
+                StructuredCategory::World, StructuredLevel::Important,
+                ok ? "code_editor.script_file.revealed" : "code_editor.script_file.action_failed",
+                ref.id, ok ? "script file revealed" : "explorer_failed", 0,
+                {{"script_id", "attach_" + ref.id}, {"absolute_path", sourcePath}},
+                __FILE__, __LINE__, __func__);
+            notify(ok ? "Opened script in File Explorer" : "Could not open script in File Explorer");
+        }
+        if (selectedAttachment && selectedAttachment->type == "Script" &&
```

### docs/specs/creator-tools/script-file-actions.md

```diff
--- /dev/null
+++ b/docs/specs/creator-tools/script-file-actions.md
@@ -0,0 +1,40 @@
+# Script file actions
+
+## R-EDITOR-SCRIPT-FILE-01
+
+Every project script selected in the map editor exposes Open in File Explorer
+and Copy Path beside Open Script, regardless of its script context. Open in
+File Explorer selects the actual editable working file. Copy Path copies its
+absolute filesystem path. Scratch buffers and missing files cannot be revealed.
+
+The working file belongs to WorldProjectStore. External saves enter the existing
+Luau validation and live reload path. A valid save activates at the next safe
+boundary while the project is running. Invalid saves retain the last valid
+runtime revision and report the error. Published versions remain immutable.
+
+## Evidence
+
+Good events include `code_editor.script_file.revealed` and
+`code_editor.script_file.path_copied` with project ID, script ID and absolute
+path. External saves must produce the existing
+`code_editor.external_change.detected` and reload events for the changed hash.
+A failed reveal or copy emits `code_editor.script_file.action_failed` with
+the reason. Missing files must never result in copying a logical object ID.
+
+Verify by selecting scripts in the project explorer, copying the path,
+revealing the file, saving a valid change in an external editor and observing
+the new runtime revision. Invalid source must leave the last valid revision
+running. Measure detection-to-activation time from the existing reload event.
+
+## Existing owners
+
+[Code editor](code-editor.md) owns script editing. The map editor owns the
+project explorer. WorldProjectStore owns the working files. The Luau script
+host owns external change validation and activation.
+
+## Decision log
+
+2026-12-27, user request in script-path-tools-20261227: expose the actual
+editable path beside each project script so creators can use VS Code and
+see saved changes in the game. Reuse the existing working-copy and reload
+owners to keep one source of truth.
```
