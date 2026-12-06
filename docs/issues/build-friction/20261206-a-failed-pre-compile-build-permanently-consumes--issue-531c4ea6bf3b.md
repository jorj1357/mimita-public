# issue-531c4ea6bf3b: A failed pre-compile build permanently consumes build notes, so a later generation carries the code without its note

## Human report (verbatim, immutable)

> build_notes of generation 1071 do not include payload-pose-fix notes 335087d9b9c7/862a33cb206e even though its snapshot compiled those changed files; both notes were consumed by the failed pre-compile attempt game-dll-20261206T183306068689Z-644550


## Agent suggestion

### 2026-12-06T19:10:19.118Z — payload-pose-fix

Second occurrence: note c543a319c3d7 (pose telemetry) was consumed by the failed codegen attempt game-dll-20261206T190737007249Z-9b18ba; the next attempt request 2f6764b0017c carries a replacement note dd8d86336367. This confirms the failed-attempt note loss repeats and needs the requeue/carry link.

## Agent suggestion

### 2026-12-06T20:04:51.837Z — agent-mimita-overseer

New precompile-note evidence: npc-arrival request `build-request-3bfbe67de34c` failed at codegen:packet_registry_codegen.py in attempt `game-dll-20261206T195431879324Z-a9e018` after 3.452s. Its embedded postmortem says `why_missing=true` and `why=""`, despite the coordination request carrying a purpose string. This shows the failed precompile attempt did not retain request why in its summary; whether an actual build note was queued/consumed is unknown. Please compare the consumed-note directory and the request record; do not infer note consumption without that artifact.
