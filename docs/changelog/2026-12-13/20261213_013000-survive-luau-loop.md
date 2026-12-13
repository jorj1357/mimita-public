# Survive the Disasters: authoritative NPC admission and Luau round phase

# Task

- Task ID: work-f570dfa33fef
- Session ID: work-f570dfa33fef
- Owner: survive-luau-loop
- Focus: smallest complete Survive the Disasters loop authored through Luau
- Summary: Runtime-spawned NPCs now enter the authoritative server NPC map and
  keep their authored role through roster adoption; server scripts can read the
  native round phase and register one callback per transition. A Luau-authored
  Jason disaster was spawned, replicated, fought, killed, cleaned up, live-edited
  in 12 ms, and replayed on the next round without a C++ rebuild.
- Status: Gate 1 functional evidence complete; Gate 1 performance not passed on
  the loaded host; Gate 2 human play pending.
- Date, time, timezone: 2026-12-13T01:30:00+00:00
- Branch: codex/creative-studio
- Base commit: 0a323033c75859ac50b73a7f9282f7a4371ac076
- Final commit: working tree (not committed by this session)

# Pre-existing changes

- The checkout was already dirty with unrelated changes in config, dev-loop,
  docs, and other source files. They were preserved.
- This session added the two issues `issue-e5c43cd079e3` and
  `issue-e3703b9886e9`, the evidence report
  `docs/evidence/20261213-survive-luau-loop.md`, the generated Luau API docs,
  and the code/config/docs listed below.
- The first withstanding build failed before compiling because the shared
  `config/hot-reload/packet-ledger.json` was stale. The canonical
  `python devscripts/packet_registry_codegen.py` regenerated it; `--check`
  then passed with `packets=89`.

# Requested behavior

User, verbatim:

> yes do that  do the current slice like the 1 nad 2 then if u can  do live
> authroign do that but just ensure we get the original thing done first

The intended architecture is generic native lifecycle/simulation authority with
game rules and disaster composition authored in Luau. The smallest complete
loop is intermission -> countdown -> selected disaster -> active -> results ->
points -> cleanup -> next round, with one disaster authored by a server script.

# Decision record (required for every source or config change)

## Change: admit runtime-spawned NPCs to the authoritative server map

- Problem and observed evidence: runs `20261212_232733` (rounds 71/75) and
  `20261213_001224` (round 78) emitted `disaster.primitive.spawn` for Jason ids
  100/101 with role/health but produced no `server.npc.lifecycle.trace`, no
  movement event, and no client actor. `spawn_npc` and Luau `actor.spawn` only
  called `finalizeServerNpcSpawn`; the roster path created a `ServerNpc` record.
- Options considered:
  1. Add a new NPC subsystem for script actors - rejected because it duplicates
     the existing NpcSystem, Npcs map, damage, and snapshot owners.
  2. Reuse the existing `ServerNpc` mirror and add one shared admission helper -
     chosen.
- Why this option: one owner and one record; native disasters and Luau use the
  same path, and `adoptNewServerNpcs`/`rebuildServerNpcMap` already know how to
  consume that map.
- Falsifiable check: `server.npc.admitted` plus `server.npc.lifecycle.trace`
  with `snapshot_included:true` for the spawned id, movement, and client avatar
  bind.
- Rollback: remove the `admitServerNpc` calls; the prior invisible-actor behavior
  returns.

## Change: preserve runtime role identity across roster adoption

- Problem and observed evidence: run `20261213_010452` (gen 1201) admitted actor
  104 with team 1, health 6666, avatar jason, but `adoptNewServerNpcs` then
  applied the mode `team_roster` profile (team 0, health 100, random avatar,
  elite_squad), so Jason never attacked.
- Options considered:
  1. Add Jason to `matchActors` - rejected because it would affect survivor
     accounting and scoring.
  2. Mark runtime-owned ids and skip roster adoption for them - chosen.
  3. Reapply role fields after finalize only - rejected alone because adoption
     runs after finalize.
- Why this option: runtime ownership is a narrow fact; the roster adoption path
  is for mode-filled actors, not disaster/script actors.
- Falsifiable check: after admission, `server.npc.lifecycle.trace` keeps avatar
  jason/health 6666, `npc.target-changed` reports team 1, and a kill is recorded
  with the same actor id.
- Rollback: remove the runtime-owned set check; the prior overwrite returns.

## Change: expose native round phases to server Luau

- Problem and observed evidence: `config/luau/capabilities.json` and
  `installApi` had no round/disaster surface; a server script could not tell
  intermission from active or read the selected disaster.
- Options considered:
  1. Move the round timer/selection/results into Luau - rejected for this slice
     because the native loop is already proven and the native/script ownership
     boundary would be rewritten.
  2. Expose read-only phase context plus one callback per native transition -
     chosen.
- Why this option: the native loop remains the single timer/selection/points
  owner; Luau owns disaster composition, matching the Luau annex.
- Falsifiable check: `luau.round.phase` and `luau.round.phase.dispatch` fire
  once each for intermission/countdown/active/results with the same round id,
  and an authored script spawns only during active.
- Rollback: remove the `notifyRoundPhase` calls and the two Luau APIs.

# Specification alignment

- `docs/specs/gamemodes/disaster-luau-packages.md`: native owns when a disaster
  starts/runs/ends; Luau owns what it does. The 2026-12-13 decision entry records
  the read-only phase context and one callback per transition.
- `docs/specs/mods/luau-scripting.md`: server context, fixed-tick script phase,
  capability registration, and live reload.
- `docs/specs/gamemodes/survive-the-disasters.md`: endless loop, selection,
  countdown, results, points, cleanup.
- No new damage, physics, networking, or player-state owner was added.

# Exact implementation changes

## `src/network/server-npc-admission.h` (new)

- Narrow declaration for `MimitaNet::admitServerNpc`; avoids a `server.h`
  fanout.

## `src/network/server-npcs.cpp`

- `admitServerNpc`: builds/refreshes the authoritative `ServerNpc` record and
  emits `server.npc.admitted`.
- `gRuntimeOwnedNpcIds`: marks runtime-owned ids; `adoptNewServerNpcs` skips the
  mode roster profile for them; removal clears the mark.
- The shared `Npc` body remains the simulation owner; no second NPC system.

## `src/gamemode/disaster-primitives.cpp`

- Calls `admitServerNpc` after finalize and re-applies the role team/health/
  avatar/loadout after the shared boundary.

## `src/luau/luau-script-host.{h,cpp}`

- `actor.spawn` accepts `role`/`preset`, resolves `MatchRoleRegistry`, applies
  the role before/after finalize, and admits the actor.
- `game.round()` and `game.on_round_phase()`; `luau.round.phase` and
  `luau.round.phase.dispatch`; one delivery per phase per round.
- `RoundPhaseContext` carries phase, round, disaster id, tick, duration, seed.

## `src/network/server-gamemode.cpp`

- Publishes intermission/countdown/active/results from the native transitions.
- `survive.actor.eliminated` now attempts to include killer/type/weapon when the
  current kill record names the victim. (Observation: the native order can
  promote the kill after actor-state evidence; `kill.reward` remains the
  authoritative attribution event for this run.)

## `config/luau/capabilities.json`, generated docs/stub

- Added `game.round` and `game.on_round_phase`; regenerated
  `docs/specs/mods/luau-api-reference.md` and `config/luau/mimita-api.luau`.

# Evidence

- Build: `game-dll-20261213T011512560004Z-a553c2`, generation 1202, 4 changed
  TUs, 142 s; postmortem in `dev-loop.game-generation.ready.postmortem`.
- Run: `20261213_011859`, generation 1202, `funworld3`, one headless client.
- 8 `survive.round.end`; 4 `survive.points.awarded`; 4
  `disaster.cleanup.done` with `orphans:0`.
- Phase sequence rounds 90-96: one intermission, countdown, active, results
  each; `luau.round.phase.dispatch` `callbacks:1`.
- Spawns: actor 101/102 `Luau Jason v2` (hash `0e7b664a...`), actor 104
  `Luau Jason v3` (hash `47a6048b...`), team 1, health 6666, avatar jason.
- Damage chain: `server.damage.applied` attacker 102 (npc, team 1) -> target 1
  (player), source `rocket_explosion`, 126 damage, `killed:true`, health 6 -> 0;
  `kill.reward` killer 102, victim 1, `rocket_launcher`. Actor 101 killed five
  bots in round 92.
- Client: `client.npc.avatar.bind` actor 101 avatar jason;
  `client.actor.render_state` bound, not dead.
- Live edit: external readable-file change produced
  `code_editor.live_reload.applied` + `luau.script.reloaded`, hash
  `0e7b664a...` -> `47a6048b...`, `reload_latency_ms:12.0`; the next eligible
  round spawned `Luau Jason v3`.
- Cleanup: `luau.actor.remove` 101 and 104 `removed:true`; no orphan event.
- Failing controls: gen 1200 invisible Jason; gen 1201 role overwrite. Gen 1202
  passes the same assertions.
- Performance caveat: `server.tick.rate` p50 59.89 Hz, p05 42.67 Hz, min
  13.01 Hz; `performance.server-tick-window` p95 34.17 ms, max 733.5 ms,
  1974 over-budget ticks while unrelated `mimita.exe` runs and desktop load were
  active. No 240 FPS claim.

# Validation

- `python devscripts/packet_registry_codegen.py --check` -> `ok packets=89`.
- Approved build `build-request-737a8a1c3c46` -> published generation 1202.
- `python devscripts/measure-events.py 20261213_011859 ...` ->
  `docs/evidence/20261213-survive-luau-loop-metrics.md`.
- No process crash; isolated run stopped after evidence capture.
- Not validated: clean-host 60 Hz/240 FPS, human visual/fun acceptance, full
  Luau-owned round manager (ROUND-01..08), and the in-game chat-to-AI authoring
  surface.

# Follow-ups

- Clean-host performance run for the 60 Hz server and 240 FPS client contracts;
  file a performance issue if the 10-actor funworld3 load is the cause.
- Move the `survive.actor.eliminated` killer fields to the promoted kill record
  so the elimination event itself names the killer; `kill.reward` already does.
- Document/use the `WorldProjects/blobs/sha256/<hash>` store path or the
  `worldproject script-save` command for AI-authored scripts; the first manual
  write used the wrong blob directory.
- Gate 2: admin plays the authored loop and confirms the experience.

# Human review still needed

- Visual quality and fun of the Luau Jason disaster, the live-edit experience,
  and whether the current native loop is the intended first playable.
