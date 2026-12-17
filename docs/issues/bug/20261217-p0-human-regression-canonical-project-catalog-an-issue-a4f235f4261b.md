# issue-a4f235f4261b: P0 human regression: canonical project catalog and storage ownership

## Human report (verbatim, immutable)

> Previously created video projects cannot be found in My Creations. Previously created map projects cannot be found reliably. The creations browser sometimes reports list failed: No such file or directory.


## Agent suggestion

### 2026-12-17T23:01:18.118Z — human-usability-wave

Implemented MimitaProjectCatalog over C01 creative-projects + WorldProjects + legacy replays/video-projects, CWD-independent CreativeKernel root, dedupe, automated filtering, missing-root creation, WorldProject list TOCTOU fix. My Creations reads catalog. Full 12-scenario migration/restart/corrupt-recovery proof still open.
