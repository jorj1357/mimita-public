# Aim Trainer multiplayer integration and partial proof

- Status: implementation integrated; generation 1711 published; P01–P33
  scenario proof partially verified with explicit unproven rows and pending
  human acceptance
- Date, time, timezone: 2026-12-28T23:45:00Z
- Issue: `issue-61d8a9f0c427`
- Proof ledger: `docs/evidence/aim-trainer-mp-20261228-proof-ledger.md`
- Preserved run directories: `.dev/aim-mp-proof-journals/<run>/`

## Changes

| Path | Change |
| --- | --- |
| `src/network/server-player-aux.h` | DLL-only side map for secondary held/pressed and duel spawn yaw so `ServerPlayer`/`ServerInput` keep the resident host EXE ABI layout. |
| `src/luau/luau-session-state.h` | Server-authoritative session state, revisioned requests, host role/departure, vote window/outcome helpers. |
| `src/luau/luau-session-state.cpp` | Request validation/rate limit, state snapshots, vote eligibility/majority/tie/timeout/disconnect handling, cleanup/reset. |
| `src/luau/luau-script-host.cpp` | Session/tool/metrics/NPC/motion/combat bindings, `metrics.load_context`, per-tick metrics/load sampling, tool action dispatch, aimtrainer spawn ownership hooks, `session.set_player_spawn` teleport via durable geometry, API install namespace fix. |
| `src/luau/luau-script-host.h` | Host declarations for new script bindings and server/client event hooks. |
| `src/luau/luau-app-ui.cpp` | App UI focus/geometry support used by visible menu and pointer tests. |
| `src/luau/luau-app-ui.h` | App UI focus declarations. |
| `src/gui/ui-system-buttons.cpp` | Blocked UI activation when gameplay cursor is captured; retained negative hover diagnostics. |
| `src/input/input-router.cpp` | Scope sensitivity scale on camera look. |
| `src/input/input-poll.cpp` | Normalized secondary held/press state and scheduled gameplay mouse helper. |
| `src/input/input-poll.h` | Scheduled gameplay mouse helper declaration. |
| `src/input/input-state.h` | Normalized secondary held/pressed state (DLL/client only; not in host EXE map). |
| `src/engine/engine-tick-net.cpp` | Publish normalized secondary/attack input to movement report; allow scheduled/scenario input while physical mouse still obeys cursor capture/focus. |
| `src/engine/engine-tick-camera.cpp` | Client FOV scale from tool modifiers. |
| `src/network/schema/packet-input.h` | `INPUT_MOVEMENT_FLAG_SECONDARY_HELD` bit definition. |
| `src/network/schema/packet-ids.h` | Luau session request/result packet ids 93/94. |
| `src/network/schema/packet-luau.h` | Snapshot kinds 6 tool visuals / 7 session state / 8 weapon definitions and session request/result structs. |
| `src/network/multiplayer-context.h` | `MpInput.secondaryHeld` (DLL/client only). |
| `src/network/multiplayer-tick.cpp` | Outbound session request/vote drain independent of input block; inbound kind 6/7/8 snapshot handling; TDM map-vote kind 5 preserved. |
| `src/network/physical-entity-replication.cpp` | Per-player visibility/interest filtering for private/mixed arenas. |
| `src/network/server-gamemode.cpp` | Aimtrainer script spawn ownership early-return in native countdown/active resets; preserved TDM map/team paths. |
| `src/network/server-gamemode.h` | Aimtrainer spawn ownership helper and TDM state declarations. |
| `src/network/server-packets.cpp` | Secondary bit parse; Luau session request packet assembly/receive; spawn preserve compatibility. |
| `src/network/server-damage.cpp` | Tool/damage attribution fields and `damageApplied` in shared damage owner. |
| `src/network/server.h` | `ServerActorDamageRequest` attribution fields and `ServerDamageResult.damageApplied` (DLL-only types). |
| `src/network/server-players.cpp` | Minimal per-actor movement speed coupling to tool modifiers. |
| `src/network/server-npcs.cpp` | TDM/weapon integration in NPC paths from concurrent TDM worker. |
| `src/combat/weapon-config.cpp` | TDM Luau weapon viewmodel overlay. |
| `src/combat/weapon-config.h` | TDM weapon overlay declarations. |
| `src/combat/weapon-json-config.cpp` | TDM Luau weapon definition validation/apply/clear. |
| `src/combat/weapon-json-config.h` | TDM Luau weapon validation declarations. |
| `src/combat/weapon-registry.cpp` | TDM Luau weapon registry overlay. |
| `src/combat/weapon-registry.h` | TDM Luau weapon registry declarations. |
| `src/tools/aim-tool-runtime.h` | Tool runtime interfaces, actor raycast parts, tool configs/events, cleanup/presentation hooks. |
| `src/tools/aim-tool-runtime.cpp` | Beam/scope/bow/projectile/grapple simulation, fixed-tick accounting, downward gravity fix, authoritative pull pose, `aimtool` deterministic control, NPC/player shared path. |
| `src/metrics/aim-metrics.h` | Metrics window, private feedback sharing, and measured load window interfaces. |
| `src/metrics/aim-metrics.cpp` | Fixed-tick smoothness/accuracy windows, gaps/punch/switch exclusion, feedback share/revoke, p50/p95/p99 load windows. |
| `src/npc/npc-aim-policy.h` | NPC aim policy tuning/policy declarations. |
| `src/npc/npc-aim-policy.cpp` | Deterministic left_right/mirror/anti_mirror reaction-delay and aim error policy. |
| `src/npc/npc-script-action.h` | Held/pressed/released NPC script action normalization declarations. |
| `src/npc/npc-script-action.cpp` | NPC action edge normalization and grapple release edges. |
| `config/luau/capabilities.json` | Documented new session/tool/metrics/npc/combat/motion/log/weapon bindings. |
| `config/luau/mimita-api.luau` | Generated Luau API stub updated to 235 entries. |
| `config/hot-reload/packet-ledger.json` | Regenerated packet ledger. |
| `src/host/generated/packet-registry-v1.h` | Regenerated packet registry with ids 93/94. |
| `config/world-projects/templates/aimtrainer/scripts/main.luau` | Template entry script legacy guard with schema-2 multiplayer active only after publish. |
| `config/world-projects/templates/aimtrainer/scripts/multiplayer.luau` | Creation-owned arenas/targets/NPCs/modes/visibility/metrics/feedback/round-phase gate/unarmed native NPC loadout/spawn pin. |
| `config/world-projects/templates/aimtrainer/scripts/menu.luau` | Editable visible Aim Trainer screen button/menu/controls; request-only mutations, cursor capture, keyboard focus, feedback controls. |
| `config/world-projects/templates/aimtrainer/template.json` | Template capabilities and script registration for multiplayer controller/menu. |
| `config/world-projects/templates/aimtrainer/map.json` | Aim Trainer arena map/spawn layout update. |
| `devscripts/dev-loop.py` | Explicit `focus_client` path may show/focus a checkout-owned hidden client when a scenario requests it; default hidden/unfocused behavior unchanged. |
| `devscripts/dev_loop/parallel_test_runs.py` | Isolated run support for focus/visible scenario execution. |
| `devscripts/scenarios/aimtrainer_mp_gui_v1.json` | P01–P03 visible menu/cursor/controls/host-request scenario. |
| `devscripts/scenarios/aimtrainer_mp_session_v1.json` | P04/P33 creation session state scenario. |
| `devscripts/scenarios/aimtrainer_mp_modes_targets_v1.json` | P07/P08/P14–P16 modes/targets/score/rifle scenario. |
| `devscripts/scenarios/aimtrainer_mp_beam_v1.json` | P17/P18 beam geometry/accounting scenario. |
| `devscripts/scenarios/aimtrainer_mp_scope_v1.json` | P19–P22 scope/charge/damage/punch scenario. |
| `devscripts/scenarios/aimtrainer_mp_scope_render_rate_v1.json` | P20 render-rate independence scenario. |
| `devscripts/scenarios/aimtrainer_mp_bow_v1.json` | P23–P25 bow/projectile scenario. |
| `devscripts/scenarios/aimtrainer_mp_grapple_v1.json` | P26/P27 world grapple scenario. |
| `devscripts/scenarios/aimtrainer_mp_grapple_moving_anchor_v1.json` | P27 moving NPC anchor scenario (currently unproven). |
| `devscripts/scenarios/aimtrainer_mp_npc_parity_beam_v1.json` | P28 NPC beam parity scenario. |
| `devscripts/scenarios/aimtrainer_mp_npc_parity_bow_v1.json` | P28 NPC bow parity scenario. |
| `devscripts/scenarios/aimtrainer_mp_npc_parity_grapple_v1.json` | P28 NPC grapple parity scenario. |
| `devscripts/scenarios/aimtrainer_mp_npc_parity_rifle_v1.json` | P28 NPC rifle parity scenario. |
| `devscripts/scenarios/aimtrainer_mp_npc_parity_scoped_v1.json` | P28 NPC scoped parity scenario. |
| `devscripts/scenarios/aimtrainer_mp_npc_v1.json` | P12/P13 NPC settings/policy scenario. |
| `devscripts/scenarios/aimtrainer_mp_npc_tools_v1.json` | NPC tool policy scenario. |
| `devscripts/scenarios/aimtrainer_mp_npc_policy_left_right_v1.json` | P13 left/right policy scenario. |
| `devscripts/scenarios/aimtrainer_mp_npc_policy_mirror_v1.json` | P13 mirror policy scenario. |
| `devscripts/scenarios/aimtrainer_mp_npc_policy_anti_mirror_v1.json` | P13 anti-mirror policy scenario. |
| `devscripts/scenarios/aimtrainer_mp_duel_v1.json` | P11 one-NPC duel/respawn scenario. |
| `devscripts/scenarios/aimtrainer_mp_target_bounds_v1.json` | P14/P15 target placement/bounds/reversal scenario. |
| `devscripts/scenarios/aimtrainer_mp_isolation_v1.json` | P07 mixed arena isolation scenario. |
| `devscripts/scenarios/aimtrainer_mp_isolation_shared_v1.json` | P07 all-shared arena scenario. |
| `devscripts/scenarios/aimtrainer_mp_isolation_private_v1.json` | P07 all-private arena scenario. |
| `devscripts/scenarios/aimtrainer_mp_vote_v1.json` | P09 host override vote scenario. |
| `devscripts/scenarios/aimtrainer_mp_join_v1.json` | P06 join/validation scenario. |
| `devscripts/scenarios/aimtrainer_mp_host_departure_v1.json` | P10 host departure scenario. |
| `devscripts/scenarios/aimtrainer_mp_metrics_v1.json` | P29 smoothness/metrics scenario. |
| `devscripts/scenarios/aimtrainer_mp_feedback_share_v1.json` | P30 private/revocable feedback sharing scenario. |
| `devscripts/scenarios/aimtrainer_mp_creator_workflow_v1.json` | P31 Map Editor edit/reload/reject/fork scenario (fork portion unproven). |
| `devscripts/scenarios/aimtrainer_mp_cleanup_v1.json` | P33 cleanup/return scenario. |
| `devscripts/scenarios/aimtrainer_mp_load_stage_8_v1.json` | P32 single-participant load-window scenario (8/32/100 participant load not proven). |
| `devscripts/scenarios/aimtrainer_mp_load_stage_32_v1.json` | P32 single-participant load-window scenario (participant load not proven). |
| `devscripts/scenarios/aimtrainer_mp_load_stage_100_v1.json` | P32 single-participant load-window scenario (participant load not proven). |

## Source and build evidence

- Spec and proof contract updated with creator decisions and canonical event
  split: `docs/specs/gamemodes/aim-trainer-multiplayer.md`,
  `docs/specs/gamemodes/aim-trainer-multiplayer-proof.md`.
- Ownership/contracts handoff:
  `docs/handoffs/2026-12-28-aim-trainer-ownership-and-contracts.md`.
- Build 1705 (`game-dll-20261228T212113267747Z-ac3a5a`) compiled/linked but
  crashed every run at ~tick 600 in resident host EXE
  `HostServerEntityAdapter::readPlayerSession`; root cause was `ServerPlayer` /
  `ServerInput` layout change against stale `mimita.exe`. Fixed by reverting
  `src/network/server-player.h` to HEAD layout and moving state into
  `src/network/server-player-aux.h`. Source/build evidence is separate from
  runtime proof; gen 1705 runtime runs are invalid.
- Build 1706 (`game-dll-20261228T215545176911Z-d4bfd9`, request
  `build-request-386f5dc17fb5`): published, 123 TUs, compile 1314.8s, link
  8.5s. Survives tick 600; emits `game.state.domain-parity`; postmortem
  appended to issue.
- Build 1707 (`game-dll-20261228T224635547784Z-9c88dd`, request
  `build-request-e567162e2f56`): A spawn-ownership/input/request-drain fixes,
  compile 471.9s.
- Build 1708 (`game-dll-20261228T232611365299Z-128dd6`, request
  `build-request-f21ec16958a9`): B grapple gravity/pull fix.
- Build 1709 (`game-dll-20261228T233559921761Z-216f19`, request
  `build-request-4882bd2a36a3`): B moving-anchor preset/kill cleanup fix,
  single-file compile 23.2s.
- Build request `build-request-626073546b0b` (attempt
  `game-dll-20261228T234259832690Z-d15db8`) FAILED changed-source preflight
  in `src/tools/aim-tool-runtime.cpp` (`RuntimeState`/`GrappleState`/
  `updateVisualRevision` out of namespace); build 1711
  (`game-dll-20261228T234607665862Z-60cec2`, request
  `build-request-795839449f07`) fixed compile with `moveanchor` hook and is
  the current published generation. Tree compiles again; gen 1709 binary
  remained published through the failed preflight.
- Preflight: `luau-api-docs.py --check` passes 235 entries;
  `packet_registry_codegen.py --check` passes 92 packets (ids 93/94 present).

## Runtime evidence (scenario verdicts)

Detailed values and journal paths are in
`docs/evidence/aim-trainer-mp-20261228-proof-ledger.md`; preserved run copies
are under `.dev/aim-mp-proof-journals/<run>/` (older logs/ stopped-run journals
were pruned before the copy mitigation; scenario result JSONs retained).

PASS scenarios (gen 1707/1708/1709):
- `aimtrainer_mp_gui_v1`: `232458` (1707), `233152` (1708), 18/18.
- `aimtrainer_mp_session_v1`: `221936`/`223406` (1706), `230548` (1707).
- `aimtrainer_mp_modes_targets_v1`: `222104` (1706), `230638` (1707).
- `aimtrainer_mp_beam_v1`: `225738` (1707), 17/17 (43 samples, 33 NPC hits,
  10 world misses, ammo 999999→999969, duplicate 1, no mismatch/crash).
- `aimtrainer_mp_scope_v1`: `230318` (1707), 22/22 (FOV/sens/speed 0.5,
  unscoped body 15/head 45, full body 75/head 225, partial 19..60, reset 0,
  charge/59/60, view punch 5, empty reject, no mismatch).
- `aimtrainer_mp_scope_render_rate_v1`: `230436` (1707).
- `aimtrainer_mp_bow_v1`: `230844` (1707), 20/20 (10/50 m/s, radius 0.15,
  contact/resolved/expired/damage, cancel, clip 999/reserve 9999, no tunnel/dup).
- `aimtrainer_mp_grapple_v1`: `233233` (1708), 12/12 (attach world first
  contact, 21 pulls max 49.89 <= cap 50, rendered 53, release/cleanup, no orphan).
- `aimtrainer_mp_grapple_moving_anchor_v1`: `234815` (1711), 12/12 (attach
  moving NPC anchor first contact, anchor distinct 2 positions `[0,2,2.684]` ->
  `[0.4,2,2.684]`, 18 pulls max 50.00002 <= cap 50.01, death cleanup 1,
  rendered 56, no speed/orphan/crash). Supersedes gen 1708/1709 failures.
- `aimtrainer_mp_npc_v1`: `230734` (1707); policy left/right `230831`, mirror
  `230942`, anti-mirror `231055` (1707).
- `aimtrainer_mp_duel_v1`: `230342` (1707), 6/6; `aimtrainer_mp_target_bounds_v1`:
  `231203` (1707); `aimtrainer_mp_metrics_v1`: `231303` (1707);
  `aimtrainer_mp_feedback_share_v1`: `231412` (1707).
- `aimtrainer_mp_isolation_v1`: `231511_01` (1707); shared `231741` (1707);
  private `232831` (1708).
- `aimtrainer_mp_join_v1`: `231511` (1707), `232913`/`233537` (1708);
  `aimtrainer_mp_vote_v1`: `231610`/`231938` (1707), `233434` (1708);
  `aimtrainer_mp_host_departure_v1`: `232029` (1707), `233623` (1708).
- `aimtrainer_mp_npc_parity_beam_v1`: `232433`; bow `232523`; grapple `232618`;
  rifle `232702` (1707); scoped `233004` (1708).
- `aimtrainer_mp_cleanup_v1`: `233821` (1709), canonical cleanup events
  (`luau.session.cleaned` 1, `aim.session.cleaned` 2, `luau.tool.cleaned` 3,
  actor removed, NPC input cleared, no script fail/crash).
- `aimtrainer_mp_load_stage_8/32/100_v1`: `233421`/`233527`/`233625` (1708)
  PASS only as single-participant load-window scenarios.

UNPROVEN / FAIL / INCONCLUSIVE rows at handoff:
- P32 capacity: all three load runs measured **participants=1** only on 12
  logical CPUs, tick p50 ~16.7ms, p95 20–31ms, p99 23–34ms, errors/drops 0;
  bandwidth/memory fields 0; no real 8/32/100 participant driver or budgets.
  Do not claim 100-player capacity.
- P31 creator workflow fork: `232112` wrong project id; `233057` fork missing
  `mode.json` + invalid probe before fork; `234116` reload/rejected pass but
  fork emitted only 1 `aim.mode.started` and 1 `luau.script.failed`; host fork
  still omits `mode.json`, P31 fork/from-editor-session requirement unproven.
- P09 full vote policy: scenario `231610`/`231938`/`233434` proves host opens
  vote, it resolves and request applies; duplicate votes, tie, timeout,
  disconnect-after-vote and non-host majority eligibility not exercised by a
  multi-client scenario.
- P06 wrong-password rejection/public join and P10 departed-host rejection path
  are not fully exercised by single-client scenarios; join scenario covers
  accepted join/no password leakage; host departure covers role/state path.
- P07 multi-client visibility agreement (two real clients same shared arena,
  private actions isolated) not exercised; single-client arena assignment and
  target spawn covered.
- P24/P25 projectile extra edges (gravity trajectory, edge contact, fast
  travel, near miss, body/head damage range) are only partially covered by bow
  scenario contact/resolved/expired/tunnel/damage; exact gravity and near-miss
  matrix unproven.
- P33 host gap: `mapeditor return` does not close Luau runtime, so
  `luau.script.stopped`/`cleanup` are absent; scenario now proves canonical
  session/tool/actor cleanup only.
- P01–P03 human visual button/menu/cursor/screenshot acceptance and all
  multi-client human acceptance remain pending; automation PASS is not human
  acceptance.
- TDM preservation scenarios for concurrent TDM/weapon changes on gen 1706–1709
  were not run by this coordinator (TDM worker reported its own work blocked
  on load; no combined TDM claim here).

# Decision record

- Problem and observed evidence: generation 1705 crashed every runtime run at
  ~tick 600 with an ACCESS_VIOLATION in host EXE
  `HostServerEntityAdapter::readPlayerSession` via
  `mimita::game::readDomain<player_session::Record>`. Map file resolution showed
  the DLL called the resident `mimita.exe` adapter compiled against the old
  `ServerPlayer` layout while the DLL had added `secondaryHeld`,
  `secondaryPressed` and `duelSpawnYaw` to `ServerPlayer`/`ServerInput`.
- Options considered: (1) keep fields in `ServerPlayer` and rebuild/refresh the
  EXE for ABI compatibility — rejected because agents may only publish the
  game DLL through the root dev-loop and the resident EXE is a fixed artifact.
  (2) append fields at the end of `ServerPlayer` — rejected because the host
  EXE allocates/constructs `ServerPlayer` with the old size and also reads
  offsets; size mismatch still corrupts memory. (3) revert
  `server-player.h` to the exact HEAD layout and move DLL-only state into
  `server-player-aux.h` keyed by player id — chosen.
- Chosen option: DLL-only side map `src/network/server-player-aux.h`; restore
  `ServerPlayer`/`ServerInput` byte layout; keep `InputState`/`MpInput`/
  `ServerActorDamageRequest`/`ServerDamageResult` changes after verifying zero
  host-EXE symbols in `build/mimita-exe.map`. For aimtrainer spawns, add
  `matchMode == "aimtrainer"` spawn-ownership early-return in
  `server-gamemode.cpp` rather than fighting native countdown relocations from
  Lua every tick.
- Why this option: it restores the real host/DLL contract without requiring a
  forbidden EXE rebuild, preserves all concurrent TDM/weapon and creation
  changes, and fixes both player/NPC relocation and tool targeting across all
  modes at one owner.
- Falsifiable check: on the next published generation, RPG/aimtrainer runs
  survive past tick 600 and emit `game.state.domain-parity` with
  mismatches=0, and `aimtrainer_mp_beam_v1` hits NPC target 100 with
  `hit_kind=npc`; both observed on gen 1706–1707 (beam PASS `225738`,
  domain-parity events present). For spawn ownership, the same beam scenario
  moved from 0/30 NPC hits to 33 NPC hits with player/NPC at configured spawn.
- Rejected alternative because: rebuilding the EXE is outside allowed agent
  authority; appending fields still breaks host allocation/layout; Lua-only
  re-placement every tick races native countdown and did not preserve arena
  ownership. Deferred/unproven items (fork mode.json copy, return runtime
  close, multi-participant load driver) remain explicit follow-ups rather
  than being claimed as done.
