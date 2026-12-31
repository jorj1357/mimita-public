# Luau-authored TDM — Luau lifecycle + replicated pose two-client proof

Issue: `issue-734b62c71cd1`
Spec: `docs/specs/gamemodes/luau-authored-teamdeathmatch.md`
Date: 2026-12-28

## Published build

- Build request: `build-request-c9c0150756d8`
- Build attempt: `game-dll-20261228T202109319803Z-c3e902`
- Published generation: `1702`
- DLL: `build/game/generation-1702/game-g1702.dll`
- DLL SHA-256: `9f989790e1d57a1a9e5da356cec5d2a6ef755198c28a1d59e3c4dff36394eea4`
- Changed source: `src/network/server-gamemode.cpp` — moved the server-authored
  Luau full-rig pose broadcast above the `luauMatchControlled` early return.
- Bundled TDM script hash: `b9c6435923f8087eac290cca216bd6bc5bd719e8c53acb513a4fa7eb12684425`
  (`scripts/modes/tdm/init.luau`).
- Build time 72.235 s total (compile 50.234 s, link 6.328 s, publish 2.421 s),
  postmortem `.dev/build-timings/game-dll-20261228T202109319803Z-c3e902.json`.
  Largest measured cause: `src/network/server-gamemode.cpp` compile 49.901 s.
  Resource pressure: peak host CPU 99.7%, minimum available memory 890 MB.

## Pinned two-client TDM run

- Isolated run: `20261228_203053`, profile `tdm-validation`, launch mode 41,
  headless, map `atdm`, mode `team_deathmatch`, gamemode `tdm`, 8 roster NPCs.
- EXE build: `2026-12-27T19:28:18.986367Z:96df71e6d7c91deafc7d13e43603116b4b7b6df92c63e77c143836e1243b9aec`.
- Pinned game generation: `1702`.
- Server journal segments:
  `logs/2026-12-28/20261228_203053/server-01/events-0004.jsonl` and
  `logs/2026-12-28/20261228_203053/server-01/events.jsonl`.
- Client journals (with rotated segments):
  `logs/2026-12-28/20261228_203053/client-01/events*.jsonl` and
  `logs/2026-12-28/20261228_203053/client-02/events*.jsonl`.
- The run was stopped by `--stop-test-run` after the timeout transition was
  recorded.

## Lifecycle and scoring evidence (server)

Server emitted 39 `luau.game.match_commit` rows and 12
`anim.script.activated` rows using `virtual-canonical-6`; no server crash.

Transitions observed:

- tick 1: intermission (round 0, timer 9.98 s)
- tick 600: countdown (round 1, timer 3.0 s)
- tick 781: go (timer 0.75 s)
- tick 826: active (timer 180.0 s)
- ticks 1036..11121: Luau-scored active play reached red 15, blue 18
- tick 11626: results (winner_team 1 blue, match_over true, timer 5.0 s) on
  time limit expiry
- tick 11927: intermission (timer 10.0 s) after results

`luau.game.request_map` accepted `atdm` at tick 1. One earlier launcher
failure at run `20261228_202731` (generation 1702) failed only the
`dev-loop.command.reader-opened` startup gate while the game itself reached
active mode and logged 260 mode-5 pose rows; the headless rerun above passed
the launcher gate.

## Replicated Luau pose evidence (both clients)

Both clients reached `network.mode.active`, saw `remote_players=1`,
`remote_npcs=8`, and emitted `luau.pose.received` rows with `mode=5`
(`RAGDOLL_NET_LUAU`) and `limb_count=6`:

| Client | Local player | Pose rows | Actor IDs observed |
|---|---|---|---|
| `client-01` | 1 | 3276 | 1 (303), 2 (277), 1004 (1), 200000 (302), 200001 (303), 200002 (302), 200003 (302), 200004 (302), 200005 (303), 200006 (303), 200007 (303), 200008 (275) |
| `client-02` | 2 | 2167 | 1 (199), 2 (199), 200000 (199), 200001 (199), 200002 (199), 200003 (199), 200004 (199), 200005 (199), 200006 (199), 200007 (199), 200008 (177) |

The per-actor log is rate-limited to one row per actor per 60 client ticks, so
the row count is not the packet count. Both clients received player (local and
remote) and NPC actor poses.

## What this proves and what remains

Proven at runtime: Luau-owned phase/score/timer/result/respawn commits continue
while the server broadcasts mode-5 six-limb poses; two clients receive them for
players and NPCs.

Not yet proven: human visual observation of limb motion in the rendered game
window (separate human visual claim), map voting UI/tally, Luau team
assignment/capacity ownership, Luau map rotation actually applying while the
Luau lifecycle early-returns (the pending manual map handling still runs after
that early return), full NPC combat decisions, and Luau-authored revolver,
shotgun and rocket launcher definitions and gameplay.
