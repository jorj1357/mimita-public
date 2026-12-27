# Code editor line selection and ImGuiColorTextEdit reference

Session codex-editor-reference, issue-0990ca8d4556.

Double-click selects a whole line. Dragging the second click extends the
selection by complete lines in either direction. Ctrl+/ toggles Luau line
comments on the current line or selection. The credits include the upstream
repository, pinned revision and MIT notice.

## Changed files

| Path | Change |
| --- | --- |
| `src/luau/luau-code-editor.cpp` | Line-numbered before/after diff below |
| `docs/specs/creator-tools/code-editor.md` | Line-numbered before/after diff below |
| `CREDITS-AND-INSPIRATION.md` | Line-numbered before/after diff below |

# Decision record

- Problem: The requested line-selection and comment gestures were missing from the editor.
- Rejected alternative: Embedding the upstream widget was rejected because MiMITA already owns its rendering, selection, clipboard and undo.
- Chosen option: Adapt the reference's line-selection mode within the existing editor and implement Luau line-comment toggling there.
- Why this option: It retains the shared buffer and undo paths while matching the requested gestures.
- Falsifiable check: Double-click and drag in both directions and check whole-line bounds; toggle two lines twice and check that the original byte length returns.
- Decision log: docs/specs/creator-tools/code-editor.md, R-EDITOR-LINE-01.

## Evidence and review

- Generation 1642, SHA 690c66b6d664122a6cec8228083cb1e6584160d3167ee14960b956888ca7f930. Build game-dll-20261227T154704226836Z-16c56d succeeded in approximately 108 s. Postmortem .dev/build-timings/game-dll-20261227T154704226836Z-16c56d.json.
- Live isolated run 20261227_154927, logs/2026-12-27/20261227_154927/client-01/events.jsonl. Double-click selected bytes 0–19 and 19–32. Both drag directions selected 0–32 across two visible lines. Two-line commenting changed 20 bytes to 26 and uncommenting restored 20. Evidence evidence-54f0221697fa and task-proof-df82924ce5c3 verified. The isolated run was stopped.
- Generation 1639 exposed an incorrect first-line boundary; generation 1642 contains the correction. An earlier build also encountered an unrelated missing include, repaired by its owner.
- The operating-system cursor and human feel of the gestures remain subject to human review. Build success and journal evidence are separate from human acceptance.
- Build pressure was recorded in issue-0c270b9799f5. Coordination tools updated issue and index records.

## Exact file changes

Diffs compare the start-of-session snapshots with the current files, preserving
pre-existing edits. Hunk headers give original and updated line numbers.

### src/luau/luau-code-editor.cpp

```diff
--- before/src/luau/luau-code-editor.cpp
+++ after/src/luau/luau-code-editor.cpp
@@ -65,4 +65,10 @@
 bool gMouseWasDown = false;
 int gMouseAnchor = 0;
+bool gMouseLineSelecting = false;
+int gLineAnchorStart = 0;
+int gLineAnchorEnd = 0;
+double gLastClickTime = -1.0;
+double gLastClickX = 0.0;
+double gLastClickY = 0.0;
 UIScrollState gSourceScroll;
 float gTextZoom = 1.0f;
@@ -337,5 +343,5 @@
 {
     position = std::clamp(position, 0, static_cast<int>(gSource.size()));
-    const std::size_t lineStart = position == 0 ? 0 :
+    const std::size_t lineStart = position == 0 ? std::string::npos :
         gSource.rfind('\n', static_cast<std::size_t>(position - 1));
     const int start = lineStart == std::string::npos
@@ -344,4 +350,97 @@
     return {start, lineEnd == std::string::npos
         ? static_cast<int>(gSource.size()) : static_cast<int>(lineEnd)};
+}
+
+// R-EDITOR-LINE-01: include the line ending in whole-line selections.
+std::pair<int, int> wholeLineBounds(int position)
+{
+    const auto bounds = lineBounds(position);
+    const int end = bounds.second < static_cast<int>(gSource.size())
+        ? bounds.second + 1 : bounds.second;
+    return {bounds.first, end};
+}
+
+bool toggleLineComments()
+{
+    const bool selected = hasSelection();
+    const auto selection = selected ? selectionBounds() : std::pair<int, int>{gCursor, gCursor};
+    const bool backward = selected && gCursor < gSelection;
+    const int first = lineBounds(selection.first).first;
+    const int last = lineBounds(selected ? selection.second - 1 : gCursor).first;
+    struct Edit { int position; int remove; std::string insert; };
+    struct Line { int indent; bool commented; bool blank; };
+    std::vector<Line> lines;
+    bool allCommented = true;
+    for (int start = first; start <= last;) {
+        const auto bounds = lineBounds(start);
+        int indent = start;
+        while (indent < bounds.second && (gSource[indent] == ' ' || gSource[indent] == '	')) ++indent;
+        const bool blank = indent == bounds.second;
+        bool commented = indent + 1 < bounds.second && gSource.compare(indent, 2, "--") == 0;
+        if (commented && indent + 2 < bounds.second && gSource[indent + 2] == '[') {
+            int bracket = indent + 3;
+            while (bracket < bounds.second && gSource[bracket] == '=') ++bracket;
+            if (bracket < bounds.second && gSource[bracket] == '[') commented = false;
+        }
+        lines.push_back({indent, commented, blank});
+        if (!blank && !commented) allCommented = false;
+        if (bounds.second >= static_cast<int>(gSource.size())) break;
+        start = bounds.second + 1;
+    }
+    const bool singleBlank = lines.size() == 1 && lines.front().blank;
+    if (singleBlank) allCommented = false;
+    std::vector<Edit> edits;
+    int delta = 0;
+    for (const auto& line : lines) {
+        if (line.blank && !singleBlank) continue;
+        if (allCommented) {
+            if (!line.commented) continue;
+            const int count = line.indent + 2 < static_cast<int>(gSource.size()) &&
+                gSource[line.indent + 2] == ' ' ? 3 : 2;
+            edits.push_back({line.indent, count, ""});
+            delta -= count;
+        } else if (!line.commented) {
+            edits.push_back({line.indent, 0, "-- "});
+            delta += 3;
+        }
+    }
+    if (edits.empty()) return false;
+    if (static_cast<long long>(gSource.size()) + delta > static_cast<long long>(kSourceLimit)) {
+        gStatus = "Source limit reached (256 KiB).";
+        return false;
+    }
+    const int rangeEnd = wholeLineBounds(last).second;
+    int nextCursor = gCursor;
+    if (!selected) {
+        int shift = 0;
+        for (const auto& edit : edits) {
+            if (gCursor >= edit.position + edit.remove) {
+                shift += static_cast<int>(edit.insert.size()) - edit.remove;
+            } else if (gCursor >= edit.position) {
+                nextCursor = edit.position + static_cast<int>(edit.insert.size());
+                break;
+            }
+        }
+        nextCursor += shift;
+    }
+    pushUndo();
+    for (auto it = edits.rbegin(); it != edits.rend(); ++it)
+        gSource.replace(static_cast<std::size_t>(it->position), static_cast<std::size_t>(it->remove), it->insert);
+    if (selected) {
+        gSelection = backward ? rangeEnd + delta : first;
+        gCursor = backward ? first : rangeEnd + delta;
+    } else {
+        gCursor = std::clamp(nextCursor, 0, static_cast<int>(gSource.size()));
+        gSelection = -1;
+    }
+    ++gBufferRevision;
+    gDesiredColumn = -1;
+    gRevealCaret = true;
+    gStatus = gProjectId.empty() ? "Unsaved scratch buffer." : "Unsaved project script " + gScriptId + ".";
+    emit("code_editor.view.comment", "R-EDITOR-LINE-01",
+         {{"buffer_id", gBufferId}, {"action", allCommented ? "uncomment" : "comment"},
+          {"line_count", lines.size()}, {"before_bytes", static_cast<long long>(gSource.size()) - delta},
+          {"after_bytes", gSource.size()}});
+    return true;
 }
 
@@ -762,4 +861,6 @@
     gMouseSelecting = false;
     gMouseWasDown = false;
+    gMouseLineSelecting = false;
+    gLastClickTime = -1.0;
     UiInputOwnership::instance().endPointerCapture("code-editor.source");
     if (gPlaytestCursorOwned) {
@@ -840,5 +941,6 @@
     }
     gRevealCaret = true;
-    const bool ctrl = (mods & GLFW_MOD_CONTROL) != 0;
+    const bool ctrl = (mods & GLFW_MOD_CONTROL) != 0 ||
+        InputRouter::keyDown(GLFW_KEY_LEFT_CONTROL) || InputRouter::keyDown(GLFW_KEY_RIGHT_CONTROL);
     const bool shift = (mods & GLFW_MOD_SHIFT) != 0;
     if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
@@ -855,4 +957,7 @@
         case GLFW_KEY_KP_ENTER:
             run();
+            return true;
+        case GLFW_KEY_SLASH:
+            toggleLineComments();
             return true;
         case GLFW_KEY_A:
@@ -1093,7 +1198,25 @@
         UISys::gMouseClickEdge = false;
         UISys::gMouseClickEdgeFramesRemaining = 0;
+        const double now = glfwGetTime();
+        const double dx = screenX - gLastClickX;
+        const double dy = screenY - gLastClickY;
+        const bool doubleClick = gLastClickTime >= 0.0 && now - gLastClickTime <= 0.35 &&
+            dx * dx + dy * dy <= 25.0;
         gCursor = indexAtPointer();
         gMouseAnchor = gCursor;
         gSelection = -1;
+        gMouseLineSelecting = doubleClick;
+        if (doubleClick) {
+            const auto line = wholeLineBounds(gCursor);
+            gLineAnchorStart = line.first;
+            gLineAnchorEnd = line.second;
+            gSelection = line.first;
+            gCursor = line.second;
+            gLastClickTime = -1.0;
+        } else {
+            gLastClickTime = now;
+            gLastClickX = screenX;
+            gLastClickY = screenY;
+        }
         gMouseSelecting = true;
         gFocused = true;
@@ -1101,8 +1224,18 @@
         gDesiredColumn = -1;
         UiInputOwnership::instance().beginPointerCapture("code-editor.source");
-        reportSelection("click");
+        reportSelection(doubleClick ? "line_select" : "click");
     } else if (gMouseSelecting && mouseDown) {
         const int index = indexAtPointer();
-        if (index != gCursor) {
+        if (gMouseLineSelecting) {
+            const auto line = wholeLineBounds(index);
+            const int anchor = line.first < gLineAnchorStart ? gLineAnchorEnd : gLineAnchorStart;
+            const int cursor = line.first < gLineAnchorStart ? line.first : line.second;
+            if (gSelection != anchor || gCursor != cursor) {
+                gSelection = anchor;
+                gCursor = cursor;
+                gRevealCaret = false;
+                reportSelection("line_drag");
+            }
+        } else if (index != gCursor) {
             gCursor = index;
             gSelection = gMouseAnchor;
@@ -1113,4 +1246,5 @@
     if (gMouseSelecting && !mouseDown) {
         gMouseSelecting = false;
+        gMouseLineSelecting = false;
         UiInputOwnership::instance().endPointerCapture("code-editor.source");
     }
```

### docs/specs/creator-tools/code-editor.md

```diff
--- before/docs/specs/creator-tools/code-editor.md
+++ after/docs/specs/creator-tools/code-editor.md
@@ -722,2 +722,29 @@
 clipboard owners and add visible selection because keyboard selection already
 exists in the editor.
+
+### R-EDITOR-LINE-01 — Whole-line selection and comments
+
+Double-click selects the complete source line, including its newline when
+present. Holding the second click and dragging extends selection by whole
+lines in either direction, retaining the initial line. A single click and
+drag retains character selection. Ctrl+/ toggles Luau line comments on the
+caret line or all selected lines. Preserve indentation and apply the operation
+as one undo step. A selection ending at the start of the next line excludes
+that next line.
+
+Existing owners / reuse map: the code editor owns selection, buffer revisions
+and undo. Adapt ImGuiColorTextEdit's line-selection mode to the existing
+byte offsets and rendering. Its reference and MIT notice are recorded in
+CREDITS-AND-INSPIRATION.md.
+
+Good evidence includes code_editor.view.selection with line_select and
+line_drag bounds, and code_editor.view.comment with action, line count and
+before/after byte lengths. Check upward and downward drags, selection of the
+last line, indentation, mixed comments and undo. Bad behavior includes a
+partial line on a line drag, changing an unselected next line, or losing
+indentation.
+
+Decision log 2026-12-27 — issue-0990ca8d4556, ctx-bdf5dfa1fc76. Adapt the
+reference's line-selection mode, with double-click selecting lines as
+requested. Toggle mixed selections by commenting only uncommented nonblank
+lines; uncomment when all nonblank lines are commented.
```

### CREDITS-AND-INSPIRATION.md

```diff
--- before/CREDITS-AND-INSPIRATION.md
+++ after/CREDITS-AND-INSPIRATION.md
@@ -105,2 +105,36 @@
 SOFTWARE.
 ``` 
+
+## Code editor — ImGuiColorTextEdit
+
+[ImGuiColorTextEdit](https://github.com/BalazsJako/ImGuiColorTextEdit) by
+BalazsJako is the MIT-licensed reference for MiMITA's line-selection mode and
+drag behavior. Reference commit `ca2f9f1462e3b60e56351bc466acda448c5ea50d`.
+MiMITA uses its own rendering and buffer integration and selects a line on
+double-click as requested.
+
+Upstream [MIT license](https://github.com/BalazsJako/ImGuiColorTextEdit/blob/master/LICENSE)
+
+```text
+MIT License
+
+Copyright (c) 2017 BalazsJako
+
+Permission is hereby granted, free of charge, to any person obtaining a copy
+of this software and associated documentation files (the "Software"), to deal
+in the Software without restriction, including without limitation the rights
+to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
+copies of the Software, and to permit persons to whom the Software is
+furnished to do so, subject to the following conditions
+
+The above copyright notice and this permission notice shall be included in all
+copies or substantial portions of the Software.
+
+THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
+IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
+FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
+AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
+LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
+OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
+SOFTWARE.
+```
```
