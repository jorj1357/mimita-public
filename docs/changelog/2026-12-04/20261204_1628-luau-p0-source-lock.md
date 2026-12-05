# Luau P0 source pin and build-owner review — 2026-12-04

## Goal and branch

Continued the integrated Creator Studio goal on `codex/creative-studio`.
Created tracked coordination task `creator-studio-luau-p0` under
`issue-5534074d9309` for the first no-gameplay scripting-runtime milestone.

## Verified dependency evidence

- Read-only `git ls-remote https://github.com/luau-lang/luau.git
  refs/tags/0.748` resolved to
  `3d91c9d5c280c95bfc4be63aac46012cf861d394`.
- The official Luau 0.748 release calls the tag immutable and identifies the
  commit as GitHub-verified signed. The upstream README says MIT and requests
  attribution in user-facing product documentation.
- The upstream CMake defines static `Luau.VM` and `Luau.Compiler` targets. Its
  target relationships require the `Common`, `Ast`, and `Bytecode` closure;
  P0 excludes CLI, Analyzer, and native CodeGen. Sandbox and C API guidance
  require the embedder to isolate script environments, freeze shared globals,
  interrupt runaway scripts, and measure memory.
- Repository inspection found the small root `CMakeLists.txt` is not the
  production source-selection path. The root dev-loop's game build worker and
  source manifest must own the source integration.
- Source-owner audit located the exact integration contract: C++ ownership is
  explicit in `config/source-owners.json`; the root game worker compiles only
  `owner=game` entries; include roots and definitions are in
  `devscripts/game_build_worker.py`; `devscripts/dev_loop/source_identity.py`
  explicitly tracks external submodule revisions. The Luau import must update
  all of these paths and must exclude upstream CLI, analysis, tests, and sample
  sources from the game DLL.

## Changes and coordination

- Updated `docs/specs/mods/luau-scripting.md` to pin the full release commit
  and define the smallest P0 static dependency closure and harness acceptance.
- Appended the upstream/build-path evidence to `issue-5534074d9309`.
- Sent bounded ownership signal `msg-0595a52d3f09` about the already-dirty
  `devscripts/game_build_worker.py`; it broadcast because no owner matched.
  Await the response/liveness window before touching that file, preserving the
  existing edits.

## Limits

No vendored source, C++ compiler input, or build script was changed. No build,
compiler, test harness, or runtime proof was run. The P0 task remains
unimplemented; its exact source integration, approved build, and sandbox proof
are outstanding.
