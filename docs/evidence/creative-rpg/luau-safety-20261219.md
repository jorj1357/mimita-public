# Luau script safety runtime evidence — 2026-12-19

## Identity

- Run: `20261219_185532` (scenario `rpg_script_safety_v1`, verdict `PASS`, 22/22 assertions, `execution_complete=true`).
- Game generation: `1397`, `game-g1397.dll` sha256
  `b2934e83bfb1451dc08f1d7bcde9355c5c86b1514bf3f465ae6b26859fbefecd`.
- Executable artifact: `.dev/builds/2026-12-17T19-21-56.702508Z/mimita.exe`, sha256
  `f6f5e1f9d7f69d1917fe7fa200e67431abfd52b392f2b4d6648ad5d0f9fbe06f`
  (known-good pinned EXE; gen-1397 DLL loaded on client/server).
- Journals: `logs/2026-12-19/20261219_185532/client-01/events.jsonl`,
  `server-01/events.jsonl`, `dev-loop/events.jsonl`; scenario result
  `logs/2026-12-19/20261219_185532/scenario-results/rpg_script_safety_v1-scenario-rpg_script_safety_v1-d064bbad.json`.
- Measured report: `docs/evidence/creative-rpg/measure-20261219_185532.md`.
- Source snapshot compiled into gen 1397 included the Luau safety edit
  (`src/luau/luau-script-host.cpp`) and the prior NPC template slice fixes;
  this run pins observed runtime only (source/compile evidence is separate).
- Calibration run before the scenario fix: `20261219_185158` (`INCONCLUSIVE`,
  timeout on memory case because identical `string.rep` strings were interned
  and the peer `log.info` event is Verbose/filtered). Not proof; retained for
  honesty.

## Scenario authorized operations

Created project `rpg_script_safety_probe`, saved `peer` and `guard` scripts,
played test, fired interactions, overwrote `guard` with malformed source
(`scripts/guard.luau:4:16: Expected identifier when parsing expression, got ')'`),
then added `spin` (infinite `while true` in `on_tick`) and `leak` (100 retained
`table.create(131072, i)` tables in `on_tick`), and returned to editor.

## Observed good events (journal byte/tick references via event ticks)

- `luau.script.loaded`/`luau.script.started` for `guard` and `peer` at tick 0.
- First valid interaction activation at tick 430: `luau.interaction.activate`
  and `vehicle.ui.announce` texts `guard valid guard`, `guard valid peer`,
  `peer alive guard`, `peer alive peer`.
- Malformed reload at tick 581:
  - `luau.script.failed` `{script_id:"guard", phase:"compile",
    reason:"compile_error", line:"4", column:"16",
    error:"scripts/guard.luau:4:16: Expected identifier when parsing expression, got ')'"}`.
  - `code_editor.live_reload.rejected` with the same `script_id`, `phase`,
    `reason`, `line`, `column`, `error` fields (one external/compile rejection
    plus one `luau.script.failed`-paired rejection at tick 581).
- Last valid script preservation at tick 749 (after malformed guard was written):
  `luau.interaction.activate` again and `vehicle.ui.announce` still emits
  `guard valid guard`, `guard valid peer`, `peer alive guard`, `peer alive peer`.
  Guard's previous VM remained active; only the invalid candidate was rejected.
- Execution budget quarantine at tick 892:
  - `luau.tick.budget_exceeded` `{script_id:"spin", phase:"runtime",
    reason:"execution_budget", quarantined:true, elapsed_ms:2.0,
    safepoint_cap:250000, error:"script exceeded its execution budget"}`.
  - `luau.script.failed` `{script_id:"spin", phase:"runtime",
    reason:"execution_budget", quarantined:true}`.
- Memory cap quarantine at tick 1095:
  - `luau.memory.cap_exceeded` `{script_id:"leak", phase:"runtime",
    reason:"memory_cap", quarantined:true, elapsed_ms:8.0,
    bytes:15055960, cap_bytes:16777216, requested_bytes:2097152,
    error:"not enough memory"}`.
  - `luau.script.failed` `{script_id:"leak", phase:"runtime",
    reason:"memory_cap", quarantined:true}`.
- No starvation / shared server continues:
  - `peer` `vehicle.ui.announce` text `peer tick` occurs every 60 ticks at
    ticks 59, 119, 179, ... 899, 959, 1019, 1079, 1139, 1199, 1259, 1319,
    1379, 1439 — including after guard rejection (581), spin budget quarantine
    (892), and leak memory quarantine (1095).
  - After quarantine, an interaction fire at tick 1350 still activates both
    live scripts and announces `guard valid *` / `peer alive *`.
  - `map-editor.returned` with `editor_active:true`; no `process.crash`,
    `luau.api.denied`, or `luau.authority.attempt` anywhere in the run.
- Events absent: `luau.api.denied`, `luau.authority.attempt`, `process.crash`.

## Separate claims / limits

- Source: gen-1397 build manifest lists compiled TU
  `src/luau/luau-script-host.cpp` (43.009 s); later idle-tuning edit in
  `src/luau/luau-script-host.cpp` and `src/npc/npc-behavior-module.cpp` is
  pending a new build and is not part of this safety proof.
- Build: generation 1397 succeeded (121.906 s; `game-dll-20261219T183500666958Z-12ed63.json`),
  though it was produced in a shared train by another request; packet-ledger
  regeneration was completed afterward for the next build.
- Runtime: the event evidence above is from pinned gen-1397 DLL + old EXE artifact.
- Human/visual acceptance: not claimed; no screenshots or human review.
- The test deliberately exercises `table.create`/interning behavior; no code
  was changed for the scenario calibration besides the scenario source text.
