# Build research audit

- Session ID: work-16b4937afe41
- Owner: codex-build-audit
- Branch: codex/creative-studio
- Time: 2026-12-20 16:17 EST
- Context: ctx-dff76168eb2f

## Decision record

The user wants fewer full C++ rebuilds. The published incremental build
already reused 787 objects but took 91.438 s. Replacing the build system
without measurements risks losing existing cache and coordination behavior.
Enabling another compiler cache immediately was also rejected because its
benefit over the current cache has not been measured. The audit recommends
profiling slow files and investigating the timeout first, then testing
bounded changes to header dependencies and caching. The falsifiable check is
lower request-to-ready time with the same source and correct artifacts.
The existing design contract remains in build-performance-budget.md.

## Changes

- Added docs/operations/build-and-exe/build-research-audit-2026-12-20.md
  with the requested ID-by-ID comparison, evidence, priorities and references.
- Updated devscripts/quality/test_game_build_cache_marker_fast_path.py
  to use schema 2 fixtures and isolate project freshness from live edits.
- Updated devscripts/quality/test_game_build_stale_layout_objects.py
  to use schema 2 fixtures so the positive freshness test reaches its check.

## Verification

The three focused Python test modules passed 14 tests after the fixture
corrections. The stdout test emitted a ResourceWarning for an unclosed pipe.
The first run failed two tests with stale schema fixtures. No compiler,
game runtime, or performance experiment was started. The published build
and timeout evidence are from existing artifacts.

## Review

The checkout contained extensive unrelated changes before this audit.
The recommendations need measured dev-loop experiments before claiming
speed improvements. GUI, multiplayer and launcher runtime checks remain open.
