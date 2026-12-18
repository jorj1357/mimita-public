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
