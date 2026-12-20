# NPC Luau goal contract + Gate 1 navigation slice

- Agent `npc-luau-migration` (session `session-61c999ab0faf`, work `work-a3813aa55149`)
- Task: phases 1-6 of `docs/handoffs/2026-12-19-npc-luau-execution-plan.md`;
  Gate 1 proven for the first navigation slice; Gate 2 and phases 4-5 open.

## Decision record

Problem/evidence: `npc.request_goal` emitted one aggregate
`luau.world.npc_goal` with no actor, decision or script hash and silently
ignored malformed or unknown requests; `npc.goal-changed` deduped on kind and
target actor only (so a script changing destination with the same
`ReachPosition` kind emitted nothing) and carried no source/decision/hash; a
mode goal override replaced a script goal with no report; and no reached/
expired/superseded/cleared outcome existed. A raw source probe then showed
that a script goal cleared at arrival lets native TDM chase movement carry the
NPC away before the next edit.

Options considered: (a) add a parallel decision event/API - rejected, it would
duplicate the existing registered capability `npc.request_goal` and its proof
event; (b) let the script override an explicitly set mode objective - rejected,
it breaks objective authority; (c) silently clear the goal on arrival -
rejected, native chase movement immediately captured the actor; (d) keep the
authored goal committed after a one-shot `reached` outcome until its bounded
lifetime ends, is replaced or cleared - chosen.

Chosen option and why: reuse the existing capability and arbitration point,
add per-actor decision identity and visible rejection, report preemption,
make goal-change edges cover script decisions without per-tick native spam, and
hold the committed goal after arrival. The design lives in `R-NPC-GOAL-01` in
`docs/specs/npc-behavior/npc-behavior.md` and the 2026-12-19 decision log entry
in `docs/specs/mods/luau-scripting.md`.

Falsifiable check: a live external edit changes the accepted goal, native goal
change and reached outcome for the same living actor without rebuild/respawn;
an invalid edit is rejected and the previous hash keeps running; a deliberate
wrong-policy mutation fails the reached assertion and the restored policy
passes (runs `20261219_212802` and `20261219_212845`, generation 1407).

## Changes

- `src/luau/luau-script-host.cpp`: per-actor accepted `luau.world.npc_goal`
  rows (`actor`, `decision_id`, `source_hash`, goal fields); malformed and
  unknown-actor requests emit `luau.world.npc_goal.rejected` with `reason_code`;
  goal lifetime bounded to `(0, 600]` seconds.
- `src/npc/npc.cpp`, `src/npc/npc-internal.h`, `src/npc/npc-navigator.cpp`:
  script-goal side-table identity, one-shot `npc.goal.outcome`
  (`reached`/`expired`/`superseded`/`cleared`/`preempted`), committed hold
  after arrival, shared `npcArrivedAtGoal3D` test, authoritative server tick on
  goal events, `npc.goal-changed` source/decision/position fields.
- `config/luau/capabilities.json`, `docs/specs/mods/luau-api-reference.md`: registry
  and generated docs for the updated capability contract.
- `docs/specs/npc-behavior/npc-behavior.md`,
  `docs/specs/mods/luau-scripting.md`: `R-NPC-GOAL-01` and decision log entries.
- `devscripts/scenarios/npc_luau_gate1_driver.py`,
  `devscripts/dev-profiles/npc-luau-proof.json`: Gate 1 positive/mutation
  driver and isolated proof profile.
- `docs/measurements/20261219-npc-luau-gate1-summary.md` and the persisted
  run measurement reports.
- Cache repair (no behavior change): one trailing comment in
  `src/combat/death-system.cpp` and `src/combat/melee-client.cpp` to force
  recompilation after stale `npc.h`-layout objects, plus the quarantined object
  folder `build/game/objects/efd78c1734aaf4da.bak-20261219T2033Z-stale-npc-h/`.
- `config/hot-reload/packet-ledger.json`: regenerated `PACKET_IMPACT_SOUND`
  server line 4461→4465 after the `luau-script-host.cpp` edit.

## Validation

- Build requests `build-request-d44986a82d14` (gen 1402),
  `build-request-c923b03c854d` (gen 1404), `build-request-e47119682664`
  (gen 1407) published with no compile/link errors. Gen 1405 was a peer
  header-refresh build of 96 `npc.h`-dependent TUs that cleared the object-cache
  ABI mix.
- `python devscripts/scenarios/npc_luau_gate1_driver.py --phase positive
  --build-id 2026-12-19T19:36:28.782358Z --game-generation 1407`: PASS, run
  `20261219_212802`.
- `python devscripts/scenarios/npc_luau_gate1_driver.py --phase mutation
  --build-id 2026-12-19T19:36:28.782358Z --game-generation 1407`: PASS, run
  `20261219_212845` (deliberate `NPCLUAU-MUTATION-REACH-01` fails; restore
  passes).
- `python devscripts/luau-api-docs.py` (166 entries) and
  `python devscripts/check-reference-coverage.py` passed.
- Runtime measurements are in `docs/measurements/20261219_212802-*.json` and
  the Gate 1 summary; build evidence and runtime evidence are separate claims.

## Human review still needed (Gate 2)

Open the same pinned candidate visibly, edit
`%LOCALAPPDATA%/Mimita/WorldProjects/npc-luau-nav-proof/working/scripts/npc-nav-policy.luau`
during the run, and review responsiveness, smoothness and readability. An
agent cannot pass Gate 2. Phases 4-5 (remaining policy domains and the Luau
game package) are not claimed complete.
