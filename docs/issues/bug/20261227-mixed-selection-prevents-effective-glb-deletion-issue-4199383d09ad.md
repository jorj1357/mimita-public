# issue-4199383d09ad: Mixed selection prevents effective GLB deletion

## Human report (verbatim, immutable)

> Can u amke it so  i can actuallt delete these  like in the game theyre goen game doesnt think  theyre there antmore and then idk 
> if ur editing a .glb map that comes with the  game then its an override for that world project  project 


## Attempt

### 2026-12-27T05:29:08.539Z — codex-glb-delete

Source: build (build-request-d016b3dd5b5f:requested)
Hypothesis: Verify effective mixed GLB and spawn deletion
Result: unknown
Files: src/mapeditor/map-editor.cpp
Build: build-request-d016b3dd5b5f generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-27T05:32:00.096Z — codex-glb-delete

Implementation now skips live actors for mixed deletes, uses existing GLB tombstones and shared spawn manifest entry creation. Build request d016b3dd5b5f failed before compilation at disk preflight, 1739 MB free vs 2048 MB required. Postmortem .dev/build-timings/game-dll-20261227T052913094081Z-ed36c4.json. Resource evidence linked to issue-1198a47be544. Runtime collision, spawn and reload proof remain pending.
