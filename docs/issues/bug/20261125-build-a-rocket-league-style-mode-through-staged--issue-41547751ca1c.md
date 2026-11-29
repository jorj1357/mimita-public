# issue-41547751ca1c: Build a Rocket League-style mode through staged playable acceptance

## Human report (verbatim, immutable)

> The first ... goal ... is I can play in a client server architecture version of Rocket League in this game mode and I can fly around, I can air roll, I can stall. I can see my car. There's no jittering. Client-side prediction stuff works for both me and the NPC. I can do a 1v1 versus an NPC. I can win the game, I can lose the game. The game should last five minutes. Server ticks should stay at like 60 hertz. The client should be at like 240 FPS or more, 99.99% of the time.


## Review (needs-evidence)

### 2026-11-25T23:57:23.918Z — vehicle-ball-contact

Reviewer: vehicle-ball-contact

Handoff continuation 2026-11-25 23:55 UTC. Progress: the free-play profile now applies (vehicle.profile.applied=2 in fresh server run 20261125_233342, profile rl_soccar_freeplay, template octane_rl, gravity 6.5), mode-60 free play launches (mode 60 require_mode_start=false; run 20261125_234424 launched and accepted), and onlinemodes.json ordering is fixed (vehicle_freeplay appended last; mode 50 still maps to vehicle_arena). Jump/air-roll path is now demonstrably live in a fresh server run: 20261125_233342 server-01 journal shows vehicle.jump (delta_vel 2.9167), vehicle.airroll (roll 0.9, yaw +-1, pitch +-0.9), vehicle.jump.double, vehicle.dodge, vehicle.flip, vehicle.jump.apex, and vehicle.state with airborne=true, air_control=true, up_dot_world_up 1.0->-0.59, angular_speed clamped 5.50. The command path vehicle_input local drives these without a physical pad. Remaining top blocker (landing/settle, not air control): run 20261125_233748 shows a 59.6 s continuous stretch (t=107.9-167.6) of airborne=true, grounded_wheels=0, speed<0.5 while the car slowly tumbles on its roof/side, with vehicle.bounce at ~45/s; because ground/flip reset requires all four wheels, no jump reset happens. This directly blocks the staged acceptance items 'wheels rest on surface', 'land on wheels', 'bounce off the world'. Separate evidence-integrity caveat: the scenario runner can pass on retained-server pre-scenario events (see issue-9b5be6c88de0), so scenario verdicts that reuse a server need windowing before they count as proof. Recommended next action: per-wheel contact clamp + chassis-vs-world bounce/restitution, then a landing proof (jump/roll/land on wheels -> settle; land on roof -> bounce, no ground jump; drop from ceiling). Journals: logs/2026-11-25/20261125_233342/, logs/2026-11-25/20261125_233748/, logs/2026-11-25/20261125_234424/.

## User quote

### 2026-11-29T17:26:00.879Z — issue-intake

Via issue-intake; supports unspecified:

> The field of view I think is too small for the Rocket League mode. ... We need to ensure that there's no bouncing for the wheels. The wheels just sit and you just land on the ground flat. There's no bouncing at all in the actual game. ... the car physics was what we were focusing on. ... my wheels need absolutely zero jitter. ... full friction because right now I don't have full friction on the ground. ... I need to naturally come to a rest on just my wheels like every single time.

## Context

### 2026-11-29T17:27:51.119Z — issue-intake

reproduction: User playtested Vehicle Free Play on RL Arena with Bluetooth controller; run/build identity unavailable.
expected_behavior: RL mode presents usable FOV and stable car/ball movement, contact, friction, and wheel-ground settling.
acceptance: Pinned live run verifies visible ball impulses and no rubberband/jitter, stable wheel support without bounce/jitter, natural rest, and selected mode FOV.
paths: ['src/vehicles', 'src/network', 'docs/specs/vehicles/vehicle-arena.md']
context_id: ctx-ca87f99c19c6

## User quote

### 2026-11-29T17:54:58.659Z — rocket-league-planning-prompt

Via rocket-league-planning-prompt; supports unspecified:

> I boost up a wall, 100% smooth no jitter no bounce, go up the wall onto the ceiling, fall off the ceiling, land and rest on roof while holding boost, then go up the opposite wall on my roof holding boost, no jitter, onto the ceiling, naturally land on wheels, then continue doing that indefinitely. Goal: no jitter, no collision issues on wall etc.

## Context

### 2026-11-29T17:54:59.022Z — rocket-league-planning-prompt

reproduction: Vehicle Arena/Rocket League mode, with boost held continuously: drive up one wall, transition onto the ceiling, fall off it, settle on the roof while boost remains held, climb the opposite wall while roof-down, reach the ceiling, transition naturally to wheels, and repeat. User has not named a run/build/map/PID/journal.
expected_behavior: Vehicle maintains coherent contact across wall/ceiling/floor transitions with no jitter, bounce, penetration, collision snag, or unexplained client/server correction; it reaches stable roof and wheel rests and sustains the boost-driven loop.
acceptance: Plan defines a pinned live scenario that records continuous boost input, each surface transition, surface/material and contact normals, wheel mask, pose, velocity, penetration, bounce, jitter, out-of-world and correction events. A bounded sustained repeat run demonstrates zero disallowed collision/jitter/bounce events and valid roof/wheel rests; loop duration/repetition is specified because indefinite runtime cannot be proven.
paths: ['src/vehicles', 'src/physics', 'src/map', 'docs/specs/gamemodes/vehicle-arena.md', 'docs/specs/vehicles/vehicles.md', 'docs/architecture/collision/collision.md']
evidence: {'source': 'user playtest goal', 'observed': 'User wants a continuous boost-held wall-ceiling-fall-roof-opposite-wall-ceiling-wheel loop without jitter, bounce, or wall collision issues', 'unknown': ['current run/build/map and exact runtime identity', 'whether the inverted roof-down climb path is already supported or needs design clarification', 'surface material/collision configuration for the chosen arena']}
risk: Unmeasured grip/adhesion or collision changes can mask geometry errors, increase instability, or change the shared vehicle feel; diagnose contact and map surfaces before tuning. Existing collision behavior is fixed at 60 Hz and uses shared cached broadphase.
proof_expectation: Pinned client/server generation and journals plus controlled visual evidence for the same run; correlate every transition to vehicle contact, pose, input, prediction/reconciliation, material and map geometry. No behavior-complete claim from a plan or build alone.
context_id: ctx-2c1566c3afad

## Agent suggestion

### 2026-11-29T17:54:59.604Z — rocket-league-planning-prompt

Initial planning prompt for the Rocket League vehicle/collision agent

Work from the shared checkout and coordinate through the root agent brain. Start with a planning and evidence pass; do not edit physics/config, request a build, or claim the behavior fixed during this pass.

Goal scenario: in Vehicle Arena/Rocket League mode, keep boost held continuously while the car drives up one wall, transitions onto the ceiling, falls off, lands and rests on its roof, continues up the opposite wall while roof-down, reaches the ceiling, naturally returns to a wheel landing, and repeats. The user expects no visible jitter, bounce, penetration, wall snag, or server/client rubberbanding. Preserve the roof-down leg as requested; if the intended meaning or required control behavior is ambiguous, identify the precise question in the plan rather than changing the goal silently.

First inspect current coordination ownership and the latest evidence in these shared issues: `issue-41547751ca1c` (staged Rocket League acceptance), `issue-e5a086b0a441` (car physics priority), `issue-a4958b2df5e5` (settling), `issue-6ef0214ec7c1` (profile/ramp collision), `issue-9b7bf195d8af` (car stuck against wall), `issue-b09435bb9d9d` (client/server static map collision scale regression), and `issue-2ba48bb85d4a` (ball dynamics, related context only). Read `docs/specs/gamemodes/vehicle-arena.md`, `docs/specs/vehicles/vehicles.md`, and `docs/architecture/collision/collision.md`; follow the router for material/contact ownership. Treat historical runs as historical until their exact identity and current relevance are verified.

Before asking for a relaunch, discover checkout-owned live runs and inspect their exact PID, map/mode, executable/build, game generation, and journals. Preserve human- or other-agent-owned runs. Trace one path from boost input through vehicle tick and wheel/suspension/adhesion forces, static map collision geometry and surface/material response, then client prediction/server authority and rendered interpolation. Identify the first incorrect or missing step for each transition. Reuse the existing vehicle/contact/collision owners; do not add a parallel solver or per-frame collision path. Keep gameplay physics at fixed 60 Hz, preserve cached broadphase, avoid hot-loop allocations, and use bounded owner-level diagnostics.

Post a short plan to the issue with: (1) current state and evidence-backed gaps, labeled observed/inferred/unknown; (2) a falsifiable baseline and the exact live scenario/input sequence; (3) event fields and visual observations needed at each surface transition, including contact surface/material, normals, wheel mask, pose/up vector, velocity, penetration, bounce/jitter, input, and correction/authority; (4) ordered smallest-slice fixes with risks and rollback; (5) a bounded sustained acceptance window (for example several complete loops over minutes) that represents the user's “indefinitely” goal without claiming infinite proof. Include surface/material friction, restitution, and wall/ceiling adhesion only where the current owner/config supports them; do not invent or globally raise values to hide a geometry defect.

Do not treat a successful build as behavior proof. Any later source change must follow DLL change-note, build-approval, and root dev-loop gates; after a build, inspect the generation postmortem. Runtime acceptance requires the exact pinned run's client/server journals and visual observation showing continuous boost through repeated wall-ceiling transitions, stable roof and wheel rests, zero unintended bounce/jitter/penetration/correction, and no loss of collision on the arena surfaces. Record the plan and any uncertainty in the shared issue before implementation proceeds.

## Agent suggestion

### 2026-11-29T18:10:50.365Z — payload-falls-acceptance

Durable initial planning prompt added at `docs/handoffs/2026-11-29-rocket-league-wall-ceiling-loop-planning-prompt.md`. It extends the 2026-11-29T17:54 suggestion rather than duplicating it, and adds:

1. Current baseline to re-verify: gen 884 (`f4d20c5b...`), `rl_arena` mode 60. Wall climb and ceiling samples are observed, but the full boost-held repeated loop (wall -> ceiling -> fall -> roof rest -> opposite wall roof-down -> ceiling -> wheel landing) is unproven.
2. Materials audit: map `material` values (`grass`/`wallv2`/`wallv4`) currently drive textures, while vehicle contact uses profile `bodyFriction`/`bodyWallFriction` and shared restitution (`rg material` finds no vehicle/physics material lookup). The planning pass must decide whether per-surface contact materials are intended before any tuning.
3. Explicit code/spec disagreement to record, not silently change: `docs/specs/gamemodes/vehicle-arena.md` says ceiling contacts do not adhere, while gen 875+ code adds a wall/ceiling tangent assist; the user now asks to drive onto and across the ceiling.
4. Evidence plan: visible isolated run at >=30 vehicle samples/s, continuous boost, surface_kind/contact/material/normal/wheel-mask/pose/velocity/penetration/out_of_world/jitter/rest/correction across every transition, plus a bounded repeated acceptance window (~5 complete loops or ~3 minutes) for "indefinitely".

The prompt directs a planning/evidence pass first: no physics/config edits, no build, and no behavior-complete claim until the plan and any user decision are recorded in this issue.
