# External vehicle AI and Lua-owned Vehicle Match

**Status:** ACTIVE — investigation complete; implementation not yet verified.
**Issue:** `issue-e861af9f7a13`.
**Reuses:** `docs/specs/gamemodes/rocket-league-mode.md`, `docs/specs/vehicles/vehicles.md`, `docs/specs/mods/luau-scripting.md`, `docs/specs/networking/networking.md`.

## Decision record

The user requires interchangeable trained policies, arbitrary supported human/bot rosters, a repeating Lua-owned match, and maximum Lua ownership. C++ must not learn individual Rocket League behaviours or own match phases.

Observed repository state (2026-12-15):

- `VehicleInput` (`src/vehicles/vehicle-types.h`) and `VehicleSystem::setInput` are the shared controller path. Reuse them.
- `src/network/vehicle-networking.cpp` owns goal detection (`tickArenaGoals`), timer expiry (`tickArenaTimeLimit`), resets and heuristic arena bots (`driveArenaNpcCar`). These are native match/AI rules to replace behind reusable capabilities, not duplicate.
- The Luau host (`src/luau/luau-script-host.cpp`) has no vehicle, ball, team, score, replicated match-state or inference capability.
- No product ONNX/runtime dependency exists.
- `config/gamemodes/vehicle_freeplay.json` is configuration, not proof that arbitrary rosters or match rules exist.

Policy decision: **Whiskers V5** is the first distributed policy because its repository, weights and reference controller are MIT-licensed. Pinned upstream is `adventure-gpt/whiskers-v5-bot` commit `c301ec471a6b94c0f61d4256e334f5baef6ecd0d`; `src/model.pt` SHA-256 is `49b757e058f86317d4b37b163e0c36bc2742854a3c80da501c1decc0306f3ef7`. It is a 90-action, 15 Hz policy with 462 inputs: 297 global values plus five other-car slots of 33 values. It supports self plus at most five others (3v3); this is an architecture limit, not evidence of 2v2/3v3 strength. Published evidence covers 1v1 only.

Rejected as distributed defaults: Nexto/Necto (CC BY-NC-SA 4.0, including model files), QuestionMark (AGPL-3.0 including policies), FlyGuy (separate wiring licence and unproven team fit). They remain replaceable local adapters only where their licences apply.

Team count and competence are separate. No audited model demonstrates competent 4v4 or 10v10. A model declares supported team sizes; unsupported requests fail explicitly. A scripted test policy may prove large-roster infrastructure and must be labelled non-neural/not gameplay quality.

## Layers and ownership

- **C++:** physics, collision, entity lifecycle, authoritative control ownership, simulation-tick barriers, reset/freeze/boost policy, goal/touch publication, generic replicated mode state, generic HUD transport, immutable model loading and tensor inference.
- **Luau:** observations, model/action adapters, decision scheduling, roster/team intent, all match phases, timers, scoring, overtime, kickoff policy, announcements.
- **External model:** mapping from an encoded observation to action scores. It never mutates entities.

No AI may set position, velocity or orientation during normal play. Only privileged phase-reset capabilities may teleport vehicles/ball, and they are unavailable to model adapters.

## Native capability contract

Names are the binding contract; implementation may group them in fewer source files. All handles are generation-checked. Calls are server-authoritative unless marked read-only. Every command is validated before commit.

```text
vehicle.list() -> [VehicleHandle]
vehicle.observe(handle) -> {id, team, position, velocity, orientation, angular_velocity,
                           forward, up, on_ground, wheel_contact[4], boost,
                           jump_available, dodge_available, controls, controller}
vehicle.claim_controller(handle, owner) -> bool
vehicle.release_controller(handle, owner) -> bool
vehicle.set_controls(handle, {throttle,steer,pitch,yaw,roll,jump,boost,powerslide}) -> bool
vehicle.set_input_gate(handle, frozen: bool) -> bool
vehicle.set_boost_policy(handle, "normal"|"infinite") -> bool
vehicle.reset(handle, pose) -> bool
vehicle.spawn(spec) -> VehicleHandle
vehicle.despawn(handle) -> bool

ball.observe() -> {position, velocity, orientation, angular_velocity}
ball.reset(pose) -> bool

team.set(actor_or_vehicle, "blue"|"orange"|"spectator") -> bool
team.roster() -> {blue=[...], orange=[...], spectators=[...]}
score.get() -> {blue, orange}
score.set(blue, orange) -> bool

mode.commit(revision, state, events) -> bool
mode.read() -> {revision, state}
ui.announce(text, seconds) -> event_id
```

Control contract: `set_controls` uses the existing normalisation and writes the same fields consumed by the human path. Exactly one owner may write a vehicle. A bot controller writes every decision tick and holds its last action between decisions. Jump press is an edge, not a held level. Frozen input is suppressed before physics and observed as neutral; release cannot replay a pre-freeze press. `reset` clears control edges and velocities. `set_boost_policy` is an overlay: removing it restores ordinary boost without granting boost.

`mode.commit` is transactional: if the Luau callback fails, no revision, score, phase or event commits. A fault is visible and the previous state remains authoritative. Replicated state is revisioned and reliable; events carry `(mode_instance, round, phase_epoch, sequence)` and are idempotent. Clients render from replicated state; they never run authoritative rules. A joining client receives a full snapshot before deltas. Timer display may extrapolate, but transitions and accepted goals only arrive from the server.

## Generic inference contract

```text
ai.load_model(manifest_id) -> ModelHandle
ai.create_session(model, shape) -> SessionHandle
ai.infer(session, float32_tensor) -> JobHandle
ai.poll(job) -> {status: "pending"|"ready"|"failed", tensor?}
ai.run_for_test(session, tensor) -> tensor
ai.destroy(session) -> bool
```

A model manifest pins id, version, file hashes, runtime, tensor names/shapes, declared team sizes, licence and attribution. Weights load once and are immutable. Sessions hold independent state; recurrent state lives in a session. Inference runs off simulation/render threads. Results carry observation tick and are discarded when stale. Physics continues if inference is late or fails. No blocking call is allowed in the authoritative tick. Batches require identical shapes and model support.

The Luau AI interface sits above this and is model-neutral:

```lua
local model = VehicleAI.loadModel("whiskers_v5")
local controller = model:createController({supported = true})
local action = controller:decode(self:observation(), prediction)
```

Model adapters, not the engine, own coordinate conversion, normalisation, team perspective, observation ordering and the action table.

## Whiskers pinned facts and conversion

Reference source is pinned, not copied into product runtime. Reference inference experiment and fixtures: `devscripts/experiments/vehicle_ai/`.

- Input: float32 `[batch, 462]`, reference `obs.py` defines layout at the pinned commit.
- Output: `[batch, 90]` logits; `actions.py` defines all 90 controller rows.
- Decision period: 8 RLBot ticks (15 Hz at 120 Hz); physics independence is preserved.
- CPU, PyTorch reference; ONNX converted actor with dynamic batch.
- Parity experiment produced identical top actions for zero, seeded and bounded inputs.
- Measured ONNX float32 max absolute error: `0.0001678466796875`; max relative error `1.044941382133402e-05`. Tolerance is `rtol=1e-4, atol=1e-5`.
- ONNX candidate SHA-256: `02eed719e26a122e4fff6e6149690b350869812ac3eed92d9a8087d9601ddf0d`. Build outputs are reproducible artefacts, not hand-authored fixtures.
- These deterministic tensors prove conversion only. Observation-encoder parity still requires game-state fixtures and the MiMITA encoder.

Acquisition and redistribution: the weights are the tracked `src/model.pt` blob at the pinned commit, not a release attachment or LFS pointer. Fetch that exact commit and verify its SHA-256 before conversion. The repository's root MIT licence names the project and covers the reference source and published weights; retain `WHISKERS-LICENSE.txt` and the attribution string `Whiskers V5, adventure-gpt/whiskers-v5-bot, MIT` in the model manifest and product credits. This permits commercial use and redistribution provided the notice is preserved. Model and ONNX binaries are intentionally absent from the experiment directory until stage 2; the experiment reproduces them from the pinned upstream. Fixtures, script, manifest, specification and issue are currently uncommitted.

The experiment was produced with the versions recorded in `model-manifest.json` (`torch 2.5.1+cpu`, `numpy 2.3.5`, `onnx 1.23.2`, `onnxruntime 1.32.0`, opset 17). ONNX bytes depend on producer versions; parity is the required invariant, not the ONNX hash. A different producer must regenerate the ONNX hash and pass the committed logits/actions. `requirements.txt` in the experiment pins these packages.

## Modes and commands

Vehicle Freeplay remains non-ending. Server-authoritative commands:

```text
vehicle_bots blue <n> <model>
vehicle_bots orange <n> <model>
vehicle_bots blue 0
vehicle_bots clear
vehicle_team blue|orange|spectator
```

`vehicle_team` changes the caller; administrative roster changes go through the same validated roster operation. Changes during play stage for the next kickoff unless they only remove a participant. Invalid model, unsupported team size, capacity or unavailable slot changes nothing and emits a rejection.

Vehicle Match is a Luau mode using the phases below. All timers use authoritative simulation ticks. A phase change increments its epoch. Participants are the vehicles assigned to blue/orange at the next kickoff.

1. **INTERMISSION, 10 s.** Move freely, infinite boost overlay, clock stopped, goals ignored. Roster changes commit. At expiry, reset and enter kickoff.
2. **KICKOFF, 3 s.** Reset ball and all participants to symmetric, non-overlapping, arena-valid spots; freeze all; display 3/2/1/GO; release every participant on one tick. No clock decrement.
3. **ACTIVE.** Normal physics/controls. Regulation is 300 s. A valid goal creates one score event.
4. **GOAL_ANNOUNCEMENT, 1 s.** Clock stopped, phase guards further scores. Show scorer; own goal names the last toucher with an own-goal label, and no touch shows the scoring team with unknown scorer. A normal goal returns to kickoff. A goal that wins in overtime goes to round complete after announcement.
5. **ROUND_COMPLETE, configurable, default 3 s.** Show round, winner and final score. Then increment round, reset scores/timer/overtime, preserve people/roster and enter intermission.

At regulation zero, higher score wins; a tie enters overtime preserving scores, resetting positions and starting an upward clock at +0:00 with no maximum. The first accepted overtime goal adds one point, determines the winner and blocks later goals. A goal detected on the same tick as expiry is ordered before expiry and counts. Contact/touch publication precedes goal evaluation; goal evaluation precedes expiry; one goal per epoch commits.

Joining/changing teams during active play makes the person a spectator until the next kickoff. Leaving removes their participant. Bot model changes apply at the next kickoff. Team membership and bot populations persist across rounds. Lua errors, model-load errors and inference failure leave committed state intact; they never transfer controller ownership or award a goal.

## Implementation stages

Each stage is executable independently after its listed dependency. Paths are proposed owners; a stage owns its files and does not edit another stage's files without coordination.

| Stage | Deliverable and paths | Depends on | Acceptance |
|---|---|---|---|
| 0 | This spec, issue, pinned experiment and fixtures in `devscripts/experiments/vehicle_ai/` | none | Reference/ONNX parity reproduces; licences/hashes recorded |
| 1 | Native control ownership, state, gate, reset, touch/goal events and transactional mode state in new modules under `src/vehicles/` and `src/simulation/`, exposed in `src/luau/` | 0 | Unit/replay tests: one writer, equal trajectories, no retained press, atomic commit, no score bypass |
| 2 | Generic inference runtime in new `src/ai/` module; model manifest in `config/models/`; C++ ONNX dependency through dev-loop cache | 0 | Loads pinned ONNX once, batch/invalid-model tests, parity against committed fixtures, worker cannot block tick |
| 3 | Whiskers Luau adapter and one bot in Vehicle Freeplay; reuse `vehicle-networking.cpp` only through new capabilities | 1, 2 | Live journal: dynamic observation/decision/controls and physical movement; no direct pose writes |
| 4 | Roster/team commands and lifecycle; replace heuristic arena bot selection without changing physics | 3 | 1v0/1v1/2v2/3v3 mixed rosters, ownership and cleanup exact; unsupported 4v4+ rejected by Whiskers |
| 5 | Luau Vehicle Match state machine and generic replicated HUD state, packaged as a mode | 1, 3 | Tick-exact phases, overtime, continuous rounds and fault retention |
| 6 | Scenario recorder AI/phase/touch/state schema extensions | 3, 5 | Full round reconstructable from durable record; no hidden model identity |
| 7 | Multiplayer and 20-vehicle verification | 4–6 | Join/leave/disconnect tests and 0/1/2/6/8/20 load profiles |
| 8 | Independent Gate 1 audit and Gate 2 human play | all | Evidence reviewed; limitations stated |

Stages 1 and 2 may run concurrently after tensor/state schemas freeze. Stage 5 Lua work may proceed against the stage-1 contract while C++ implements it. No stage may claim visual, multiplayer or human proof from compilation.

## Required proof

Gate 1 uses real pinned executable runs and `events.jsonl`, plus deterministic headless tests where they isolate logic. Events: model load result, inference start/ready/stale/failed with tick and duration, controller claim/deny, input applied/blocked, goal proposed/accepted/rejected, phase commit/rejected, round reset, roster change. Prohibited: two writers for one vehicle, AI pose writes, a goal accepted twice, clock change outside active/overtime, release on different ticks, stale inference applied, score/phase commit after callback error, leaked boost overlay/subscription/entity.

Regression tests retain existing Vehicle Freeplay, human driving and goal behaviour. Mutation tests remove a tick guard, duplicate a goal event, reverse goal/expiry ordering, reuse an old input edge, omit a reset, make commit partial and introduce a second writer; each must fail a named assertion. Fault tests cover corrupt/missing model, runtime error, late inference, disconnect, server shutdown and unsupported team size.

Performance records 0, 1, 2, 6, 8, 20 bots: tick percentiles, observation/encoding, inference queue age/duration, decode, allocations, load time and memory. Establish baselines before thresholds. Never trade authoritative tick timing for inference completion. A 100-round accelerated run checks monotonic numbering, constant entity/event/subscription counts, bounded memory, no intermission boost and no state leak.

Commands (subject to dev-loop approval gate): queue `build-note.py`, file `agent-coord.py build request --auto`, then `dev-loop.py --request agent-build --build-request <id>`; use the dev-loop's isolated run/control path for runtime proof. Do not compile directly.

## Frozen schemas and exact file owners

This section is the interface freeze for parallel work. Types live in `src/simulation/vehicle-ai-types.h`; changing this header requires notifying all stage owners.

- `VehicleHandle {uint32 id; uint32 generation}`. A handle is valid only while both match the live vehicle. Despawn, replacement, actor disconnect and mode restart invalidate it; stale handles return a typed rejection, never act on a reused id.
- `ControllerOwner {kind:"human"|"bot"|"none", id:uint64}`. Human ids are actor ids; bot ids are mode-instance-local monotonically increasing ids. `claim_controller` succeeds only from `none` or for the same owner. Leaving and reconnecting creates a new owner id.
- `Pose {x,y,z,pitch,yaw,roll}` in MiMITA world metres/radians. `reset` zeroes linear and angular velocity, wheel spin, suspension history, powerslide, jump/dodge availability and edge latches, clears the prior controller's held action, restores ordinary boost (kickoff uses configured default 33), and removes infinite-boost overlays. It does not change team or controller ownership.
- `VehicleObservation` is the fields listed in the native contract plus `tick`, handle, and finite-number validation. Angles use the same convention as `VehicleInput`; model adapters own coordinate conversion.
- `mode.commit` receives a table whose `state` is a JSON-compatible scalar/array/table with string keys, max 16 KiB, and whose `events` is at most 32 entries of `{type, fields}`. Revision must equal current revision; stale revisions reject without effects. Commit writes state and emits events in one mutex-protected step at the tick barrier.
- `mode.read` returns the last committed document. A rejected callback sets `fault` in the read result but does not change the committed document.

Exact stage file ownership:

- Stage 1: `src/simulation/vehicle-ai-types.h`, `src/vehicles/vehicle-control-arbiter.h/.cpp`, `src/vehicles/vehicle-script-capabilities.h/.cpp`; register bindings at the capability table in `src/luau/luau-script-host.cpp` and declare them in `config/luau/capabilities.json`.
- Stage 2: `src/ai/model-runtime.h/.cpp`, `src/ai/model-manifest.h/.cpp`, `config/models/whiskers_v5.json`, and the build dependency recipe under `devscripts/` selected by the dependency owner.
- Stage 3: `scripts/modes/whiskers_adapter.luau`, plus `src/ai` only through the stage-2 interface.
- Stage 4: `config/gamemodes/vehicle_freeplay.json` and roster commands in `src/terminal/` through the stage-1 API.
- Stage 5: `config/gamemodes/vehicle_match.json`, `scripts/modes/vehicle_match/init.luau`, and HUD projection in the existing mode UI owner, driven only by replicated state.
- Stage 6: scenario schema/recorder under `src/devtools/` and `devscripts/scenarios/vehicle_ai/`.

The model manifest fields are exactly those in `devscripts/experiments/vehicle_ai/model-manifest.json`: id, version, hashes, shapes, decision period, declared team sizes, licence/attribution and dependencies. C++ binds ONNX Runtime CPU with one shared immutable session per model file, intra-op threads configurable with default 1, and no Python. Model files live under a content-managed `models/<id>/<version>/` directory; the source-repo manifest is the reviewed template, not a second runtime path.

## Kickoff placement and reset policy

Spots are generated once per kickoff from the arena bounds owned by the map configuration and the vehicle collision extent. For each side, start from canonical map kickoff points when the map supplies at least the required count. Otherwise generate rows parallel to the goal line: lateral offsets `0, +d, -d, +2d, -2d...` and depth offsets `d0, d0 + xStep...`, where `d` is car width plus 0.4 m and `xStep` is car length plus 0.4 m. Filter spots outside bounds minus the car footprint and inside goal mouths; sort by `(depth, lateral distance)`. Take the first `min(teamCount, validSpots)` for each side. Mirror the two sides through the arena centre, assign blue to the negative-x end and orange to the positive-x end, and orient each car toward the centre. Every chosen spot is checked against all other chosen spots and the ball with conservative bounding radii. If either fielded side lacks spots, do not start kickoff; remain in intermission with `waiting_for_spots`. Standard 1–3 configurations must select existing canonical spots where available.

`GO` releases the input gates of all participants in one tick-barrier operation before that tick's control application. Non-participants have no active vehicle. During kickoff and goal announcement only participants' gates close; intermission leaves all vehicles movable.

## Touch, goal and lifecycle edge policy

A touch is a vehicle-ball contact manifold with positive impulse on the ball. Contacts in one tick are coalesced; the last valid contact in tick order is last touch, with ties broken by larger impulse then lower vehicle id. Touches are ignored outside ACTIVE and overtime. A stored last-toucher keeps a stable display name and team after despawn or disconnect, so an announced own goal never becomes unknown.

A goal is physical containment in an enabled goal mouth, published once per entry with a latch that rearms only after reset. The mode accepts at most one goal per `(round, phase_epoch)`. Unknown scorer is allowed; scoring team always comes from the goal mouth. A goal in INTERMISSION, KICKOFF, GOAL_ANNOUNCEMENT or ROUND_COMPLETE is rejected with an event and no score change.

If no team has a participant, kickoff waits in intermission. A side with zero players is valid only if the other side has at least one; otherwise no match starts. Roster adds/switches during any non-intermission phase stage for the next kickoff; removal takes effect immediately and removes the vehicle. A staged change does not alter current participants or scores. Disconnecting after a goal commits does not reverse it. Server shutdown persists no partial transition; restart starts a new mode instance and round 1. Round is an unsigned 32-bit counter; reaching its limit faults visibly instead of wrapping. `winner_announcement_seconds` is the config key (default 3.0). Clock text is `M:SS` counting down in regulation and `+M:SS` counting up in overtime; values come only from committed tick state.

## Events and verification commands

Event types and required fields are fixed for assertions:

- `vehicle.ai.model_loaded`: model_id, version, hashes_ok, duration_ms, team_sizes.
- `vehicle.ai.inference`: tick, job_id, bot_id, duration_ms, batch, status (`ready|failed|stale`), model_id.
- `vehicle.controller.claim` / `.deny`: vehicle_id, owner_kind, owner_id, reason.
- `vehicle.input.applied` / `.blocked`: tick, vehicle_id, owner_id, frozen, controls_hash.
- `vehicle.touch`: tick, vehicle_id, impulse.
- `vehicle.goal.proposed` / `.accepted` / `.rejected`: tick, goal_id, scoring_team, scorer_id, phase_epoch, reason.
- `vehicle.match.phase_committed` / `.rejected`: round, from, to, epoch, tick, reason.
- `vehicle.match.round_reset`: round, blue, orange, participants.
- `vehicle.match.roster_changed`: round, team, actor_or_bot, result.

Build/run commands follow `docs/specs/dev-loop/agent-proof-and-verification.md`. Queue one note with `build-note.py`, obtain an approved request with `agent-coord.py build request --auto`, then build only through `dev-loop.py --request agent-build --build-request <id>`. Run scenarios only as dev-loop isolated runs pinned to the resulting generation and executable; record run id, generation and journal path. Stage 1–2 logic asserts through focused tests of the pure modules and then the live journal; stage 3–5 require a pinned live journal; stage 7 measures profiles at 0, 1, 2, 6, 8 and 20 bots. Numeric budgets are set from that recorded baseline and reviewed before becoming gates. Gate 2 remains a human play record, not an automated assertion.

## Cold-agent review

An independent read-only reviewer checked this specification, the issue context and the experiment without conversation context. It verified all three observation hashes, argmax actions, tolerance and errors, confirmed the cited symbols exist and identified missing acquisition/reproducibility commands, untyped contracts, unspecified kickoff/touch/lifecycle corners, and missing exact proof commands/event names. The sections above now pin acquisition and producer versions, typed schemas and file owners, kickoff geometry, touch/lifecycle edge policy, exact event fields and verification commands. Remaining unknowns are listed below; none require conversation context.

## Known gaps

- No trained policy with demonstrated 4v4/10v10 competence. Infrastructure can be proved independently.
- Exact MiMITA action quantization and observation encoder still need mapping to the pinned reference.
- Twenty-vehicle replication/physics limits are unmeasured until stage 7.
- Gate 1/Gate 2 are not satisfied; stage 0 experiments are development evidence only.

## Implementation notes and decision log (2026-12-16)

- Decision (context ctx-61d199278e5a): the native capability contract is implemented additively by `vehicle-script-capabilities` and Luau bindings in `luau-script-host.cpp`. To feed the pinned 462-value observation without baking model semantics into C++, `vehicle.pads()` exposes the authored boost-pad active/cooldown state and additive flag fields are returned by `vehicle.observe` (`has_jumped`, `has_double_jumped`, `has_flipped`, `is_jumping`, `is_flipping`, `is_supersonic`, `dodge_time_left`, `demo_time_left`) alongside the frozen fields. Generic async inference is exposed through `ModelService` (`ai.load_model/create_session/infer/poll/run_for_test/destroy`): one shared immutable ONNX Runtime session per model file, independent sessions, background worker, non-blocking poll with observation tick and bounded stale discard in the Luau scheduler. Model-specific coordinate conversion, mirroring, normalisation, ball prediction, action table and scheduling live in generated `scripts/modes/whiskers_adapter.luau`.
- Engine ownership decision: `VehicleSystem` registers controller tickets on spawn, enforces one owner (human seat claims deny bot-owned vehicles; direct `setInput` rejects bot-owned vehicles; bots submit only through the arbiter), closes input gates by discarding pending input/edges, and suppresses frozen input to neutral before physics. Existing heuristic arena bot and arena goal/reset code remain in `vehicle-networking.cpp`; replacing them behind the generic match/touch capabilities is still open.
- Verification: independent targets `whiskers_observation` (6 MiMITA-state fixtures, max abs 4.77e-7), `model_runtime` (3 parity cases, max abs 1.68e-4, invalid model/failure tests), `whiskers_policy` (6 end-to-end PyTorch-reference cases, 5 distinct actions), `model_service` (shared cache, independent sessions, async job parity, error handling). Live gameplay, Gate 1/Gate 2, Vehicle Match, multiplayer and 0-20 bot performance proof remain unproven.
- Decision log (2026-12-16, Task 2): `vehicle_bots blue|orange <n> [model]`, `vehicle_bots clear`, and `vehicle_team blue|orange|spectator` are server-authoritative commands usable from the game terminal (forwarded to the server while connected) and server chat; `vehicle.bot_config()` exposes the configured roster read-only to the Luau schedule. Counts are validated independently against the model manifest `declared_team_sizes` (Whiskers accepts 1-3 per side and rejects 4+) and against `config/gamemodes/vehicle_freeplay.json` engine team capacity; unknown models reject. The Luau adapter manages one controller/session/job/action record per configured bot slot (`blue:N` owner 1000+N, `orange:N` owner 2000+N), claims an unoccupied authored vehicle preferring the requested team, otherwise spawns `octane_rl` at lateral/depth-separated kickoff rows, and releases/despawns removed bots. With no roster command the original one-bot legacy auto behavior is preserved (`config.auto=true`, owner 1001). Live proof (generation 1315, run `20261216_035651`, scenario `vehicle_ai_teams_v1`): 26/26 assertions, progression 1v0 -> 1v1 -> 2v2 -> 3v3, 7 claim events (legacy + six configured owners 1001-1003/2001-2003), 4v4 and 9 rejected, `vehicle_team` blue/orange/spectator accepted, 1251 ready inferences and 737 applied inputs; single-bot regression run `20261216_035757` passed 9/9.
