# Project-file Lua disaster lifecycle

# Task

- Task ID: work-483d02f74dc8
- Session ID: work-483d02f74dc8
- Owner: live-lua-disaster-impl
- Focus: a project `.luau` file becomes a selectable Survive the Disasters
  disaster and activates live without a per-disaster C++ build
- Summary: adopted newly added `working/scripts/*.luau` files into the project
  manifest, required an explicit `-- @capabilities` header, parsed an
  `-- @disaster` header into a process-wide disaster registry, appended those
  definitions to the active mode pack in place, propagated deletions, removed
  parts a script owned when it stopped, added round/seed/disaster correlation to
  effect events, and added a client `physical_entity.mirror_despawned` event.
- Status: runtime-proven on generation 1215 for add/edit/delete/re-add,
  disaster registration across restart, selection, ten replicated crates,
  client replication, and cleanup. Duplicate-id and missing-capability
  rejections pass; an invalid edit is rejected at reload and keeps last-good
  active, with one stale-registration follow-up (`issue-769961174e17`). Human
  Gate 2 pending.
- Date, time, timezone: 2026-12-13T19:35:00+00:00
- Branch: codex/creative-studio
- Base commit: 93b972e721c248efcc3f9b45388acd380947eb82
- Final commit: working tree (not committed by this session)

# Pre-existing changes

- The checkout was dirty with many agents' work, including the Wasp disaster,
  round-phase Luau APIs, the Create menu, and RocketSim integration. They were
  preserved.
- `src/luau/luau-script-host.cpp` and `src/gamemode/disaster-package.cpp` were
  under an advisory lease from `survive-luau-loop`; its active task was the
  Create menu and the files had not changed for hours. I asked once, recorded
  the liveness decision in `issue-fc2dadbf5bd3`, and edited disjoint regions.
- A whole-game build (`game-dll-20261213T184928955535Z-8876c5`) was active and
  is another agent's; this session did not stop or restart it. It later failed
  at the 3600 s attempt timeout. The next attempt failed a pre-compile check
  (`packet_registry_codegen.py` stale ledger); the canonical
  `python devscripts/packet_registry_codegen.py` was run to restore the shared
  build (unchanged packet count 89), and the build request was then filed.

# Requested behavior

User, verbatim:

> yes do all taht

The handed-off outcome: while playing Survive the Disasters, an AI coding agent
writes a novel disaster as a Luau file into the active project; the running
server discovers, validates, activates, and executes it without rebuilding C++;
the disaster is observable in live play and its events trace to the file
revision, round, and world state.

# Decision record

## Change: the active project file is the disaster definition

- Problem and observed evidence: `checkExternalFiles` only matched files against
  already-known script documents, so a new file was ignored; only repo
  `config/disasters` packages were selectable; `DisasterCatalog::pollReload` has
  no caller. The user's outcome requires one new project file, not a repo edit.
- Options considered:
  1. Repo `config/disasters/<id>/config.json` plus a project behavior script -
     rejected because a "new disaster" would be two files and one would live
     outside the active project.
  2. Register a new file as a plain world script and gate its behavior on an
     existing disaster id - rejected because the disaster would not be novel or
     selectable.
  3. Parse a `-- @disaster` header from a new project file into a registry the
     native director appends to the active pack - chosen.
- Why: one file is the definition and the behavior; the native director stays
  the selector; `scripts.json` and the blob store stay canonical; no second VM
  or damage path.
- Falsifiable check: adding `crate_fall.luau` produces
  `code_editor.external_file.detected` -> `luau.disaster.registered` ->
  `luau.script.loaded` -> `survive.disaster.selected` -> `luau.world.part_spawned`,
  and deleting it produces `luau.disaster.unregistered` plus cleanup, with no
  C++ build between those steps.
- Rollback: remove the new header parsing, registry, and mode-pack append; the
  old edit-only reconciliation path remains.

## Change: external files declare capabilities, default deny

- Problem and observed evidence: a new file cannot edit `scripts.json`, and the
  existing empty capability list means unrestricted. Requiring no header would
  let any dropped file run with every capability.
- Options considered:
  1. Make an empty capability list deny-all globally - rejected because every
     script created by `script-save` writes an empty list and would break.
  2. Trust a file-system manifest rewrite - rejected because a file could grant
     itself authority.
  3. Require a non-empty `-- @capabilities` header for new external files and
     keep requiring it on later edits - chosen.
- Why: default-deny at the authoring boundary without changing legacy manifest
  semantics; `*` still works when written explicitly.
- Falsifiable check: a new file without `-- @capabilities` emits
  `code_editor.external_file.rejected` with reason `missing_capabilities` and
  does not register or run.
- Rollback: drop the requirement; existing manifest capabilities are unchanged.

## Change: part ownership is per script and cleaned on stop

- Problem and observed evidence: `Script` tracked held parts but not parts it
  spawned. A deleted or crashed script could orphan replicated bodies.
- Options considered:
  1. Rely on every script to clean up in `on_round_phase` - rejected because a
     deleted or failed script cannot run cleanup.
  2. Track spawned ids per script and remove leftovers in `closeScript` -
     chosen.
- Why: one owner (`Script`), one removal path (`PhysicalEntitySystem`), and the
  existing reload/shutdown boundaries already call `closeScript`.
- Falsifiable check: deleting a script with live parts emits
  `luau.script.cleanup` with `removed_parts` and the parts no longer exist.
- Rollback: remove `ownedParts` and the `releaseOwnedParts` call.

## Change: effect events carry round identity

- Problem and observed evidence: `emitEffect` carried world/script/hash/path but
  not `round`, `seed`, or `disaster_id`; joining a spawn to the round required a
  second lookup.
- Options considered:
  1. Add a second correlation logger - rejected as duplicate ownership.
  2. Merge the existing `gLastRoundPhase` into `emitEffect` when a phase is
     known - chosen.
- Why: one event, one owner, no schema fork.
- Falsifiable check: `luau.world.part_spawned` for the crate disaster carries
  the same `round`, `seed`, and `disaster_id` as `survive.disaster.selected`.
- Rollback: remove `roundCorrelationFields` from `emitEffect`.

# Files changed

- `src/luau/luau-script-host.cpp`
- `src/gamemode/disaster-script-registry.h` (new)
- `src/gamemode/disaster-script-registry.cpp` (new)
- `src/gamemode/mode-pack.h`
- `src/gamemode/mode-pack-registry.h`
- `src/gamemode/mode-pack-registry.cpp`
- `src/network/multiplayer-physical-entities.cpp`
- `docs/specs/gamemodes/disaster-luau-packages.md`
- `docs/specs/mods/luau-scripting.md`
- `docs/specs/world-projects/world-projects.md`
- `docs/architecture/naming/canonical-names.md`
- `devscripts/scenarios/live_lua_disaster_crate_fall_v1.json` (new)
- `docs/issues/bug/20261213-rejected-external-luau-edit-briefly-registers-a--issue-769961174e17.md` (follow-up)
- Test data (not repository): `%LOCALAPPDATA%\Mimita\WorldProjects\survive_the_disasters\working\scripts\crate_fall.luau`; probes and summaries under `.dev/` (`crate_fall_delete_probe.py/.json`, `crate_fall_reject_probe.py`, `crate_fall.luau.reject-backup`).

# Evidence

## Source and specification

- `python devscripts/source_manifest.py --check` passed (1359 sources).
- `python devscripts/check-reference-coverage.py` and
  `python devscripts/check-control-coverage.py` passed (29/29 consumed).
- `python devscripts/dev-loop.py --scenario-file
  devscripts/scenarios/live_lua_disaster_crate_fall_v1.json --scenario-explain`
  accepted the scenario.

## Build

- Published generation **1215** (`build/game/generation-1215/game-g1215.dll`,
  attempt `game-dll-20261213T212813374976Z-14dde8`, request
  `build-request-130dd9ffedff`, 40.6 s) contains the restart-registration fix in
  `src/luau/luau-script-host.cpp`. The proof runs below use 1215.
- Published generation **1213** (`build/game/generation-1213/game-g1213.dll`,
  revision `a66df464772e8531b43a9f8d4905ec48ec43cf0cd6ceec9223cf81da7062c5b3`,
  attempt `game-dll-20261213T204836424809Z-a6896d`) was the first build whose
  snapshot contained the change; the final attempt reused the compiled objects
  (`translation_unit.completed status=skipped cache_result=hit`).
- Build note `note_id=d7edfba1fd12` was queued. The earlier shared failures
  were the packet-ledger codegen check (fixed by the canonical generator) and
  the RocketSim C++17/C++20 dialect mismatch in `vehicle-system.cpp`, which the
  `rocketsim-backend-integration` owner fixed; this session did not edit the
  builder or that file.
- Published generation observed while working: 1206/1208 before this change;
  1213 now includes it. Runtime proof is captured below once the scenario
  completes.

## Runtime

- Run `20261213_210050` (isolated, generation **1213**, profile `survive-core`,
  mode `survive_disasters`, map `funworld3`, server pid 29844, client pid 28460;
  journals under `logs/2026-12-13/20261213_210050/`). The project was pinned with
  `--luau-project survive_the_disasters`.
- Adoption chain on the live server:
  `code_editor.external_file.detected` 21:00:56.448Z ->
  `luau.disaster.registered` 21:00:56.448Z ->
  `luau.script.loaded` 21:00:56.458Z -> `luau.script.started` 21:00:56.465Z
  for `crate_fall` (hash `b5bd75a6d2fa…`); the whole chain is 17 ms, inside one
  100 ms reconciliation poll.
- Selection/spawn/cleanup on run `20261213_210909`:
  `survive.disaster.selected` round 358 at 21:15:36.966Z (tick 22603, seed
  2955814831) -> `luau.round.phase` active 21:15:50.746Z (tick 23430) -> first
  `luau.world.part_spawned` 21:15:50.828Z (tick 23431, **82 ms / one tick**
  after active); 10 parts, network ids 31-40. The client emitted
  `physical_entity.mirror_spawned` for all ten ids 31-40 at
  21:15:50.831-50.832Z (3 ms after the server). Results at 21:16:35.932Z;
  ten `luau.world.part_removed` at 21:16:35.950Z.
- The first scenario run asserted the first-ever `external_file.detected`
  event, which is emitted only when the file is first adopted; the file was
  already in `scripts.json` for the re-run, so that assertion and its sequence
  prefix failed while the other six assertions passed. The scenario was
  corrected to start at `luau.disaster.registered`; the first-adoption chain is
  the 21:00:56 run above.
- Restart regression found by the re-run (run `20261213_211826`): a file already
  present in `scripts.json` loaded (`luau.script.loaded`) but did **not**
  re-register its disaster, so the director could never select it. Fixed in
  `reloadRuntime`: every successful server reload rebuilds script-owned
  disaster definitions from the active documents, and registration is
  idempotent (no duplicate `luau.disaster.registered` on unchanged reloads).
  Rebuild `build-request-130dd9ffedff` queued.
- Delete probe on run `20261213_212958` (generation 1215): file deleted at
  21:34:15.523Z -> `luau.disaster.unregistered` 21:34:15.590Z (67 ms, reason
  `file_removed`) -> `code_editor.external_file.deleted` 21:34:15.591Z ->
  `luau.script.stopped` 21:34:15.596Z -> `luau.script.cleanup` 21:34:15.597Z
  with `owned_parts:10`, `removed_parts:10`. The crate round was selected at
  21:34:01.444Z and active at 21:34:15.227Z; first spawn 21:34:15.363Z
  (**136 ms / two ticks**), network ids 11-20; the client mirrored 11-20 at
  21:34:15.366-15.368Z. The file was restored after the probe.
- Scenario verdict on run `20261213_212958` (generation 1215):
  **PASS, 7/7 assertions**. The delete probe removed the file at the first
  crate spawn (cleanup 10, network ids 11-20) and restored it ~1.1 s later; the
  server re-adopted and re-registered it at 21:34:16.704Z, reloaded, and the
  new VM spawned a second batch (21-30) at 21:34:16.717Z because the round was
  still active. Results at 21:35:02.341Z removed that batch. This one run shows
  add, delete/unregister/owned-part cleanup, re-add, and round-end cleanup.
- Negative controls on run `20261213_213731` (generation 1215):
  a second file declaring `@disaster id=crate_fall` produced
  `code_editor.external_file.rejected` reason `duplicate_disaster_id` at
  21:38:03.193Z; a new file without `-- @capabilities` produced the same event
  with `missing_capabilities` at 21:38:03.367Z. Overwriting the valid
  `crate_fall.luau` with incomplete Luau (hash `b799807a…`) triggered
  `luau.script.failed` (line 4, expected identifier) and
  `code_editor.live_reload.rejected` reason `compile_error`; the active script
  hash stayed `0828…`. The invalid candidate did briefly register a stale
  definition before the reload rejected it; tracked as `issue-769961174e17`.
- Delete probe: the next scenario run deletes `crate_fall.luau` at the first
  crate spawn and records `code_editor.external_file.deleted`,
  `luau.disaster.unregistered`, `luau.script.stopped`,
  `luau.script.cleanup`, and the removed-part count.
- Live edit on run `20261213_210909` (generation 1213): save at
  **21:09:24.498Z** -> `luau.script.reloaded` at **21:09:24.600Z** = **102 ms**
  end-to-end (100 ms poll + compile + activation), `reload_latency_ms=9.0`,
  `from_hash b5bd75a6d2fa…` -> `source_hash 0828c843b2b4…`, tick 461. This is the
  save-to-activation half of the <=1000 ms claim.

## Human acceptance

- Pending (Gate 2).

# Open gaps and follow-ups

- `issue-769961174e17`: a rejected external edit can briefly register a stale
  disaster definition before the reload rejects the compile. Last-good behavior
  is preserved, but the director must not see a definition whose script failed.
- The native director scores by `(seed, pack id, disaster id)`; the header
  `weight` is recorded but not yet used for selection.
- If persisting a newly adopted file fails repeatedly, the registry entry is
  re-announced each poll; add a persist-failure rate limiter if observed.
- A compile failure in a different document can leave a newly registered
  disaster definition without its script for one poll; the next successful
  reload corrects it.
- Event-driven `ReadDirectoryChangesW` watching remains a follow-up; this slice
  uses the existing 100 ms reconciliation scan.
