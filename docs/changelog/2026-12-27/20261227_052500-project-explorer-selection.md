# Select project explorer rows and show hover borders

- Session ID: work-cabbbfe8cc13
- Owner: codex-object-selection
- Status: implemented and runtime routing verified, visual review open

## Requested behavior

Select all visible explorer rows, including ServerScriptService scripts, with
the existing blue selection highlight. Show a configurable 2-pixel border on
the hovered row.

## Decision record

- Problem and evidence: project script clicks previously only expanded sections or opened scripts on double-click. The world-object rows owned the blue highlight.
- Considered treating scripts as spatial objects. Rejected because scripts have no world transform.
- Considered using a fixed hover color. Rejected because the request requires configurable color.
- Chosen: keep project-row selection separate from spatial selection and reuse the existing row-selected styling and GUI layout colors.
- Why: this preserves world editing operations and gives project rows the same feedback.
- Falsifiable check: a script click selects its stable key and hover entry and exit report the matching row.
- Design decision: docs/specs/creator-tools/code-editor.md, R-CODE-EXPLORER-SELECTION-01, ctx-84eb28212325.

## Validation

- Build request build-request-7b52eb77b1f4 published generation 1630.
- Postmortem .dev/build-timings/game-dll-20261227T051627137354Z-911784.json records 113.645 s total and 85.755 s for map-editor.cpp.
- Headless isolated run 20261227_051859, DLL SHA 0283f58624e21d5f3f75f74339f89621b026c5fdc4bb53710c6a56f0753235a2.
- Client journal logs/2026-12-27/20261227_051859/client-01/events.jsonl: hover seq 10076, script selected seq 10478, hover exit seq 12642, service selected seq 13186.
- The isolated run was stopped. Visual appearance and human acceptance remain unverified.
- Issue issue-0211d7a1c5bf remains open for visual review.

## Changed lines

The following zero-context diffs quote the changed lines. Hunk headers give
the original and new line numbers. Existing unrelated edits are excluded.

### src/mapeditor/map-editor.cpp

```diff
@@ -200,0 +202,14 @@ std::string explorerLastScript;
+// R-CODE-EXPLORER-SELECTION-01: project rows have no world transform.
+std::vector<ProjectRow> explorerSelection;
+std::string explorerAnchor;
+std::string explorerHover;
+std::string projectRowIdentity(const ProjectRow& row)
+{
+    return std::to_string(static_cast<int>(row.kind)) + ":" + row.key;
+}
+bool projectRowSelected(const ProjectRow& row)
+{
+    const std::string id = projectRowIdentity(row);
+    return std::any_of(explorerSelection.begin(), explorerSelection.end(),
+        [&](const ProjectRow& selected) { return projectRowIdentity(selected) == id; });
+}
@@ -222,0 +238,2 @@ std::vector<ProjectRow> projectExplorerRows(bool& showWorld)
+        explorerSelection.clear();
+        explorerAnchor.clear();
@@ -912,0 +930,2 @@ void MapEditor::clearSelection()
+    explorerSelection.clear();
+    explorerAnchor.clear();
@@ -919,0 +939,2 @@ void MapEditor::selectOnly(const EditorObjectRef& ref)
+    explorerSelection.clear();
+    explorerAnchor.clear();
@@ -12645 +12666,6 @@ void MapEditor::updateInput(GLFWwindow* window, float dt)
-            if (item.expandable) {
+            const bool ctrl = InputRouter::keyDown(GLFW_KEY_LEFT_CONTROL) ||
+                              InputRouter::keyDown(GLFW_KEY_RIGHT_CONTROL);
+            const bool shift = InputRouter::keyDown(GLFW_KEY_LEFT_SHIFT) ||
+                               InputRouter::keyDown(GLFW_KEY_RIGHT_SHIFT);
+            const float rowLeft = screenWidth() - MapEditorConfig::instance().data().outlinerWidth + 12.0f;
+            if (item.expandable && screenCursor.x < rowLeft + item.depth * 14.0f + 26.0f) {
@@ -12647,5 +12673,37 @@ void MapEditor::updateInput(GLFWwindow* window, float dt)
-            } else if (item.kind == ProjectRowKind::Script) {
-                if (explorerLastScript == item.key && now - explorerLastClick < 0.4)
-                    openWorldProjectScript(explorerProjectId(), item.key);
-                explorerLastScript = item.key;
-                explorerLastClick = now;
+            } else {
+                auto previous = explorerSelection;
+                const std::string anchor = explorerAnchor;
+                clearSelection();
+                const std::string id = projectRowIdentity(item);
+                if (shift && !anchor.empty()) {
+                    int anchorRow = -1;
+                    for (size_t i = 0; i < rows.size(); ++i)
+                        if (projectRowIdentity(rows[i]) == anchor) anchorRow = (int)i;
+                    if (anchorRow >= 0) {
+                        const int lo = std::min(anchorRow, projectRow);
+                        const int hi = std::max(anchorRow, projectRow);
+                        explorerSelection.assign(rows.begin() + lo, rows.begin() + hi + 1);
+                        explorerAnchor = anchor;
+                    }
+                }
+                if (explorerSelection.empty()) {
+                    if (ctrl) {
+                        explorerSelection = std::move(previous);
+                        auto it = std::find_if(explorerSelection.begin(), explorerSelection.end(),
+                            [&](const ProjectRow& row) { return projectRowIdentity(row) == id; });
+                        if (it == explorerSelection.end()) explorerSelection.push_back(item);
+                        else explorerSelection.erase(it);
+                    } else explorerSelection.push_back(item);
+                    explorerAnchor = id;
+                }
+                StructuredLogger::instance().writeEvent(
+                    StructuredCategory::World, StructuredLevel::Important,
+                    "map-editor.explorer.selection", item.key, "project explorer selection changed", 0,
+                    {{"kind", (int)item.kind}, {"key", item.key}, {"selected", projectRowSelected(item)},
+                     {"count", explorerSelection.size()}}, __FILE__, __LINE__, __FUNCTION__);
+                if (item.kind == ProjectRowKind::Script) {
+                    if (explorerLastScript == item.key && now - explorerLastClick < 0.4)
+                        openWorldProjectScript(explorerProjectId(), item.key);
+                    explorerLastScript = item.key;
+                    explorerLastClick = now;
+                } else explorerLastScript.clear();
@@ -12667,0 +12726,2 @@ void MapEditor::updateInput(GLFWwindow* window, float dt)
+                explorerSelection.clear();
+                explorerAnchor.clear();
@@ -18357,0 +18418,27 @@ void MapEditor::renderUI(GLFWwindow* window)
+    const glm::vec2 listCursor = cursorScreen(nullptr, mMouseX, mMouseY);
+    int hoveredRow = -1;
+    if (!explorerMenu && listCursor.x >= listRect.x && listCursor.x < listRect.x + listRect.w - scrollbarSpace &&
+        listCursor.y >= listY && listCursor.y < listY + listH) {
+        const int candidate = (int)std::floor((listCursor.y - listY + mOutlinerScroll.scrollY) / cfg.rowHeight);
+        if (candidate >= 0 && candidate < totalRows) hoveredRow = candidate;
+    }
+    std::string hoverKey;
+    if (hoveredRow >= 0 && hoveredRow < projectRowCount)
+        hoverKey = projectRowIdentity(projectRows[(size_t)hoveredRow]);
+    if (hoverKey != explorerHover) {
+        explorerHover = hoverKey;
+        StructuredLogger::instance().writeEvent(
+            StructuredCategory::World, StructuredLevel::Important,
+            "map-editor.explorer.hover", hoverKey, "project explorer hover changed", 0,
+            {{"key", hoverKey}}, __FILE__, __LINE__, __FUNCTION__);
+    }
+    auto drawHoverBorder = [&](int row, float rowY) {
+        if (row != hoveredRow) return;
+        const UIRect r{px + 8.0f, rowY, listRect.w - scrollbarSpace - 8.0f, cfg.rowHeight - 2.0f};
+        const glm::vec4 color = outlineOf("map-editor.row-hover", {0.55f, 0.80f, 1.0f, 1.0f});
+        const float thickness = 2.0f;
+        uiDrawRect({r.x, r.y, r.w, thickness}, color, "map-editor-hover-top");
+        uiDrawRect({r.x, r.y + r.h - thickness, r.w, thickness}, color, "map-editor-hover-bottom");
+        uiDrawRect({r.x, r.y + thickness, thickness, r.h - 2 * thickness}, color, "map-editor-hover-left");
+        uiDrawRect({r.x + r.w - thickness, r.y + thickness, thickness, r.h - 2 * thickness}, color, "map-editor-hover-right");
+    };
@@ -18362,0 +18450,6 @@ void MapEditor::renderUI(GLFWwindow* window)
+            if (projectRowSelected(item)) {
+                const UIRect rect{px + 8.0f, rowY, listRect.w - scrollbarSpace - 8.0f, cfg.rowHeight - 2.0f};
+                uiDrawRect(rect, bgOf("map-editor.row-selected", {0.24f, 0.42f, 0.68f, 0.9f}), "map-editor-row-selected");
+                uiDrawRectOutline(rect, outlineOf("map-editor.row-selected", {0.65f, 0.85f, 1.0f, 1.0f}), "map-editor-row-selected-outline");
+            }
+            drawHoverBorder(row, rowY);
@@ -18380,0 +18474 @@ void MapEditor::renderUI(GLFWwindow* window)
+        drawHoverBorder(row, rowY);
@@ -18626 +18720,19 @@ void MapEditor::renderUI(GLFWwindow* window)
-    if (mSelection.empty()) {
+    if (!explorerSelection.empty()) {
+        const ProjectRow& selected = explorerSelection.back();
+        uiDrawText(("SELECTED  " + selected.label).c_str(), px + 10.0f, propY + 8.0f, cfg.rowScale, text);
+        uiDrawText(("Project  " + explorerProjectId()).c_str(), px + 10.0f, propY + 32.0f, cfg.rowScale, dim);
+        if (explorerSelection.size() > 1)
+            uiDrawText((std::to_string(explorerSelection.size()) + " rows selected").c_str(),
+                px + 10.0f, propY + 56.0f, cfg.rowScale, dim);
+        if (selected.kind == ProjectRowKind::Script) {
+            for (const auto& script : explorerScripts) {
+                if (script.scriptId != selected.key) continue;
+                uiDrawText(("Path  " + script.path).c_str(), px + 10.0f, propY + 56.0f, cfg.rowScale, dim);
+                uiDrawText(("Context  " + script.context).c_str(), px + 10.0f, propY + 80.0f, cfg.rowScale, dim);
+                if (uiButton(window, "Open Script", {px + 10.0f, propY + 108.0f, 110.0f, 22.0f},
+                    {0.16f, 0.28f, 0.40f, 0.95f}, "mapeditor_open_project_script").clicked)
+                    openWorldProjectScript(explorerProjectId(), selected.key);
+                break;
+            }
+        }
+    } else if (mSelection.empty()) {
```

### config/gui/map-editor.json

```diff
diff --git a/config/gui/map-editor.json b/config/gui/map-editor.json
index 0592d25a9..dcd2b9806 100644
--- a/config/gui/map-editor.json
+++ b/config/gui/map-editor.json
@@ -179,0 +180,5 @@
+    {
+      "id": "map-editor.row-hover",
+      "type": "panel",
+      "outlineColor": [0.55, 0.8, 1.0, 1.0]
+    },
```

### docs/specs/creator-tools/code-editor.md

```diff
diff --git a/docs/specs/creator-tools/code-editor.md b/docs/specs/creator-tools/code-editor.md
index 49acd1930..2b9e39d0b 100644
--- a/docs/specs/creator-tools/code-editor.md
+++ b/docs/specs/creator-tools/code-editor.md
@@ -358,0 +359,32 @@ sample.
+#### R-CODE-EXPLORER-SELECTION-01 — Explorer selection and hover (2026-12-27)
+
+Every visible project, service, section and script row can be selected.
+Click the row to select it with the same blue highlight used for world objects.
+Click the disclosure control to expand or collapse a section. Double-click a
+script to open it in the shared code editor. Selecting a project row clears
+world-object selection, and selecting a world object clears project selection.
+The inspector identifies the selected project row and shows script metadata
+when a script is selected. Hovering any explorer row draws a 2-pixel border
+around the row. Its color is configurable through the map-editor GUI layout.
+The border follows the same row hit area used for selection and disappears
+when the pointer leaves. Selection remains visible while hovering.
+
+Proof events are map-editor.explorer.selection and
+map-editor.explorer.hover (on changes only). The selection event identifies
+the row kind and key. The hover event identifies the same row, or an empty
+key on exit. A bad result is a selected row without its highlight or a
+hover event for a different row than the border. Verify script selection,
+opening, section expansion, world selection and hover entry/exit in the
+running editor. Runtime and human visual acceptance remain open until observed.
+
+Decision log: 2026-12-27, user request in context
+ctx-84eb28212325. Reuse the existing
+outliner highlight and layout color so all rows share interaction feedback.
+
+Runtime evidence: isolated run 20261227_051859, generation 1630, client journal
+logs/2026-12-27/20261227_051859/client-01/events.jsonl. The script hover
+and selection appeared at sequences 10076 and 10478, hover exit at 12642,
+and service selection at 13186. This headless run verifies event routing.
+Visual appearance and human acceptance remain open. Evidence is linked to
+issue-0211d7a1c5bf.
+
```

### docs/issues/bug/20261227-project-explorer-rows-cannot-be-selected-issue-0211d7a1c5bf.md

No prior text. Added the generated issue record.

```diff
@@ -0,0 +1,32 @@
+# issue-0211d7a1c5bf: Project explorer rows cannot be selected
+
+## Human report (verbatim, immutable)
+
+> can u make it so i can select all things here, all get the slect thing liek blue box, bc i cant for the scritps in severrscriptsreveice
+> 
+> also mouse is over it = a 2px  configurable color border around it, so that is what it knows ur hovering over and u know that ur hovering over it
+
+
+## Attempt
+
+### 2026-12-27T05:15:22.309Z — codex-object-selection
+
+Source: build (build-request-7b52eb77b1f4:requested)
+Hypothesis: Verify project explorer selection and hover
+Result: unknown
+Files: src/mapeditor/map-editor.cpp, config/gui/map-editor.json
+Build: build-request-7b52eb77b1f4 generation=0
+Run: 
+Next: wait for build approval and publish
+
+## Agent suggestion
+
+### 2026-12-27T05:18:39.203Z — codex-object-selection
+
+Build request build-request-7b52eb77b1f4 published generation 1630. Attempt game-dll-20261227T051627137354Z-911784 took 113.645 s, map-editor.cpp compile 85.755 s, link 15.223 s, seal-to-start 65.202 s. Largest measured cost was changed-source preflight/compilation; retain one-TU scope. Postmortem .dev/build-timings/game-dll-20261227T051627137354Z-911784.json. Runtime selection and hover verification pending.
+
+## Agent suggestion
+
+### 2026-12-27T05:21:04.437Z — codex-object-selection
+
+Runtime proof: isolated headless run 20261227_051859 pinned generation 1630, DLL SHA 0283f58624e21d5f3f75f74339f89621b026c5fdc4bb53710c6a56f0753235a2. Client journal logs/2026-12-27/20261227_051859/client-01/events.jsonl seq 10076 hovered script attach_child_26d175de4a24cdd28835a97385ef20ce, seq 10478 selected=true count=1 for that script, seq 12642 hover key empty on exit, seq 13186 selected server service. The run was stopped after proof. Visual appearance and human acceptance remain unverified.
```

### docs/issues/README.md

The generated index added this issue row at line 15. Other regenerated rows reflect shared issue activity.

```diff
+| issue-0211d7a1c5bf | new | bug | normal | - | Project explorer script rows open on double click but lack selection and hover feedback. | bug/20261227-project-explorer-rows-cannot-be-selected-issue-0211d7a1c5bf.md |
```
