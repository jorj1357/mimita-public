# Creator Studio: project-backed script contract

## Objective

Advance the Creator Studio goal from current-buffer Luau execution toward
project-backed script documents, without implementing persistence before the
world-project storage owner agrees on the content-hash migration.

## Changes

- Updated `docs/specs/creator-tools/code-editor.md` with project script open,
  persistence, package verification and rejection events; hash and failure
  indicators; a working-copy/version/draft/package contract; the current
  generation 1032 execution evidence and measured performance misses; and the
  open version-ID migration decision.
- Updated `docs/specs/world-projects/world-projects.md` with the matching
  script document target contract and explicit owner-review gate.
- Raised the versioning decision in the append-only discussion for
  `issue-5534074d9309`.

## Evidence

- Existing owner confirmed in source: `WorldProjectStore::saveVersion` sets
  version ID and `map_sha256` to the canonical map SHA-256; `tree_sha256`
  hashes map SHA plus dependencies. `readVersion` rejects IDs that do not
  equal the map SHA-256. `exportPackage` includes `map.json`, `version.json`,
  and dependency blobs. Source: `src/worldproject/world-project-store.cpp`.
- Existing project types contain map/version/dependency metadata but no script
  document collection: `src/worldproject/world-project-types.h`.
- Prior runtime evidence: generation 1032, run `20261204_183905`, with
  `code_editor.scratchpad.opened`, Luau compile/execution events, and
  `code_editor.scratchpad.run`. This proves in-memory current-buffer execution,
  not typing, visible UI acceptance, script persistence, or reopen behavior.
- Performance from that run: 549 of 4727 client frames exceeded 4.167 ms
  (11.6%); 139 of 2020 server ticks exceeded 16.667 ms (6.88%). This does not
  meet the requested 240 FPS / 60 Hz target.
- `git diff --check` passed for the two edited specs. No code, build, or new
  runtime test was performed in this activation.

## Review status and next step

The schema and events are a target draft, not an agreed storage migration.
Implementation remains blocked on world-project owner review of version IDs,
manifest shape, compatibility reads, draft representation, safe path/size
caps, and atomic import/promotion. Continue other Creator Studio work while
that review is pending. The scratchpad remains an in-memory editor; the full
video editor, audio editor/TTS, code workspace, sample place, and performance
acceptance remain outstanding.

## Focused review

- Skill applied: `docs/skills/spec-behavior-review-v1.md`.
- Related contracts reviewed: `docs/specs/creator-tools/code-editor.md`,
  `docs/specs/world-projects/world-projects.md`, and
  `docs/specs/mods/luau-scripting.md`.
- Owner evidence reviewed: `src/worldproject/world-project-types.h` and
  `src/worldproject/world-project-store.cpp`.
- Human visual and interaction acceptance remains required for the editor UI.
