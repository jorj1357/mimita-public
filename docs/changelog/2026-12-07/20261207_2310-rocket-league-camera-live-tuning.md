# Rocket League camera live tuning

# Task

- Task ID: issue-76c1a6c2ff82
- Session ID: rl-camera-live-distance
- Owner: rl-camera-live-distance
- Focus: Rocket League vehicle camera safety, response, and airborne framing
- Summary: Expose camera clearance and snap response in the hot-reloaded vehicle camera JSON; keep the camera world-upright while airborne and flipped.
- Status: BLOCKED_BUILD_CONTROL
- Date, time, timezone: 2026-12-07T23:10:00Z
- Branch: codex/creative-studio
- Base commit: 85edd64bb811f53c4cd04ce12a2ecf770c0998be
- Final commit: 85edd64bb811f53c4cd04ce12a2ecf770c0998be

# Pre-existing changes

The shared checkout had broad unrelated edits before and during this task. The five touched paths also contain pre-existing Rocket League work; the aggregate diff is 698 insertions and 100 deletions and must not be attributed entirely to this task. No unrelated work was reverted.

# Requested behavior

The user asked: “ca u  mkae it so the camera config  rocket elauge disance thing is editable live” and clarified “like  the stuff that was added to keep camera out of going into the car or the world” and “or like how quick it snaps to each position or actual behaior like if ua re in air  dont do tthat  bc if u flip tehn camera  lower”.

# Decision record

## Change: Live safety tuning and airborne camera up direction

- Problem and evidence: Existing vehicle camera settings already reload when the JSON file timestamp changes, but the camera/world collision clearance and response rates were not exposed there. Airborne framing mixed car-up into camera-up, making the horizon tilt as the car flipped.
- Options considered:
  1. Expose only the nominal camera distance. Rejected because the user clarified that safety pushback, collision clearance, and how quickly the camera moves are the values they want to tune.
  2. Put every response and clearance value in the existing vehicle camera JSON and keep collision resolution in the current camera owner. Chosen because it keeps one hot-reloaded config source and preserves the existing collision owner.
- Chosen behavior: Rule `R-RL-CAMERA-LIVE-TUNING-01` adds bounded live settings for collision pushback/minimum distance, collision in/out response, distance response, and surface-up response. Airborne camera-up uses world-up; when supported, it follows the support normal. The actual safe world distance takes precedence when the requested car-clearance floor cannot fit, and a conflict is reported.
- Falsifiable check: After a built runtime loads the change, editing one JSON key must produce a new `vehicle.camera.applied` revision and matching `vehicle.camera.state` values without restarting; changing a rate must measurably change camera settling; flipping while airborne must leave camera-up aligned to world-up; collision events must keep the camera outside the car/world and report clearance conflicts. Any failed condition falsifies the implementation or the rule.
- Durable decision: `docs/specs/vehicles/rl-freeplay-1to1.md`, rule `R-RL-CAMERA-LIVE-TUNING-01`, Decision log; issue `issue-76c1a6c2ff82`.

# Changes

- `config/cameras/vehicle-camera.json`: added live tuning keys with bounded defaults documented in the spec.
- `src/engine/engine-tick-camera.cpp`: reads and reports the new settings, scales camera settling by configured rates, keeps airborne framing world-up, and clamps the smoothed camera position to the safe world clearance.
- `src/camera-collision-probe.h` and `src/camera.cpp`: added a one-call collision response-rate override scoped to the next camera collision smoothing operation, retaining existing defaults for other camera callers.
- `docs/specs/vehicles/rl-freeplay-1to1.md`: added the behavior rule, event contract, limits, and decision record.

# Build and validation

- DLL build note: `61800e1aafc0`.
- Approved build request: `build-request-c1cbe023b8bf`; expected duration 240 s.
- Build result: not started/published. The request remains approved with no attempt ID or generation. Root dev-loop status has no active build and its agent-build call reported that daemon/watchdog recovery failed with no control endpoint. The issue records the recovery evidence. No direct compiler or alternate build path was used.
- Runtime proof: not run. There is no published generation containing this change; camera hot-reload, collision behavior, and airborne framing remain unverified in-game.
- Human visual acceptance: pending.
- `python devscripts/spec-lint.py`: ran; 4 unrelated existing errors and 23 warnings were reported; no error was attributed to `R-RL-CAMERA-LIVE-TUNING-01`.
- `git diff --check -- docs/specs/vehicles/rl-freeplay-1to1.md config/cameras/vehicle-camera.json src/engine/engine-tick-camera.cpp src/camera.cpp src/camera-collision-probe.h`: passed with only Git line-ending warnings.

# Measured evidence

- Before/after camera motion measurements: unavailable; no pinned runtime was available.
- Source changed; the published build remains stale at generation 0 for this request.
- Build control evidence and timestamps: `issue-76c1a6c2ff82` discussion; approved request `build-request-c1cbe023b8bf`.

# Regression review

- Confirmed regression entry appended: no. This is new behavior without runtime evidence.
- Proof expectation: after build control recovers, publish one generation, run the Rocket League free-play executable through dev-loop, edit JSON live, exercise collision and flipped airborne states, and inspect that run's `events.jsonl` for the specified applied/state/collision events.

# Human acceptance

Pending live visual review after the approved build can be published.
