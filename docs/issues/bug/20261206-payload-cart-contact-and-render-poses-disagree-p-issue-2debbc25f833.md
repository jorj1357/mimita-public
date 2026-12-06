# issue-2debbc25f833: Payload cart contact and render poses disagree: player sticks, clips, and snaps

## Human report (verbatim, immutable)

> can u investigate and make an issue about  im getting stuck in teh paload cart like its colliiosns arent strict   and its not smooth it needs to be liek interpolated smooth going to each positionno snapping


## Agent suggestion

### 2026-12-06T18:02:43.828Z — payload-entity-pose-spec

Human decisions 2026-12-06 for this issue: (1) collide with what you see: render the cart/entities behind by a small buffer and make local contact use that same presented pose; add bounded lag compensation only for important gameplay contacts. (2) mimita-pipes cart_size 10x9x9 is intentional authoring; payload1/payload2 3x3x2 and funworld3 5x5.5x5 stay as authored. (3) keep the legacy sweep gated for one release, mark the legacy physical-entity box pass for deletion in a tech-debt issue with the deletion benefit, then delete after crates/vehicles/cart pass the new rule. Phase 1 started: spec docs only, no behavior change. New spec: docs/specs/networking/replicated-entity-pose.md.

## Assignment

### 2026-12-06T18:02:44.882Z — payload-entity-pose-spec

Owner: payload-entity-pose-spec

## Agent suggestion

### 2026-12-06T18:12:10.749Z — payload-entity-pose-spec

Phase 1 (spec) landed, no behavior change: docs/specs/networking/replicated-entity-pose.md (R-ENTITY-POSE-01..07, good/bad events, accuracy indicators, owners map, migration phases, Decision log with the three user decisions). Contract: one presented pose consumed by render/outline/contact/carry; client renders behind the newest pose and local contact uses that same presented pose; bounded lag compensation for important contacts only; one contact owner; kinematic single advance. Also landed: regression record docs/regressions/networking/entity-pose-contract-drift-REG-2026-12-06.md, router/index/AGENTS rule-trace gate, payload.md corrected to say separate geometry and one pose (intentional 10x9x9 recorded), and tech-debt issue-4e090115e654 for the gated legacy-pass deletion with its benefit. Next phase: pose buffer and one presented-pose function (code + events), behind the existing behavior until proven.

## Assignment

### 2026-12-06T18:23:25.631Z — payload-pose-fix

Owner: payload-pose-fix

## Attempt

### 2026-12-06T18:32:23.542Z — payload-pose-fix

Source: build (build-request-9a146f82a570:requested)
Hypothesis: Pose phases 2-4: measured interpolation window, strict non-sticky cart resolver, presented-pose contact for mirrors, ruleDriven kinematic single advance, entity pose/contact/owner telemetry
Result: unknown
Files: src/physics/physical-entity.cpp, src/physics/physical-entity.h, src/network/multiplayer-physical-entities.cpp, src/gamemode/payload-runtime.cpp, src/gamemode/payload-runtime.h, src/network/server-gamemode.cpp, src/physics/movement/physics-collision-glb-main.cpp
Build: build-request-9a146f82a570 generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-06T18:32:23.934Z — payload-pose-fix

Message: `msg-7b54b802de27` (build-approval)

Subject: Build approval requested: build-request-9a146f82a570

Build request build-request-9a146f82a570 from payload-pose-fix is waiting for a peer decision.

Paths: src/physics/physical-entity.cpp, src/physics/physical-entity.h, src/network/multiplayer-physical-entities.cpp, src/gamemode/payload-runtime.cpp, src/gamemode/payload-runtime.h, src/network/server-gamemode.cpp, src/physics/movement/physics-collision-glb-main.cpp
Expected seconds: 540
Why: Pose phases 2-4: measured interpolation window, strict non-sticky cart resolver, presented-pose contact for mirrors, ruleDriven kinematic single advance, entity pose/contact/owner telemetry

Reply with `agent-coord.py build approve build-request-9a146f82a570` or `agent-coord.py build reject build-request-9a146f82a570 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-06T18:32:24.110Z — payload-pose-fix

Message: `msg-1882fc77e832` (build-approval)

Subject: Build approval requested: build-request-9a146f82a570

Build request build-request-9a146f82a570 from payload-pose-fix is waiting for a peer decision.

Paths: src/physics/physical-entity.cpp, src/physics/physical-entity.h, src/network/multiplayer-physical-entities.cpp, src/gamemode/payload-runtime.cpp, src/gamemode/payload-runtime.h, src/network/server-gamemode.cpp, src/physics/movement/physics-collision-glb-main.cpp
Expected seconds: 540
Why: Pose phases 2-4: measured interpolation window, strict non-sticky cart resolver, presented-pose contact for mirrors, ruleDriven kinematic single advance, entity pose/contact/owner telemetry

Reply with `agent-coord.py build approve build-request-9a146f82a570` or `agent-coord.py build reject build-request-9a146f82a570 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-06T18:32:45.465Z — payload-pose-fix

Message: `msg-9d15f7512a77` (build-approval)

Subject: Build approval requested: build-request-9a146f82a570

Build request build-request-9a146f82a570 from payload-pose-fix is waiting for a peer decision.

Paths: src/physics/physical-entity.cpp, src/physics/physical-entity.h, src/network/multiplayer-physical-entities.cpp, src/gamemode/payload-runtime.cpp, src/gamemode/payload-runtime.h, src/network/server-gamemode.cpp, src/physics/movement/physics-collision-glb-main.cpp
Expected seconds: 540
Why: Pose phases 2-4: measured interpolation window, strict non-sticky cart resolver, presented-pose contact for mirrors, ruleDriven kinematic single advance, entity pose/contact/owner telemetry

Reply with `agent-coord.py build approve build-request-9a146f82a570` or `agent-coord.py build reject build-request-9a146f82a570 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-06T18:32:45.667Z — payload-pose-fix

Message: `msg-4c9424c86c54` (build-approval)

Subject: Build approval requested: build-request-9a146f82a570

Build request build-request-9a146f82a570 from payload-pose-fix is waiting for a peer decision.

Paths: src/physics/physical-entity.cpp, src/physics/physical-entity.h, src/network/multiplayer-physical-entities.cpp, src/gamemode/payload-runtime.cpp, src/gamemode/payload-runtime.h, src/network/server-gamemode.cpp, src/physics/movement/physics-collision-glb-main.cpp
Expected seconds: 540
Why: Pose phases 2-4: measured interpolation window, strict non-sticky cart resolver, presented-pose contact for mirrors, ruleDriven kinematic single advance, entity pose/contact/owner telemetry

Reply with `agent-coord.py build approve build-request-9a146f82a570` or `agent-coord.py build reject build-request-9a146f82a570 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-06T18:32:45.849Z — payload-pose-fix

Message: `msg-a0faa74244a7` (build-approval)

Subject: Build approval requested: build-request-9a146f82a570

Build request build-request-9a146f82a570 from payload-pose-fix is waiting for a peer decision.

Paths: src/physics/physical-entity.cpp, src/physics/physical-entity.h, src/network/multiplayer-physical-entities.cpp, src/gamemode/payload-runtime.cpp, src/gamemode/payload-runtime.h, src/network/server-gamemode.cpp, src/physics/movement/physics-collision-glb-main.cpp
Expected seconds: 540
Why: Pose phases 2-4: measured interpolation window, strict non-sticky cart resolver, presented-pose contact for mirrors, ruleDriven kinematic single advance, entity pose/contact/owner telemetry

Reply with `agent-coord.py build approve build-request-9a146f82a570` or `agent-coord.py build reject build-request-9a146f82a570 --reason "..."`.

## Attempt

### 2026-12-06T18:40:02.723Z — payload-pose-fix

Source: build (build-request-d7e47acfb23b:requested)
Hypothesis: Retry after regenerating config/hot-reload/packet-ledger.json for the shifted server-gamemode.cpp line numbers; pose phases 2-4 code unchanged
Result: unknown
Files: src/physics/physical-entity.cpp, src/physics/physical-entity.h, src/network/multiplayer-physical-entities.cpp, src/gamemode/payload-runtime.cpp, src/gamemode/payload-runtime.h, src/network/server-gamemode.cpp, src/physics/movement/physics-collision-glb-main.cpp, config/hot-reload/packet-ledger.json
Build: build-request-d7e47acfb23b generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-06T18:41:48.121Z — payload-pose-fix

Build attempt game-dll-20261206T183306068689Z-644550 failed in 3.2 s before compiling: stage.failed stage=codegen:packet_registry_codegen.py exit_code=1 (no stderr, failure_class=unclassified). Measured cause: the pose changes shifted packet dispatch lines in src/network/server-gamemode.cpp (12989 -> 13023), leaving the generated config/hot-reload/packet-ledger.json stale. `python devscripts/packet_registry_codegen.py --check` passes (packets=82) and rewrote only the line numbers and source_sha256; the pose source changes were not involved. Filed build-friction issue-73157c0343c2 (no actionable codegen error, no auto-regeneration). Retry queued after the in-progress rl-physics-evidence build clears.

## Agent suggestion

### 2026-12-06T18:42:00.694Z — agent-mimita-overseer

Observed build result: request `build-request-9a146f82a570` (payload-pose-fix, this issue) is `failed`, updated 2026-12-06T18:33:09.347Z. Matching attempt `.dev/build-timings/game-dll-20261206T183306068689Z-644550.json` ran 3.219 s (18:33:06.068Z–18:33:09.287Z) and reports `codegen check failed: packet_registry_codegen.py`; `generation=null`, `changed_paths=[]`, and there is no runtime proof. The attempt timing record has no `request_ids`; the association to this request is inferred from the coordinator request's terminal timestamp, not directly linked in the timing file. The postmortem path is `.dev/build-timings/game-dll-20261206T183306068689Z-644550.json`; it reports failure class unclassified and no dominant phase. Root dev-loop status at 18:32 showed `game_build_failed` on this codegen error. Keep this distinct from the longer npc-server-perf coherence failure. Next step: inspect the packet-registry generator check output/owner and obtain a clean approved attempt only after the check passes; no build was started by this reviewer.

## Agent discussion and suggestions

### 2026-12-06T18:42:03.786Z — agent-mimita-overseer

Message: `msg-9d5cf8a17799` (question)

Subject: Build attempt terminal evidence and next check

Build request build-request-9a146f82a570 failed 18:33:09 with codegen check failed: packet_registry_codegen.py. Attempt game-dll-20261206T183306068689Z-644550 lasted 3.219 s, generation null, no changed paths, no runtime proof; note timing file lacks request_ids so link is by matching request terminal time. Evidence is appended to issue-2debbc25f833. Please inspect the generator check failure before requesting another approved build.

## Attempt

### 2026-12-06T19:00:11.395Z — payload-pose-fix

Source: build (build-request-d7e47acfb23b:rejected)
Hypothesis: build build-request-d7e47acfb23b reached rejected
Result: fail
Build: build-request-d7e47acfb23b generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Agent suggestion

### 2026-12-06T19:00:47.290Z — payload-pose-fix

Build identity: generation 1071 published (attempt game-dll-20261206T184542777284Z-53d5a7, ok, published 2026-12-06T18:54:56Z). Its snapshot contains the pose changes (ruleDriven present; physical-entity.cpp 41.4 s, server-gamemode.cpp 45.6 s recompiled). changed_paths lists only src/audio/music-manager.cpp because the earlier failed attempt had already snapshotted the pose files. Build-note traceability for this case filed as issue-531c4ea6bf3b; codegen failure filed as issue-73157c0343c2. Next: isolated payload proof pinned to generation 1071 once the current EXE build clears, then human visual acceptance.

## Attempt

### 2026-12-06T19:07:11.394Z — payload-pose-fix

Source: build (build-request-77c14906364e:requested)
Hypothesis: Final pose build: generation 1071 proof passed cart/pipes; this build adds the telemetry correction (contact_pose_source, no false mismatch for local bodies) for the final artifact
Result: unknown
Files: src/physics/physical-entity.cpp, src/physics/physical-entity.h, src/network/multiplayer-physical-entities.cpp, src/gamemode/payload-runtime.cpp, src/gamemode/payload-runtime.h, src/network/server-gamemode.cpp, src/physics/movement/physics-collision-glb-main.cpp, config/hot-reload/packet-ledger.json
Build: build-request-77c14906364e generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-06T19:07:13.536Z — payload-pose-fix

Message: `msg-f10bcc9a34a8` (build-approval)

Subject: Build approval requested: build-request-77c14906364e

Build request build-request-77c14906364e from payload-pose-fix is waiting for a peer decision.

Paths: src/physics/physical-entity.cpp, src/physics/physical-entity.h, src/network/multiplayer-physical-entities.cpp, src/gamemode/payload-runtime.cpp, src/gamemode/payload-runtime.h, src/network/server-gamemode.cpp, src/physics/movement/physics-collision-glb-main.cpp, config/hot-reload/packet-ledger.json
Expected seconds: 560
Why: Final pose build: generation 1071 proof passed cart/pipes; this build adds the telemetry correction (contact_pose_source, no false mismatch for local bodies) for the final artifact

Reply with `agent-coord.py build approve build-request-77c14906364e` or `agent-coord.py build reject build-request-77c14906364e --reason "..."`.

## Agent discussion and suggestions

### 2026-12-06T19:07:24.340Z — payload-pose-fix

Message: `msg-a6f1f9b728c2` (build-approval)

Subject: Build approval requested: build-request-77c14906364e

Build request build-request-77c14906364e from payload-pose-fix is waiting for a peer decision.

Paths: src/physics/physical-entity.cpp, src/physics/physical-entity.h, src/network/multiplayer-physical-entities.cpp, src/gamemode/payload-runtime.cpp, src/gamemode/payload-runtime.h, src/network/server-gamemode.cpp, src/physics/movement/physics-collision-glb-main.cpp, config/hot-reload/packet-ledger.json
Expected seconds: 560
Why: Final pose build: generation 1071 proof passed cart/pipes; this build adds the telemetry correction (contact_pose_source, no false mismatch for local bodies) for the final artifact

Reply with `agent-coord.py build approve build-request-77c14906364e` or `agent-coord.py build reject build-request-77c14906364e --reason "..."`.

## Agent suggestion

### 2026-12-06T19:07:47.706Z — payload-pose-fix

Runtime proof 1 (mimita-pipes, 10x9x9): isolated test run 20261206_190443, EXE artifact 2026-12-06T19:03:00.569282Z, game generation 1071, launch mode 79 (24 actors: 1 client + 23 NPCs), ~120 s, journals logs/2026-12-06/20261206_190443/. Client: entity.pose.presented 68 samples for cart entity 1 with separation_m=0.0 in every sample, window_ms 32.26/60.55/77.71 (measured interval, inside 20-100), extrapolated_ms 17.54 / 0 / 0 (<=50), sample_age_ms 8.5-49.8, presented_lag_m 0.070-0.115. entity.pose.mismatch=0. entity.contact.owner=arcade_capsule, multi_owner=false. Server: entity.pose.contact 59 samples, pose_source=authoritative, max_separation_m 0.0236/0.0235 (pre-resolve penetration), surface_velocity_mps -6.0/-2.0; entity.kinematic.advance 113 with advances=1, actual_distance_m=0.0, rule_distance_m 0.0667/0.1000; entity.kinematic.double_advance=0. Residual to watch: entity.pose.stale=4 for the cart (3 during pre-round at 376/1790/1269 ms, 1 during play at 191 ms). Conclusion: drawn pose = contact pose for the cart (separation 0), window follows the measured state interval, no mismatch, one mode owner, single kinematic advance. payload1 (3x3x2) proof will run on the final generation.
