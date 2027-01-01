# Live Parts gap closure, durable Luau Settings and integrated TDM observation

- Date: 2027-01-01 UTC
- Agent: plan-parts-live
- Issues: `issue-5810e023e925`, `issue-abf78ac324d9`, `issue-734b62c71cd1`
- Status: partial (targeted gaps proven; broader GUI migration/TDM picker and human review remain)

## Task

Close the remaining connected-physics, dynamic-editing, late-join and shutdown
gaps from the live Parts proof, then continue the Luau GUI and integrated TDM
roadmap with real-game operator evidence.

## Changes

- `src/network/multiplayer-context.h`, `src/network/multiplayer-context.cpp`,
  `src/network/multiplayer-physical-entities.cpp`: pending authored entity
  spawn queue; spawns whose shape needs the remote map config (Boolean/profile)
  defer with `physical_entity.authored_spawn_deferred` and retry after
  `mpApplyPendingMapConfig` succeeds (`physical_entity.authored_spawn_retried`,
  `mirror_present`), preserving authored persistence id.
- `src/mapeditor/map-editor.cpp`: clear `authoredPhysicsPreviewActive` before
  `mpShutdown`/`stopListenServer` in `returnFromPlayTest` so no server tick can
  respawn bodies after `editor.runtime.reset` and before stop.
- `src/luau/luau-script-host.cpp`: `settingsUiTick` preserves an existing
  non-empty header-valid `settings-ui-runtime` working `scripts/settings.luau`
  across relaunch instead of overwriting it with the embedded default; seeds
  the default only when missing or header-invalid; emits
  `settings.ui.working_script preserved=true|false` and
  `settings.ui.default_seed_failed` on write failure.
- `docs/specs/gui/guiv2.md`: `R-GUI-LUAU-SETTINGS-01` decision log updated for
  durable customization and pause-menu pointer entry.
- `config/hot-reload/packet-ledger.json`: regenerated after stale codegen check.
- Proof/operator artifacts: `docs/evidence/live-parts/20270101-033423-*.json`,
  `20270101-023641-targeted-measure.json`,
  `docs/evidence/luau-settings/20270101-durable-settings-proof.{json,md}`,
  `20270101-040128-durable-settings.png`,
  `docs/evidence/luau-tdm/20270101-025207-integrated-tdm-proof.md`,
  `20270101-025207-two-client-{host,remote}.mp4`, and operator plans
  `devscripts/operator-plans/live_parts_*.json`, `tdm_integrated_proof_v*.json`,
  `luau_settings_durable_*.json`.
- Handoff appended to `docs/handoffs/2026-12-31-ai-game-operation-plan.md`.

## Evidence

- **Generation 1788** published (attempt
  `game-dll-20270101T025726724659Z-cdd22b`, request
  `build-request-5e7646a649b1`, compile succeeded 99 TUs, no errors) after
  refreshing stale `packet-ledger.json`.
  - Run `20270101_033423` (gen 1788): shutdown race fixed — one spawn at
    `03:35:22.814Z`; `editor.runtime.reset network-shutdown` at
    `03:35:27.763Z` followed by `listen-server-stop` reset at
    `03:35:27.778Z` with zero spawns between them (gen 1787 spawned body 1 in
    that window).
  - Same run late-join Boolean: block
    `boolean_d303a1a19812d21c7d9760db4c4b21ca`; client-02 emitted
    `physical_entity.authored_spawn_deferred` `03:37:57.729Z` then
    `physical_entity.mirror_spawned` `03:37:57.913Z` with `local_triangles=28`
    and `persistence_id=authored-block:boolean_d303...`, then
    `authored_spawn_retried queued_again=false mirror_present=true`.
- **Generation 1787** run `20270101_023641`: `world.transform` during Play
  Test updated the same runtime body id `2` for `dyn_part`; mass `320→1080 kg`;
  `map-editor.authored.body.updated`; no duplicate. Tuned spring project:
  216 samples, 73 direction reversals, final-quarter range `0.0321 m` (≤0.05),
  finite (`docs/evidence/live-parts/20270101-023641-targeted-measure.json`).
- **Generation 1789** published (request `build-request-3a159bc2c72a`).
  - Run `20270101_035745`: live `worldproject script-save` reloaded edited
    minimal Settings UI hash `46cd4399... -> db51a36b...` and marker event; real
    Escape + pause pointer click opened Luau UI.
  - Run `20270101_040128`: fresh process emitted
    `settings.ui.working_script preserved=true` and loaded same edited hash
    `db51a36b...`; real Escape → pause pointer click opened persisted UI with
    title `SETTINGS - LUAU DURABLE PROOF 20270101`; marker fired again. Working
    settings project restored to shipped default after proof.
- **Integrated TDM** run `20270101_025207` (gen 1787): round 2 timeout →
  results tick 10599 → round 3 active; map vote opened twice with three
  candidates; 3 Luau weapon definitions; both clients TDM active
  participant_count 10; pose receipts 5047 / 4380; zero crashes/script/API
  denials; clips and screenshots recorded. Human visual acceptance open.
- Build 1789 postmortem/identity recorded in `build/game/current.json` and
  evidence docs.

## Decision record

- **Problem and evidence.** Gen 1787 shutdown returned from Play Test with a
  transient authored spawn between network-shutdown reset and listen-server
  stop (2 ms race); late-joining remote clients dropped Boolean/profile
  mirrored spawns when they arrived before the remote map config snapshot (and
  previously rejected cone/cylinder before descriptor replication). Luau
  Settings overwrote the working script from the embedded default on every
  process start, making live edits session-only. Integrated TDM had lifecycle,
  weapon and pose evidence only across separate prior runs.
- **Alternatives rejected.** Causing the server to wait/sleep for map snapshots
  was rejected as racy and blocking; adding triangle payloads to the network
  protocol was rejected as heavy and unnecessary; writing a second settings
  store was rejected because `WorldProjectStore` already owns working scripts;
  adding native TDM policy was rejected because the roadmap requires Luau
  ownership and shared owners.
- **Chosen option.** Queue deferred authored spawns in the existing
  `MultiplayerContext` and retry them from the existing map-config apply owner;
  clear authored preview ownership before starting Play Test shutdown; preserve
  the existing working Settings script when its header is valid and seed the
  embedded default only when missing/invalid; observe integrated TDM through
  the existing operator/evidence/clip path without touching leased TDM sources.
- **Falsifiable check.** (1) On gen 1788 no authored spawn appears between the
  two reset events on Play Test return; (2) a late-joining client defers then
  mirrors a Boolean authored body with authored persistence id and triangles;
  (3) dynamic transform during Play Test keeps the same runtime body id and
  updates mass/pose; (4) spring yields ≥3 reversals and settled range ≤0.05 m;
  (5) on gen 1789 a fresh process emits `preserved=true` and loads the edited
  Settings hash, with a real pause pointer showing the edited UI; (6) TDM
  run completes timeout→results→next round with both clients receiving poses
  and no failures. All observed true; remaining limitations are listed in the
  evidence docs (profile mirror deferral only Boolean runtime-tested, spring
  proof separate from heavy assembly, TDM project-picker and live-edit in the
  same run, human visual review).
