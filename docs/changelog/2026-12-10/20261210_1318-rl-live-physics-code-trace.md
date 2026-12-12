// 2026-12-10 13:18 EST
# Rocket League physics code trace

# Task

- Task ID: session-0ba83ab5f423
- Session ID: session-0ba83ab5f423
- Owner: rl-live-code-trace
- Focus: Explain wheel contact, ball impact, powerslide, special cases, active work, and build status from source
- Summary: Read-only code/reference audit. Findings and unresolved hypotheses were appended to `issue-76c1a6c2ff82`; no gameplay source/config/spec was edited.
- Status: Source trace complete; live runtime proof unavailable because the dev-loop had no client process.
- Date, time, timezone: 2026-12-10T18:18:00Z
- Branch: codex/creative-studio

# Evidence inspected

- `src/vehicles/vehicle-system.cpp`: `rlParityWheels`, suspension/contact classification, powerslide and ball profile setup.
- `src/vehicles/rl-constants.h`: front/rear suspension scales, damping, steering, handbrake, ball-hit curve, and car speed constant.
- `src/physics/physical-entity.cpp`: car-ball impulse and contact event path.
- `src/network/multiplayer-physical-entities.cpp`: predicted ball correction and hard-snap thresholds.
- `src/network/server-packet-chat.cpp`: `va_ball_pass` directly assigns the ball velocity from a pass plan.
- `C:\mimita-reference\rocketsim\src\RLConst.h`, `src\Sim\Car\Car.cpp`, and `src\Sim\Ball\Ball.cpp`: reference constants and behavior.
- `docs/specs/vehicles/rocketsim-parity.md` and `docs/specs/vehicles/bullet-vs-mimita-parity-audit.md`.
- Live status: dev-loop run `20261210_154414_01`, `rl_arena`, server PID 19732, no client PIDs; build reported 738 sources, five jobs, about 70% CPU and 3081 MB RAM. No game client was available for current playtest proof.
- Latest build result observed later in the inspection: request `build-request-c5bf2d58cb86`, attempt `game-dll-20261210T182114228072Z-b3c2d5`, failed at `2026-12-10T18:24:47Z`. Changed-source preflight took 192.417 s; 3 changed sources were attempted, 1 compiled, 1 failed, and 1 was cancelled. `src/luau/luau-script-host.cpp:748` failed because `ServerNpcRewardShareView` did not name a type. That TU took 187.216 s; `src/network/server-packet-chat.cpp` took 192.104 s before cancellation. No postmortem file was present; progress and `.dev/build-timings/game-dll-20261210T182114228072Z-b3c2d5.json` carry the failure evidence. The attempt is cross-linked to RPG issue `issue-f671d8d149fd` and Rocket League issue `issue-76c1a6c2ff82`.

# Findings

- Rear/front suspension force scales (54.265 rear, 35.75 front) match RocketSim's published source. The local custom solver also scales damping, computes a wheel-mass damping impulse, and caps each suspension impulse. These are candidates for a matched front/rear landing comparison, not yet a proven root cause.
- The RL path samples three lateral rays per wheel and can query two previous-pose sweep samples plus a 0.20 m wall/ceiling envelope. Current code makes only an in-range current-pose ray load-bearing. The prior Bullet/RocketSim audit incorrectly says extra reach can set `grounded=true`; the active contact-kind rule and implementation say it is evidence-only. Reconcile this stale audit.
- The `va_ball_pass` command assigns a planned velocity directly, bypassing car-ball collision, so its speed is not a valid comparison for a physical hit.
- Ball-car extra-impulse constants and 0.03/s ball drag match RocketSim. Client reconciliation can still hard-correct when position error exceeds 1 m; `arena.ball.soft_correct` includes correction mode and error, so the actual snap source requires the pinned journal.
- The 23 m/s total vehicle velocity clamp matches RocketSim's 2300 uu/s cap but can scale velocity delivered to the car by a ball hit. Preserve pending a dedicated parity decision.
- Powerslide steering curve and handbrake friction logic exist. Handbrake value ramps at 5/s; yaw comes from the tire/contact forces, not a scripted 180-degree turn. Compare the delivered input, ramp value, wheel contacts, speed, and yaw before altering curves.
- MiMITA-only behaviors identified in the parity audit include multi-ray/swept/envelope wheel contacts, post-jump sticky pull, proximity-based flip reset, arena containment projection/velocity clipping, and network reconciliation snaps. Distinguish these from RocketSim-faithful front/rear values, speed limit, and ball impulse curve.

# Coordination

- Active implementation owner: `opencode-rl-evidence-20261209`, issue `issue-76c1a6c2ff82`; paths overlap this trace and include vehicle physics, physical entity contact, networking, render/camera, and configs. Next step reported: postmortem then profile/landing/ball/seam/side/trail/camera scenarios.
- `rl-contact-plan` is reviewing the P0 contact/landing slice; its next step is landing-detection cadence and authoritative pose, then rear/roof proof.
- No overlapping files were edited.

# Validation and proof

- No build or test was started by this investigation. The already-running shared game-DLL attempt failed as described above; the first error and measured durations were appended to the owning RPG issue and cross-linked from the Rocket League issue.
- Source/reference comparison is not runtime proof. Rear-wheel settling, wall side-rest, physical ball-hit speed, powerslide 180, and the reported snap remain unverified in a pinned current run.
