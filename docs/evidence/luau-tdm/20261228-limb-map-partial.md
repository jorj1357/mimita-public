# Luau-authored TDM — limb/replication and map-phase evidence

Issue: `issue-734b62c71cd1`
Spec: `docs/specs/gamemodes/luau-authored-teamdeathmatch.md`
Date: 2026-12-28

## Published builds

- Virtual-rig + client replication fix: `build-request-828f4a0601f3`,
  attempt `game-dll-20261228T171557421732Z-a8807a`, generation 1696,
  DLL SHA-256 `fd99dbcfbeaccfca817836b408248a71d036d4654d69362d415d8fe7740e43e2`.
- Phase notification + `game.request_map`: `build-request-8c13294baedc`,
  attempt `game-dll-20261228T172935663479Z-b77806`, generation 1699,
  DLL SHA-256 `c4e7ad7e7ca0b544715ff3c5cc079469d057d9f9f87416838732d00e7a3bd050`.
- Bundled TDM script hash for generation 1699 runs:
  `1559cdbec0b42df3981612b98b47be0408d45d3561639f67c4ccaec971c7c388`.

## Limb claims and network replication

Isolated run `20261228_172558` (generation 1696, `atdm`/`tdm`):

- Server: 6 `anim.script.activated` rows using
  `rig_hash=virtual-canonical-6`, including player and NPC actors, with
  563 `anim.script.evaluated` rows.
- Server did not crash on player join after the stale-pointer and
  invalid-`playerPtr` fixes.
- Client: 64 `luau.pose.received` rows, all `mode=5`, `limb_count=6`.
  Received actor IDs included player `1`, NPC `1004`, and TDM NPCs
  `200000`, `200001`, `200005`, `200006`, `200007`, `200008`.
- The isolated launcher still marked the run failed because its startup
  health gate counted host-contended boot time against the 15 tick/s
  startup-rate threshold. The server world-phase steady-state samples were
  about 1 ms/tick and the process did not crash.

Runs `20261228_181403` and `20261228_181557` (generation 1699):

- Server phase notifications observed: `luau.round.phase` intermission,
  countdown dispatch, and `round=2`.
- Client received 32 and 26 `luau.pose.received` rows respectively, including
  local player actor `1`, `mode=5`, `limb_count=6`.
- Server emitted 546 and 443 `anim.script.evaluated` rows and 8 and 5
  `anim.script.activated` rows; no crash.
- Initial intermission phase was emitted at tick 0 before the project script
  loaded (`scripts=0`), so the first intermission did not dispatch a script
  callback. Added an on-tick `game.round()` catch so the map picker can request
  a map immediately on script load; that new script path is not yet observed
  in a runtime journal.

## Still open

- A clean isolated run that completes the launcher startup health gate and
  reaches multiple round transitions with two clients.
- Lifecycle, teams, scoring, results, timeout/respawn ownership in Luau.
- Map voting UI/contract; only scripted map request and phase notifications
  exist.
- Luau-authored revolver, shotgun and rocket launcher models/effects/gameplay.
- Visual/human acceptance of limb motion and replicated poses.
