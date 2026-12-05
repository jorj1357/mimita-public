# issue-df4cf4a36f14: Whole-game DLL build can publish a generation compiled from pre-final snapshot bytes and omit the saved edit

## Human report (verbatim, immutable)

> Observed build correctness defect (not a user report): generation 1023 compiled src/vehicles/vehicle-system.cpp from a 04:42:05Z snapshot while the live final save was 04:42:44Z, and src/vehicles/vehicle-commands.cpp from a 03:41:55Z snapshot while the live final save was 04:42:16Z. The build succeeded and published without naming either stale file.


## Agent suggestion

### 2026-12-04T05:31:17.896Z — rl-freeplay-1to1

Implemented the fail-closed guard in devscripts/game_build_worker.py: verify_live_sources() compares every live source/header SHA-256 to the manifest snapshot during coherence_validation and returns exit 2 with 'source_changed_during_build: <path> (expected <12> got <12>)' without publishing. Fast path skips hashing when size+mtime match; focused tests in devscripts/quality/test_game_build_snapshot.py cover matching, changed (both hashes), and missing live sources; 23 tests pass. Passing-path evidence: generation 1026 (attempt game-dll-20261204T052350069991Z-513643) ran initial_source_coherence in 0.496 s over 666 sources and coherence_validation in 27.7 s with no source_changed_during_build event; the 27.7 s is before the size+mtime fast path and should drop on the next build. The controlled save-during-build failure path is not yet exercised: append a source edit after the snapshot and verify the build fails with the named path/hashes and does not publish.
