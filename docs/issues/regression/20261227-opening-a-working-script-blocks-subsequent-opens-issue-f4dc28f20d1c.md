# issue-f4dc28f20d1c: Opening a working script blocks subsequent opens and live refresh

## Human report (verbatim, immutable)

> i click open script = nothing


## Attempt

### 2026-12-27T16:02:23.523Z — codex-editor-live

Source: build (build-request-3960c9c52d19:requested)
Hypothesis: Fix working script load baseline and live refresh
Result: unknown
Files: src/luau/luau-code-editor.cpp, src/mapeditor/map-editor-projects.cpp
Build: build-request-3960c9c52d19 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-27T16:02:37.722Z — codex-editor-live

Live run 20261227_152954 pid 21536: Open Script was accepted, followed by unsaved_buffer rejection. The working-file load went through replaceBufferText and left the loaded disk text different from the stored baseline. Fix loads disk text as the local baseline and retains the stored save hash. Lua auto reload is session-off by default and requires the Map Editor toggle.

## Attempt

### 2026-12-27T16:10:41.881Z — codex-editor-live

Source: build (build-request-3960c9c52d19:rejected)
Hypothesis: build build-request-3960c9c52d19 reached rejected
Result: fail
Build: build-request-3960c9c52d19 generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Attempt

### 2026-12-27T16:10:42.424Z — codex-editor-live

Source: build (build-request-b248d9a3dd10:requested)
Hypothesis: Fix working script load baseline and live refresh
Result: unknown
Files: src/luau/luau-code-editor.cpp, src/mapeditor/map-editor-projects.cpp
Build: build-request-b248d9a3dd10 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-27T16:16:23.962Z — codex-editor-live

Generation 1644, run 20261227_161525: externally changed working file opened three times, then Lua auto reload enabled through Editor settings. A subsequent disk save produced external_buffer.refreshed and .rendered with draw_submitted=true and the exact disk SHA-256 fc1e475ac82b3c804c5156cbe9aca5e63687a622675c65fce3920efeb29a7b7f. Journal logs/2026-12-27/20261227_161525/client-01/events.jsonl. The isolated run was stopped; human visual acceptance remains separate.

## Attempt

### 2026-12-27T16:16:37.395Z — codex-editor-live

Source: proof (task-proof-dd50319d6478)
Hypothesis: verify proof task-proof-dd50319d6478 for task-editor-working-baseline
Result: fail
Build: game-dll-20261227T161047082775Z-d378e0 generation=1644
Run: 20261227_161525
First error: journal event predicate not found
Evidence: logs/2026-12-27/20261227_161525/client-01/events.jsonl
Next: run the missing event and re-verify

## Attempt

### 2026-12-27T16:16:52.528Z — codex-editor-live

Source: proof (task-proof-dd23accb7cef)
Hypothesis: verify proof task-proof-dd23accb7cef for task-editor-working-baseline
Result: pass
Build: game-dll-20261227T161047082775Z-d378e0 generation=1644
Run: 20261227_161525
Evidence: logs/2026-12-27/20261227_161525/client-01/events.jsonl
Next: close the task with this proof
