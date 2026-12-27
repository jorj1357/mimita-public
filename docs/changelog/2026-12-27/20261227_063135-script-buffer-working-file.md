# Show the working script when opening the editor

- Session ID: script-buffer-sync-20261227
- Owner: script-buffer-sync
- Status: built and isolated editor buffer verified

## Requested behavior

Show the animation source from the working file in the in-game editor.

## Decision record

- Problem and evidence: the editor opened stored hash d7d24ea6 while the working file contained hash 1495cec7, matching the three-line screenshot.
- Considered importing automatically on open. Rejected because opening should preserve the stored revision and avoid writing a file.
- Chosen: load the working text into the existing revision-checked buffer, keeping the stored hash as the save base.
- Falsifiable check: open a script whose working file differs and compare the loaded working and buffer hashes.
- Design: docs/specs/creator-tools/script-file-actions.md, R-EDITOR-SCRIPT-FILE-01, context script-buffer-sync-20261227:1.

## Validation

- Generation 1637, build game-dll-20261227T062943942296Z-c0173b, published successfully. Source snapshot matched the edited file. Postmortem .dev/build-timings/game-dll-20261227T062943942296Z-c0173b.json records 22.437 seconds total.
- Isolated run 20261227_063024 opened a temporary fork with the user's working file copied into it. logs/2026-12-27/20261227_063024/client-01/events.jsonl records code_editor.script.external_buffer.loaded with working hash 1495cec71f17e14289462111da76af206f24cea4c02daa58d2f71334cf54d568 and dirty=true. The buffer hash differs due to newline normalization.
- The isolated run was stopped and the temporary fork removed. The user's project and running process were preserved. Human visual acceptance remains open.

## Changed lines

The source diff quotes the before and after lines. The spec addition follows.

```diff
diff --git a/src/mapeditor/map-editor-projects.cpp b/src/mapeditor/map-editor-projects.cpp
index f571fbfd1..3d4d62c02 100644
--- a/src/mapeditor/map-editor-projects.cpp
+++ b/src/mapeditor/map-editor-projects.cpp
@@ -5,6 +5,7 @@
 #include <algorithm>
 #include <cstring>
 #include <filesystem>
+#include <fstream>
 #include <new>
 #include <string>
 #include <utility>
@@ -431,6 +432,36 @@ bool openWorldProjectScript(const std::string& projectId, const std::string& scr
         log("[WORLDPROJECT] open the map editor before opening a script");
         return false;
     }
+    // R-EDITOR-SCRIPT-FILE-01: opening before Play Test must see the
+    // external working file even when its stored blob has not been updated.
+    const fs::path workingFile = fs::path(store.root()) / projectId / "working"
+        / fs::path(found->path);
+    std::string workingSource;
+    std::error_code fileError;
+    const bool hasWorkingFile = fs::is_regular_file(workingFile, fileError);
+    if (hasWorkingFile) {
+        const auto size = fs::file_size(workingFile, fileError);
+        if (fileError || size > MimitaWorldProject::kWorldProjectMaxScriptBytes) {
+            log("[WORLDPROJECT] working script exceeds the editor limit");
+            return false;
+        }
+        std::ifstream input(workingFile, std::ios::binary);
+        workingSource.resize(static_cast<std::size_t>(size));
+        if (!input || (size && !input.read(workingSource.data(), size)) ||
+            input.peek() != std::char_traits<char>::eof() ||
+            workingSource.find('\0') != std::string::npos) {
+            log("[WORLDPROJECT] could not read a stable working script");
+            return false;
+        }
+        try {
+            (void)nlohmann::json(workingSource).dump();
+        } catch (const std::exception&) {
+            log("[WORLDPROJECT] working script is not valid UTF-8");
+            return false;
+        }
+    }
+    const std::string workingHash = hasWorkingFile
+        ? MimitaWorldProject::sha256Hex(workingSource) : found->sourceSha256;
     if (!LuauCodeEditor::openProjectDocument(
             MapEditor::instance().mapId(), projectId, found->scriptId,
             found->path, found->source, found->sourceSha256,
@@ -438,6 +469,19 @@ bool openWorldProjectScript(const std::string& projectId, const std::string& scr
         log("[WORLDPROJECT] script could not be opened in the editor");
         return false;
     }
+    if (hasWorkingFile && workingHash != found->sourceSha256) {
+        const auto state = LuauCodeEditor::bufferState();
+        const auto edit = LuauCodeEditor::replaceBufferText(
+            std::to_string(state.revision), state.sourceHash, workingSource, -1, -1);
+        if (!edit.ok) {
+            log("[WORLDPROJECT] could not load working script into editor: " + edit.reason);
+            return false;
+        }
+        event("code_editor.script.external_buffer.loaded", projectId,
+              {{"world_id", projectId}, {"script_id", found->scriptId},
+               {"working_hash", workingHash}, {"stored_hash", found->sourceSha256},
+               {"buffer_hash", edit.state.sourceHash}});
+    }
     log("[WORLDPROJECT] opened script " + found->scriptId +
         " in the Luau editor");
     return true;
```

### docs/specs/creator-tools/script-file-actions.md

```text
## Opening externally edited scripts

When a project script is opened in the in-game editor, the editable working
file is displayed if it differs from the stored project revision. The editor
keeps the stored revision as its save base and marks the external text as
unsaved until it is committed. Opening a script never overwrites the working
file. Invalid or oversized text is reported without replacing the buffer.

The opening event identifies the stored hash. A
`code_editor.script.external_buffer.loaded` event records the working hash,
stored hash, project and script IDs. A changed buffer must remain protected
against replacing another saved project revision.

Decision 2026-12-27, script-buffer-sync-20261227: show the working text on
open because an external edit can precede Play Test and its runtime watcher.
```
