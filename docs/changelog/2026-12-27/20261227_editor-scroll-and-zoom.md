# In-game code editor zoom and scrolling

Session ID: work-658b73c02f3b
Agent: codex-editor-scroll

Added text zoom buttons and document navigation to the in-game code editor. Wheel input follows the hovered shared scroll region. Page Up and Page Down move the viewport and editor caret. Home and End go to the document boundaries in the editor and the scroll boundaries in shared scroll regions.

## Changed files

| Path | Change |
| --- | --- |
| `src/luau/luau-code-editor.cpp` | See the line-numbered diff below |
| `src/gui/ui-system-buttons.cpp` | See the line-numbered diff below |
| `src/input/input-commands.cpp` | See the line-numbered diff below |
| `src/game/game-input-module.cpp` | See the line-numbered diff below |
| `src/gui/ui-scroll-navigation.h` | See the line-numbered diff below |
| `config/gui/code-editor.json` | See the line-numbered diff below |
| `docs/specs/gui/guiv2.md` | See the line-numbered diff below |
| `docs/specs/creator-tools/code-editor.md` | See the line-numbered diff below |
| `docs/architecture/naming/canonical-names.md` | See the line-numbered diff below |

# Decision record

### Shared scrolling and editor viewport

- Problem: The editor kept its own top-line state and shared scroll regions lacked keyboard navigation. Live inspection showed that game input also has a separate dispatch path.
- Rejected alternative: Implement navigation separately in each editor widget, rejected because shared scroll regions would diverge.
- Chosen option: Route hovered keyboard navigation through the shared scroll state and dispatch through both input paths.
- Why this option: The viewport has one owner and the editor can reveal its caret independently of wheel scrolling.
- Falsifiable check: In a pinned live run, Home and End reach the exact boundaries, page keys change the viewport, and zoom buttons change and restore the text scale.
- Decision log: docs/specs/creator-tools/code-editor.md and docs/specs/gui/guiv2.md.

## Evidence

- Game DLL generation 1634, SHA c576475e1d5480301f8c1508c5384b0874bae4fca455bfddd1588c093b0b97d6. Build attempt game-dll-20261227T060921757077Z-e6e212 succeeded in 25.797 seconds. Postmortem .dev/build-timings/game-dll-20261227T060921757077Z-e6e212.json.
- Live runs 20261227_061013 and 20261227_061130 at 1024x768 and 1594x1067. Journals logs/2026-12-27/<run>/client-01/events.jsonl show zoom 1.0 to 1.1 to 1.0, wheel scrolling in both directions, editor boundary and page navigation, and shared panel navigation. Page viewport movement was 312.89 and 434.70 pixels respectively.
- Runtime proofs were verified through the coordination tool. Agent-owned test runs were stopped. Human visual acceptance remains open.
- Custom notification and avatar dropdown handlers remain separate from the shared scroll widget and were not migrated.
- Feature issue b7b4ca26b60b and build-friction issue 951993dbe683 track the feature and an unintended cold EXE build triggered by the train command.

## File changes

The following diffs show exact changed text and line ranges. The code-editor specification had pre-existing user changes, which were preserved. Issue records and indexes were updated by the coordination tools.

### src/luau/luau-code-editor.cpp

```diff
--- before/src/luau/luau-code-editor.cpp
+++ after/src/luau/luau-code-editor.cpp
@@ -7,2 +7,3 @@
 #include "gui/ui-system.h"
+#include "gui/ui-input-ownership.h"
 #include "luau/luau-runtime.h"
@@ -59,3 +60,10 @@
 int gSelection = -1;
-int gTopLine = 0;
+UIScrollState gSourceScroll;
+float gTextZoom = 1.0f;
+int gVisibleLines = 1;
+float gLineHeight = 1.0f;
+bool gRevealCaret = true;
+int gNavigationKey = 0;
+int gNavigationCursorBefore = 0;
+float gNavigationScrollBefore = 0.0f;
 int gDesiredColumn = -1;
@@ -301,2 +309,3 @@
     deleteSelection();
+    gRevealCaret = true;
     gSource.insert(static_cast<std::size_t>(gCursor), normalized);
@@ -346,9 +355,21 @@
 
-void ensureCursorVisible(int visibleLines)
-{
-    const int line = currentLine();
-    if (line < gTopLine) gTopLine = line;
-    else if (line >= gTopLine + visibleLines)
-        gTopLine = line - visibleLines + 1;
-    gTopLine = std::clamp(gTopLine, 0, std::max(0, lineCount() - 1));
+void ensureCursorVisible(float lineHeight, float viewportHeight, float padding)
+{
+    if (!gRevealCaret) return;
+    if (gCursor == 0) {
+        gSourceScroll.scrollY = 0.0f;
+        gRevealCaret = false;
+        return;
+    }
+    if (gCursor == static_cast<int>(gSource.size())) {
+        gSourceScroll.scrollY = std::max(0.0f, lineCount() * lineHeight + 2 * padding - viewportHeight);
+        gRevealCaret = false;
+        return;
+    }
+    const float top = padding + currentLine() * lineHeight;
+    if (top < gSourceScroll.scrollY)
+        gSourceScroll.scrollY = top;
+    else if (top + lineHeight > gSourceScroll.scrollY + viewportHeight)
+        gSourceScroll.scrollY = top + lineHeight - viewportHeight;
+    gRevealCaret = false;
 }
@@ -359,2 +380,3 @@
     gCursor = std::clamp(destination, 0, static_cast<int>(gSource.size()));
+    gRevealCaret = true;
 }
@@ -365,7 +387,10 @@
     if (gDesiredColumn < 0) gDesiredColumn = gCursor - bounds.first;
-    const int line = currentLine() + delta;
-    if (line < 0 || line >= lineCount()) return;
+    const int line = std::clamp(currentLine() + delta, 0, lineCount() - 1);
     const int start = lineStartAt(line);
     const auto targetBounds = lineBounds(start);
-    moveCursor(std::min(start + gDesiredColumn, targetBounds.second), shift);
+    int destination = std::min(start + gDesiredColumn, targetBounds.second);
+    while (destination > start && destination < static_cast<int>(gSource.size()) &&
+           (static_cast<unsigned char>(gSource[destination]) & 0xC0) == 0x80)
+        --destination;
+    moveCursor(destination, shift);
 }
@@ -530,3 +555,4 @@
     gSelection = -1;
-    gTopLine = 0;
+    gSourceScroll = {};
+    gRevealCaret = true;
     gDesiredColumn = -1;
@@ -671,3 +697,4 @@
     gDesiredColumn = -1;
-    gTopLine = 0;
+    gSourceScroll = {};
+    gRevealCaret = true;
     ++gBufferRevision;
@@ -789,2 +816,9 @@
         return false;
+    if (key == GLFW_KEY_PAGE_UP || key == GLFW_KEY_PAGE_DOWN ||
+        key == GLFW_KEY_HOME || key == GLFW_KEY_END) {
+        gNavigationKey = key;
+        gNavigationCursorBefore = gCursor;
+        gNavigationScrollBefore = gSourceScroll.scrollY;
+    }
+    gRevealCaret = true;
     const bool ctrl = (mods & GLFW_MOD_CONTROL) != 0;
@@ -898,4 +932,16 @@
         return true;
+    case GLFW_KEY_PAGE_UP:
+    case GLFW_KEY_PAGE_DOWN: {
+        const int direction = key == GLFW_KEY_PAGE_UP ? -1 : 1;
+        const int first = std::max(0, static_cast<int>(gSourceScroll.scrollY / gLineHeight));
+        const int row = std::clamp(currentLine() - first, 0, gVisibleLines - 1);
+        const int nextFirst = std::clamp(first + direction * gVisibleLines,
+                                         0, std::max(0, lineCount() - gVisibleLines));
+        moveVertical(std::min(nextFirst + row, lineCount() - 1) - currentLine(), shift);
+        gSourceScroll.scrollY = nextFirst * gLineHeight;
+        gRevealCaret = false;
+        return true;
+    }
     case GLFW_KEY_HOME:
-        moveCursor(lineBounds(gCursor).first, shift);
+        moveCursor(0, shift);
         gDesiredColumn = -1;
@@ -903,3 +949,3 @@
     case GLFW_KEY_END:
-        moveCursor(lineBounds(gCursor).second, shift);
+        moveCursor(static_cast<int>(gSource.size()), shift);
         gDesiredColumn = -1;
@@ -923,3 +969,3 @@
         "code-editor.caret", "code-editor.status", "code-editor.run",
-        "code-editor.close", "code-editor.help",
+        "code-editor.close", "code-editor.help", "code-editor.zoom-in", "code-editor.zoom-out",
     };
@@ -937,3 +983,3 @@
                            "code-editor.run", "code-editor.close",
-                           "code-editor.help"}) {
+                           "code-editor.help", "code-editor.zoom-in", "code-editor.zoom-out"}) {
         if (fontOf(layout, id) <= 0.0f)
@@ -943,3 +989,3 @@
                            "code-editor.run", "code-editor.close",
-                           "code-editor.help"}) {
+                           "code-editor.help", "code-editor.zoom-in", "code-editor.zoom-out"}) {
         if (textOf(layout, id).empty())
@@ -967,4 +1013,6 @@
     const float scaleY = uiScreenH() / kDesignHeight;
-    const float lineHeight = sourceTextElement->lineHeight * scaleY;
-    const float sourceFont = fontOf(layout, "code-editor.source-text");
+    const float lineHeight = sourceTextElement->lineHeight * scaleY * gTextZoom;
+    gLineHeight = lineHeight;
+    const float sourceFont = fontOf(layout, "code-editor.source-text") * gTextZoom;
+    UiInputOwnership::instance().registerRegion("code-editor.panel", panel);
     uiDrawRect(panel, colorOf(layout, "code-editor.panel", false),
@@ -982,6 +1030,19 @@
 
-    const int visibleLines = std::max(1,
-        static_cast<int>((sourceRect.y + sourceRect.h - sourceTextRect.y) /
-                         lineHeight));
-    ensureCursorVisible(visibleLines);
+    // R-EDITOR-SCROLL-01: the shared scroll widget owns the viewport.
+    const float padding = std::max(0.0f, sourceTextRect.y - sourceRect.y);
+    gVisibleLines = std::max(1, static_cast<int>((sourceRect.h - 2 * padding) / lineHeight));
+    const int totalLines = lineCount();
+    const float contentHeight = totalLines * lineHeight + 2 * padding;
+    ensureCursorVisible(lineHeight, sourceRect.h, padding);
+    uiBeginScreenScrollArea(window, sourceRect, contentHeight, gSourceScroll);
+    if (gNavigationKey) {
+        emit("code_editor.view.navigate", "R-EDITOR-SCROLL-01",
+             {{"buffer_id", gBufferId}, {"key", gNavigationKey},
+              {"cursor_before", gNavigationCursorBefore}, {"cursor_after", gCursor},
+              {"scroll_before", gNavigationScrollBefore}, {"scroll_after", gSourceScroll.scrollY}});
+        gNavigationKey = 0;
+    }
+    const int firstLine = std::max(0, static_cast<int>(gSourceScroll.scrollY / lineHeight));
+    const float remainder = gSourceScroll.scrollY - firstLine * lineHeight;
+    const int visibleLines = std::max(1, static_cast<int>(sourceRect.h / lineHeight) + 2);
     refreshSyntaxSpans();
@@ -989,5 +1050,4 @@
     std::size_t coloredSpans = 0;
-    const int totalLines = lineCount();
-    for (int row = 0; row < visibleLines && gTopLine + row < totalLines; ++row) {
-        const int line = gTopLine + row;
+    for (int row = 0; row < visibleLines && firstLine + row < totalLines; ++row) {
+        const int line = firstLine + row;
         const int start = lineStartAt(line);
@@ -998,5 +1058,5 @@
         std::snprintf(number, sizeof(number), "%4d", line + 1);
-        const float y = sourceTextRect.y + row * lineHeight;
+        const float y = sourceTextRect.y + row * lineHeight - remainder;
         uiDrawText(number, lineNumberRect.x, y,
-            fontOf(layout, "code-editor.line-number"),
+            fontOf(layout, "code-editor.line-number") * gTextZoom,
             colorOf(layout, "code-editor.line-number", true));
@@ -1032,5 +1092,22 @@
                 uiMeasureText(prefix.c_str(), sourceFont);
-            uiDrawRect({cursorX, y, caretRect.w, caretRect.h},
+            uiDrawRect({cursorX, y, caretRect.w, caretRect.h * gTextZoom},
                 colorOf(layout, "code-editor.caret", false),
                 "code-editor-caret");
+        }
+    }
+
+    uiEndScreenScrollArea(sourceRect, contentHeight, gSourceScroll);
+
+    for (const char* id : {"code-editor.zoom-out", "code-editor.zoom-in"}) {
+        const UIRect rect = scaledRect(layout, id);
+        const std::string label = textOf(layout, id);
+        if (uiButton(window, label.c_str(), GuiCoordinateSystem::instance().screenToDesign(rect),
+                colorOf(layout, id, false), id, nullptr, nullptr, nullptr, nullptr,
+                fontOf(layout, id)).clicked) {
+            const float before = gTextZoom;
+            gTextZoom = std::clamp(gTextZoom + (std::string_view(id) == "code-editor.zoom-in"
+                ? 0.1f : -0.1f), 0.7f, 2.0f);
+            gSourceScroll.scrollY *= gTextZoom / before;
+            emit("code_editor.view.zoom", "R-EDITOR-SCROLL-01",
+                {{"buffer_id", gBufferId}, {"before", before}, {"after", gTextZoom}});
         }

```

### src/gui/ui-system-buttons.cpp

```diff
--- before/src/gui/ui-system-buttons.cpp
+++ after/src/gui/ui-system-buttons.cpp
@@ -1 +1,2 @@
+#include "gui/ui-scroll-navigation.h"
 #include "gui/ui-system.h"
@@ -215,2 +216,8 @@
 namespace {
+struct ScrollNavigation {
+    int key;
+    float x, y;
+    std::uint64_t frame;
+};
+std::vector<ScrollNavigation> gScrollNavigation;
 
@@ -291,3 +298,31 @@
     const bool hovered = UiInputOwnership::instance().scrollAreaHovered(win, fbArea);
-    if (!hovered || UISys::gScrollYOffset == 0.0) return;
+    const auto frame = UiInputOwnership::instance().frameSerial();
+    gScrollNavigation.erase(std::remove_if(gScrollNavigation.begin(), gScrollNavigation.end(),
+        [frame](const ScrollNavigation& nav) { return frame > nav.frame + 1; }),
+        gScrollNavigation.end());
+    if (!hovered) return;
+    const float maxScroll = std::max(0.0f, contentHeight - viewportHeight);
+    for (auto it = gScrollNavigation.begin(); it != gScrollNavigation.end();) {
+        if (it->x < fbArea.x || it->x > fbArea.x + fbArea.w ||
+            it->y < fbArea.y || it->y > fbArea.y + fbArea.h) {
+            ++it;
+            continue;
+        }
+        const int key = it->key;
+        it = gScrollNavigation.erase(it);
+        const float before = scroll.scrollY;
+        switch (key) {
+        case GLFW_KEY_PAGE_UP: scroll.scrollY -= viewportHeight; break;
+        case GLFW_KEY_PAGE_DOWN: scroll.scrollY += viewportHeight; break;
+        case GLFW_KEY_HOME: scroll.scrollY = 0.0f; break;
+        case GLFW_KEY_END: scroll.scrollY = maxScroll; break;
+        }
+        scroll.scrollY = std::clamp(scroll.scrollY, 0.0f, maxScroll);
+        StructuredLogger::instance().writeEvent(
+            StructuredCategory::Gui, StructuredLevel::Important,
+            "ui.scroll.navigation", "R-GUI-SCROLL-OWNERSHIP-01", "hovered scroll navigation", 0,
+            {{"key", key}, {"before", before}, {"after", scroll.scrollY}, {"max_scroll", maxScroll}},
+            __FILE__, __LINE__, __FUNCTION__);
+    }
+    if (UISys::gScrollYOffset == 0.0) return;
     const double delta = UISys::gScrollYOffset;
@@ -295,3 +330,2 @@
     const float before = scroll.scrollY;
-    const float maxScroll = std::max(0.0f, contentHeight - viewportHeight);
     scroll.scrollY = std::clamp(before - (float)(delta * 40.0f), 0.0f, maxScroll);
@@ -354,2 +388,18 @@
 } // namespace
+
+bool uiQueueScrollNavigation(GLFWwindow* win, int key, int mods)
+{
+    if (mods != 0 || (key != GLFW_KEY_PAGE_UP && key != GLFW_KEY_PAGE_DOWN &&
+                      key != GLFW_KEY_HOME && key != GLFW_KEY_END) ||
+        !UiInputOwnership::instance().scrollRegionHovered(win))
+        return false;
+    double x = 0.0, y = 0.0;
+    InputRouter::cursorPos(win, &x, &y);
+    double fx = x, fy = y;
+    GuiCoordinateSystem::instance().cursorWindowToScreen(x, y, fx, fy);
+    if (gScrollNavigation.size() < 32)
+        gScrollNavigation.push_back({key, static_cast<float>(fx), static_cast<float>(fy),
+            UiInputOwnership::instance().frameSerial()});
+    return true;
+}
 

```

### src/input/input-commands.cpp

```diff
--- before/src/input/input-commands.cpp
+++ after/src/input/input-commands.cpp
@@ -1 +1,2 @@
+#include "gui/ui-scroll-navigation.h"
 #include "input-commands.h"
@@ -140,2 +141,5 @@
             return;
+        if (!MapEditor::instance().wantsTextInput() &&
+            uiQueueScrollNavigation(window, key, mods))
+            return;
         if (MapEditor::instance().handleKey(key, mods, action))

```

### src/gui/ui-scroll-navigation.h

No prior file.

```diff
--- before/src/gui/ui-scroll-navigation.h
+++ after/src/gui/ui-scroll-navigation.h
@@ -0,0 +1,6 @@
+#pragma once
+
+struct GLFWwindow;
+
+// Queue navigation for the topmost hovered scroll area on the next UI pass.
+bool uiQueueScrollNavigation(GLFWwindow* win, int key, int mods);

```

### config/gui/code-editor.json

```diff
--- before/config/gui/code-editor.json
+++ after/config/gui/code-editor.json
@@ -34,2 +34,26 @@
       ]
+    },
+    {
+      "id": "code-editor.zoom-out",
+      "type": "button",
+      "x": 1460,
+      "y": 100,
+      "width": 50,
+      "height": 42,
+      "text": "-",
+      "fontSize": 0.30,
+      "textColor": [1.0, 1.0, 1.0, 1.0],
+      "backgroundColor": [0.12, 0.22, 0.34, 1.0]
+    },
+    {
+      "id": "code-editor.zoom-in",
+      "type": "button",
+      "x": 1520,
+      "y": 100,
+      "width": 50,
+      "height": 42,
+      "text": "+",
+      "fontSize": 0.30,
+      "textColor": [1.0, 1.0, 1.0, 1.0],
+      "backgroundColor": [0.12, 0.22, 0.34, 1.0]
     },

```

### docs/specs/gui/guiv2.md

```diff
--- before/docs/specs/gui/guiv2.md
+++ after/docs/specs/gui/guiv2.md
@@ -1629 +1629,14 @@
 The user reported that the Object Explorer would not scroll.
+
+### Keyboard navigation extension — R-GUI-SCROLL-OWNERSHIP-01
+
+A non-text scroll region under the pointer accepts Page Up and Page Down
+(one viewport), Home (start), and End (maximum offset). Route to the same
+topmost region that owns the wheel. Focused text inputs and modal controls
+retain their keyboard shortcuts. Wheel and keyboard navigation clamp to the
+content bounds and never move an obscured region or the editor camera.
+
+Decision log 2026-12-27 — ctx-3cc6ffe6017c. Extend shared scroll widgets so
+keyboard navigation follows the pointer across panels. Prove with
+`ui.scroll.navigation` and `ui.scroll.wheel`, checking two overlapping
+regions and both boundaries.

```

### docs/specs/creator-tools/code-editor.md

```diff
--- before/docs/specs/creator-tools/code-editor.md
+++ after/docs/specs/creator-tools/code-editor.md
@@ -679 +679,21 @@
 diagnosis remain open.
+
+### R-EDITOR-SCROLL-01 — Text zoom and document navigation
+
+The code editor exposes + and - buttons for source text zoom. Zoom changes
+source text, line spacing and caret size together, within readable bounds.
+Wheel input over the source viewport scrolls that viewport without moving
+the caret. Page Up and Page Down move the caret by a visible page. Home and
+End move to the beginning and end of the entire file, with Shift extending
+the selection. Editing and keyboard navigation reveal the caret; wheel
+scrolling must remain independent of it.
+
+Good evidence includes `code_editor.view.zoom`, `ui.scroll.wheel` and
+`code_editor.view.navigate` with before/after offsets and cursor positions.
+Bad behavior includes the viewport snapping back after wheel input or a
+neighboring panel receiving the wheel. Check long files, both limits and
+two window sizes.
+
+Decision log 2026-12-27 — ctx-3cc6ffe6017c. Reuse shared scroll ownership and
+JSON-defined buttons. Keep viewport position independent of the caret so
+creators can read elsewhere without changing their editing position.

```

### docs/architecture/naming/canonical-names.md

```diff
--- before/docs/architecture/naming/canonical-names.md
+++ after/docs/architecture/naming/canonical-names.md
@@ -149,4 +149,5 @@
 | Starter text-to-speech presets | `voice_neutral`, `voice_bright`, `voice_deep`, `voice_boy`, `voice_girl`, `voice_feminine`, `voice_masculine`, `voice_whisper`, `voice_shout`, `voice_creepy`, `voice_warm` | fictional editable styles, each with its own preset ID/revision; see `docs/specs/live-voice-generation/live-voice-generation.md` |
-| In-game code/place editor | `code_editor` | `code_editor.workspace.*`, `code_editor.external_change.*`, `code_editor.external_file.*`, `code_editor.script.*`, `code_editor.world.*`, `code_editor.automation.*`, `code_editor.live_reload.*`, `code_editor.project.*`, `code_editor.api.*`, `code_editor.authority.*`, `code_editor.scratchpad.*`, `code_editor.collaboration.hash_mismatch`; see `docs/specs/creator-tools/code-editor.md` |
+| In-game code/place editor | `code_editor` | `code_editor.workspace.*`, `code_editor.external_change.*`, `code_editor.external_file.*`, `code_editor.script.*`, `code_editor.world.*`, `code_editor.automation.*`, `code_editor.live_reload.*`, `code_editor.project.*`, `code_editor.api.*`, `code_editor.authority.*`, `code_editor.scratchpad.*`, `code_editor.view.*`, `code_editor.collaboration.hash_mismatch`; see `docs/specs/creator-tools/code-editor.md` |
 | In-game Map Editor | `map-editor` | `map-editor.transform.*`, `map-editor.scene.*`, `map-editor.goal_volume.applied`, `map-editor.project.*`; see `docs/specs/entity-editor/entity-editor.md` |
+| Shared GUI scrolling | `ui.scroll.*` | Hover routing, wheel, navigation and scrollbar evidence; see `docs/specs/gui/guiv2.md` |
 | Shared GUI renderer batch evidence | `ui.render.batch_flush`, `ui.render.batch_flush_failed` | bounded renderer submission diagnostics; see `docs/specs/gui/guiv2.md` |

```

### src/game/game-input-module.cpp

```diff
--- before/src/game/game-input-module.cpp
+++ after/src/game/game-input-module.cpp
@@ -26,2 +26,3 @@
 #include "gui/ui-input-ownership.h"
+#include "gui/ui-scroll-navigation.h"
 #include "gui/ui-scale.h"
@@ -119,5 +120,10 @@
         if (MapEditor::instance().handleTextKey(key, mods, action)) return;
-        if (MapEditor::instance().active() &&
-            MapEditor::instance().handleKey(key, mods, action)) return;
-    }
+    }
+
+    // R-GUI-SCROLL-OWNERSHIP-01: host and agent keys use this dispatch path.
+    if (!MapEditor::instance().wantsTextInput() &&
+        uiQueueScrollNavigation(gRenderer ? gRenderer->window : nullptr, key, mods))
+        return;
+    if (MapEditor::instance().active() &&
+        MapEditor::instance().handleKey(key, mods, action)) return;
 

```
