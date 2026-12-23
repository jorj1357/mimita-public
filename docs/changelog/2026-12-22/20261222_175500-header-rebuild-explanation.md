# Explain generation 1478 and header rebuild options

- Task ID: rebuild-followup
- Session ID: codex-rebuild-followup-20261222
- Owner: rebuild-followup
- Issue: issue-196c3045b4cb
- Status: investigation complete, implementation options recorded

## Decision record

- Problem and evidence. Generation 1478 reported 130 compiles with no
  changed paths after an interrupted attempt. Retained manifests and
  translation-unit events explain the apparent discrepancy.
- Options. Disabling header checks could link incompatible object layouts.
  Converting the entire project to C++ modules would require build graph
  changes and still invalidate importers when exported interfaces change.
- Chosen option. Reduce dependencies at measured public header boundaries,
  starting with player.h. Keep cache validity checks intact.
- Why. The header change reached 253 units. The interrupted attempt compiled
  124 of them and the next attempt compiled the remaining 129.
- Falsifiable check. After a narrow boundary change, compare affected source
  counts and perform an approved dev-loop build. A source-only edit should
  compile one game source, with generated identity work accounted separately.
- Decision log. [Header hygiene](../../architecture/headers/header-hygiene.md)
  and [header boundaries](../../specs/dev-loop/hot-modules-and-header-boundaries.md).

## Evidence

- Compared `.dev/build-snapshots/game-dll-20261222T015335135389Z-bdb8f0/source-manifest.json`
  (generation 1470) and
  `.dev/build-snapshots/game-dll-20261222T035927319612Z-383bb5/source-manifest.json`
  (revision abe9320452ba). Changed headers were
  `src/entities/player.h`, `src/motion/motion-policy.h`, and
  `src/entities/animation-procedural-solver.h`.
- Using the worker's object keys, depfile parser, and header signature
  functions with the retained manifests, the changed-header closure contained
  253 sources. Current depfiles were used, so historical sidecar contents
  cannot be independently recovered.
- The interrupted attempt's JSONL recorded 124 completed sources in that
  closure plus one generated identity provider. The next attempt recorded
  129 invalidations in the closure, with no overlap with those 124. All 129
  signatures differ between the two manifests. Of those, 128 include
  player.h and seven include motion-policy.h, with overlap.
- Generation 1478 had the same revision and no new changed paths. It compiled
  the 129 remaining sources plus its generated identity provider.
- No compiler inputs or cache rules changed. No build was started.
