# C02 discoverable capability registry, function discovery, Lua interoperability and proof events

# Task

- Task ID: C02-capability-registry
- Session ID: creative-c02-agent3
- Owner: creative-c02-agent3 (Agent 3 of 4)
- Focus: implement `issue-0e45626f7eda` (C02 Discoverable Capability Registry) under parent `issue-7fa82d2dcce5`: unified registry schema v2, console `functions` commands, Lua `mimita.functions.*`, permission/context/remote-safe enforcement, binding/doc/event drift validation and runtime proof events.
- Summary: promoted `config/luau/capabilities.json` to schema v2 (initially 73 Lua entries including `wait` and `functions.list/describe/call`; concurrent vehicle-AI work later added 26 vehicle/ball/team/score/mode/ai/ui-announce entries using the same schema, validated at 99 entries), added runtime `CapabilityRegistry` merged with `ConsoleCommand` and native-adapter hooks, added `functions validate/list/describe/call/remote/remote_call` and Lua `functions.list/describe/call`, enforced capability/context/permission/remote-safe policy with `creative.capability.{described,called,denied}` and bounded `luau.api.call`/Lua-called aggregation, added generator/static+CI validation and regression/mutation tests, and added runtime scenario `capability_registry_v1` (final PASS 33/33 on generation 1312, run `20261216_023508`).
- Status: implementation and C02 runtime proof complete; no full platform Gate 1/Gate 2 or human acceptance claim.
- Date, time, timezone: 2026-12-16T02:35:00Z, ISO 8601
- Branch: codex/creative-studio
- Base commit: ac299b0b9 (working tree already dirty with Stage 1–3 and concurrent agent changes; concurrent C01/C05/C10/vehicle changes preserved)
- Final commit: uncommitted (this session did not commit)

# Pre-existing changes

- Exact status output: working tree already contained Stage 1–3 creative-platform docs/ledger/issues, concurrent Wave 0 agents' C01/C05/C14/C15 changes, unrelated vehicle/RL/config changes and untracked experiments. This session modified only C02-owned files listed below plus the auto-generated `config/hot-reload/packet-ledger.json` line-shift refresh required by the `src/luau/luau-script-host.cpp` edits.
- Files not created or modified by this session: all other agents' source/config/docs and unrelated dirty files; no C01 kernel/creative files, C05 replay capture files, C14/C15 scripts/docs, or architecture spec edits were made by this session.

# Requested behavior

User asked Agent 3 to read `issue-0e45626f7eda`, capability matrix, master investigation, Stage 3 corrections and creative-platform architecture specification, then implement the generalized discoverable capability registry, function enumeration, function descriptions, console execution, Lua interoperability and runtime proof-event contracts so humans and AI agents can discover, understand and execute authorized capabilities without manually inspecting the repository. Requirements included coordination/workflow, explicit ownership, reuse of `capabilities.json`/console/Lua bindings, minimal/non-redundant builds, generalized capabilities, `events.jsonl` evidence, expected-vs-actual verification, required/prohibited events, regression and mutation tests, visible runtime demo, issue evidence update, coordination with Agent 1 (integration/build/ledger) and Agent 2 (creative kernel compatibility), and avoiding premature Gate claims.

# Decision record (required for every source or config change)

## Change: runtime-validated discoverable capability registry v2 with unified Lua/console/native metadata and `functions` discovery/execution

- Problem and observed evidence (run/issue link): repository audit (`issue-0e45626f7eda`, `docs/investigations/2026-12-15-creative-platform-investigation.md` §4/§14) found 69 static `config/luau/capabilities.json` entries that were documentation-only (not loaded/enforced by runtime), missing descriptions/defaults/side-effects/reversibility/persistence/events/remote-safe fields, `luau.api.call` declared on 11 entries but never emitted, no `functions list/describe` console command or Lua inspection, and no permission-filtered remote-safe discovery/binding validation. `src/luau/luau-script-host.cpp` hardcoded `installApi` and only checked a script-declared capability list; console commands had limited metadata.
- Options considered:
  1. Keep static JSON/docs only and add fake `functions` output - rejected because metadata can drift from bindings, permissions/context cannot be enforced at runtime, and remote-safe filtering would be documentation-only.
  2. Keep separate console and Lua registries - rejected because it creates two metadata owners and violates one-registry discovery; console commands and Lua capabilities must be discoverable through the same query/authorization surface.
  3. Expose all console commands/functions remotely by default - rejected because most console commands are private/local native tooling and mutating Lua capabilities have persistent or authoritative side effects; remote discovery must default-deny.
  4. Chosen: one `CapabilityRegistry` that loads `config/luau/capabilities.json` schema v2, merges `ConsoleCommand` registrations and an optional native-adapter hook (`registerNativeCapability`), validates Lua entries against installed bindings both directions, exposes `functions validate/list/describe/call/remote/remote_call` plus Lua `mimita.functions.list/describe/call`, and enforces permission/context/remote-safe policy while emitting canonical events. Remote-safe entries are restricted to explicit read-only non-persistent entries.
- Why this option: reuses existing `capabilities.json`, `ConsoleCommand`, `installApi` and generator patterns; gives one authoritative machine-readable metadata source and one enforcement/event path; supports future C01/C03 capability additions through the native hook without special cases; preserves legacy world-script semantics (empty capability list remains legacy allow-all, nonempty lists are enforced) while adding registry/context/permission checks and denial events.
- Falsifiable check (event or metric that proves it worked): `python devscripts/luau-api-docs.py --check` passes (99 entries valid after concurrent vehicle entries; generated docs/stub current); `python devscripts/quality/test_capability_registry.py` passes 11 tests including duplicate/missing owner-source/missing proof-event/renamed-or-removed binding/source-binding-removal/remote-leak/forbidden-native/stale-doc mutations; runtime scenario `devscripts/scenarios/capability_registry_v1.json` PASSES 33/33 on generation 1312 run `20261216_023508` with `creative.capability.described` (metadata/source/permissions/remote-safe/events/args), `creative.capability.called` (bounded), `creative.capability.denied`, `luau.api.call`, `luau.api.denied`, hidden non-remote-safe entries, validate_ok, and no `luau.world.part_spawned` for `capability-probe`.
- Rollback: revert the listed C02 files to the pre-session versions; remove new `src/luau/capability-registry.{h,cpp}`, `devscripts/quality/test_capability_registry.py`, `devscripts/scenarios/capability_registry_v1.json`; restore `config/hot-reload/packet-ledger.json` only if `src/luau/luau-script-host.cpp` is also reverted (otherwise regenerate with `python devscripts/packet_registry_codegen.py`); regenerated docs/stub restore together with `config/luau/capabilities.json` and `devscripts/luau-api-docs.py`. Tracker issue appends are append-only history; do not edit/delete prior entries.

# Specification alignment

- Current specification paths: `docs/specs/creator-tools/creative-platform-architecture.md` (R-CREATIVE-REG-01 / creative capability events), `docs/specs/mods/luau-scripting.md` (updated Registry contract + C02 section + Decision log), `docs/specs/mods/luau-api-reference.md` (generated from registry), `config/luau/capabilities.json`, `config/luau/mimita-api.luau`.
- Exact requirements: `issue-0e45626f7eda` acceptance/expected behavior; ledger capability IDs `CAP-REG-CONFIG-STATIC`, `CAP-REG-CONSOLE-COMMANDS`, `CAP-REG-DISCOVERY-MISSING`, `CAP-REG-VALIDATION-MISSING`; events `creative.capability.{described,called,denied}`; `luau.api.call` emitter drift correction (Stage 3 S3-006); assertions A-REG-01..04; tests T-REG-01/02; mutations M-REG-01/02.
- Why the change follows the specification: one registry drives docs/stub, console, Lua and remote-safe discovery; metadata covers name/namespace/source/description/args+types+defaults/returns/permission/side-effects/reversibility/persistent-state/events/example/contexts/remote-safe; drift validation + CI check fail stale/duplicate/missing/undocumented states; denied capabilities emit canonical denial events with no side effects and no unrestricted native/OS/file primitive is registered.
- Conflicts or decisions: console commands are included in the unified local registry with default local-only permission `console.local` and `remote_safe=false`; remote-safe is explicitly limited to read-only non-persistent entries (`functions.list`, `functions.describe`, `world.get_time`, `game.round`); C01 creative operation Lua bindings are coordinated through `CapabilityRegistry::registerNativeCapability` rather than editing `src/creative/*` or adding special-case entries in C02; no architecture spec edit was made by this agent (Agent 1 owns integration/ledger docs).

# Exact implementation changes

## File: `src/luau/capability-registry.h` (new)

- New module interface: `Capability`, `ArgumentInfo`, `Principal`, `ValidationResult`, `NativeCallHandler`; registry load/reload, unified `list/describe/authorizeCall/find/all`, Lua/console/native registration hooks, validation, metadata JSON/digest and canonical event emitters.

## File: `src/luau/capability-registry.cpp` (new)

- Loads schema v2 `config/luau/capabilities.json`, validates duplicate/incomplete entries, merges live console/native entries across reloads, filters by permission/remote-safe/context, emits `creative.capability.described/called/denied` and `luau.api.call`, validates required fields/source existence/forbidden native namespaces/remote-safe read-only policy/Lua binding drift both directions, and exposes `registerNativeCapability`/`invokeNativeCapability`.

## File: `src/luau/luau-script-host.cpp` / `src/luau/luau-script-host.h`

- Loads registry and validates bindings at `registerLuauScriptCommands`; emits startup `validate_failed` described summary on failure.
- Adds Lua `mimita.functions.list/describe/call` via `kApiFunctions`, including options-based remote principal/permission filtering, JSON-to-Lua metadata tables, registry-authorized dispatch and `luau.api.denied`/`creative.capability.denied` events.
- `requireCapability` now validates registry entry/context, emits `creative.capability.called`/`denied`, emits aggregated `luau.api.call` (first sample immediately, then at most 1 Hz per script/api with calls/denied fields), and emits enriched `luau.api.denied` fields (`api`, `capability`, `reason_code`, tick); `requireServer`/`requireClient` also emit registry denial events. `log.*` now enforces declared capabilities.
- Adds `LuauScriptHost::invokeFromConsole` temporary single-capability sandbox bridge used by console `functions call`/`remote_call`.
- Adds idempotent `capability-probe` script to the Luau demo project to exercise Lua discovery/call/remote filtering/denial in the runtime scenario.

## File: `src/devtools/terminal.h` / `src/devtools/terminal.cpp`

- Extends `ConsoleCommand` with optional capability metadata (owner/source/permission/remote-safe/side-effects/reversibility/persistent/events/example/contexts) with defaults preserving existing aggregate initializers.
- Registers every accepted console command into the shared registry (default local-only permission/owner/source/metadata; aliases are not separate capabilities); adds `Terminal::invokeRegisteredCommand` for registry-dispatched execution.

## File: `src/terminal/terminal-help-commands.cpp`

- Registers console `functions` command with subcommands `validate`, `list [filter]`, `describe <name>`, `call <name> [args...]`, `remote <principal> <permissions> [filter]`, `remote_call <principal> <permissions> <name> [args...]`; prints all required metadata fields, executes registered console/native/Lua capabilities through the registry, emits called/denied/luau.api.denied events, and refuses recursive `functions` console dispatch.

## File: `config/luau/capabilities.json`

- Schema v2: initially 73 entries (69 existing + `wait`, `functions.list`, `functions.describe`, `functions.call`), structured argument metadata (name/type/required/default/description), namespace/kind/contexts/permission/source_location/owner/description/side_effects/reversibility/persistent_state/exact emitted_events/example/remote_safe; exact proof-event literal list; `world.get_time` signature unchanged; remote-safe only `functions.list`, `functions.describe`, `world.get_time`, `game.round` (explicit read-only/non-persistent policy). Concurrent vehicle-AI agent added 26 `vehicle.*`/`ball.*`/`team.*`/`score.*`/`mode.*`/`ai.*`/`ui.announce` entries using the same schema and regenerated docs/stub; `luau-api-docs.py --check` validates all 99 entries and all `test_capability_registry.py` tests still pass.

## File: `devscripts/luau-api-docs.py`

- Validates schema v2 required fields, unique names, owner/source existence, forbidden native/OS/file namespaces, emitted-event literals in `src`, remote-safe read-only/non-persistent policy, static Lua binding coverage (parses `kApiFunctions` + `wait`), and `--check` freshness of generated docs/stub; renders rich reference (summary + signatures/args/defaults/effects/events/examples) and updated stub (global `wait`).

## File: `config/luau/mimita-api.luau`, `docs/specs/mods/luau-api-reference.md`

- Regenerated from schema v2 registry by `devscripts/luau-api-docs.py` (99 entries after concurrent vehicle additions); `--check` confirms generated files match registry.

## File: `docs/specs/mods/luau-scripting.md`

- Updated v1 Registry contract to schema v2 and appended `Discoverable capability registry (C02...)` contract section + Decision log entry (context `issue-0e45626f7eda`, `ctx-2375c6142752`).

## File: `devscripts/quality/test_capability_registry.py` (new)

- 11 offline regression/mutation tests (current validity, docs/stub match, remote-safe narrow set, duplicate name, missing owner/source, missing proof event literal, removed/renamed entry + source binding removal, remote-safe leak policy, forbidden native namespace, stale generated docs).

## File: `devscripts/scenarios/capability_registry_v1.json` (new)

- Visible isolated runtime scenario (profile `rpg-grasslands`, mode 82, map `grasslands`) exercising `functions validate/describe/list/call/remote/remote_call`, console and Lua capability discovery, metadata fields, remote-safe filtering, called/denied events and prohibited side effect.

## File: `.github/workflows/json-contracts.yml`

- Adds CI job `capability-registry` running `python devscripts/luau-api-docs.py --check` and `python devscripts/quality/test_capability_registry.py` so undocumented binding, stale doc, missing proof event, duplicate name or missing owner/source fails CI.

## File: `config/hot-reload/packet-ledger.json`

- Auto-regenerated by `python devscripts/packet_registry_codegen.py` for line-number shifts in `src/luau/luau-script-host.cpp` (packet registry check passes).

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `src/luau/capability-registry.h` | absent | new runtime registry interface | unified registry/hooks | Remove-Item |
| `src/luau/capability-registry.cpp` | absent | new runtime implementation | load/validate/filter/events | Remove-Item |
| `src/luau/luau-script-host.cpp` | hardcoded API/capability check | registry enforcement, functions API, events, probe script | Lua interoperability/proof | git checkout -- |
| `src/luau/luau-script-host.h` | status only | console invoke bridge declaration | console execution | git checkout -- |
| `src/devtools/terminal.h` | basic ConsoleCommand | optional capability metadata + direct invoke | unified console registry | git checkout -- |
| `src/devtools/terminal.cpp` | registration without metadata | registers commands into capability registry | discovery metadata | git checkout -- |
| `src/terminal/terminal-help-commands.cpp` | help commands only | adds `functions` discovery/execution commands | console discovery | git checkout -- |
| `config/luau/capabilities.json` | schema v1 69 entries | schema v2 73 full metadata entries | authoritative registry | git checkout -- |
| `config/luau/mimita-api.luau` | generated v1 stub | generated v2 stub | docs/stub sync | regenerate/restore |
| `docs/specs/mods/luau-api-reference.md` | generated v1 reference | generated v2 reference | docs sync | regenerate/restore |
| `devscripts/luau-api-docs.py` | generator minimal validation | full schema/binding/event validator + --check | CI drift check | git checkout -- |
| `docs/specs/mods/luau-scripting.md` | v1 registry contract | v2 contract + C02 decision log | spec alignment | edit revert |
| `devscripts/quality/test_capability_registry.py` | absent | 11 regression/mutation tests | T-REG/M-REG | Remove-Item |
| `devscripts/scenarios/capability_registry_v1.json` | absent | visible runtime scenario | V-SINGLE/A-REG runtime proof | Remove-Item |
| `.github/workflows/json-contracts.yml` | JSON contract job | + capability-registry CI job | CI failure gate | revert added job |
| `config/hot-reload/packet-ledger.json` | stale line refs | regenerated line refs | packet registry check | regenerate after source revert |

# Contract / ABI changes

- Contract: capability registry schema v1 → v2 (`config/luau/capabilities.json`); new console command `functions`; new Lua API `mimita.functions.{list,describe,call}`; new `CapabilityRegistry::registerNativeCapability` native-adapter hook.
- Version bump: registry `schema_version: 2`; `registry_version` event field `2`.
- Compatibility: all existing 69 capability names/signatures preserved; legacy world-script empty capability list semantics preserved; existing terminal commands untouched except added metadata registration; generated docs/stub regenerated in same change.
- Reverse: per table above.

# State / schema changes

- Domain: Luau/Lua capability metadata and discovery.
- Old schema: schema v1 entries with 10 fields, static only.
- New schema: schema v2 entries with structured args/defaults/permissions/contexts/side-effects/reversibility/persistent/emitted_events/example/remote_safe/source_location; runtime registry merges console/native entries.
- Migration: no persisted world-project script format change; api_version remains `"1"`; existing script manifests continue to work.
- Reverse: revert registry JSON/schema/generator/host files; no data migration needed.

# Deleted paths

- None.

# Diagnostics

- Owner/category: `CapabilityRegistry` using existing `StructuredLogger` canonical JSONL envelope (no parallel log).
- Input: capability query/describe/call/denial from console, Lua, or remote-principal simulation.
- Decision: registry validation/permission/context/remote-safe policy.
- Output: `creative.capability.described/called/denied`, `luau.api.call`, `luau.api.denied` with metadata/call IDs/digests; bounded list summary (64 names max) and 1 Hz `luau.api.call` sampling.
- Failure or rejection reason: `unknown-capability`, `capability-not-declared`, `unregistered-capability`, `context-not-allowed`, `permission-denied`, `not-remote-safe`, `not-lua-callable`, `execution-error`, `binding-missing`, `recursive-console-command`.
- Rate limiting: `luau.api.call` first call then at most once per 60 ticks (1 second) per script/api with calls/denied counters.

# Validation

- Focused skill paths and results:
- Tests and exact commands (static/offline):
  - `python devscripts/luau-api-docs.py --check` -> `luau-api-docs: 99 entries valid and generated files current`
  - `python devscripts/quality/test_capability_registry.py` -> 11/11 tests OK
  - `python devscripts/packet_registry_codegen.py --check` -> `ok packets=89`
  - `python devscripts/quality/test_packet_registry_codegen.py` -> 4/4 OK
  - `python devscripts/quality/test_capability_registry.py` mutation coverage includes M-REG-01 (removed/renamed binding + source binding removal) and M-REG-02 (remote-safe leak policy) + duplicate/missing owner-source/event/stale-doc/forbidden native
  - `python devscripts/spec-lint.py --changed --json` -> 0 errors, 0 warnings
  - `python devscripts/check-json-contracts.py --changed --base HEAD` -> PASS
  - `python devscripts/dev-loop.py --scenario-file devscripts/scenarios/capability_registry_v1.json --scenario-explain` -> scenario schema/purpose/steps valid
- Build status:
  - Combined C01+C02+C05 attempt `game-dll-20261216T004823316459Z-b08bd7` published generation 1304 (110 compiled, 652 skipped, 1324.926s compile, 3.995s link; postmortem `.dev/build-timings/game-dll-20261216T004823316459Z-b08bd7.json`).
  - C02 bounded-event incremental attempt `game-dll-20261216T011907735022Z-661c00` published generation 1305 (3 compiled incl `luau-script-host.cpp` 65.46s, 759 skipped, 105.386s total under 120s budget; `.dev/build-timings/game-dll-20261216T011907735022Z-661c00.json`; post-build verification passed).
  - Current-tree matching build `game-dll-...-849363` published generation 1312 (via `build-request-02051c04f051`) including 99-entry registry/vehicle bindings; verify `.dev/build-timings` for latest postmortem.
  - Earlier failed attempt `game-dll-20261216T003053480757Z-71ee4d` fixed compile error `return luaL_error(...)` (Luau `luaL_error` returns void) -> `luaL_error(...); return 0;`.
- Runtime or hot-reload evidence:
  - Final C02 proof: scenario `capability_registry_v1`, generation **1312**, DLL sha256 `5cdc880c6078e4cad10cb46469bd81cc73587ae28826d331f588e56e70cb2b02`, run **`20261216_023508`**, verdict **PASS**, `execution_complete=true`, **33/33 assertions**, result `logs/2026-12-16/20261216_023508/scenario-results/capability_registry_v1-scenario-capability_registry_v1-f4106e01.json`; journals `logs/2026-12-16/20261216_023508/{client-01,server-01,dev-loop}/events.jsonl`. Observed event counts: `creative.capability.described`=12, `creative.capability.called`=36 (bounded; down from 1238 in gen1304 run `011520` before aggregation), `creative.capability.denied`=4, `luau.api.call`=35, `luau.api.denied`=4, `luau.script.loaded`=5, `luau.world.part_spawned`=3 total (all from demo `gravity-gun`; 0 with `script_id=capability-probe`), `process.crash`=0; registry validation `validate_ok` result_count=1020 entries (99 Lua + 921 console/native) and `validate_failed` absent.
  - Verified command/metadata behavior via enforced assertions: console `functions validate` PASS; `functions describe world.get_time` emits name/namespace/kind/permission/source_location/description/arguments/side_effects/reversibility/persistent_state/emitted_events/contexts/remote_safe; `functions describe clear` console kind namespace console permission console.local remote_safe=false; `functions list world` filtered result_count>=1; `functions call world.get_time` local-console called and Lua target called; `functions remote remote-low functions.read,world.get_time` shows `functions.list`/`world.get_time` and hides `entity.spawn_part`, `help`, and all `remote_safe=false`; `functions remote_call` denied `entity.spawn_part` emits both denial events with reason `not-remote-safe`; allowed remote read `world.get_time` emits called; Lua `capability-probe` emits `lua_describe` + called events, permission-denied and not-remote-safe denials, and `luau.api.denied`; no `luau.world.part_spawned` from probe.
  - Earlier gen1304 PASS run `20261216_011520` (33/33) established feature behavior before bounded-event fix; gen1309 run `20261216_015631` executed all steps with bounded `called`=39 but validation failed solely because concurrent vehicle config had 99 entries while gen1309 binary predated vehicle bindings; final gen1312 run above matches source/config.
- Output files: `docs/changelog/2026-12-16/20261216_0025-c02-discoverable-capability-registry.md`; scenario results above; generated `docs/specs/mods/luau-api-reference.md`, `config/luau/mimita-api.luau`.

# Measured evidence

- Before values: 69 static entries, 0 runtime registry load/validation, no functions command/API, 0 `luau.api.call` emitters (declared on 11 entries), no remote-safe filtering.
- After values: 99 valid registry rows (73 C02 + 26 concurrent vehicle entries) and 1020 unified registry entries observed at runtime (Lua + console/native), `validate_ok`; required described/called/denied + luau.api.call/denied events observed; Lua called-event volume reduced 1238 → 36 (bounded 1 Hz aggregation) between gen1304 and gen1312 runs.
- Timestamps: 2026-12-16T00:25:00Z static validation; 2026-12-16T00:47–01:11Z combined build; 2026-12-16T01:17–01:20Z C02 bounded fix build; final runtime 2026-12-16T02:35:08Z.
- Tick/frame/network measurements: not applicable beyond bounded event cadence (Lua called/luau.api.call sampled at most 1 Hz per script/capability after first call); no simulation tick changes.

# Regression review

- Regression entry appended: no (not a human-observed regression; capability registry behavior is new).
- Why this is or is not a confirmed regression: existing capability names/signatures and demo scripts preserved; `log.*` now enforces declared capability list matching existing manifests; no prior runtime registry existed.
- Related regression paths: none.

# Human acceptance

- Human acceptance: not claimed. Gate 2 remains pending. Full creative-platform Gate 1 is not claimed; this session only claims C02 issue-scoped runtime evidence from run `20261216_023508` on generation 1312.
- Remaining risks/blockers: (1) isolated test command-file reader flake observed under concurrent build/hot-reload (commands delivered ~16s late or not at all; Agent1 is tracking/fixing the reader; C02 code untouched and final clean run passed with no active build); (2) concurrent vehicle-AI changes expanded `capabilities.json` to 99 entries and require future builds to keep binary binding set and config in sync (validator now enforces this); (3) C03/C04/C10 remain dependent on C01+C02 completion/coordination by Agent1; no C02 implementation blocker remains.
