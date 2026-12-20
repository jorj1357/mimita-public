# NPC Luau generic movement input + Gate 1 movement slice

- Agent `npc-luau-migration` (session `session-61c999ab0faf`, work `work-a3813aa55149`)
- Task: `issue-b3d7a9a0efb8`, user request 2026-12-20; rule `R-NPC-MOVE-01`.
- Scope: generic NPC movement input capability and live Luau movement policy
  ownership proven on generation 1410; perception/targeting/combat/team policy
  and the Luau game package remain subsequent slices.

## Decision record

Problem/evidence: server Luau had only `npc.request_goal` (a native navigator
goal) and could not provide raw movement inputs or own the shared movement
kernel. The handoff/audit listed missing generic per-tick NPC movement input as
a required capability. A live script edit must change an NPC's actual movement
for the same living actor without a rebuild or respawn and without depending on
behavior presets.

Options considered: (a) extend `npc.request_goal` with movement hints - rejected
because the native navigator and preset navigation policy still choose movement;
(b) add fields to the public `Npc` struct - rejected because it recompiles ~100
hot-module dependents for no capability gain; (c) send raw movement through the
legacy behavior module ABI - rejected because it preserves preset dependence;
(d) add bounded `npc.set_move_input`/`npc.clear_move_input` with a per-actor
side table in `npc.cpp` and a script-owned input boundary before the shared
physics call - chosen.

The script input path builds the shared `InputState` directly (without
`NpcBrain::decide`, `ActorIntentAdapter` or behavior presets), replaces every
native movement decision at the input boundary, and still runs shared
`physicsMainUpdate`/collision and ability legality. One `decision_id` and
`source_hash` per accepted actor request join `luau.world.npc_move_input`,
`npc.move-input.applied` and the one-shot `npc.move-input.outcome` with actual
path/net displacement.

Falsifiable check: live script edit reverses actual net displacement direction
for the same actor id with no respawn; invalid edit rejected and old revision
continues moving; repaired revision reloads and moves; wrong-direction mutation
fails the expected-displacement assertion and restore passes (runs
`20261220_065441` and `20261220_065639`, generation 1410).

## Changes

- `src/luau/luau-script-host.cpp`: `npc.set_move_input` / `npc.clear_move_input`
  with validation (finite direction clamped to unit, duration `(0, 30]`),
  unique decision ids, `luau.world.npc_move_input` /`.rejected`/`_cleared`.
- `src/npc/npc.cpp`, `src/npc/npc-internal.h`: per-actor script movement input
  side table, applied/outcome events, path/net displacement, script input
  boundary in `NpcSystem::updateOneNpc` (direct `InputState`, facing/yaw from
  input, edge detection for jump/dash/down-dash).
- `config/luau/capabilities.json`, generated docs `docs/specs/mods/luau-api-reference.md`,
  `config/luau/mimita-api.luau`; packet ledger regenerated for
  `PACKET_IMPACT_SOUND` line shift.
- `docs/specs/npc-behavior/npc-behavior.md` (`R-NPC-MOVE-01` + decision log),
  `docs/specs/mods/luau-scripting.md` (API table + decision log).
- `devscripts/scenarios/npc_luau_move_driver.py`,
  `devscripts/dev-profiles/npc-luau-move-proof.json`.
- `docs/measurements/20261220-npc-luau-move-gate1-summary.md` and persisted
  measurement JSON/markdown reports.

## Validation

- Build request `build-request-a5379e09138e` published generation 1410
  (`game-dll-20261220T063705129028Z-46b82d`, 13 TUs compiled, no errors).
- `python devscripts/scenarios/npc_luau_move_driver.py --phase positive
  --build-id 2026-12-19T19:36:28.782358Z --game-generation 1410`: PASS, run
  `20261220_065441`.
- `python devscripts/scenarios/npc_luau_move_driver.py --phase mutation
  --build-id 2026-12-19T19:36:28.782358Z --game-generation 1410`: PASS, run
  `20261220_065639` (wrong-direction mutation fails as intended).
- `python devscripts/luau-api-docs.py` (168 entries),
  `python devscripts/packet_registry_codegen.py --check`,
  `python devscripts/check-reference-coverage.py` passed.
- Runtime measurements and known gaps (one 4 ms Lua budget miss at tick 960,
  startup-heavy tick windows, adoption visibility, native pre-boundary policy
  evaluation) are in the summary and the positive report.

## Human review still needed (Gate 2)

Open the pinned visible run, edit
`%LOCALAPPDATA%/Mimita/WorldProjects/npc-luau-move-proof/working/scripts/npc-move-policy.luau`
(target direction/phases) during play and review movement responsiveness and
smoothness. An agent cannot pass Gate 2.
