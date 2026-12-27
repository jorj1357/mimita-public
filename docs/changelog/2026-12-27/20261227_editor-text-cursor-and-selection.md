# Code editor text cursor and selection

Session codex-editor-cursor, issue issue-09e028b063bc.

The code editor now shows the shared I-beam over editable source, supports
click-and-drag selection, and draws selection behind syntax-colored text.
Existing Ctrl+A/C/X/V and undo paths remain in use. The shared text input
also uses the hover cursor. Pointer ownership keeps covered controls from
receiving the text cursor.

## Changed files

| Path | Change |
| --- | --- |
| `src/gui/ui-input-ownership.cpp` | Line-numbered before/after diff below |
| `src/gui/ui-system.cpp` | Line-numbered before/after diff below |
| `src/luau/luau-code-editor.cpp` | Line-numbered before/after diff below |
| `docs/specs/creator-tools/code-editor.md` | Line-numbered before/after diff below |
| `docs/specs/gui/guiv2.md` | Line-numbered before/after diff below |

# Decision record

- Problem: The editor had keyboard selection and clipboard shortcuts, but no source hover registration or selection drawing. Live run 062441 also showed mouse selection failing to start.
- Rejected alternative: Use the shared consumable click edge, rejected because another widget can consume it before the editor sees it.
- Rejected alternative: Keep the I-beam while text has focus, rejected because the pointer can be outside the text.
- Chosen option: Resolve hover through UiInputOwnership and use the editor's own mouse press edge and existing selection bounds.
- Why this option: It respects topmost regions and uses the same selection for drawing, clipboard and undo.
- Falsifiable check: Drag across lines, select all and cut in a pinned run. Check hover entry and exit, highlighted bounds and resulting buffer length.
- Decision log: docs/specs/creator-tools/code-editor.md and docs/specs/gui/guiv2.md.

## Evidence and review

- Generation 1637, SHA 34b4d19bfec8c80edd0c8a50d0c5525a9cc814602f8aef1e9ad7bf65329b9718. Build game-dll-20261227T062943942296Z-c0173b succeeded in 22.437 s. Postmortem .dev/build-timings/game-dll-20261227T062943942296Z-c0173b.json.
- Live run 20261227_063023, logs/2026-12-27/20261227_063023/client-01/events.jsonl. Hover entered and exited the source, drag selected bytes 3–32, Ctrl+A highlighted bytes 0–32 over two lines, and Ctrl+X reduced the buffer to zero bytes. Screenshot logs/2026-12-27/20261227_063023/client-01/selection.png shows the selected text.
- Runtime proof evidence-72c3de9e05d7 and evidence-d27476985769 verified. The agent-owned test run was stopped.
- docs/skills/spec-behavior-review-v1.md identified the missing drawing and mouse registration. docs/skills/documentation-checker-v1.md was used to check the updated rule references. The operating-system cursor itself was not visible in the framebuffer screenshot and still needs human visual confirmation.
- Issue intake and generated indexes were updated through the coordination tools.

## Exact file changes

Diffs use the files as they were at the start of this session, preserving prior edits.

### src/gui/ui-input-ownership.cpp

```diff
--- before/src/gui/ui-input-ownership.cpp
+++ after/src/gui/ui-input-ownership.cpp
@@ -200,3 +200,7 @@
     if (!window) return;
-    const int index = static_cast<int>(mCursorState);
+    // R-EDITOR-TEXT-01: hover is resolved from the topmost drawn region.
+    const bool textHover = pointerOwner(window).rfind("ui.text:", 0) == 0;
+    const UiCursorState effective = textHover ? UiCursorState::TextEditing
+        : mCursorState == UiCursorState::TextEditing ? UiCursorState::Default : mCursorState;
+    const int index = static_cast<int>(effective);
     if (index <= 0) {
@@ -208,9 +212,9 @@
         int shape = GLFW_ARROW_CURSOR;
-        if (mCursorState == UiCursorState::HoverHandle)
+        if (effective == UiCursorState::HoverHandle)
             shape = GLFW_POINTING_HAND_CURSOR;
-        else if (mCursorState == UiCursorState::Grabbing)
+        else if (effective == UiCursorState::Grabbing)
             shape = GLFW_RESIZE_ALL_CURSOR;
-        else if (mCursorState == UiCursorState::TextEditing)
+        else if (effective == UiCursorState::TextEditing)
             shape = GLFW_IBEAM_CURSOR;
-        else if (mCursorState == UiCursorState::CameraNavigation)
+        else if (effective == UiCursorState::CameraNavigation)
             shape = GLFW_CROSSHAIR_CURSOR;

```

### src/gui/ui-system.cpp

```diff
--- before/src/gui/ui-system.cpp
+++ after/src/gui/ui-system.cpp
@@ -380,4 +380,19 @@
         gMousePrev = gMouseDown;
-    if (gOwnsHoverInput)
-        UiInputOwnership::instance().endFrame();
+    if (gOwnsHoverInput) {
+        auto& ownership = UiInputOwnership::instance();
+        ownership.endFrame();
+        const std::string pointerOwner = ownership.pointerOwner(gWindow);
+        const bool textHover = pointerOwner.rfind("ui.text:", 0) == 0;
+        static bool previousTextHover = false;
+        if (textHover || previousTextHover) ownership.applyCursor(gWindow);
+        if (textHover != previousTextHover) {
+            StructuredLogger::instance().writeEvent(
+                StructuredCategory::Gui, StructuredLevel::Important,
+                "ui.cursor.text_hover", "R-EDITOR-TEXT-01",
+                "text hover cursor changed", 0,
+                nlohmann::json{{"hovered", textHover}, {"owner", pointerOwner}},
+                __FILE__, __LINE__, __FUNCTION__);
+            previousTextHover = textHover;
+        }
+    }
     if (gOwnsHoverInput && gMouseClickEdgeFramesRemaining > 0 &&

```

### src/luau/luau-code-editor.cpp

```diff
--- before/src/luau/luau-code-editor.cpp
+++ after/src/luau/luau-code-editor.cpp
@@ -7,2 +7,4 @@
 #include "gui/ui-system.h"
+#include "gui/ui-system-internal.h"
+#include "input/input-router.h"
 #include "gui/ui-input-ownership.h"
@@ -21,2 +23,3 @@
 #include <chrono>
+#include <cmath>
 #include <cctype>
@@ -60,2 +63,5 @@
 int gSelection = -1;
+bool gMouseSelecting = false;
+bool gMouseWasDown = false;
+int gMouseAnchor = 0;
 UIScrollState gSourceScroll;
@@ -245,2 +251,11 @@
 
+void reportSelection(const char* action)
+{
+    const int start = gSelection < 0 ? gCursor : std::min(gSelection, gCursor);
+    const int end = gSelection < 0 ? gCursor : std::max(gSelection, gCursor);
+    emit("code_editor.view.selection", "R-EDITOR-TEXT-01",
+         {{"buffer_id", gBufferId}, {"action", action}, {"start", start},
+          {"end", end}, {"source_bytes", gSource.size()}});
+}
+
 void beginSelection(bool shift)
@@ -746,2 +761,5 @@
 {
+    gMouseSelecting = false;
+    gMouseWasDown = false;
+    UiInputOwnership::instance().endPointerCapture("code-editor.source");
     if (gPlaytestCursorOwned) {
@@ -842,2 +860,3 @@
             gCursor = static_cast<int>(gSource.size());
+            reportSelection("select_all");
             return true;
@@ -845,2 +864,3 @@
             if (hasSelection()) {
+                reportSelection("copy");
                 const auto bounds = selectionBounds();
@@ -853,2 +873,3 @@
             if (hasSelection()) {
+                reportSelection("cut");
                 const auto bounds = selectionBounds();
@@ -859,2 +880,3 @@
                 deleteSelection();
+                reportSelection("cut_complete");
             }
@@ -1037,2 +1059,59 @@
     uiBeginScreenScrollArea(window, sourceRect, contentHeight, gSourceScroll);
+    // R-EDITOR-TEXT-01: the scrollbar keeps the rightmost 12 pixels.
+    UIRect sourceHit = sourceRect;
+    sourceHit.w = std::max(0.0f, sourceHit.w - 12.0f);
+    UiInputOwnership::instance().registerRegion("ui.text:code-editor.source", sourceHit, 1);
+    double mouseX = 0.0, mouseY = 0.0;
+    InputRouter::cursorPos(window, &mouseX, &mouseY);
+    double screenX = mouseX, screenY = mouseY;
+    GuiCoordinateSystem::instance().cursorWindowToScreen(mouseX, mouseY, screenX, screenY);
+    const bool sourceHovered = UiInputOwnership::instance().pointerOwner(window)
+        == "ui.text:code-editor.source";
+    auto indexAtPointer = [&]() {
+        const float y = std::clamp(static_cast<float>(screenY), sourceRect.y,
+                                   sourceRect.y + sourceRect.h);
+        const int line = std::clamp(static_cast<int>(std::floor(
+            (y - sourceTextRect.y + gSourceScroll.scrollY) / lineHeight)), 0, totalLines - 1);
+        const auto bounds = lineBounds(lineStartAt(line));
+        int index = bounds.first;
+        float previousWidth = 0.0f;
+        while (index < bounds.second) {
+            const int next = nextCharacter(gSource, index);
+            const std::string prefix = gSource.substr(static_cast<std::size_t>(bounds.first),
+                static_cast<std::size_t>(next - bounds.first));
+            const float width = uiMeasureText(prefix.c_str(), sourceFont);
+            if (screenX - sourceTextRect.x < (previousWidth + width) * 0.5f) break;
+            index = next;
+            previousWidth = width;
+        }
+        return index;
+    };
+    const bool mouseDown = InputRouter::mouseDown(GLFW_MOUSE_BUTTON_LEFT);
+    const bool mousePressed = mouseDown && !gMouseWasDown;
+    gMouseWasDown = mouseDown;
+    if (sourceHovered && mousePressed && !UISys::gDropdownModalActive) {
+        UISys::gMouseClickEdge = false;
+        UISys::gMouseClickEdgeFramesRemaining = 0;
+        gCursor = indexAtPointer();
+        gMouseAnchor = gCursor;
+        gSelection = -1;
+        gMouseSelecting = true;
+        gFocused = true;
+        gRevealCaret = false;
+        gDesiredColumn = -1;
+        UiInputOwnership::instance().beginPointerCapture("code-editor.source");
+        reportSelection("click");
+    } else if (gMouseSelecting && mouseDown) {
+        const int index = indexAtPointer();
+        if (index != gCursor) {
+            gCursor = index;
+            gSelection = gMouseAnchor;
+            gRevealCaret = false;
+            reportSelection("drag");
+        }
+    }
+    if (gMouseSelecting && !mouseDown) {
+        gMouseSelecting = false;
+        UiInputOwnership::instance().endPointerCapture("code-editor.source");
+    }
     if (gNavigationKey) {
@@ -1050,2 +1129,3 @@
     std::size_t coloredSpans = 0;
+    int highlightedLines = 0;
     for (int row = 0; row < visibleLines && firstLine + row < totalLines; ++row) {
@@ -1064,2 +1144,19 @@
         const auto lineEnd = static_cast<std::size_t>(bounds.second);
+        if (hasSelection()) {
+            const auto selected = selectionBounds();
+            const int from = std::max(start, selected.first);
+            const int to = std::min(bounds.second, selected.second);
+            const bool newlineSelected = bounds.second < static_cast<int>(gSource.size()) &&
+                selected.first <= bounds.second && selected.second > bounds.second;
+            if (from < to || newlineSelected) {
+                const std::string before = gSource.substr(lineStart, static_cast<std::size_t>(from - start));
+                const std::string through = gSource.substr(lineStart, static_cast<std::size_t>(std::max(from, to) - start));
+                const float x = uiMeasureText(before.c_str(), sourceFont);
+                const float endX = uiMeasureText(through.c_str(), sourceFont);
+                const float extra = newlineSelected ? uiMeasureText(" ", sourceFont) : 0.0f;
+                uiDrawRect({sourceTextRect.x + x, y, std::max(1.0f, endX - x + extra), lineHeight},
+                           {0.3f, 0.55f, 0.9f, 0.4f}, "code-editor-selection");
+                ++highlightedLines;
+            }
+        }
         auto span = std::lower_bound(gSyntaxSpans.begin(), gSyntaxSpans.end(), lineStart,
@@ -1098,2 +1195,15 @@
 
+    static int lastHighlightedLines = 0;
+    static int lastHighlightCursor = -1;
+    static int lastHighlightAnchor = -1;
+    if (highlightedLines > 0 && (highlightedLines != lastHighlightedLines ||
+        gCursor != lastHighlightCursor || gSelection != lastHighlightAnchor)) {
+        emit("code_editor.view.selection", "R-EDITOR-TEXT-01",
+             {{"buffer_id", gBufferId}, {"action", "highlight"},
+              {"start", selectionBounds().first}, {"end", selectionBounds().second},
+              {"visible_lines", highlightedLines}, {"source_bytes", gSource.size()}});
+    }
+    lastHighlightedLines = highlightedLines;
+    lastHighlightCursor = gCursor;
+    lastHighlightAnchor = gSelection;
     uiEndScreenScrollArea(sourceRect, contentHeight, gSourceScroll);

```

### docs/specs/creator-tools/code-editor.md

```diff
--- before/docs/specs/creator-tools/code-editor.md
+++ after/docs/specs/creator-tools/code-editor.md
@@ -699 +699,25 @@
 creators can read elsewhere without changing their editing position.
+
+### R-EDITOR-TEXT-01 — Text cursor and selection
+
+Hovering editable source shows the shared I-beam pointer. Clicking positions
+the caret and dragging selects text in either direction. Draw the selection
+behind syntax-colored text, including across lines. Ctrl+A selects the entire
+buffer, Ctrl+C copies, Ctrl+X cuts, and Ctrl+V pastes through the existing
+clipboard and undo owners. Buttons, scrollbars and covering windows retain
+pointer ownership. Release a drag when the editor closes.
+
+Existing owners / reuse map: UiInputOwnership resolves the topmost region and
+applies the I-beam; the code editor owns the buffer selection and caret. The
+shared text input draws its selection using the same highlight color.
+
+Good events: ui.cursor.text_hover records entry and exit, and
+code_editor.view.selection records selection changes and clipboard actions.
+Check selected byte bounds and cut buffer lengths in a pinned live run. Bad
+behavior includes a text cursor over a covering button, unhighlighted selected
+text, or cutting outside the selected range. Selection endpoints stay on UTF-8
+character boundaries.
+
+Decision log 2026-12-27 — issue-09e028b063bc. Reuse the existing cursor and
+clipboard owners and add visible selection because keyboard selection already
+exists in the editor.

```

### docs/specs/gui/guiv2.md

```diff
--- before/docs/specs/gui/guiv2.md
+++ after/docs/specs/gui/guiv2.md
@@ -1644 +1644,13 @@
 Decision log 2026-12-27 — issue-b7b4ca26b60b. Live testing showed host-dispatched keys bypassed the resident callback. Route both through the shared scroll navigation owner.
+
+### Text hover cursor — R-EDITOR-TEXT-01
+
+The topmost editable text region uses the shared I-beam cursor on hover,
+including before focus. Other regions retain their existing cursor behavior.
+The pointer returns to the owning editor's cursor when it leaves the text.
+The shared text input and code editor register text regions with the same
+pointer ownership system. Check ui.cursor.text_hover transitions and covered
+regions in a live window.
+
+Decision log 2026-12-27 — issue-09e028b063bc. Resolve hover through the existing
+topmost region so overlapping controls keep their pointer behavior.

```
