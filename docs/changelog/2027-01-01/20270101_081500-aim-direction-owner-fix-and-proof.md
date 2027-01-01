# R-AIM-DIRECTION-01 aim owner fix and operator parity proof

## Task

Fix `issue-eb474eb43715`: trace and repair the existing aim owner so the AI
`agent.aim` requested direction matches the actual client trace and
server-authoritative result, then prove baseline, rotated-camera, moving-shooter
and invalid-input behavior with the autonomous operator and persisted events and
clips. Keep host crash `issue-55883d1dde58` separate and unclaimed.

## Changes

- `src/combat/weapon-fire-raycast.cpp`: `computeAim` initializes every
  `AimSolution` field with a finite normalized direction and explicitly uses
  normalized `camera.front` for CamForward (`R-AIM-DIRECTION-01`), removing the
  uninitialized direction path.
- `src/main-systems.cpp`: `agent.aim` validates finite arguments and rejects a
  target at the camera position with `avatar.command.rejected`
  (`invalid_arguments` / `target_at_camera_position`) without mutating state;
  accepted aim emits `requested_direction`, `camera_position` and `aim_mode` on
  `avatar.command.dispatch` and `agent.aim.applied`. `agent.shoot` rejects
  unexpected arguments via `avatar.command.rejected`.
- `src/network/server-attack.cpp`: `weapon.attack.received` and
  `weapon.attack.result` include `aim_origin`, `aim_dir` and `muzzle_pos` so
  requested/client/server directions correlate by request id.
- `src/gamemode/gamemode-runtime-resolver.cpp`: `applyGameplayAimPolicy` gates
  GameplayConfig aim-mode/origin override reapplication by mode id plus
  authored aim mode/origin key, reset in `clearClient`. Repeated
  `DuelStatePacket` calls to `applyClient` no longer clear the active
  `agent.aim` CamForward override before the following `agent.shoot`, while
  real mode/aim policy changes and `clearClient` still apply.
- `docs/specs/weapons/weapons.md`: added/updated `R-AIM-DIRECTION-01`
  (direction-parity contract, good/bad events, falsifier and Decision log) with
  the resolver-clearing cause and fix.
- `docs/specs/dev-loop/dev-loop.md`: documented `agent.aim` operator proof
  events/fields and `avatar.command.rejected` in the command-evidence table.
- Evidence:
  `docs/evidence/aim-direction/20270101_080318-aim-direction-proof.json`,
  `docs/evidence/aim-direction/20270101-080318-aim-direction-proof.md`,
  `docs/evidence/aim-direction/20270101_080318-*.json` operator reports,
  19 MP4 clips and PNG/sidecar screenshots under
  `docs/evidence/aim-direction/`.
- Builds: generation 1791
  (`game-dll-20270101T064429900417Z-2c6589`, note `833c0b4952d2`) compiled the
  first three source fixes; generation 1793
  (`game-dll-20270101T074413958939Z-06e50e`, note `978d5589f1fe`, approved
  request `build-request-06051b536f14`) compiled the resolver fix.
- Proof task `aim-direction-parity-v1` proof `task-proof-4cdb1b2a82a7`
  verified `proven`; issue evidence `evidence-895847c2fa0c` verified `proven`.

## Evidence

- Negative evidence run `20270101_052613` (issue report): `agent.aim` set a
  valid camera forward but `agent.shoot` fired `~[0,0,-1]` with
  `fired_camera_forward_dot ~-0.033`.
- Negative evidence run `20270101_053933` (pre-fix): revolver shots still had
  `fired_camera_forward_dot ~0.9996`, i.e. a small crosshair-parallax mismatch
  from the mode resolver not yet fixed.
- Negative evidence run `20270101_073606` on generation 1791: after
  `computeAim` initialization, `agent.aim` requested direction matched
  `agent.aim.applied.camera_front` at command time, but repeated
  `gamemode.bodycam.cleared` / `applyClient` packets cleared the CamForward
  override before `agent.shoot`; shot request 1 showed
  `fired_camera_forward_dot = 0.9995662` and
  `fired_direction != camera_forward`. This exposed the resolver clearing
  defect fixed in generation 1793.
- Final proof run `20270101_080318` on generation 1793 (DLL sha256
  `f476efdf0e4220384057d23e6e8b42af1e5bc5b6c26e82d7a8e02f3fdde147c7`,
  isolated `rpg-grasslands` client-01/server-01 pair, operator stages
  `a_equip` revolver, `a_clear_npcs`, baseline, two rotated looks, valid aim
  before invalid, syntax invalid aims, settled-camera at-camera rejection,
  post-invalid shot, and final W-moving case):
  - all 5 aims: `requested_vs_camera_front_dot >= 0.99999998` and
    `target_minus_camera_dot >= 0.99999997`;
  - all 5 shots: server accepted (`reason=accepted`, `hit_verdict=3` miss)
    matching client claim `claimed_target_id=0` / no hits; requested vs client
    `fired_direction`/`camera_forward`/`local_request.aim_dir` and server
    `weapon.attack.received`/`weapon.attack.result.aim_dir` dots all
    `>= 0.99999994`; `fired_camera_forward_dot` was `1.0` (float print
    `1.00000012` in one case);
  - rotated-camera cases: look `450 -60` changed requested direction `13.19°`,
    yaw `-2.45°`, pitch `-12.98°`, camera position `19.18 m`; look `-900 180`
    changed requested direction `17.01°`, yaw `+7.50°`, pitch `-15.44°`,
    camera position `13.29 m`; all parity checks still passed;
  - moving case: `local.reconcile` horizontal displacement `69.807 m` during
    W hold with 4 `input.state.w=true` samples; all parity checks passed;
  - invalid inputs: `agent.aim 1 2`, `nan 0 0`, `x y z`, `1 2 3 4` all
    rejected `invalid_arguments`; settled-camera target distance `4.77e-7 m`
    rejected `target_at_camera_position`; zero `agent.aim.applied` for rejected
    correlations and zero applied events between `aim_before_invalid` and
    `shoot_after_invalid`;
  - analyzer `all_checks_ok: true`; evidence document
    `docs/evidence/aim-direction/20270101-080318-aim-direction-proof.md`.
- Build postmortem for generation 1793
  (`.dev/build-timings/game-dll-20270101T074413958939Z-06e50e.json`):
  total `200.603 s` vs `120 s` note budget (overrun `80.6 s`), queue wait
  `42.361 s`, compile `44.511 s` (resolver TU `42.35 s`), link `15.676 s`,
  mean host CPU `95.05%` / peak `100%`, minimum available memory `650.8 MB`.
  Measured cause: queue/shared-host CPU contention plus the single resolver TU
  compile; next build should avoid overlapping heavy agent work and use a
  realistic expected budget.

# Decision record

- Problem and observed evidence: `agent.aim` selected CamForward via
  `GameplayConfig::setAimModeOverride`, but proof run `20270101_073606`
  showed repeated match-state packets calling
  `GamemodeRuntimeResolver::applyClient` several times per second, whose
  `applyAimPolicy` unconditionally cleared the override. The following
  `agent.shoot` therefore used base crosshair mode: requested direction vs
  fired direction dot `0.999566` (`fired_camera_forward_dot 0.999566`). The
  original `AimSolution.direction` uninitialized defect was also fixed in
  `computeAim` on generation 1791.
- Options considered:
  - (a) Add a separate AI aim path or force aim mode at shoot time — rejected
    because it duplicates the single camera/weapon aim owner and would bypass
    the mode resolver contract.
  - (b) Add a new persistent agent override member to `GameplayConfig` —
    rejected because it edits a shared header (fan-out) and adds a second
    priority layer to the config owner when the actual defect is redundant
    reapplication of an unchanged mode policy.
  - (c) Gate `GamemodeRuntimeResolver` GameplayConfig aim policy application
    by a key containing mode id and authored aim mode/origin, reset in
    `clearClient`; retain full reapplication when policy/mode changes —
    chosen. It is a cpp-only change in the existing resolver owner, preserves
    real mode/policy changes, and stops clearing a valid active agent override
    on unchanged match-state packets.
- Chosen option: initialize `computeAim` directions and gate unchanged
  gameplay aim policy reapplication in
  `src/gamemode/gamemode-runtime-resolver.cpp`; validate invalid `agent.aim`
  inputs before mutation and publish requested/server aim fields on existing
  aim/attack events.
- Why chosen: smallest changes to existing owners, no duplicate aim path or
  header fan-out, preserves crosshair/physical modes for normal gameplay while
  allowing `agent.aim` CamForward to remain effective until mode/policy changes
  or reset.
- Falsifiable check: on a run with repeated `rpg` match-state packets after
  `agent.aim` and before `agent.shoot`, `weapon.attack.command.fired_direction`,
  `fired_camera_forward_dot`, client local request `aim_dir` and server
  received/result `aim_dir` must all agree with the recorded requested
  direction within dot `>= 0.999999`; invalid aim inputs must emit only
  `avatar.command.rejected` and leave the prior valid aim state for the next
  shot. Observed in run `20270101_080318`; a future run showing
  `fired_camera_forward_dot < 0.999999` after `agent.aim` or an applied event
  from an invalid input re-opens the defect.

## Remaining / limits

- Human visual acceptance remains unclaimed.
- Final proof is an isolated single-client `rpg-grasslands` run with RPG
  goblins deleted via `npc_delete_all`; shot results are accepted misses at a
  fixed sky point matching claim 0, while entity-hit raycast behavior is
  separately proven by run `20270101_053933`.
- Earlier setup attempts in this task (`20270101_070027`,
  `20270101_071714`, `20270101_072127`, `20270101_072441`, `20270101_074904`,
  `20270101_075036`, `20270101_075346`, `20270101_075731`, `20270101_080015`) include harness/startup failures and
  are not claimed as proof; the retained proof is `20270101_080318`.
- Host crash `issue-55883d1dde58` remains separate, intermittent and
  unclaimed; the final proof run did not use the map-editor Play Test host or a
  second client.
