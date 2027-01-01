# issue-eb474eb43715: agent.aim CamForward fires uninitialized AimSolution.direction instead of camera forward

## Human report (verbatim, immutable)

> Observed 2027-01-01 during client raycast probe run 20270101_052613: after agent.aim set camera_forward [-0.9405,0.3382,0.0333], agent.shoot emitted weapon.attack.command fired_direction [~0,~0,-1.0] with fired_camera_forward_dot -0.0333 / 0.0037 and no weapon_blocked event, so both shots fired vertically downward instead of along the aimed camera line.


## User context

### 2027-01-01T06:31:11.244Z — opencode

<!-- user-context:ctx-ce23b4975590 -->
Context: `ctx-ce23b4975590`
Source reference: `ses_d31435fe1ffekYQZNVxXZhlqUs:msg_2cff1f7150010g5oc02nYuCw7i`

```text
Fix issue-eb474eb43715 by tracing the existing aim owner. Prove that the AI's requested direction matches the actual client trace and server-authoritative result. Include rotated cameras, movement and invalid inputs. Use the autonomous operator and capture events and clips. Keep the host crash tracked separately.
```

## Attempt

### 2027-01-01T06:38:32.721Z — mimita-continuation

Source: build (build-request-32ad60e39d37:requested)
Hypothesis: Fix R-AIM-DIRECTION-01 / issue-eb474eb43715: initialize computeAim direction and use normalized camera forward for CamForward; add agent.aim requested-direction/rejection diagnostics and server attack aim_origin/aim_dir fields for requested/client/server parity proof
Result: unknown
Files: src/combat/weapon-fire-raycast.cpp, src/main-systems.cpp, src/network/server-attack.cpp
Build: build-request-32ad60e39d37 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2027-01-01T06:38:52.575Z — opencode

<!-- user-context:ctx-d9d2bff216a1 -->
Context: `ctx-d9d2bff216a1`
Source reference: `ses_d3007021cffeAlnKJCMOPfngz9:msg_2cff8fe21001xtHFeAcyyAvSQT`

```text
You are a subagent spawned by another session.
Observation-only task. In C:\mimita-v9, watch root dev-loop build request `build-request-32ad60e39d37` (issue-eb474eb43715, build note 833c0b4952d2) until it reaches a terminal state (published, failed, cancelled, or rejected). Do not edit any repository files, do not run builds or compilers, do not start/stop runs or processes. You may run read-only commands such as `python devscripts/dev-loop.py --status`, `python devscripts/agent-coord.py build list`, and read `.dev/build-timings/` / `.dev/build-events/` JSON/JSONL. Wait using bounded sleep/checks between polls. When terminal, return: request id, build attempt id, published generation, status, first compile/link error if any, postmortem/attempt summary path, and whether `build/game/current.json` now has the new generation. Keep the report concise and factual.
```

## Agent suggestion

### 2027-01-01T06:46:38.836Z — mimita-continuation

Build/postmortem note for issue-eb474eb43715: my build request build-request-32ad60e39d37 attempt game-dll-20270101T063845486041Z-75dd25 failed pre-compile at codegen:packet_registry_codegen.py (6.767 s total, no compile/link); postmortem shows changed_sources=0 because codegen failed during shared-tree packet-ledger check. Live packet_registry_codegen.py --check passes now (packets=92), and generation 1791 attempt game-dll-20270101T064429900417Z-2c6589 (creator-authoring build-request-3710527ee571) published the same source snapshot including my src/combat/weapon-fire-raycast.cpp, src/main-systems.cpp and src/network/server-attack.cpp changes; changed_sources lists all three. Next proof runs on generation 1791.

## Attempt

### 2027-01-01T07:42:53.249Z — mimita-continuation

Source: build (build-request-06051b536f14:requested)
Hypothesis: R-AIM-DIRECTION-01 fix: preserve agent.aim CamForward override across repeated GamemodeRuntimeResolver applyClient state packets (proof run 20270101_073606 showed fired direction dot 0.999566)
Result: unknown
Files: src/gamemode/gamemode-runtime-resolver.cpp
Build: build-request-06051b536f14 generation=0
Run: 
Next: wait for build approval and publish

## User context

### 2027-01-01T07:43:28.144Z — opencode

<!-- user-context:ctx-d9cd5de30ca5 -->
Context: `ctx-d9cd5de30ca5`
Source reference: `ses_d2fcbded8ffeCDj6jKRo5ImZCw:msg_2d03422d5001W2Qi6cwjaHhvhU`

```text
You are a subagent spawned by another session.
Observation-only task in C:\mimita-v9. Watch the root dev-loop build request `build-request-06051b536f14` (issue issue-eb474eb43715, build note 978d5589f1fe, changed path src/gamemode/gamemode-runtime-resolver.cpp) until it reaches a terminal state (published, failed, cancelled, or rejected). Do not edit any repository files, do not run compilers/builds, do not start/stop runs or processes. You may run read-only commands such as `python devscripts/dev-loop.py --status`, `python devscripts/agent-coord.py --agent mimita-continuation build list`, and read `.dev/build-timings/` / `.dev/build-events/` / `build/game/current.json`. Wait with bounded sleeps between checks (e.g. 10-15 seconds). When terminal, return concisely: request id, build attempt id, generation, status, first compile/link error if any (or none), postmortem/attempt summary path, and whether `build/game/current.json` has the new generation. Do not stop until terminal.
```

## Agent suggestion

### 2027-01-01T07:54:23.689Z — plan-parts-live

Final-match note only: in pinned gen 1790 run 20270101_073909 both clients agent.shoot produced server weapon.attack.received slot=1 request_id=1 at 07:44:09.099/132Z, map-editor.actor.primitive.server_boxes accepted and primitive_tool.use wound/heal at 07:44:09.105/136Z; no weapon.attack.rejected observed. This is not a fix or verification of the aim issue itself.

## Attempt

### 2027-01-01T08:07:09.150Z — mimita-continuation

Source: proof (task-proof-4cdb1b2a82a7)
Hypothesis: verify proof task-proof-4cdb1b2a82a7 for aim-direction-parity-v1
Result: pass
Build: game-dll-20270101T074413958939Z-06e50e generation=1793
Run: 20270101_080318
Evidence: logs/2027-01-01/20270101_080318/client-01/events.jsonl
Next: close the task with this proof

## Agent suggestion

### 2027-01-01T08:07:19.662Z — mimita-continuation

R-AIM-DIRECTION-01 proof complete on generation 1793 (attempt game-dll-20270101T074413958939Z-06e50e, DLL sha256 f476efdf0e4220384057d23e6e8b42af1e5bc5b6c26e82d7a8e02f3fdde147c7). Root trace: (1) computeAim now initializes every AimSolution field to a finite normalized direction and CamForward uses normalized camera.front; (2) proof run 20270101_073606 on gen 1791 exposed a second owner defect: repeated DuelStatePacket handling called GamemodeRuntimeResolver::applyClient several times per second and applyAimPolicy cleared the agent.aim CamForward override before agent.shoot, so shots used base crosshair parallax (fired_camera_forward_dot 0.999566); fixed by gating GameplayConfig aim override reapplication by mode id/aim mode/origin key (applyGameplayAimPolicy, reset in clearClient) in src/gamemode/gamemode-runtime-resolver.cpp, build note 978d5589f1fe, approved build-request-06051b536f14, gen 1793 published. Postmortem .dev/build-timings/game-dll-20270101T074413958939Z-06e50e.json: total 200.603s vs 120s expected (overrun 80.6s), queue wait 42.361s, compile 44.511s (resolver TU 42.35s), link 15.676s, mean CPU 95.05%, min free RAM 650.8MB; measured cause queue delay/shared-host CPU pressure plus one heavy resolver TU; suggestion next build avoid overlapping heavy agent runs and use a realistic expected budget. Runtime proof run 20270101_080318 on gen 1793 (isolated rpg-grasslands client-01/server-01, operator equip revolver + npc_delete_all, baseline, two rotated-camera looks 450/-60 and -900/180, moving W case 69.807m horizontal displacement, four syntax-invalid aims, settled-camera at-camera target distance 4.77e-7m, post-invalid shot): all 5 aims requested/camera_front dots >=0.99999998; all 5 shots accepted reason accepted hit_verdict 3 miss matching client claim 0/no hits; requested vs client fired_direction/camera_forward/local_request and server received/result aim_dir dots all >=0.99999994, fired_camera_forward_dot 1.0; all 5 invalid inputs rejected expected reasons with zero applied events; zero applied between valid aim and post-invalid shot. Analyzer all_checks_ok true: docs/evidence/aim-direction/20270101_080318-aim-direction-proof.json; evidence doc 20270101-080318-aim-direction-proof.md; 19 MP4 clips + PNG sidecars in docs/evidence/aim-direction/20270101_080318-*; proof task task-proof-4cdb1b2a82a7 proven; issue evidence evidence-895847c2fa0c proven. Human visual acceptance unclaimed; host crash issue-55883d1dde58 remains separate/unfixed and the final proof run did not use map-editor Play Test host or a second client.

## Resolution

### 2027-01-01T08:09:20.130Z — mimita-continuation

Fixed R-AIM-DIRECTION-01 in existing aim owner: computeAim initializes finite normalized CamForward direction; GamemodeRuntimeResolver applyGameplayAimPolicy no longer clears agent.aim override on unchanged match-state packets; agent.aim/agent.shoot reject invalid input without mutating state; server attack events publish aim origin/dir/muzzle. Generation 1793 run 20270101_080318 operator proof all_checks_ok=true (requested/client/server aim_dir dot >=0.99999994, rotated cameras, movement, invalid inputs accepted/rejected as specified). Host crash issue-55883d1dde58 remains separate and open; human visual acceptance unclaimed.

Evidence: docs/evidence/aim-direction/20270101_080318-aim-direction-proof.json; docs/evidence/aim-direction/20270101-080318-aim-direction-proof.md; task-proof-4cdb1b2a82a7; evidence-895847c2fa0c (integration, proven)
