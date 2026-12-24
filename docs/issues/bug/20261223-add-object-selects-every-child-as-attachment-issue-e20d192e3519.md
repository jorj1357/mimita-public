# issue-e20d192e3519: Add Object selects every child as Attachment

## Human report (verbatim, immutable)

> also the problem with add object, every button resolves to attachemnt, can u invesitaget why and make a issue about ti and if its ez enoguh tehn fix


## Assignment

### 2026-12-23T20:50:01.691Z — codex-shop-editor

Owner: codex-shop-editor

## Attempt

### 2026-12-23T20:55:33.188Z — codex-shop-editor

Source: build (build-request-289deae0c168:requested)
Hypothesis: Object Explorer labels and Copy Path for issue-e20d192e3519
Result: unknown
Files: src/mapeditor/map-editor.cpp
Build: build-request-289deae0c168 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-23T20:56:49.946Z — codex-shop-editor

Source fix in map-editor.cpp displays MapAttachment.type in explorer rows and adds Copy Path using map/kind/id. Internal storage remains unchanged. git diff --check passed. Build request build-request-289deae0c168 is proposed because another build is active; runtime proof is pending.
