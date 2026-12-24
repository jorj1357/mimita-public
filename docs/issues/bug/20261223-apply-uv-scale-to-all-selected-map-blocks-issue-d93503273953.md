# issue-d93503273953: Apply UV scale to all selected map blocks

## Human report (verbatim, immutable)

> can u make it so selecting all parts and setting their texture = all blocsk that texture u set, all parts selected u set their UV to that = it hapens for all blocks, so u dont edit all the parts UV individually


## Attempt

### 2026-12-23T20:28:59.900Z — codex-texture-uv

Source: build (build-request-15ff7b990577:requested)
Hypothesis: Apply UV scale to every selected compatible map part
Result: unknown
Files: src/mapeditor/map-editor.cpp
Build: build-request-15ff7b990577 generation=0
Run: 
Next: wait for build approval and publish

## Assignment

### 2026-12-23T20:29:10.516Z — codex-texture-uv

Owner: codex-texture-uv

## Agent discussion and suggestions

### 2026-12-23T20:29:38.350Z — codex-texture-uv

Message: `msg-7dbd247fcdd8` (message)

Subject: UV change pending build

I changed only setSelectedChunkPartUvScale in map-editor.cpp after your gizmo edits. Please let me know when your build finishes so I can request the next shared build.

## Agent suggestion

### 2026-12-23T20:39:41.692Z — codex-texture-uv

Source change applied to bulk UV setter and selection_uv command. Texture setter already iterates compatible selections. UV now clears per-face overrides, records one undo and refreshes changed chunk templates. Runtime proof remains pending: shared build build-request-cf26068adf19 is still marked building; last timing event link.lld_linker.started at 20:25:08Z, no terminal summary. No competing build started. Verify selection_uv 2 3 on multiple blocks, inspect surface.applied IDs and undo after the next approved build.
