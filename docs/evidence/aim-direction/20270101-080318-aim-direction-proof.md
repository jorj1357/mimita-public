# R-AIM-DIRECTION-01 aim direction proof — run 20270101_080318 (generation 1793)

## Result

PASS. On generation **1793** (`game-dll-20270101T074413958939Z-06e50e`,
`build/game/generation-1793/game-g1793.dll`, sha256
`f476efdf0e4220384057d23e6e8b42af1e5bc5b6c26e82d7a8e02f3fdde147c7`) the
autonomous operator completed all stages for the isolated `rpg-grasslands`
test run `20270101_080318` (launch mode 82, map `grasslands`, isolated
client-01 + server-01 pair). `agent.aim` requested direction matched:

- `agent.aim.applied.camera_front` (dot `>= 0.99999998`),
- `weapon.attack.command.fired_direction` (dot `>= 0.99999994`),
- `weapon.attack.command.camera_forward` (dot `>= 0.99999998`),
- `weapon.attack.local_request.aim_dir` (dot `>= 0.99999998`),
- server-01 `weapon.attack.received.aim_dir` and
  `weapon.attack.result.aim_dir` (dot `>= 0.99999994`),

and `weapon.attack.command.fired_camera_forward_dot` was `1.0` (baseline
emitted `1.00000012` from float rounding). All five shots were accepted by
server-01 (`reason=accepted`, `hit_verdict=3` miss) matching the client's
requested work (`claimed_target_id=0`, `claimed_hit_count=0`, no
`weapon.shot.hit`/damage). Aim origins matched across client command,
local request, server received and server result.

The analyzer emitted `all_checks_ok: true` in
`docs/evidence/aim-direction/20270101_080318-aim-direction-proof.json`.

## Build provenance

- Generation **1791** (`game-dll-20270101T064429900417Z-2c6589`) compiled the
  initial owner fixes:
  `src/combat/weapon-fire-raycast.cpp` (`computeAim` initialized finite
  normalized direction and CamForward camera-forward direction),
  `src/main-systems.cpp` (`agent.aim` diagnostics/rejections and
  `requested_direction`, `camera_position`, `aim_mode`), and
  `src/network/server-attack.cpp` (`aim_origin`, `aim_dir`, `muzzle_pos` on
  `weapon.attack.received`/`weapon.attack.result`).
- Proof run `20270101_073606` on generation 1791 exposed the second cause:
  repeated match-state packets called `GamemodeRuntimeResolver::applyClient`
  several times per second, and `applyAimPolicy` cleared the `agent.aim`
  CamForward override before `agent.shoot`, leaving crosshair parallax
  (`fired_camera_forward_dot = 0.999566`). Fixed in
  `src/gamemode/gamemode-runtime-resolver.cpp` by reapplying the
  GameplayConfig aim override only when the mode id/aim mode/origin policy
  changes or after `clearClient` (`applyGameplayAimPolicy`, reset by
  `clearClient`). Build note `978d5589f1fe`; approved request
  `build-request-06051b536f14`.
- Generation **1793** (`game-dll-20270101T074413958939Z-06e50e`,
  `src/gamemode/gamemode-runtime-resolver.cpp` incremental compile) published
  the resolver fix. Postmortem
  `.dev/build-timings/game-dll-20270101T074413958939Z-06e50e.json`:
  total 200.603 s, queue wait 42.361 s, compile 44.511 s (resolver TU
  42.35 s), link 15.676 s, peak host CPU 100%, minimum available memory
  650.8 MB; budget overrun 80.6 s over the 120 s note budget was caused by
  shared-host CPU contention/queue wait plus the single resolver TU compile.

## Setup and cases

Setup through the autonomous operator on client-01: `equipweapon revolver`,
then `npc_delete_all` (server command) to remove RPG goblins so they could
not knock the player around during the camera/invalid checks. Aim target was
the fixed world point `[38.6811, -58.4986, 9.1154]` derived from the initial
camera sample.

| Case | Commands | Analyzer result |
|---|---|---|
| Baseline | `agent.aim`, `agent.shoot` | requested/camera/client/server dots `>= 0.99999996`; shot request 1 accepted/miss claim match |
| Rotated camera 1 | `agent.input look 450 -60`, `agent.aim`, `agent.shoot` | requested direction changed `13.19°`, yaw delta `-2.45°`, pitch delta `-12.98°`, camera position moved `19.18 m`; dots `>= 0.99999998`; request 2 accepted/miss |
| Rotated camera 2 | `agent.input look -900 180`, `agent.aim`, `agent.shoot` | requested direction changed `17.01°`, yaw delta `+7.50°`, pitch delta `-15.44°`, camera position moved `13.29 m`; dots `>= 0.99999998`; request 3 accepted/miss |
| Moving shooter | `agent.aim`, `agent.input key w down`, `agent.shoot`, `agent.input key w up` | `local.reconcile` moved horizontally `69.807 m` across the W hold (4 `input.state` samples with `w=true`); dots `>= 0.99999999`; request 5 accepted/miss |
| Valid aim before invalid input | `agent.aim` | dots `>= 0.99999997`; request 4 after invalid steps reuses this state |
| Invalid syntax | `agent.aim 1 2`, `agent.aim nan 0 0`, `agent.aim x y z`, `agent.aim 1 2 3 4` | all rejected with `avatar.command.rejected` reason `invalid_arguments`; zero matching `agent.aim.applied` |
| Invalid at camera | `agent.aim <camera pos>` (6-decimal rounded target distance `4.77e-7 m`) | rejected reason `target_at_camera_position`; zero matching `agent.aim.applied` |
| Post-invalid shot | `agent.shoot` | request 4 accepted/miss; zero `agent.aim.applied` events between `aim_before_invalid` and `shoot_after_invalid`; dots `>= 0.99999994` |

## Evidence artifacts

- Proof summary JSON:
  `docs/evidence/aim-direction/20270101_080318-aim-direction-proof.json`
- Run manifest metadata:
  `docs/evidence/aim-direction/20270101_080318-run.json`
- Operator stage reports:
  `20270101_080318-operator-a_equip.json`, `-a_clear_npcs.json`,
  `-c1_baseline.json`, `-c1_rot1.json`, `-c1_rot2.json`,
  `-c1_moving.json`, `-c2a_valid_aim.json`, `-c2b_invalid_syntax.json`,
  `-c2c_invalid_camera.json` (all under `docs/evidence/aim-direction/`).
- 19 MP4 clips (one per recorded operator step with frames) and copied
  PNG/sidecar screenshots in `docs/evidence/aim-direction/20270101_080318-*`.
- Raw journals:
  `logs/2027-01-01/20270101_080318/client-01/events.jsonl` and
  `logs/2027-01-01/20270101_080318/server-01/events.jsonl`.

## Limits / scope

- The final proof used an isolated single-client `rpg-grasslands` run with
  RPG goblins deleted; hit verdicts are accepted misses at a fixed sky point
  (`claimed_target_id=0`, no hit/damage), while entity-hit raycast behavior
  is separately proven by run `20270101_053933` (`docs/evidence/playable-character/20270101_053933-client-raycast-proof.md`).
- Human visual acceptance remains unclaimed.
- Intermittent host crash `issue-55883d1dde58` remains separate and is not
  claimed fixed; the final proof run did not use the map-editor Play Test
  host or a second client.
