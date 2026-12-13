# issue-73e423aeeda7: Make hitfx JSON fields documented and verifiably effective

## Human report (verbatim, immutable)

> C:\\mimita-v9\\config\\hitfx.json  need to amke it so this file has comments for everyt hing every time something showos like wath situaton and some fields dotn work, wen ened a json checker like  a pthon script that u rnu so that every time u make a json  every single field in it  is editable/called in teh game and effects omething not liek a fake field; also what little sphere that shows up when u shoot like i cant disable it  idk where it is  like  it  was impact tick but idk


## Summary

Document each active `config/hitfx.json` field with the event/context that displays it and its supported value semantics. Add a Python checker that uses the same comment-tolerant JSON format as the game, rejects unknown or ignored fields, checks schema/type/range, and verifies each field maps to an actual runtime reader and behavior owner. Investigate and fix the small sphere emitted on weapon hits so the user can disable it. Keep configuration documentation separate from proof that runtime behavior changes; use controlled field mutations and live events/journal evidence.

## Reproduction

Open `config/hitfx.json` and shoot a target in a mode where weapon damage is applied. The user reports a small impact tick/sphere remains visible and cannot be disabled. The currently modified working copy has `impactTick.radius=0` and `impactTick.lifetime=0`.

## Expected behavior

Every active hitfx setting explains what visual/event invokes it and how its value affects appearance/timing. A supported disable field for the weapon-hit impact tick prevents the sphere from spawning in every local, network, and replay path where that effect is generated.

## Acceptance criteria

1. Inventory every effective `config/hitfx.json` field and document triggering context, units/range, reload/application boundary, and source owner.
2. Checker accepts the current comment-tolerant file and has passing/failing fixtures for malformed syntax, missing/unknown/wrong-type fields, and a declared field without a loader/runtime consumer; no fake field passes.
3. Every field has explicit evidence mapping to a config reader and consumer; intentionally deprecated/dead fields are deleted or reported.
4. Add/confirm an explicit `impactTick` disable control and ensure all weapon-hit spawn routes honor it, including replay.
5. Through dev-loop run a real hit scenario: enabled positive control produces the effect; disabled setting produces no impact-tick spawn/render event; other configured hit effects still work.
6. Mutation test makes checker/runtime assertion fail, then restore and pass. Add and validate a changelog; preserve pre-existing dirty edits.

## Paths

- `config/hitfx.json`
- `src/effects/hit-effects-config.cpp`, `src/effects/hit-effects.h`, `src/effects/effect-part.cpp`
- `src/combat/weapon-fire-damage.cpp`, `src/network/multiplayer-shots.cpp`, `src/engine/engine-tick-net.cpp`, `src/engine/engine-tick-camera.cpp`
- `devscripts/`
- `docs/architecture/json-configuration/json-configuration.md`
- `docs/specs/effects/effects.md`

## Evidence and current findings

Observed in source: `src/effects/hit-effects-config.cpp:203-207` reads `impactTick.color`, `radius`, and `lifetime`; there is no `impactTick.enabled` field. `src/effects/effect-part.cpp:236-254` always creates an `impact_tick`; its config-based helper supplies the configured color/radius. Weapon-hit paths call the helper from `src/combat/weapon-fire-damage.cpp:605,818`, `src/network/multiplayer-shots.cpp:845`, and `src/engine/engine-tick-net.cpp:1339`. Replay reconstructs the effect at `src/engine/engine-tick-camera.cpp:2345-2354`; full replay behavior still needs tracing.

Observed: the working copy of `config/hitfx.json` has comments and a zero radius/lifetime under `impactTick`. Python `json.loads()` rejects these comments. Do not strip comments with a naive regular expression; it can alter `//` inside quoted strings. Identify the runtime parser's accepted syntax and reuse that parser or implement a string-aware conversion.

No live run was inspected. There is no current generation, run ID, or runtime proof yet. The working tree already contains numerous unrelated edits, including `config/hitfx.json`; preserve them and inspect the live file before any edit.

## Risk and proof expectation

Config field removals or loader changes can break existing tuning. A checker must not claim a field works merely because it is parsed or mentioned in a comment. Disabling this tick must not disable independent explosions, world impacts, damage numbers, decals, or replay effects. Runtime proof must pin EXE/DLL identity, run ID, mode/map, config hash, journal path, firing event identity, and effect spawn/render counts. Human visual acceptance remains required.

## Decision record

- Problem/evidence: existing JSON architecture says schema validation and runtime consumption are separate responsibilities; this issue has an uncertain visual origin whose config reader and spawn routes can be traced. Current source shows no explicit `impactTick.enabled` field, while the user reports the visual persists with current zero radius/lifetime values.
- Options considered: (1) change `radius` semantics silently, rejected because the current zero may be clamped or overridden and it would leave no explicit enable contract; (2) make a narrowly scoped fix without proving the loader/consumer path, rejected because the user's larger request is to prevent ineffective fields and runtime proof is not yet gathered; (3) inventory the whole file, make a checker tied to actual schema/readers/consumers, and add an explicit disable gate tested across local/network/replay routes, chosen.
- Why chosen: it addresses both the reported sphere and the system-level cause of confusing/unverifiable JSON fields.
- Falsifiable check: with the effect enabled, a pinned real hit run records the expected impact-tick spawn/render; with it disabled, the same hit does not, while unrelated hit effects remain. The checker must fail when a field has no reader or behavior owner and accept after restoring a valid mapping.

## User context

### 2026-12-13T01:21:25.199Z — hitfx-impact-disable

<!-- user-context:ctx-a4d30e80cad8 -->
Context: `ctx-a4d30e80cad8`
Source reference: `generated:source-08f71f0af4a4`

> C:\\mimita-v9\\config\\hitfx.json  need to amke it so this file has comments for everyt hing every time something showos like wath situaton and some fields dotn work, wen ened a json checker like  a pthon script that u rnu so that every time u make a json  every single field in it  is editable/called in teh game and effects omething not liek a fake field; also what little sphere that shows up when u shoot like i cant disable it  idk where it is  like  it  was impact tick but idk

## Attempt

### 2026-12-13T01:22:14.285Z — hitfx-impact-disable

Source: build (build-request-f43d94650b32:requested)
Hypothesis: Build user-authorized R-HITFX-IMPACT-TICK-01 code/config implementation and produce exact executable/runtime evidence for the disable control.
Result: unknown
Files: config/hitfx.json, src/effects/hit-effects.h, src/effects/hit-effects-config.cpp, src/effects/effect-part.h, src/effects/effect-part.cpp, src/engine/engine-tick-camera.cpp, docs/specs/effects/effects.md
Build: build-request-f43d94650b32 generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-13T01:22:17.629Z — hitfx-impact-disable

Message: `msg-2d0a17e7d67e` (build-approval)

Subject: Build approval requested: build-request-f43d94650b32

Build request build-request-f43d94650b32 from hitfx-impact-disable is waiting for a peer decision.

Paths: config/hitfx.json, src/effects/hit-effects.h, src/effects/hit-effects-config.cpp, src/effects/effect-part.h, src/effects/effect-part.cpp, src/engine/engine-tick-camera.cpp, docs/specs/effects/effects.md
Expected seconds: 900
Why: Build user-authorized R-HITFX-IMPACT-TICK-01 code/config implementation and produce exact executable/runtime evidence for the disable control.

Reply with `agent-coord.py build approve build-request-f43d94650b32` or `agent-coord.py build reject build-request-f43d94650b32 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-13T01:23:19.945Z — hitfx-impact-disable

Message: `msg-5a00e1757996` (build-approval)

Subject: Second approval ask: impact tick build

Second bounded ask for approval of build-request-f43d94650b32. This shared integration build includes R-HITFX-IMPACT-TICK-01 and requires the DLL. Current sample is 90.4% CPU and 1968 MB available RAM, so it cannot start while the resource policy is over limit. Please approve/reject in this thread.

## Agent suggestion

### 2026-12-13T01:23:20.654Z — hitfx-impact-disable

Implementation added an explicit impactTick.enabled (default false in the currently modified config), tags config-driven replay entries, and gates live/replay reconstruction while leaving direct ticks untouched. Source trace: config-driven callers include weapon-fire-damage.cpp, multiplayer-shots.cpp, and engine-tick-net.cpp; direct explicit calls also serve explosions/disaster/UI, which the gate deliberately excludes. Spec rule R-HITFX-IMPACT-TICK-01 is pending the build and exact runtime proof. spec-lint.py --changed reports this rule as pending and also reports unrelated errors in already modified dashboard/launch-feedback specs. Build request build-request-f43d94650b32 is proposed; approval required and current CPU sample is over resource limit.

## Attempt

### 2026-12-13T01:26:25.009Z — hitfx-impact-disable

Source: build (build-request-f43d94650b32:rejected)
Hypothesis: build build-request-f43d94650b32 reached rejected
Result: fail
Build: build-request-f43d94650b32 generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Attempt

### 2026-12-13T01:27:36.139Z — hitfx-impact-disable

Source: build (build-request-dd3c33ec8a9c:requested)
Hypothesis: train train-b9de4cd2d73e: R-HITFX-IMPACT-TICK-01 explicit disable gate across live/replay, with effects spec field contract
Result: unknown
Files: config/hitfx.json, docs/specs/effects/effects.md, src/effects/effect-part.cpp, src/effects/effect-part.h, src/effects/hit-effects-config.cpp, src/effects/hit-effects.h, src/engine/engine-tick-camera.cpp
Build: build-request-dd3c33ec8a9c generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-13T01:27:37.388Z — hitfx-impact-disable

Message: `msg-6bc30c86d1e3` (build-approval)

Subject: Build approval requested: build-request-dd3c33ec8a9c

Build request build-request-dd3c33ec8a9c from hitfx-impact-disable is waiting for a peer decision.

Paths: config/hitfx.json, docs/specs/effects/effects.md, src/effects/effect-part.cpp, src/effects/effect-part.h, src/effects/hit-effects-config.cpp, src/effects/hit-effects.h, src/engine/engine-tick-camera.cpp
Expected seconds: 0
Why: train train-b9de4cd2d73e: R-HITFX-IMPACT-TICK-01 explicit disable gate across live/replay, with effects spec field contract

Reply with `agent-coord.py build approve build-request-dd3c33ec8a9c` or `agent-coord.py build reject build-request-dd3c33ec8a9c --reason "..."`.

## Agent discussion and suggestions

### 2026-12-13T01:28:20.678Z — hitfx-impact-disable

Message: `msg-ef4d23ae2fa5` (build-approval)

Subject: Build approval requested: build-request-dd3c33ec8a9c

Build request build-request-dd3c33ec8a9c from hitfx-impact-disable is waiting for a peer decision.

Paths: config/hitfx.json, docs/specs/effects/effects.md, src/effects/effect-part.cpp, src/effects/effect-part.h, src/effects/hit-effects-config.cpp, src/effects/hit-effects.h, src/engine/engine-tick-camera.cpp
Expected seconds: 0
Why: train train-b9de4cd2d73e: R-HITFX-IMPACT-TICK-01 explicit disable gate across live/replay, with effects spec field contract

Reply with `agent-coord.py build approve build-request-dd3c33ec8a9c` or `agent-coord.py build reject build-request-dd3c33ec8a9c --reason "..."`.

## Agent discussion and suggestions

### 2026-12-13T01:28:28.314Z — hitfx-impact-disable

Message: `msg-ef4d61ca3759` (build-approval)

Subject: Second approval ask for build-request-dd3c33ec8a9c

Second bounded approval ask for the hitfx integration train. The first approval request was sent as msg-ef4d23ae2fa5. Please approve or object to build-request-dd3c33ec8a9c. Current host sample remains over CPU policy (90.1% vs 90% max), so the build will not start until resources clear.

## Agent suggestion

### 2026-12-13T01:35:02.843Z — hitfx-impact-disable

2026-12-13 implementation update: Added impactTick.enabled to the loader/config and set it false in the existing modified hitfx.json with comments describing when the effect appears, what it controls, and units. Config-driven effect spawns now tag replay events and emit trace-gated hitfx.impact_tick.decision records for spawned/suppressed decisions; replay suppresses only tagged events when disabled. Direct explicit impact ticks used by explosion/disaster/UI callers do not inherit the enable gate. Effects spec now contains R-HITFX-IMPACT-TICK-01 and a general field-to-schema-to-reader-to-runtime-consumer rule. Static validation: git diff --check passed; spec-lint.py --changed reports 9 pre-existing errors in docs/specs/dev-loop/dashboard.md and launch-feedback.md, with no error for this effects rule. Build request uild-request-dd3c33ec8a9c is approved and train 	rain-b9de4cd2d73e is sealed, but no build attempt exists: dev-loop.py --request train-build returned [DEV CONTROL] unable to contact daemon before build start, both before and after recovery. No runtime proof claimed. Current dev-loop state includes an unrelated active run id 20261213_004247_01 but server/client evidence is inconsistent; preserve its journal. Waiting on root control endpoint recovery; then retry only the approved sealed train.

## Attempt

### 2026-12-13T16:26:46.088Z — survive-luau-loop

Source: build (build-request-dd3c33ec8a9c:superseded)
Hypothesis: build build-request-dd3c33ec8a9c reached superseded
Result: blocked
Build: build-request-dd3c33ec8a9c generation=0
Run: 
Next: read the build postmortem and fix the first cause
