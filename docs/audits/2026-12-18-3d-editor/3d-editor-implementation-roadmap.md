# Proposed dependency roadmap

No new product code was written. Reuse existing owners; avoid parallel replacements. Each phase requires accepted spec/rule IDs, an approved root dev-loop build if needed, pinned runtime proof with explicit assertions, and human acceptance of visible behavior.

| Phase | Implement / decide | Reuse | Gate 1 and Gate 2 |
|---|---|---|---|
| 0 | Resolve open questions, canonical ledger crosswalk | entity-editor ledger, creative-platform and world-project specs | Every feature has owner, intended behavior, units/errors, proof; owner review |
| 1 | Repair fundamentals: Ctrl selection, camera, 1–4 gizmo, part ray placement | InputRouter, MapEditor, MapConfigRegistry | Both input routes; UI click/drag/undo/reopen, render proof; user confirms |
| 2 | Universal graph, stable identity and migration | WorldProjectStore, creative-kernel, typed map adapter | Model+children, rename/reparent, cyclic/stale refs, roundtrip |
| 3 | Schema inspector and object explorer | existing UI and creative property owner | mixed values, numeric expressions, errors, group/delete/undo and viewport sync |
| 4 | Complete appearance and per-face asset flow | material config, authored renderer | six faces, alpha independence, UV and asset refs, pixel checks |
| 5 | Server script service/tag/clone API | Luau host/registry, graph | tagged healing pool and clone independent IDs, hot reload error handling |
| 6 | Actor authoring and shared time/animation | native actor presets, animation panel, C04 core | two NPCs, unique IDs, 30-tick animation scrub/save/runtime playback |
| 7 | Playtest and collaboration | PlaytestSnapshot, WorldEditSession, transport | authored hash preserved; two clients edit/conflict/undo/reconnect; own process cleanup |
| 8 | Attachments and constraints; physical material extension | existing solver/body/contact authority | connect two parts, move anchored endpoint, hinge/spring/weld/rope separately, endpoint deletion and reload |
| 9 | Asset import/export/distribution | GLB loader, package import/export and asset refs | each claimed format reimports without silent loss; offline hash/cache and peer transfer |
| 10 | Full authored RPG slice | prior minimum capabilities | blank project -> pool/door -> tag scripts -> NPC template/idle -> spawn/kill/reward -> inventory persistence -> Stop/reopen -> two clients |

## First executable slice

Phase 1 scenario: create/open template, add an approved default-size block on known floor, Ctrl add second object, move + cancel, scale/rotate, paste, undo/redo, save/reopen. Assert model coordinates, render and collision align, one undo per committed gesture, no mutation on cancel. Fault mutations: wrong modifier, wrong placement fallback, duplicate ID, double undo, stale transform, invisible handles. Human checks same interaction. Do not conflate static checker or event counters with actual appearance. Confirm placement and default before changes. Use existing test scenarios and root train, never a standalone compiler.

## Scope boundary

Do not make new native physics or universal timelines to repair elementary editor input. Settle identity and graph first so constraints/scripts/rigs share one reference mechanism. Keep current generation 1372/1383 historical results separate. Final release proof requires direct user visual acceptance and independent fresh-PC and multiplayer verification. No estimated completion date until phase scopes and build costs measured.
