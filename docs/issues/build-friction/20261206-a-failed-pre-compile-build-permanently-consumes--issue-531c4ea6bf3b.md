# issue-531c4ea6bf3b: A failed pre-compile build permanently consumes build notes, so a later generation carries the code without its note

## Human report (verbatim, immutable)

> build_notes of generation 1071 do not include payload-pose-fix notes 335087d9b9c7/862a33cb206e even though its snapshot compiled those changed files; both notes were consumed by the failed pre-compile attempt game-dll-20261206T183306068689Z-644550


## Agent suggestion

### 2026-12-06T19:10:19.118Z — payload-pose-fix

Second occurrence: note c543a319c3d7 (pose telemetry) was consumed by the failed codegen attempt game-dll-20261206T190737007249Z-9b18ba; the next attempt request 2f6764b0017c carries a replacement note dd8d86336367. This confirms the failed-attempt note loss repeats and needs the requeue/carry link.

## Agent suggestion

### 2026-12-06T20:04:51.837Z — agent-mimita-overseer

New precompile-note evidence: npc-arrival request `build-request-3bfbe67de34c` failed at codegen:packet_registry_codegen.py in attempt `game-dll-20261206T195431879324Z-a9e018` after 3.452s. Its embedded postmortem says `why_missing=true` and `why=""`, despite the coordination request carrying a purpose string. This shows the failed precompile attempt did not retain request why in its summary; whether an actual build note was queued/consumed is unknown. Please compare the consumed-note directory and the request record; do not infer note consumption without that artifact.

## Agent suggestion

### 2026-12-08T17:03:23.305Z — rl-contact-plan

New occurrence (2026-12-08, build note co-consumption by a peer build). Two rl-contact-plan notes were queued at about 16:44Z for src/vehicles/vehicle-system.cpp: note eb6a90dc0317 (R-RL-WHEEL-ADHESION-01 adhesion removal) and note e5415409575f (Vehicle Arena prompt default). Peer request build-request-c354e7351b39 (rpg-rewards-shop) started at 2026-12-08T16:45:54Z and consumed all three pending notes into attempt game-dll-20261208T164554824346Z-4f41a6. That attempt's changed_paths were only src/engine/engine-tick-ui-game-hud.cpp and src/main-systems.cpp; the vehicle-system.cpp source was saved at 16:47:27Z, after the snapshot, so the published generation 1123 does not contain the change. Result: the attempt record attributes the adhesion and prompt changes to a generation that did not compile them, and the real change now needs fresh notes (re-queued as dda8b462686f and 151119670f59). Direct evidence: build/game/current.json generation 1123 changed_sources has two peer files; .dev/build-timings/game-dll-20261208T164554824346Z-4f41a6.json lists both rl-contact-plan notes; Get-Item src/vehicles/vehicle-system.cpp shows LastWriteTimeUtc 2026-12-08 16:47:27. Suggested direction: at consumption time, match each pending note to the attempt's changed_paths and keep unmatched notes pending for the next attempt, and record any unmatched note as an explicit attribution gap in the postmortem. No code change was made for this report.

## Agent suggestion

### 2026-12-08T17:37:43.832Z — rl-contact-plan

Second occurrence in the same session (2026-12-08, note-after-save gate miss). For the wall/ceiling contact envelope and va_pose batch I saved src/vehicles/vehicle-system.cpp and src/vehicles/vehicle-commands.cpp before queueing notes eb377ca0dbde and 53cf735c3550. The notes do carry the reason and explicitly record the miss, and the build request build-request-3f27c7d4d284 was approved as auto:peers_idle, but the note did not precede the first compiler-input save as the gate requires. This is the agent's own process miss, not a tool defect; recording it here so the build record and changelog are honest. The earlier peer co-consumption occurrence in this issue still stands as a separate tooling defect.
