# Rocket League issue intake and requirement trace

## Task

- Session ID: session-7b0f2732dbf2
- Date: 2026-12-08
- Issues: `issue-76c1a6c2ff82` (Rocket League backlog), `issue-fdaeea93b8bb` (missed spoken requirements), `issue-91e3384b219b` (live-evidence observer discrepancy)
- Scope: read-only investigation, issue intake, and planning; no source or spec edits

## Work performed

Created a separate improvement issue to trace why repeated spoken requirements can be present in user reports and still not reach active behavior. The Rocket League F prompt/default is the concrete example. Linked this process issue to the existing Rocket League backlog rather than creating duplicate physics tasks. The new issue is ready for cold-agent investigation and records the source/config/runtime evidence gap.

Inspected `docs/specs/vehicles/rocket-league-recovery-plan.md`, `docs/specs/vehicles/rocketsim-parity.md`, `docs/specs/vehicles/rl-freeplay-1to1.md`, the existing backlog and linked context, and the current vehicle interaction/profile owners.

Source-level lead for the F prompt: vehicle interaction targets are constructed with `enabled=true` by default (`src/interaction/interaction-system.h:43`). Both local and network-mirror vehicle creation add a target without disabling it (`src/vehicles/vehicle-system.cpp:1082` and `:1214`). The profile's `exitPrompt=false` only gates a later `updateTarget` call (`:6856`), so the created target remains enabled. Separately, both Rocket League profile JSON files currently have `manualSeatEnter:true`, while the nearby `VehicleProfile` comment says RL disables manual entry (`src/vehicles/vehicle-profile.h:210-217`). These are distinct settings. The previous linked user acceptance says keep F entry/exit available while hiding the on-screen prompt. The source lead is plausible but still needs an on-screen runtime reproduction. A later append-only issue entry provides a clean restatement because shell escaping damaged inline-code tokens in the first discussion note.

Inspected the already-running pair without controlling it. `run.json` identifies run `20261208_150457`, map `rl_arena`, mode `Vehicle Arena - Rocket League Free Play`, loopback address, server PID 24388, client PID 27544, and executable build ID `2026-12-06T19:03:00.569282Z:932e6f5d...`. Dev-loop separately reported published game-DLL generation 1118, but the run manifest does not pin the loaded game-DLL generation. `evidence-watch list` returned no processes and `evidence-watch show` failed to match the run even though dev-loop and `run.json` showed fresh live processes. The identity mismatch was appended to the existing agent-awareness issue.

Recorded live journal observations on the Rocket League backlog:

- Client: 315 `arena.ball.soft_correct` events; max server-position error 0.92389 m; max `visible_step_m` 0; zero `arena.ball.hard_resync`; 651 `arena.ball.handoff` samples, max handoff error 0.66635 m.
- Client: 90 `vehicle.prompt.state` events, all `enabled=true`; zero `visible=true`, 37 projected; no `vehicle.seat.key` or `vehicle.seat.policy` events. This run did not reproduce a visible prompt or F press.
- Server: one `arena.goal.detected` event with `full_sphere_crossing=1`. This supports that event's scoring path, not Map Editor goal-volume visibility or editing.
- Wall-related: 33 client / 118 server `vehicle.stick` samples and 13 client / 88 server `vehicle.wall.gap` samples. Without a controlled wall route, these counts alone do not prove the reported contact or release failure.
- Client camera journal has 5,678 `vehicle.camera.state` samples, but no controlled camera transition route or human feel review was performed.

The existing backlog already has seven ordered tasks. The current next task is `rl-ball-authority`; later slices cover car motion/controls, camera, collision visualization, seat input, arena visuals, and integrated proof. No duplicate tasks were created. The report's disputed prompt-vs-entry wording, camera stiffness behavior, wall release/grace limits, ball mass/bounce/pinch, dodge/air-roll maximum speed, goal-volume editor surface, and ball trail remain acceptance details for those owners to resolve before behavior changes.

## Decision record

- Problem: Several behavior owners and stages are involved, and the user asked for a plan plus a separate investigation into repeated spoken requirements that seem not to reach implementation.
- Options considered: immediately change the vehicle interaction and physics code; create another general Rocket League issue; append all requirements to the existing backlog and create a distinct process investigation. Immediate code changes were rejected because the live run did not exercise the reported routes, prompt visibility and F-key entry are separate behaviors, and the user asked to plan the work. A duplicate gameplay issue was rejected because the existing backlog already owns the ordered slices.
- Chosen: append current evidence and source hypotheses to the existing Rocket League backlog, open `issue-fdaeea93b8bb` for the requirement-to-implementation failure trace, and add the evidence-watch mismatch to `issue-91e3384b219b`. Leave implementation and spec changes for the ordered owners after acceptance is unambiguous.
- Falsifiable check: in a visible, pinned `rl_arena` run, approach a vehicle until its target is projected and within prompt range, then separately test the prompt and F key on foot/in-seat. Expected evidence must show the intended prompt default and working F behavior in `vehicle.prompt.state`, `vehicle.seat.policy`, and `vehicle.seat.key`. For each later physics slice, compare the first incorrect event/state against the same route and generation before and after. A cold reviewer must be able to trace each stated requirement to one spec owner, task, build, run, and human acceptance state.

## Evidence and limits

- Live process identity and journals: `logs/2026-12-08/20261208_150457/run.json`, `client-01/events.jsonl`, `server-01/events.jsonl`; the pair was left running.
- The visible prompt was not reproduced. No F press, wall jump/release, rear-wheel-first landing, or camera transition was observed as a controlled scenario. No current human feel acceptance was recorded.
- Soft corrections prove nonzero client/server state disagreement in this localhost run; zero `visible_step_m` indicates no instantaneous pose jump in the recorded corrections, not that a human perceived no motion or that reconciliation is unnecessary.
- The goal event proves one full-sphere crossing at the server, not editable/visible goal volumes.
- At a dev-loop status snapshot, four build jobs were reported with CPU 97%, RAM 6044.4 MiB, policy `host-saturated-aggressive-jobs`. `[Environment]::ProcessorCount` returned 12 in a separate 2.15-second sample; process-level CPU attribution and competing-process details were unavailable. No causal claim about gameplay or build performance is made from that snapshot.
- No build, test, process launch, stop, or source/spec edit was performed. Existing unrelated working-tree changes were preserved.

## Files and records

- `docs/issues/improvement/20261208-investigate-repeated-spoken-requirements-missing-issue-fdaeea93b8bb.md`
- `docs/issues/capability/20261207-rocket-league-end-to-end-implementation-backlog-issue-76c1a6c2ff82.md`
- `docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md`
- `docs/specs/vehicles/rl-freeplay-1to1.md`
- `logs/2026-12-08/20261208_150457/run.json`
- `logs/2026-12-08/20261208_150457/client-01/events.jsonl`
- `logs/2026-12-08/20261208_150457/server-01/events.jsonl`



