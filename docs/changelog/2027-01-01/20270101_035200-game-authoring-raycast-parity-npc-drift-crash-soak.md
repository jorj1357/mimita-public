# Game authoring — server raycast parity for primitive players, locked primitive-NPC drift proof, and host stale-peer soak

## Task

Close the remaining primitive-actor verification gaps on
`issue-e449b56a4e8b`: make server `combat.raycast`/tool actor boxes consume
the shared authored primitive player pose boxes with the correct degree yaw,
prove `collision=false` parts are excluded while `collision=true` parts are
hit, run a locked primitive-NPC limb-animation drift probe, and perform a
current-generation stale-peer host survival soak for `issue-55883d1dde58`.

## Changes

- `src/tools/aim-tool-runtime.cpp`
  - `actorBodyBoxes` now calls
    `ActorParts::buildPlayerCharacterPoseBoxes(actorId, pos, yaw, tick, ...)`
    for players when the map has the authored playable primitive character;
    `collision=false` parts are absent and the box names map to
    `ActorBodyPart` ids for hit reporting.
  - Player fallback body boxes convert `ServerPlayer.yaw` from degrees to
    radians; `actorForward` player fallback does the same. `ServerNpc.yaw`
    remains radians as before.
  - Includes `entities/actor-part-transforms.h`; header fanout measured for
    the shared header was 83 sources in the build postmortem.
- `docs/specs/entity-editor/entity-editor.md`
  - Updated primitive playable actor proof state with generation 1788 server
    raycast parity results, the locked primitive-NPC drift probe, and the
    remaining boundary that client weapon raycasts use the triangle-empty
    guard path and were not separately driven as a client-aim UI event.
- Evidence records added:
  - `docs/evidence/playable-character/20270101_033637-raycast-probe.json`
    (+ operator JSON and two screenshots);
  - `docs/evidence/playable-character/20270101_034326-npc-drift-probe.json`
    (+ operator JSON and screenshot);
  - `docs/evidence/crashes/20270101_034542-host-stale-soak-gen1789.json`.

## Evidence

- Build: generation 1788, DLL
  `3f3101cfb71a6547cf7ff75f0e08d6120ae5baf9770798e526895142588aa68a`,
  attempt `game-dll-20270101T025726724659Z-cdd22b`, request
  `build-request-5e7646a649b1`, note `650fdf1969c2`; no compile error. Note
  gen 1789 (`game-dll-20270101T034115947790Z-12e5bc`) subsequently published
  a whole-tree build including this change.
- Server raycast proof run `20270101_033637` on gen 1788, project
  `actor_raycast_probe_v1` (copy of `game_authoring_actor_correctness_v1`
  with a server probe script replacing the animation script; fixture changes
  reported, real Play Test button click used). Host Play Test port 24567;
  client-02 joined 127.0.0.1:24567. Target root
  `(12.1608, -12, 2.31)`, yaw -90°, probe rays from
  `root + (5,0,z)` toward -x:
  - `z=root+2.10` through `ghost_hat` (`collision=false`): **0 actor hits**,
    `world_hit=false`.
  - `z=root+1.75` through `antenna` (`collision=true`): **1 actor hit** at
    distance **4.875 m**, exactly the antenna entry box
    (`x=12.2858 = root.x+0.125`); reported `body_part=torso` because
    `ActorBodyPart` has no antenna enum and maps nonstandard parts to torso.
  - `z=root+0.40` through torso row: 1 actor hit at **4.10 m** `leftArm`,
    the nearest rotated collider on that ray.
  - First attempt `20270101_033208` failed because the fixture script blob
    had CRLF bytes vs LF sha; corrected blob bytes verified, then reran.
- Locked primitive-NPC drift probe run `20270101_034326` on gen 1788,
  project `actor_npc_drift_v4`: primitive NPC at `(6,0,2.13)` created with
  real fixture commands, locked with
  `npc.set_move_input({x=0,y=0,duration_seconds=5})` every 60 ticks while a
  6-part limb swing ran ±1. 53 `npc_drift.probe` samples over **26.106 s**
  (tick 30..1590) all report exactly `(6,0,2.31)` — one distinct position,
  ranges x 6..6, y 0..0, z 2.31..2.31. Claim rig hash
  `0183bd70f8d31821`, nodes
  `head,leftArm,leftLeg,rightArm,rightLeg,torso`. Earlier unlocked run
  `20270101_023424` wandered under AI navigation, not limb drift.
- Host stale-peer soak run `20270101_034542` on latest gen 1789 (project
  `creator_item_beacon_proof_v3`, host client-01 pid 25764, Play Test port
  1357, client-02 pid 17796 joined, then force-stopped): host recorded
  `network.server.timeout.stale` at t=124.765 (03:47:48Z) and hard-timeout
  lost peer health at t=132.261 (03:47:55Z), stayed alive for 15.26 s after
  kill with no `process.crash`; verdict `no_crash_observed`. Previous gen
  1783 soak `20270101_012920` also no crash; original crash remains
  intermittent/open without confirmed root cause.
- Postmortem gen 1788 (`game-dll-20270101T025726724659Z-cdd22b`): total
  1999.4 s; compile 1624.8 s, link 6.3 s, object_scan 95.9 s, max queue wait
  1609.1 s, manifest_snapshot 157.7 s; header fanout 83; slowest TUs
  `src/actor/player-ai.cpp` 85.8 s, `src/mapeditor/map-editor.cpp` 69.1 s,
  `src/network/server-gamemode.cpp` 59.0 s,
  `src/luau/luau-script-host.cpp` 56.5 s,
  `src/engine/engine-tick-ui-game-hud.cpp` 53.7 s. Peak CPU 100%, min free
  RAM 384 MB. Recorded in `issue-e449b56a4e8b`.

# Decision record

- Problem and observed evidence: server `combat.raycast`/AimTools actor body
  boxes still used the static humanoid template with `ServerPlayer.yaw`
  (degrees) passed directly into `cos/sin`, so it could not match the authored
  primitive pose or omit `collision=false` parts; the locked primitive-NPC
  drift probe and host stale-peer soak were required remaining checks.
- Options considered:
  (a) Add a second box builder inside `aim-tool-runtime.cpp` — rejected
  because it would duplicate the authored part/pose/collision logic and drift
  from `server-attack`/`server-contact`; reuse
  `ActorParts::buildPlayerCharacterPoseBoxes` instead.
  (b) Change `ActorBodyPart` enum to add accessory names — rejected because
  it changes shared body-part ABI and all hit consumers; retain enum mapping
  and report exact distances/geometry in evidence while leaving enum mapping
  unchanged.
  (c) Treat unlocked NPC movement as drift — rejected because the first probe
  had no movement lock and pathing/AI moved the NPC; add periodic zero move
  input to isolate limb animation.
  (d) Declare the host crash fixed from a negative soak — rejected because
  the original ACCESS_VIOLATION remains unreproduced and unroot-caused; record
  new negative evidence only.
- Chosen option: reuse shared `buildPlayerCharacterPoseBoxes` in AimTools,
  fix player degree-yaw fallbacks, prove via scripted `combat.raycast` rays
  through `ghost_hat` and `antenna`, run a locked primitive-NPC probe, and
  record a current-gen stale-peer soak without claiming a crash fix.
- Why: keeps one authored-box owner, no packet/schema/fanout change, and
  yields falsifiable geometry/distance and position-invariance measurements.
- Falsifiable check: a ray through `ghost_hat` would hit if the guard
  regressed; a ray through `antenna` would miss if collision boxes were
  dropped; locked NPC probe x/y/z would change if limb animation moved the
  root. Observed: 0 hits for ghost_hat, 1 hit at 4.875 m for antenna, 53/53
  identical NPC root positions.

## Remaining

Human visual acceptance unclaimed; client-side weapon raycast against a
`collision=false` part still rests on triangle-empty guards plus the
server-authoritative box/raycast proof (no separate client-aim UI event);
host crash `issue-55883d1dde58` remains intermittent/open; Luau GUI and
integrated TDM acceptance are handled under `issue-abf78ac324d9` /
`issue-734b62c71cd1` by their owners.
