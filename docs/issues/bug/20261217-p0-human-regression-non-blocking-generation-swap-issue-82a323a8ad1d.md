# issue-82a323a8ad1d: P0 human regression: non-blocking generation swap and runtime journal ownership

## Human report (verbatim, immutable)

> During hot reload, the application temporarily becomes unresponsive.


## Agent suggestion

### 2026-12-17T23:01:15.783Z — human-usability-wave

Implemented O(1) hardlink rollback snapshot + immutable fallback in host-runtime.cpp and exclusive client journal lock redirecting concurrent client to events-pid<PID>.jsonl. Gen1371 runtime scenarios passed without crash/denial; dedicated hot-reload timing proof still pending.
