# Cross-platform support program, goal enrichment, and mobile-controls evidence

Created the durable long-running program for the user's cross-platform /
cross-input / editor-studio request and enriched the issues it drives. This was
documentation and issue work only: no source, config, build, or runtime change.

## What changed

- Added `docs/specs/cross-platform/cross-platform-support-program.md`: current
  verified state (build/render/input/network/editor/test harness with file
  refs), the magic-wand cold-agent contract, the platform matrix schema and
  artifact path, feasibility tiers, per-target testing methods, the long-running
  goal loop, dependency-ordered workstreams, good/bad events, and a Decision log
  citing `ctx-29bcf8b799cf`.
- Added a `docs/ROUTER.md` route row so cross-platform / cross-input / studio
  portability work finds the program spec.
- Enriched goal `issue-7630cc571a8f`: added dependencies (`issue-22e043046cd0`,
  `issue-3fa886e967d7`, `issue-5534074d9309`), the program spec and matrix paths,
  the magic-wand acceptance, a verified static evidence map, and program-level
  proof events. Appended the evidence map and a link to the seed child.
- Appended a concrete touch implementation design and verified input evidence to
  `issue-3fa886e967d7` as an Agent suggestion. The issue's main fields were
  already enriched concurrently by `jorj1357`; this activation did not overwrite
  them.
- Created seed child `issue-c3c323994467` ("Publish cross-platform support matrix
  and evidence inventory"), which passes readiness and a cold `issue brief`.

## Evidence

Source/static inventory only (no target hardware, SDK, browser, console, TV, or
VR runtime inspected). Key facts: Windows x64-only MinGW build
(`build_toolchain.py:35-52`, `build.py:76-78,1347,255`); OpenGL 3.3 via
GLFW+GLAD (`src/renderer/renderer.cpp:53-75`); `InputRouter` sources
Host/Win32/Agent/Scenario only (`src/input/input-router.h:15`), no touch/VR/TV
adapters; `MimitaNet::PROTOCOL_VERSION = 53`
(`src/host/generated/packet-registry-v1.h:12`); code/script editor aspirational
(`docs/specs/creator-tools/meta.md:18`), no Lua/Luau runtime.

## Coordination

- `ctx-29bcf8b799cf` acknowledged; canonical home kept on the umbrella goal,
  with the matrix child linked as `related` (one routing correction recorded).
- Messaged `jorj1357` to keep mobile-issue field ownership and `survive-
  disaster-primitives` with the cross-platform evidence-map answer.

## Not claimed

No platform is marked supported. All non-Windows rows remain
`inferred`/`unknown`/`blocked_external` until pinned evidence exists.
