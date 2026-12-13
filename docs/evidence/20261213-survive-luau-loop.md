# Survive the Disasters: Luau round-phase and authored-disaster evidence

Date: 2026-12-13. Issues: `issue-e5c43cd079e3` (authoritative NPC admission),
`issue-e3703b9886e9` (Luau round-phase context). This is runtime evidence, not
human acceptance; Gate 2 is still open.

## Identity

- Run: `20261213_011859`
- Game generation: `1202` (`game-dll-20261213T011512560004Z-a553c2`,
  `build/game/generation-1202/game-g1202.dll`, SHA-256
  `2e14ef54af34406139a9918b8bb8b51acac5c36fc416a68d7f76983cd6f890aa`)
- EXE artifact: `2026-12-10T19:09:50.806543Z`, SHA-256
  `7117261c493b95b5d3255eee43dee4138b86eacf104ef533b1a78e4899b05d8f`
- Profile/mode/map: `survive-core` / `survive_disasters` / `funworld3`
- Server `server-01` pid 6912; client `client-01` pid 20400
- Journals:
  - `logs/2026-12-13/20261213_011859/server-01/events.jsonl`
  - `logs/2026-12-13/20261213_011859/client-01/events.jsonl`
- Persisted metrics:
  `docs/evidence/20261213-survive-luau-loop-metrics.md`

## Functional assertions observed

| Assertion | Evidence |
|---|---|
| Phase context reaches Luau once per transition | `luau.round.phase` and `luau.round.phase.dispatch` with `callbacks:1`; rounds 90-96 each have intermission, countdown, active, results exactly once |
| Script loads and reacts to active | `luau.script.loaded` / `luau.script.started` for `world_id=survive-luau-proof`, then `luau.actor.spawn` in a non-native active round |
| Authored role identity survives spawn and adoption | `server.npc.admitted` actor 101: team 1, health 6666, avatar `jason`; `server.npc.lifecycle.trace` actor 101: `snapshot_included:true`, health 6666, avatar jason |
| Actor moves | Actor 101 positions changed from `[121,90.98,325]` to `[141,91,312]`, `[159,82,312]`, `[231,22,312]`; `npc.path-progress` progress 21.5 m/s |
| Attack, damage, death use one actor/target chain | `server.damage.applied` attacker 102 (npc, team 1), `target_actor_id:1` (player), `source:rocket_explosion`, damage 126, `killed:true`, health 6 -> 0; `kill.reward` killer 102, victim 1, weapon `rocket_launcher`; 5 bot kills by actor 101 in round 92 |
| Client receives the actor | `client.npc.avatar.bind` actor 101 avatar `jason`; `client.actor.render_state` actor 101 avatar bound, not dead |
| Cleanup removes owned actors | `luau.actor.remove` actor 101 `removed:true` at round 92 results; actor 104 `removed:true` at round 96 results; `disaster.cleanup.done` 4 events, `orphans:0` |
| Live edit changes the next round | `code_editor.live_reload.applied` and `luau.script.reloaded` at 01:24:10, hash `0e7b664a...` -> `47a6048b...`, `reload_latency_ms:12.0`; next eligible round spawned actor 104 `Luau Jason v3` with the new hash |
| Core loop regression | 8 `survive.round.end`, 4 `survive.points.awarded`, 4 `disaster.cleanup.done`, no crash |

### Phase sequence

Rounds 90-96 each delivered exactly one intermission, countdown, active, and
results phase. Round 89 was already active when the project was pinned, so it
delivered only the remaining phases; round 97 was still active when the run was
stopped. This is the expected "load mid-round, do not replay old phases"
behavior.

### Authored disaster spawns

| Time (UTC) | Actor | Source hash | Name | Role/health |
|---|---|---|---|---|
| 01:22:47 | 101 | `0e7b664a` | Luau Jason v2 | `vs_jason_jason`, 6666 |
| 01:23:55 | 102 | `0e7b664a` | Luau Jason v2 | `vs_jason_jason`, 6666 |
| 01:27:13 | 104 | `47a6048b` | Luau Jason v3 | `vs_jason_jason`, 6666 |

The script deliberately does not spawn during native `jason_fog` or
`avalanche`; it composes a new disaster during `nothing_happens` and
`random_weapons`.

### Live authoring

The pure external path was used for the final edit: only the readable
`working/scripts/luau-jason.luau` file was changed. The server detected it,
persisted the new working revision, and applied it in **12 ms** at tick 17310.
The next eligible round used the new source hash. No C++ rebuild and no server
restart were involved.

## Negative and failing controls

- **Pre-fix failing control (gen 1200):** runs `20261212_232733` and
  `20261213_001224` emitted `disaster.primitive.spawn` for Jason ids 100/101
  but no `server.npc.lifecycle.trace`, no movement, and no client actor for
  those ids. The test detects the missing admission.
- **Intermediate failing control (gen 1201):** run `20261213_010452` admitted
  actor 104 with team 1/health 6666/jason avatar, but `adoptNewServerNpcs`
  replaced it with the team_roster profile (team 0, health 100, random avatar),
  so Jason never attacked. Gen 1202 preserves the runtime role.
- **Test setup, not product:** an AI-written script was first placed at
  `WorldProjects/blobs/<sha>` instead of `WorldProjects/blobs/sha256/<sha>` and
  produced `luau.script.failed` until corrected. The supported editor/store
  path (`worldproject script-save`) writes the correct blob location.

## Performance

The functional run is not a valid 60 Hz/240 FPS performance proof. During the
run, `server.tick.rate` had p50 **59.89 Hz**, p05 **42.67 Hz**, min **13.01 Hz**
(530 one-second windows); `performance.server-tick-window` had p95-of-window
**34.17 ms**, max **733.5 ms**, and **1974** ticks over the 16.667 ms budget.
The host was loaded by unrelated processes (two other `mimita.exe` runs at the
time, GoogleDriveFS, and other desktop processes). No 240 FPS client claim was
made. A clean performance run is a follow-up; the server loop still reached
60 Hz at p50 and completed all rounds without a crash.

## Gate status

- Gate 1 functional: passed for the authored disaster, actor visibility,
  movement, damage/kill chain, phase sequence, live edit, and cleanup.
- Gate 1 performance: **not passed** on this host/run; follow-up required.
- Gate 2: human play/acceptance still required.
