# issue-0b71e1797c64: Reusable sorting for collections with texture picker proof

## Human report (verbatim, immutable)

> texturepicker in map editor can u make  it so u preview teh textures like little boxes, and u 
> 
> issue for this - a reusable sort by function for antthign anwhere 
> so that u can just sort whatver tings in a specifc order like we ahve it for server browser but need ot make it like general andprove it here


## Agent suggestion

### 2026-12-23T20:30:33.695Z — texture-picker

Implemented projection-based stable sortBy in src/utils/sort-by.h and wired map material picker name A-Z/Z-A sorting with square previews. Spec docs/specs/architecture/collection-sorting.md. Live visual proof and server browser compatibility review remain.

## Attempt

### 2026-12-23T20:31:55.492Z — texture-picker

Source: build (build-request-d4725261efed:requested)
Hypothesis: Verify texture picker previews and reusable sorting
Result: unknown
Files: src/mapeditor/map-editor.cpp, src/utils/sort-by.h
Build: build-request-d4725261efed generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-23T20:52:44.773Z — texture-picker

Build request build-request-d4725261efed is proposed and unapproved while shared request build-request-cf26068adf19 is stalled in link. Source and diff validation completed. Compile and live picker proof remain open; see issue-239be4ddd57f for link evidence.
