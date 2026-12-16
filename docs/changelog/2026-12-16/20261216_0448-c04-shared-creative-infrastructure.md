# C01 runtime-proof fixes and C04 shared creative infrastructure: generalized property/keyframe/timeline/time model, console/Lua/C02 accessibility and runtime verification

# Task

- Task ID: C01-selftest-runtime + C04-shared-creative-infrastructure
- Session ID: ses_d83ea59acffetSitWsOrJsRh8H
- Owner: creative-kernel-agent2 (Stage 4 Agent 2 of 4)
- Focus: complete `issue-7c09f9f8bea1` C01 runtime selftest proof (console/Lua/persistence/selftest) and implement/verify `issue-bb26b5394484` C04 shared creative infrastructure under parent `issue-7fa82d2dcce5`: generalized properties, keyframes, interpolation capability matrix, rational clocks/time remapping, timelines/tracks/clips/markers, shared C01 operation/history/persistence, console/Lua/C02 discoverability, custom Lua interpolation determinism/sandbox, and interfaces published for C06/C08/C09.
- Status: C01 selftest runtime proof PASS on generation 1316 (console 25/25, Lua 24/24, persist write 2/2, persist reopen 5/5); C04 offline tests PASS (211 checks/5 mutants + 52 checks/3 mutants) and runtime verified on generation 1321 (demo 41/41, reload 6/6, lua 23/23 = 70/70 assertions). No Gate 1/Gate 2 or human acceptance claim.
- Date, time, timezone: 2026-12-16T04:48:00Z, ISO 8601
- Branch: codex/creative-studio
- Base commit: 2ee192f21 (working tree already dirty with concurrent C01/C02/C03/C05/C06/C10/vehicle changes preserved; this session did not commit)
- Final commit: uncommitted

# Pre-existing changes

The shared checkout already contained concurrent C01/C02/C03/C05/C10/vehicle changes, generated docs/registry updates and Stage 1-3 creative docs. This session modified only the files listed below plus queued build notes and coordination records; C02 registry (`config/luau/capabilities.json`), `src/luau/*`, C03, C05 and vehicle source were not edited by this session. Build notes were queued before compiler-input saves where required; `creative-lua.cpp` integration note `c178d45a1ab5` was queued before the flat-args fix save; earlier C04 foundation notes `ee29920eaa35`/`d6ebcd494860` and C01 selftest notes covered earlier saves.

# Requested behavior

User requested continued C01/C04 implementation and verification: make generalized creative foundations accessible through Lua, console and discoverable C02 registry; expose property/keyframe/timeline/track/clip/marker/time-remapping operations; route GUI/console/Lua through the same underlying operations; integrate persistent mutations with C01 history/undo/redo and canonical state; preserve independent local timeline/viewport state; verify custom Lua interpolation determinism/sandboxing; reuse existing widgets/owners; execute runtime scenarios/regressions/mutations; and publish interfaces to unlock C06/C08/C09.

# Decision record

## Change: C04 shared property/keyframe/timeline/rational-time foundations routed through the single C01 operation pipeline

- Problem and observed evidence (run/issue link): `issue-bb26b5394484` and R-CREATIVE-PROP-01/R-CREATIVE-TIME-01 require one typed property/keyframe/interpolation/rational-time/timeline model reused by editors; C01 only had object-local keyframes and `unsigned` time_us with no typed interpolation matrix, quaternions, Bezier/custom interpolation, rational remap or timeline document, and C01/C04 had to remain on the single operation/journal/history owner.
- Options considered:
  1. Add editor-specific keyframe/timeline structs to video/replay/audio owners - rejected because R-CREATIVE-PROP-01 and the user forbid another video-specific keyframe or timeline system and would fragment hash/time semantics.
  2. Add a second Lua/console mutation path bypassing `CreativeKernel::submit` - rejected because it would bypass duplicate/stale/authorization checks, journal, snapshots and undo/redo and violate R-CREATIVE-OP-01.
  3. Store C04 state only in memory/view state or treat custom Lua interpolation as arbitrary C++/Lua eval - rejected because durable edits must survive restart/reload and canonical hashing, and arbitrary code/nondeterminism would violate sandbox and determinism proof.
  4. Chosen: new shared C04 owners under `src/creative/` (`creative-property`, `creative-time`, `creative-timeline`) plus `creative-service` read/eval facade; extend C01 kernel canonical state with `properties` and `timelines` sections and durable op types `property.define`, `property.keyframe`, `timeline.create`, `timeline.track`, `timeline.clip`, `timeline.marker`, `timeline.remap`; console `creative` subcommands and Lua `creative.*` convenience functions build the same C01 envelope; C02 native capabilities register unique creative.* entries without colliding with existing C03 config entries; custom Lua callbacks run inside the stripped Luau sandbox, are invoked twice and type-validated, while default/console evaluation only accepts host-validated deterministic interpolators.
- Why this option: reuses one hash/journal/undo owner and existing C01 operation envelope; gives exact rational reference values, deterministic serialization and cross-interface parity; keeps local view state excluded; lets C06/C08/C09 reuse property/timeline/time owners instead of duplicating.
- Falsifiable check (event or metric that proves it worked): `devscripts/module_verify.py creative_c04` 211 checks/5 mutants PASS; `devscripts/module_verify.py creative_c04_timeline` 52 checks/3 mutants PASS; gen1321 runtime `creative_c04_demo_v1` run 20261216_044404 PASS 41/41, `creative_c04_reload_v1` run 20261216_044436 PASS 6/6, `creative_c04_lua_v1` run 20261216_044453 PASS 23/23; exact values linear 10, cubic 6.307136251450789, slerp y 0.19509032201612825, nlerp y 0.18736555, remap seeks 17/4 (ramp/freeze), 6/1 catch-up, 19/2 reverse; separate-process reload exact key 20 and seeks; Lua nondeterministic/sandbox callbacks rejected and deterministic custom function returns 25; console/Lua canonical hash/revision parity equal.
- Rollback: revert the changed/added C04 and C01 files listed in the table below; remove new tests/scenarios/evidence docs; delete queued pending notes if a build has not consumed them; regenerate packet ledger if a reverted source line-shift requires it. No production/website changes.

## Change: C01 selftest journal scan made type-safe for arbitrary canonical events

- Problem and observed evidence (run/issue link): gen1309 run 015034 exposed `type_error.306` on null `fields`; after null-safe extraction, gen1312 run 023303 exposed `type_error.302` on numeric `operation_id` in unrelated `rpg.*` journal records during `creative selftest`.
- Options considered: (1) restrict selftest to only creative events before parsing - rejected because the contract explicitly asserts prohibited events are absent across the actual canonical journal; (2) catch exceptions and skip all records - rejected because it could hide malformed required creative lifecycle events; (3) chosen: add `eventFields` null-safe object extraction and `stringField` type-safe string extraction, preserving all checks/assertions and ignoring non-string/non-object unrelated records.
- Why this option: minimal selftest-only fix in `creative-kernel.cpp`; keeps event-contract strictness for valid creative records and avoids fragility from other subsystems' numeric fields.
- Falsifiable check (event or metric that proves it worked): C01 `creative selftest` completed PASS with 26 checks/7 mutations; runtime scenarios on gen1316: console 040701 PASS 25/25, lua 040738 PASS 24/24, persist_write 040812 PASS 2/2, persist_reopen 040830 PASS 5/5; no further selftest exceptions in gen1321 C04 runs.
- Rollback: revert `src/creative/creative-kernel.cpp` selftest helper changes only.

# Exact implementation changes

## File: `src/creative/creative-property.h`, `src/creative/creative-property.cpp` (new)

- Typed property model (`scalar`, `vector2/3/4`, `color`, `position`, `rotation`, `scale`, `boolean`, `enum`, `string`), explicit interpolation capability matrix (continuous types: constant/linear/cubic_bezier/custom_lua; rotation: constant/linear/cubic_bezier/quaternion_nlerp/quaternion_slerp/custom_lua; discrete types: constant only), finite-value and quaternion non-zero validation.
- Keyframe model/to/from JSON, canonical SHA-256 hash reusing `MimitaWorldProject::sha256Hex`, deterministic insert/update/delete/move/copy/paste primitives, exact-key evaluation and boundary hold, linear/Bezier easing, quaternion nlerp/slerp, host-validated deterministic built-in custom interpolators (`ease_quad`, `ease_smoothstep`, `ease_cubic_in_out`), unknown-id rejection, keyframe ID uniqueness and sorted-time validation.

## File: `src/creative/creative-time.h`, `src/creative/creative-time.cpp` (new)

- Exact normalized `Rational` int64 arithmetic with overflow errors, floor/ceil/round conversion, explicit clock domain names and conversions (ticks/seconds/frames/samples), frame counts across 24/60/120/240 fps.
- `TimeRemap` piecewise segments with exact linear speed-ramp integration, explicit freeze, negative reverse speeds, catch-up speed calculation, resync, exact constant/freeze inversion and marked-approximate ramp inversion, discrete event boundary sampling preserving source tick/time and order at every output fps.

## File: `src/creative/creative-timeline.h`, `src/creative/creative-timeline.cpp` (new)

- `TimelineDocument` tracks/clips/markers with validation, non-overlap, JSON persistence, canonical hash, clip insert/delete/move with close-gap ripple, copy/paste with unique IDs, marker create/move/delete and timeline-to-source time mapping.
- Separate `TimelineViewState`/`TimelineSelection` (zoom, playhead, active tool, selection) never included in document JSON/hash.

## File: `src/creative/creative-service.h`, `src/creative/creative-service.cpp` (new)

- `evaluateProperty` reads canonical state through `CreativeKernel::queryProject`, parses stored `PropertyTrack`, evaluates with optional custom callback or built-in validated custom resolver, emits `creative.keyframe.evaluated` (including exact value fields `value_0..`, `numeric_value`, interpolation/type/revision/hash) or `creative.keyframe.evaluation_failed`.
- `seekTimeline` maps timeline_us through clip source range or stored rational remap, parses fps rational, emits `creative.timeline.seek_completed` with exact rational strings/decimals/source_us/output_frame and gap errors.
- `registerCreativeCapabilities` registers C02 native capabilities via `CapabilityRegistry::registerNativeCapability`; skips names already owned by config/console entries so no duplicate validation errors.

## File: `src/creative/creative-kernel.h`, `src/creative/creative-kernel.cpp`

- Extended canonical/empty state with `properties` and `timelines` object sections; included them in full/diff/touched undo-redo restoration so C04 mutations persist in snapshots/journal and participate in author-scoped undo/redo.
- Added known/validated/authorized op types `property.define` (create capability), `property.keyframe` (keyframe capability), `timeline.create` (create), `timeline.track`/`clip`/`marker`/`remap` (write); validation rejects invalid target/type/interpolation/remap/clip overlap/missing entities; apply handlers mutate C04 models, store normalized JSON, emit `creative.property.defined`, `creative.keyframe.{created,updated,deleted}`, `creative.timeline.{created,remap.updated}`, `creative.timeline.track.added`, `creative.timeline.clip.{added,moved,removed}`, `creative.timeline.marker.{created,updated,deleted}` through the single operation pipeline.
- Preserved all existing C01 operations/events/selftest; added type-safe string/object extraction in selftest event journal scan (`eventFields`, `stringField`) to ignore numeric/null unrelated fields.

## File: `src/creative/creative-commands.cpp`, `src/creative/creative-lua.cpp`

- Console `creative` subcommands: `timeline-create`, `track-add`, `clip-add`, `clip-move`, `clip-delete`, `marker-create`, `marker-move`, `marker-delete`, `remap`, `property-define`, `keyframe <insert|update|delete|move>`, `evaluate`, `seek`; each mutation constructs the same C01 `OperationRequest`; read paths call shared service; `registerCreativeCapabilities()` invoked once at registration.
- Lua `creative.*` additions: `property_define`, `property_keyframe`, `timeline_create`, `timeline_track`, `timeline_clip`, `timeline_marker`, `timeline_remap`, `evaluate_property(opts, fn?)`, `timeline_seek(opts)`; option tables accept flat operation fields or `args`; `hasExplicitArgs` fix ensures flat fields are not lost to default `args_json="{}"`; Lua custom interpolation callback invoked twice for determinism, sandboxed in existing Luau runtime, and result/type validation errors propagate as `evaluation_failed`; capability-called events emitted.

## File: `config/module-targets.json`, `devscripts/quality/creative_c04_test.cpp`, `devscripts/quality/creative_c04_timeline_test.cpp` (new tests)

- Added `creative_c04` and `creative_c04_timeline` independent module verification targets compiling only C04 modules + SHA-256 owner + offline test; 211 checks/5 mutants and 52 checks/3 mutants PASS; no game-build dependency.

## File: `devscripts/scenarios/creative_c04_demo_v1.json`, `creative_c04_reload_v1.json`, `creative_c04_lua_v1.json` (new)

- Visible serialized runtime demo (steps cover timeline, track, clips, marker create/move/delete, property/keyframe insert/update/move semantics, interpolation switches, exact numeric evaluations, rational slow-motion/freeze/catch-up/reverse seeks, C02 validate/describe/list/call, undo/redo, reopen) with 41 assertions.
- Separate-process reload scenario (6 assertions); Lua parity/custom interpolation determinism/sandbox scenario (23 assertions) using `luau_eval` with no semicolons/whitespace-safe single-line scripts and Lua table segments.

## File: `docs/specs/creator-tools/creative-platform-architecture.md`, `docs/evidence/creative-c04/c04-scenario-contract.md`, `docs/evidence/creative-c04/c04-interface-publication.md` (new/updated)

- Recorded C04 foundation, integration and verified-decision logs, scenario/reference contract and published reuse interfaces for C06/C08/C09; C02/C03 source/config untouched.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `src/creative/creative-property.h/.cpp` | absent | typed property/keyframe/interpolation model | single C04 property owner | Remove-Item |
| `src/creative/creative-time.h/.cpp` | absent | rational clocks/remap/discrete event model | single C04 time owner | Remove-Item |
| `src/creative/creative-timeline.h/.cpp` | absent | timeline tracks/clips/markers/view state | single C04 timeline owner | Remove-Item |
| `src/creative/creative-service.h/.cpp` | absent | evaluation/seek facade + C02 native capabilities | shared console/Lua/GUI access | Remove-Item |
| `src/creative/creative-kernel.cpp/.h` | C01 object/asset/render state and keyframe op only; null/type-unsafe selftest journal scan | C04 sections/ops/events + string-safe selftest scan | durable history/persistence/integration | git checkout -- (or revert hunks) |
| `src/creative/creative-commands.cpp` | C01/create/submit/open/undo/etc only | C04 console subcommands + native registration | console access to same ops | git checkout -- |
| `src/creative/creative-lua.cpp` | C01 project/submit/undo/etc bindings | C04 convenience bindings + custom Lua callback + flat args fix | Lua access/parity/sandbox proof | git checkout -- (or revert hunks) |
| `config/module-targets.json` | C02 module targets | +creative_c04, +creative_c04_timeline | offline compile/run/mutation proof | remove added targets |
| `devscripts/quality/creative_c04_test.cpp` | absent | 211-check/5-mutant offline verification | T/M-KF/TIME/CAM proof | Remove-Item |
| `devscripts/quality/creative_c04_timeline_test.cpp` | absent | 52-check/3-mutant offline verification | timeline/ripple/view-hash proof | Remove-Item |
| `devscripts/scenarios/creative_c04_demo_v1.json` | absent | visible 41-assertion runtime demo | V-SINGLE/C04 visible proof | Remove-Item |
| `devscripts/scenarios/creative_c04_reload_v1.json` | absent | 6-assertion separate-process reload proof | durability/reopen proof | Remove-Item |
| `devscripts/scenarios/creative_c04_lua_v1.json` | absent | 23-assertion Lua parity/custom/sandbox proof | A-KF-07/parity/custom proof | Remove-Item |
| `docs/specs/creator-tools/creative-platform-architecture.md` | C04 rules/earlier decisions | appended C04 integration/verified decision logs | durable spec decision record | revert appended sections |
| `docs/evidence/creative-c04/*.md` | absent | contract, runtime evidence, interface publication | evidence/handoff for C06/C08/C09 | Remove-Item |

# Contract / ABI changes

- C01 operation types extended with `property.define`, `property.keyframe`, `timeline.create`, `timeline.track`, `timeline.clip`, `timeline.marker`, `timeline.remap`; project canonical state schema remains version 2 with new object sections `properties` and `timelines` (additive, normalized empty on old projects); operation envelope/version 2 unchanged.
- New console `creative` subcommands and Lua global functions listed above; C02 native capability entries added at runtime with existing names skipped to preserve C03 config ownership; custom Lua interpolation callback contract `fn(from,to,t,id)` deterministic/type-validated/sandboxed.
- Reverse compatibility: existing C01/C02/C03 operations/bindings remain; revert table restores previous behavior; no external network/production changes.

# State / schema changes

- Project canonical state now always carries `properties`/`timelines` object sections; old snapshots loaded through `canonicalState` add empty sections; v1/v2 migration round-trip selftest and C01 persistence scenarios remain PASS.
- Durable C04 keyframes use microsecond `time_us`; remap segments persist normalized rational `{num,den}` under `timelines[tid].remaps[clipId]`; view state remains excluded from state/hash. Migration v2->v1 rejects lossy keyframes as before; C04 state is optional/additive (no destructive migration).

# Validation

- Offline/static:
  - `python devscripts/module_verify.py creative_c04` -> `{"checks":211,"failed":0,"mutations_detected":5,"passed":true}`.
  - `python devscripts/module_verify.py creative_c04_timeline` -> `{"checks":52,"failed":0,"mutations_detected":3,"passed":true}`.
  - Syntax-only compile verification of `creative-property/time/timeline/service/kernel/commands/lua` (no errors; only expected missing-exe from `-fsyntax-only` harness) and later gen1321 `creative-lua.cpp` compiled (22.687s).
  - `python devscripts/spec-lint.py --changed` -> 0 errors, 0 warnings; `source_manifest.py --check`, `packet_registry_codegen.py --check`, `check-json-contracts.py --changed` PASS.
- Build/compile evidence:
  - Gen1314/1315/1316 built C04 foundation/integration (creative-kernel compiled gen1314; creative-service/commands/lua compiled gen1315/1316; gen1321 build 470850 compiled creative-lua fix, published DLL sha256 `57b60c72c684dd85b16f33ee12fd7708ee5e496f32df6515fea253df9a0a063e`).
  - Build posts mortems: no compile/link error; C04 build note `c178d45a1ab5` attached to gen1321; no separate second build while one active.
- Runtime/event evidence (isolated visible RPG Grasslands runs):
  - C01 gen1316: console run `20261216_040701` PASS 25/25 (selftest included); Lua `040738` PASS 24/24; persist_write `040812` PASS 2/2; persist_reopen `040830` PASS 5/5. Earlier gen1314 console run `20261216_034041`/040701 confirmed selftest recovery after stringField fix.
  - C04 gen1321: `creative_c04_demo_v1` run `20261216_044404` PASS 41/41, result `logs/2026-12-16/20261216_044404/scenario-results/creative_c04_demo_v1-scenario-creative_c04_demo_v1-afd1bcd4.json`; `creative_c04_reload_v1` run `20261216_044436` PASS 6/6, result `...-ba751fca.json`; `creative_c04_lua_v1` run `20261216_044453` PASS 23/23, result `...-3443d840.json`. Earlier gen1319 demo `043626` PASS 41/41 and reload `043659` PASS 6/6 were also observed. Proof records: `evidence-481c6906dfb4` (demo), reload and lua proof records returned `result=proven`.
  - Measured values: linear midpoint 10; cubic-bezier midpoint 6.307136251450789; slerp y 0.19509032201612825; nlerp y 0.18736555; remap seeks timeline 4.0s source 4/1 frame 96, 4.5s source 17/4 frame 108, 5.0s freeze 17/4, 6.0s catch-up 6/1, 7.5s reverse clip2 19/2 frame 180; reload exact key 2s value 20 and seeks; Lua deterministic custom interpolation 25, nondeterministic error `custom Lua interpolator is not deterministic`, sandbox `os.time()` rejection; zero rejected ops on parity projects, zero `process.crash`, zero `luau.runtime.execution.failed` in Lua scenario.
- Regression/mutation coverage: offline mutations M-OP/UNDO/CANON from C01 selftest plus C04 M-KF-01/02/03, M-TIME-01, M-CAM-01, M-TL-01/02/03 all detected; existing C01/C02/C05 scenarios preserved by shared tree and Agent1 proofs.

# Measured evidence

- Before C04: only C01 object-local keyframes (linear/constant interpolation limited), no typed property capability matrix, quaternion nlerp/slerp, rational remap/freeze/reverse/catch-up, timeline document/tracks/clips/markers, console/Lua C04 operations or C02 discoverable C04 native entries.
- After C04: 3 new shared model TUs + service TU compile into game DLL; 263 offline checks and 8 mutations pass; 70 runtime assertions pass across demo/reload/Lua; numeric values exact/rational as above across 24/60/120/240 fps identities; separate-process reload pins state; Lua/console parity hash/revision equal; C02 native capabilities discovered and called. Build time for fix TU 22.7s; no runtime crash.
- Timestamps: C04 foundation/integration implementation 2026-12-16T02:00–04:40Z; gen1321 publish 04:41:32Z; runtime runs 04:44:04–04:44:53Z; evidence recorded 04:47–04:48Z.

# Regression review

- Regression entry appended: no new human-confirmed regression; C01 selftest null/type exceptions were pre-verification defects in new session code fixed before C01 runtime proof. Existing C01/C02/C03/C05 runtime behavior preserved by Agent1 final gen1316 proofs (C01 console/Lua/persist, C02 33/33, C05 completeness/vehicle/mutations); no C02/C03/C05 source edits in this session. Related regression paths: none.

# Human acceptance

- Human acceptance: not claimed. Agent1 must update ledger/parent verification and coordinate C06/C08/C09 unlock/assignment; interface publication is `docs/evidence/creative-c04/c04-interface-publication.md`. C06/C08 already noted unlocked by Agent1 per owner decisions; C09 remaining media/codec/licensing decisions remain owner decisions. No Gate 1/Gate 2 or visual/human acceptance claim.
