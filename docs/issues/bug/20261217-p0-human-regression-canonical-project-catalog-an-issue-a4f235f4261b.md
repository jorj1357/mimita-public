# issue-a4f235f4261b: P0 human regression: canonical project catalog and storage ownership

## Human report (verbatim, immutable)

> Previously created video projects cannot be found in My Creations. Previously created map projects cannot be found reliably. The creations browser sometimes reports list failed: No such file or directory.


## Agent suggestion

### 2026-12-17T23:01:18.118Z — human-usability-wave

Implemented MimitaProjectCatalog over C01 creative-projects + WorldProjects + legacy replays/video-projects, CWD-independent CreativeKernel root, dedupe, automated filtering, missing-root creation, WorldProject list TOCTOU fix. My Creations reads catalog. Full 12-scenario migration/restart/corrupt-recovery proof still open.

## Wave 2 verification update — 2026-12-17T19:45:00-05:00

Agent: `human-usability-wave`. Gen1381 `human_usability_v2` run `20261218_003842` PASS 13/13 created and listed probe video/map; fresh-process `persistence_verify_v1` run `20261218_003910` PASS 4/4. `WorldProjectStore::listProjects` snapshots directory names with ENOENT retry to prevent browser list failures during concurrent project changes. Probe entries remain filtered from default human scope and visible with `project_catalog all`.

## Map editor Phase A / first slice update — 2026-12-18T04:30:00-05:00

Agent: `human-usability-wave`. Map editor starter geometry override path fixed for GLB objects: visible and deleted overrides now effective; block visibility persisted and respected in render/collision/picking. Details in `docs/specs/entity-editor/entity-editor.md` ledger and current changelog.

## Agent suggestion

### 2026-12-19T22:26:56.317Z — creations-crash

User report ctx-0fdaaac70ec3: My Creations crashes on click. Observed run 20261219_221939 client-03 PID 15200 gen 1407: ui.button_input accepted at 22:24:48.517Z then game.frame.render-failed type_error.302 string null, repeated 2274 times. Suspected uncaught manifestFromJson in WorldProjectStore::readManifest called by catalog list. Fix malformed manifest isolation and verify live.

## Attempt

### 2026-12-19T22:28:13.562Z — creations-crash

Source: build (build-request-cbf5a7087e98:requested)
Hypothesis: Fix My Creations crash on invalid world manifests
Result: unknown
Files: src/worldproject/world-project-store.cpp, src/project/project-catalog.cpp, src/gui/gui-main.cpp
Build: build-request-cbf5a7087e98 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-19T22:35:41.128Z — creations-crash

Source mitigation: readManifest catches JSON type exceptions, skips invalid world manifests, catalog emits creator.catalog.scanned and reports warnings while keeping valid entries. Added creations_menu_crash_v1 runtime scenario. Build request cbf5a7087e98 approved but dev-loop returned queued without a build attempt; repeated control delivery also lacked matching journal events. Runtime proof pending. Exact offending manifest remains unconfirmed.

## User context

### 2026-12-19T22:40:55.702Z — creations-crash

<!-- user-context:ctx-86e7f953f8cb -->
Context: `ctx-86e7f953f8cb`
Source reference: `creations-build-user-2`

> why not started build can u strat it

## Attempt

### 2026-12-19T22:51:33.179Z — codex-project-script-explorer

Source: build (build-request-cbf5a7087e98:superseded)
Hypothesis: build build-request-cbf5a7087e98 reached superseded
Result: blocked
Build: build-request-cbf5a7087e98 generation=0
Run: 
Next: read the build postmortem and fix the first cause
