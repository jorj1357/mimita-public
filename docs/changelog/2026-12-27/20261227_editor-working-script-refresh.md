# Working script opens and external refresh

Issue issue-f4dc28f20d1c, context ctx-c70594b9766d.

The map editor loaded an externally edited working file through the agent
replacement operation. This left the working text different from the local
baseline, so later Open Script requests were rejected as unsaved edits.
The fix loads the working text directly as the local baseline while retaining
the stored project revision for saving. Genuine local edits remain protected.
Blocked opens now show a notification.

## Changed files

| Path | Change |
| --- | --- |
| `src/luau/luau-code-editor.cpp` | Line-numbered diff below |
| `src/mapeditor/map-editor-projects.cpp` | Line-numbered diff below |
| `docs/specs/creator-tools/script-file-actions.md` | Line-numbered diff below |

# Decision record

- Problem: The live Open Script button was accepted but the document was rejected as unsaved.
- Rejected alternative: Clearing the dirty guard, rejected because replacing genuine local edits would lose work.
- Chosen option: Initialize the editor with working text and retain the stored revision separately.
- Why this option: It preserves the existing conflict guard and external polling path.
- Falsifiable check: Open an externally modified working file twice, enable Lua auto reload, save a second change externally, and match the refreshed and rendered hashes.
- Decision log: docs/specs/creator-tools/script-file-actions.md, R-EDITOR-SCRIPT-FILE-01.

## Evidence

Run 20261227_152954, client PID 21536, journal
logs/2026-12-27/20261227_152954/client-01/events.jsonl. Open Script was
accepted and 16 requests were rejected with unsaved_buffer. The initial
external_buffer.loaded event had different stored and working hashes.
Zoom events were separate. Lua auto reload defaults to off and polls the
open document once per second when enabled.

Build game-dll-20261227T161047082775Z-d378e0 published generation 1644,
SHA-256 cab59e25a1e76414aac8a6572bd16b69ae8a048d15dde58b9a95f019bdb72960.
Postmortem .dev/build-timings/game-dll-20261227T161047082775Z-d378e0.json.
The compile phase reported 15 ms with cached objects, link 1594 ms and
changed-source preflight 8219 ms.

Isolated visible run 20261227_161525 opened the externally edited document
three times. With Lua auto reload enabled, a subsequent disk edit produced
external_buffer.refreshed and external_buffer.rendered with draw_submitted=true.
The rendered hash matched the file SHA-256
fc1e475ac82b3c804c5156cbe9aca5e63687a622675c65fce3920efeb29a7b7f.
Journal logs/2026-12-27/20261227_161525/client-01/events.jsonl.
Evidence evidence-2b79e009c815 and task-proof-dd23accb7cef verified.
The isolated processes were stopped. The user's live game and project were
left untouched. Human visual acceptance and runtime script execution remain
separate from the editor draw-submission proof.

## Exact file changes

Diffs compare the session's starting files with the current files.
Hunk headers give before and after line numbers.

### src/luau/luau-code-editor.cpp

```diff
--- before/src/luau/luau-code-editor.cpp
+++ after/src/luau/luau-code-editor.cpp
@@ -652,4 +652,6 @@
               {"active_revision", gProjectRevision}});
         gStatus = "Current buffer has unsaved edits; undo them before opening another script.";
+        NotificationSystem::instance().pushHotReloadFailure(
+            "Script open blocked", "Save or undo the current in-game edits first.", 180);
         return false;
     }
@@ -667,5 +669,5 @@
     gPendingExternalRenderHash.clear();
     gExternalConflictHash.clear();
-    gLastObservedExternalHash.clear();
+    gLastObservedExternalHash = MimitaWorldProject::sha256Hex(source);
     gExternalRejection.clear();
     gFocused = true;
@@ -698,5 +700,6 @@
          {{"world_id", gProjectId}, {"script_id", gScriptId},
           {"revision", gScriptSourceHash},
-          {"source_hash", gScriptSourceHash},
+          {"source_hash", gLastObservedExternalHash},
+          {"stored_source_hash", gScriptSourceHash},
           {"project_revision", gProjectRevision}});
     return true;
```

### src/mapeditor/map-editor-projects.cpp

```diff
--- before/src/mapeditor/map-editor-projects.cpp
+++ after/src/mapeditor/map-editor-projects.cpp
@@ -465,5 +465,5 @@
     if (!LuauCodeEditor::openProjectDocument(
             MapEditor::instance().mapId(), projectId, found->scriptId,
-            found->path, found->source, found->sourceSha256,
+            found->path, hasWorkingFile ? workingSource : found->source, found->sourceSha256,
             manifest.head)) {
         log("[WORLDPROJECT] script could not be opened in the editor");
@@ -471,15 +471,8 @@
     }
     if (hasWorkingFile && workingHash != found->sourceSha256) {
-        const auto state = LuauCodeEditor::bufferState();
-        const auto edit = LuauCodeEditor::replaceBufferText(
-            std::to_string(state.revision), state.sourceHash, workingSource, -1, -1);
-        if (!edit.ok) {
-            log("[WORLDPROJECT] could not load working script into editor: " + edit.reason);
-            return false;
-        }
         event("code_editor.script.external_buffer.loaded", projectId,
               {{"world_id", projectId}, {"script_id", found->scriptId},
                {"working_hash", workingHash}, {"stored_hash", found->sourceSha256},
-               {"buffer_hash", edit.state.sourceHash}});
+               {"buffer_hash", workingHash}});
     }
     log("[WORLDPROJECT] opened script " + found->scriptId +
```

### docs/specs/creator-tools/script-file-actions.md

```diff
--- before/docs/specs/creator-tools/script-file-actions.md
+++ after/docs/specs/creator-tools/script-file-actions.md
@@ -44,7 +44,8 @@
 When a project script is opened in the in-game editor, the editable working
 file is displayed if it differs from the stored project revision. The editor
-keeps the stored revision as its save base and marks the external text as
-unsaved until it is committed. Opening a script never overwrites the working
-file. Invalid or oversized text is reported without replacing the buffer.
+keeps the stored revision as its project save base and the working text as its
+local edit baseline. Loading a working file does not create an unsaved local
+edit. Opening a script never overwrites the working file. Invalid or oversized
+text is reported without replacing the buffer.
 
 The opening event identifies the stored hash. A
@@ -105,2 +106,10 @@
 filesystem work and introduce another change owner. Preserve the independent
 server scanner and limit the new editor check to the open document.
+
+Decision 2026-12-27, issue-f4dc28f20d1c. Load working text as the local
+baseline while retaining the stored project save revision. This allows repeated
+opens and subsequent disk refreshes while preserving real unsaved local edits.
+
+A blocked open due to genuine local edits shows a notification even when the
+code editor is closed, with code_editor.script.document.rejected recording
+unsaved_buffer. Save or undo the local edits before switching documents.
```
