# issue-1dda9a0f7b11: Map editor live actor selection and inspection

## Human report (verbatim, immutable)

> actors should be objects in the map eidtor and selectabel and inspectable like a dropdown with their info like what inventory and what name and limbs and health and stuff


## Attempt

### 2026-12-21T21:12:54.916Z — actor-inspector

Source: build (build-request-7e6d64ad39ec:requested)
Hypothesis: R-MAP-EDITOR-ACTOR-01 selectable live actor inspector
Result: unknown
Files: src/mapeditor/map-editor.cpp, src/mapeditor/map-editor.h
Build: build-request-7e6d64ad39ec generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-21T21:17:51.199Z — actor-inspector

Source adds read-only live actor outliner, approximate viewport picking and expandable identity, health, limb and local RPG inventory sections under R-MAP-EDITOR-ACTOR-01. NPC and remote inventory is unavailable without an actor inventory snapshot. Build request build-request-7e6d64ad39ec was approved before final source edits but not started due to sustained host resource pressure. Compile and pinned runtime selection, expansion and despawn proof remain open.

## Attempt

### 2026-12-21T21:23:57.833Z — ffatest-impl

Source: build (build-request-7e6d64ad39ec:superseded)
Hypothesis: build build-request-7e6d64ad39ec reached superseded
Result: blocked
Build: build-request-7e6d64ad39ec generation=0
Run: 
Next: read the build postmortem and fix the first cause
