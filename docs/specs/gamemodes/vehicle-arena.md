### 2026 12 01 jorj issues

ok the issues i think were

last couple days i was doing tests but 
just letting eth auto tests run and accepting it as proof that it works

but the issue with this i is that this is a total new thing like 
we are doing new phsics new collisions
120hz  instead of 60hz

i need to do the testing  mselfa nd then work 
accept the transietnt nature of just talking to 1 ai and the work that it prob requires
or time

it prob cant be like auto tests and auto prove that its working
ti needs ot be more feel based

for the rocket legaue mode

but this is suepr improtant to me bc 

if we do this
and combine replay editor
and tas editor

we can make super cool videos and fights

and we can also get super pro RL bots and practice and stuff
and can do like

TAS stuff in general like
freestles that are near impossible in real game

etc

but waht we are stuck on rightnow is 
performacne in the overall game with like other actors liek the 3d run around  shooter game

but

here the issues are like
collisiosna nd phsics

theyre like
idk

idk what is wrong or how to even fix it or what the correct method of doing it i s

other than  lookinga t what RL sim does
or what bullet phsics does
and then do smth inspired by what they do 

adn then 

using that we can make rocket league mode better and 
do networkgin tests
improvemtns
maybe tehre is a better method of handlign packet loss, out of order packets
otherthan like

snapping ur car back to where it was at last previous/agreed upon tick
idk

or, if u ever are doing that, then  it shoudl beliek a entire server agrees that we need to snap back 
to a better time/pos

and then liek a countdown
idk

but the main sisue here is that phsics and collisioisn were not doing so good

and 

todo n eed to move this into appropriate spec
not sure what that even is,?
approrpitae
spec

like what hta menas, i jsut sa that to ai  so that it will pick a spec that makes sense for ahtever i 
said
to get into a spcc

# Vehicle Arena

**Purpose:** define the ball, goal, scoring, and match rules for a
Rocket-League-style vehicle arena mode.
**Audience:** gamemode, vehicle, physics, networking, map, HUD, and replay
contributors.
**Status:** desired behavior with a working first slice. Physics, match, and bot
probe evidence is recorded in the milestone ladder; presentation parity,
opponent quality, and the remaining physics parity rows are still open.
**Does not:** add a second vehicle physics solver, require vehicle-mounted
weapons, or replace the shared gamemode lifecycle.

## The dream

Two cars, one ball, one arena. The controls, the car, the ball, and the camera
behave the way Rocket League players already have in their hands. Documented
Rocket League references (§9) are starting hypotheses, not a substitute for
human acceptance. For unfamiliar or unreliable behavior, a human first
establishes the intended result in live play; bounded journal evidence then
explains what happened, and automated regressions follow only after repeatable
accepted behavior exists (`docs/workflows/runtime-scenario-validation.md`).

## Milestone ladder

The mode ships as a ladder, not a pile of features. Each milestone closes only
on journal evidence from the exact run that exercised it; a successful build is
not evidence of behavior. The `state` column is the current truth and belongs in
the same commit as any change to it.

| # | Milestone | State | Proof |
|---|---|---|---|
| M1 | Input contract: one logical action, any device. Profile data owns the keyboard mapping; the pad owns its own device mapping; nothing hardcodes a key. | partial | Server-side `vehicle.airroll` after a transmitted roll input: run `20261125_233342`, game generation 656. Keyboard rebind path is source-only, not yet runtime-proven |
| M2 | Air handling: jump, double jump, dodge, air roll (all four), stall, flip reset, angular cap | partial | Jump and air roll proven in run `20261125_233342` (`vehicle.jump`, `vehicle.airroll`, `air_control=true`, 184 samples). Roll and yaw direction proven in run `20261126_014900`: intent sign matched the measured `roll_rate_local`/`yaw_rate_local`, zero `vehicle.aircontrol.mismatch`. Dodge is a full 360 (`rocket_dodge_360_v1`, 359.85 deg) and cancel stops it (`rocket_dodge_cancel_v1`, `cancelled=true`, 162 deg). Stall and NPC flip reset are unproven |
| M3 | Ground handling: throttle curve, 23 m/s cap, supersonic, powerslide, wall drive, landing, ground attitude | partial | Drive at 17.5-20 m/s proven earlier. Run `20261126_014657`: 3,726 grounded samples with max \|pitch_rate_local\| and \|roll_rate_local\| of 0.000 and max tilt 0.00 deg under throttle and reverse. Run `20261126_014117`: jump lands with `up_dot 1.0000`, `wheel_mask 15`, zero penetration. Run `20261126_013852`: hard landing plus wall ram, zero penetration events, zero resting penetration. Run `20261126_014423`: a 90-degree roll landing touches down on the chassis (`wheel_mask 0`), never reports a tilted rest, and holds 0.005 m resting overlap. Powerslide effect still unproven |
| M4 | Ball: roll-down, wall/ceiling bounce, car-ball impulse curve, 50/50 convergence | partial | Speed cap 60 m/s, spin cap 66 rad/s, floor restitution 0.6, spin-dependent bounce, and rest-height fix are proven in §9.0. Clean rolling drag, wall bounce isolation, car-ball impulse curve, 50/50 convergence, and dribble remain unproven (§20) |
| M5a | HUD: arena-only scoreboard, clock, phase, goal flash, boost meter, ball-cam indicator; debug readouts default off | partial | Run `20261127_080234`: `vehicle.hud hud_mode=arena`, `hud_speed=false`; command `hud_speed on` logged and the HUD reported `hud_speed=true`. Run `20261127_080258`: `arena.hud.snapshot` reports phase/score/clock. Goal flash still needs a scored goal; visual boost-meter placement is a human check |
| M5b | Camera and audio: one RL camera JSON, ball-cam/swivel, goal/touch cues | partial | Ball cam on/off/on recorded in run `20261125_233213` from the command surface; camera distance/height/FOV/pitch and audio are not implemented (§18.6-18.7) |
| M5c | Tick VFX and debug views: touch/boost/jump/dodge/powerslide markers, hitbox view, speed readout | not started | Spec §18.5, §18.8 |
| M6 | 1v1 versus an NPC: kickoff, goal, reset, score, timer, full match | partial | A full NPC-vs-NPC match is proven (run `20261126_200435`, 7 goals, 4-3, time limit). A human 1v1 against a non-probe opponent, and kickoff behavior, are unproven |
| M7 | 3v3 and SSL-level bots | not started | later, data-driven rosters |

Rules for the ladder:

- A mechanic with no journal proof is described as unproven, never as working.
- A proof names its run, build identity, and journal path.
- `runtime_proven` and `human_accepted` are separate claims. A journal event
  proves only its named path and measured fields. For new or reworked handling,
  do not advance the human acceptance gate until a person has driven it in the
  live game and accepted the result; automated regressions follow that baseline
  and do not replace continued live review.
- Work one user-visible behavior slice at a time. After each implementation
  pass, show the changed behavior for human review before opening another
  behavior slice, unless only gathering non-invasive evidence.
- New mode work extends an existing milestone or adds one. It does not create a
  parallel controller, physics, or ball path.
- The repeatable proofs live in `devscripts/scenarios/rocket_*_v1.json`
  (`rocket_input_rotation_v1`, `rocket_jump_airroll_v1`,
  `rocket_ballcam_v1`, `rocket_landing_flat_v1`, `rocket_landing_tilted_v1`,
  `rocket_ground_tilt_v1`, `rocket_airroll_dir_v1`,
  `rocket_no_underground_v1`). Their commands accept `local` as the vehicle id
  and resolve the seated vehicle, so a scenario never depends on a spawn slot.
- `event_field_all_at_most` / `event_field_all_at_least` assertions require every
  matching sample to satisfy the bound (and at least one sample to exist), which
  is how "the car never pitched while grounded" is expressed.

## 1. Scope

Vehicle Arena is a mode on top of the shared vehicle library. It owns:

- the arena match phases and team rules,
- the ball,
- goal volumes,
- scoring and results,
- arena-specific HUD and reset behavior.

It does not own vehicle suspension, tires, drivetrain, collision, or
replication. Those remain in `docs/specs/vehicles/vehicles.md` and the shared
physical-object owners.

## 2. Core loop

Two teams drive cars in a walled arena. A ball starts at the arena center. Teams
push, hit, or carry the ball toward the opposing goal. A goal scores for the
attacking team, resets the ball, and returns cars to their kickoff positions.
The match ends at the configured score or time limit.

The first playable milestone is one stable, authored arena, one physical ball,
two teams, kickoff, goals, scoring, resets, and a score/timer HUD. Vehicle
mounted weapons, NPC drivers, primitive vehicle construction, live map editing,
and generated arena modules follow this focused mode. Existing player-held
weapons remain a separate sandbox/custom-rule option, not a default arena rule.

## 3. Arena and goal data

Arena data belongs to the map and mode configuration, not vehicle code:

- arena bounds and walls use authored map geometry,
- goal volumes are authored zones with a team owner, center, half-extents or
  radius, facing direction, and enabled flag,
- the Map Editor shows each goal's actual scoring volume as a selectable,
  editable overlay, including team, center, half-extents/radius, facing, and
  enabled state. The overlay edits this same authored goal record; it does not
  create a second visual-only volume or alter arena mesh collision,
- kickoff positions are authored spawn points with a team tag,
- the ball spawn is an authored point or the arena center fallback.

A goal counts when the authoritative ball center crosses the goal plane or
enters the goal volume on the scoring tick. Visual goal geometry may be larger
than the scoring volume; the scoring volume is the authority.

## 4. Ball

- The ball is one dynamic shared `PhysicalEntity` with a stable network id.
- Physics use the shared mass, collision, restitution, friction, and impulse
  path. A sphere may be tessellated for triangle collision; it must not get a
  mode-only collision solver.
- The server owns ball motion, goal detection, and reset.
- Clients receive spawn/despawn/state through the shared physical-entity
  replication path.
- Ball mass, radius, restitution, and drag are mode or map data.
- A goal reset returns the ball to its spawn with zero velocity and no residual
  contact or sleep state.

## 5. Cars in the arena

- Cars use shared vehicle templates and the shared fixed-tick simulation.
- Car mass, suspension, grip, acceleration, and top speed come from templates.
- The source-backed engine comparison and shared collision architecture contract
  are in `docs/specs/vehicles/rocketsim-parity.md` §1b. Read it before changing
  the vehicle, crate, ball, or character contact paths.
- Boost, jump, air control, and the arcade control profile are selected through
  mode/template data on the shared vehicle input and physics owners. They do
  not introduce an arena-only car controller.
- Car contact uses the shared physical contact path. The client may predict its
  immediate car-ball response; the server confirms the authoritative ball
  state and scoring under the networking contract.
- The chassis, ball, and crates use the shared `PhysicalEntity` world body
  integration/contact-response owner where their shape pairs overlap. Their
  narrow-phase tests may differ by shape, but they must feed consistent contact
  conventions and common response rules. Vehicle suspension rays query that
  same authoritative map geometry and apply suspension/tire forces to the
  chassis; they are not physical wheel colliders or a second chassis solver.
  Do not add a separate vehicle-world penetration push or impulse response.
  Required reference reading and the exact shared-world/query contract are in
  `docs/specs/vehicles/rocketsim-parity.md` §1b.
- A player entering the arena spawns into a vehicle, not on foot. The server
  seats an active player in the nearest free authored team vehicle and selects
  the arena profile's automatic transmission/engine-on defaults. This reuses the
  shared seat and vehicle owners; it is not a mode-only vehicle solver.
- An unseated actor that touches the ball uses the shared actor-to-entity push
  path. `arena.ball.contact` records the actor, ball network id, tick,
  pre/post-contact velocity, contact point, and normal.
- The first NPC slice is one human versus one NPC-driven car. The NPC car uses
  the same `VehicleInput` surface and shared vehicle tick as a human driver; it
  is not a separate vehicle solver. Later 2v2/3v3 rosters remain data-driven.
- Human playtesting must accept steering response, recovery, boost, jump, and
  aerial control. The reference table below guides tuning but does not replace
  the recorded playtest decision.
- Car destruction and vehicle-mounted weapons are not required for the first
  playable arena.

## 6. Match lifecycle

The mode uses the shared gamemode lifecycle:

`WAITING -> INTERMISSION -> COUNTDOWN -> GO -> ACTIVE -> RESULTS -> INTERMISSION`

The mode declares:

- team names and capacities,
- score goal,
- time limit and timeout outcome,
- countdown and intermission seconds,
- kickoff layout and spawn assignment,
- overtime or tie behavior when decided,
- whether the match resets the ball and cars on each goal.

A goal during the final active tick still counts if the server accepts it before
the phase transition, matching the shared score-limit ordering rule.

## 7. Scoring and HUD

- The server is the only scoring authority.
- A goal event records tick, scoring team, scorer when known, ball position,
  goal id, and the score before/after.
- Own goals score for the opposing team.
- The HUD shows both team scores, authoritative active timer, goal
  flash/reason, and match phase, following the shared
  [Objective and Round HUD contract](objective-hud.md).
- Killfeed-style goal text may use the shared killfeed/presentation owner, but
  scoring data remains mode state.
- Results show the winner, final score, and reason (`score`, `time`, or
  `forfeit`).

## 8. Networking acceptance

- Two clients can complete the full match and receive the same authoritative
  match phase, score, timer, goal, and reset state.
- Both clients predict their local car control; car-ball contact prediction is
  reconciled to the server result without applying a confirmed impulse twice.
- Contested 50/50 hits converge to the same confirmed ball outcome on both
  clients. Test with simultaneous opposing approaches and compare first-contact
  tick, contact point, pre-contact velocities, predicted result, and correction.
- Clients agree on ball position within the established physical-entity
  interpolation tolerance after reconciliation.
- A goal is confirmed once by the server; clients do not score locally.
- The same client is never awarded two goals for one crossing.
- Car contact with the ball produces the same visible outcome on all clients.
- A late or duplicate state packet cannot reverse a confirmed goal or score.
- A missing ball or goal definition fails closed with a diagnostic; it does not
  invent a default scoring zone.

## 9. Reference tuning

### 9.0 Ball measurement record (2026-11-26)

Ball behaviour is measured, not felt. The ball owner exposes a test surface so a
run can be reproduced without a human:

- `ball_set <x> <y> <z> [vx vy vz]` places the arena ball with a velocity. It is
  server-authoritative: a client-side placement is overwritten, so the command
  belongs on the server (a dev launch mode may pass it as a startup command).
- `ball_status` logs `arena.ball.status` on request.
- `arena.ball.state` samples position, velocity, linear and angular speed at
  10 Hz; `arena.ball.contact` and `arena.ball.extra_impulse` record the
  pre/post contact velocities and the added impulse.

Each row below is filled from a run and compared with §9.1. Empty cells are
unmeasured, not "fine".

| Behaviour | Scenario | Reference | Measured | Delta |
|---|---|---|---|---|
| Car→ball impulse, slow hit (~5 m/s) | `rocket_ball_hit_v1` | curve 0.65, Z 0.35 | | |
| Car→ball impulse, fast hit (~23 m/s) | `rocket_ball_hit_v1` | curve 0.55 | | |
| Ball roll-down on flat ground | clean-roll mode `74`, run `20261127_074605_01`, gen 786; prior mode `62` run `20261127_052258` | drag 0.03/s (0.9 m/s^2 at 30 m/s) | 2.9902 -> 2.2638 m/s over 9.185 s = **k 0.03030 /s**; angular 3.2769 -> 2.4809 = **k 0.03030 /s**; `omega / v = 1.0959 = 1/r`; z exactly 0.90250 | **matches**; prior 0.052 was wall-contaminated and included the 10 mm slop bounce |
| Ball spin during roll | run `20261127_052258` | angular speed consistent with rolling at `v/r` | ratio 0.95-0.98 at 1.08-3.20 m/s | rolling; old 6 rad/s cap no longer limits it |
| Ball resting height | clean-roll mode `74`, run `20261127_074605_01`, gen 786 | radius 0.9125 m -> centre at 0.9125 above the floor | centre `0.90250` with floor top `-0.01` = **0.91250 above floor**; constant for 160 samples; prior 0.9093-0.9175 sawtooth gone | **exact**; no lift, no sawtooth |
| Floor rebound at 20 m/s | run `20261127_052258` | restitution 0.6 | -13.95 -> +8.37, -8.17 -> +4.90, -4.84 -> +2.90 m/s | matches 0.6 |
| Wall rebound at 20 m/s | `rocket_ball_bounce_v1` | restitution 0.6 | 0.6 configured; not isolated | unmeasured |
| Ball speed cap | any | 60 m/s | 60 m/s (proven earlier) | 0 |
| Ball spin cap | any | 65.7 rad/s is rolling at the 60 m/s cap | 66 rad/s | raised from 6 so the ball can roll instead of slide |
| 50/50 convergence | `rocket_ball_50_50_v1` | one authoritative result | | |
| Dribble carry | `rocket_ball_dribble_v1` | friction 2.0, restitution 0.0 | | |

2026-11-27 measurement note: the 2026-11-26 "inscribed tessellation"
explanation for the 0.10 m rest was wrong. Sphere entities used the shared
physical-entity 0.1 m rounded mesh shell; they now use analytic sphere-vs-world
contact. arena2 uses one solid floor/ceiling box because the 10 m tile seams
caught the rounded shell and launched the ball. The ball carries friction 0.35
and restitution 0.6 from arena1. The remaining drag excess is contact friction,
not the authored 0.03 drag. See
`docs/regressions/collisions/static-map-double-scale-REG-2026-11-27.md`.

### 9.0.1 Rolling contact model and clean-roll probe (2026-11-27)

The 0.052/s drag fit above was taken over a path that had already bounced off
walls and ramps, so it is not a clean rolling measurement. It also exposed a
real contact bug: the shared depenetration solver builds its target as
`penetration + slop` (10 mm), so every sphere contact lifted the ball by up to
10 mm. A rolling ball therefore fell, was teleported back up, and fed that
energy through the friction solve. `arena.ball.state` shows the cycle directly:
rest `z` oscillates `0.90933 -> 0.91750` and speed rises inside each cycle
(`0.70 -> 0.79 m/s`, run `20261127_052258`, while angular speed decays at the
authored 0.03/s).

The sphere contact path now:

- uses the authored collision radius with no added skin,
- passes zero correction slop (actors keep their 10 mm allowance),
- keeps the authored restitution 0.6 and friction 0.35,
- keeps one decay constant (`linearDamping = angularDamping = 0.03/s`).

`devscripts/dev-launch-modes.json` mode `74` is the clean probe: it starts the
ball at the arena centre at rest height with a pure rolling velocity and spin
(`v = 3 m/s`, `omega = v / r`), so the first 9 s never touch a wall. Acceptance
for the row below is a fitted late-roll `k` of `0.030 +/- 0.003 /s` over at least
6 s with no wall contact, plus a stable rest height (no `z` sawtooth) and
`|omega| = |v| / r` within 2 percent. The earlier contaminated fit is retained
as history, not as the acceptance value.

**Measured 2026-11-27, run `20261127_074605_01`, generation 786, mode 74:**
2.9902 -> 2.2638 m/s over 9.185 s gives `k = 0.03030 /s`; angular speed
3.2769 -> 2.4809 rad/s gives the same `0.03030 /s`; `omega / v = 1.0959`, exactly
`1 / 0.9125`; centre `z = 0.90250` with floor top `-0.01` is exactly one radius
above the floor and constant across all 160 samples. Acceptance met.

### 9.1 Rocket League reference baseline

This is a comparison baseline, not a claim that Epic published Rocket League's
physics constants. Epic's support page confirms six hitbox classes and says
cars share stats; numeric dimensions and physics values below come from
community extraction or reverse-engineered simulators. Treat those values as
starting evidence, not authoritative source code. The extracted database
identifies build `25914621`; its hitbox page says it was updated 2026-10-21 and
its physics page says 2026-11-04. Both pages were retrieved 2026-11-04.
RocketSim `main` was retrieved the same day but is not pinned to a commit. Keep
uncertain or conflicting values flagged until measured against the game.

Rocket League game distances are Unreal units (UU), with 100 UU = 1 m; retain
UU values when comparing curves and convert to SI for MiMITA's metre-based
vehicle templates. Speeds are UU/s. RocketSim notes that force/impulse values
use simulator-specific engine scales, so those raw numbers must not be copied
into MiMITA as Newtons. Confidence describes confidence in the cited reference
or transcription, not official endorsement.

| Behavior or parameter | Rocket League value | Units | Source/build | Confidence | MiMITA comparison |
|---|---|---|---|---|---|
| Body classes and shared stats | Six classes: Breakout, Dominus, Hybrid, Merc, Octane, Plank; cars share stats and differ by hitbox | Classes | [Epic support](https://www.epicgames.com/help/c-37599050/c-7261959845275/a20257614?lang=en-US), retrieved 2026-11-04 | High for published statement | This baseline selects Octane; MiMITA sedan is a separate template |
| Octane hitbox dimensions | 118.01 × 84.20 × 36.16 = 1.1801 × 0.8420 × 0.3616 | UU (cm) × m; length × width × height | [rl.source.gs hitboxes](https://rl.source.gs/hitboxes/), build 25914621, updated 2026-10-21; retrieved 2026-11-04 | Medium; extracted, not official | `car_sedan.json`: 5.0 × 3.0 × 1.0 m body dimensions; compare collision shape separately |
| Hitbox shape, orientation, and visual offset | A box; base Octane box sits 13.88 UU forward and 20.75 UU above car centre (0.1388 m, 0.2075 m); pitch angle not published | Shape; UU/m; degrees | [rl.source.gs Octane body](https://rl.source.gs/items/bodies/octane/), build 25914621, updated 2026-10-21; retrieved 2026-11-04 | Medium for reported offset; pitch unknown | MiMITA collision shape and offset need an explicit arena template measurement |
| Car mass and center of mass | Mass 180; center of mass not listed | Community mass units; COM unknown | [rl.source.gs](https://rl.source.gs/physics/), build 25914621, updated 2026-11-04 | Medium for mass; unknown COM | `car_sedan.json`: 2,600 kg, COM [0, 0, -0.35] m; units/mass are not directly equivalent |
| Speed caps | Car 2,300 (supersonic threshold 2,200); ball 6,000 | UU/s (23, 22, 60 m/s) | [rl.source.gs](https://rl.source.gs/physics/) and [RocketSim RLConst.h](https://github.com/ZealanL/RocketSim/blob/main/src/RLConst.h), retrieved 2026-11-04 | Medium-high, community extracted | Sedan target is 999 km/h (configuration cap is not evidence of achieved speed); measure arena car cap |
| Gravity and standard arena scale | Gravity Z −650; half extents X 4,096, Y 5,120 (excluding inner goal), height 2,048 | UU/s² (−6.5 m/s²); full field 81.92 × 102.4 m, height 20.48 m | [RocketSim RLConst.h](https://github.com/ZealanL/RocketSim/blob/main/src/RLConst.h), retrieved 2026-11-04 | Medium; simulator constants | MiMITA arena dimensions and gravity: not set by this mode spec; author map scale before comparison |
| Center of mass / suspension | COM unknown; travel 12, stiffness 500, compression damping 25, relaxation damping 40, max raise 2.5 | UU (0.12 m, 0.025 m max raise); engine-specific spring/damper values | [rl.source.gs](https://rl.source.gs/physics/) and [RocketSim RLConst.h](https://github.com/ZealanL/RocketSim/blob/main/src/RLConst.h), retrieved 2026-11-04 | Medium for reported values; units/model mapping uncertain | Sedan: COM −0.35 m; travel 0.18 m, spring 420,000 N/m, damper 22,000; tune only after matching mass and force scales |
| Wheel contact model | Simulator uses four raycast wheel contacts; exact retail game implementation is inferred | Contact model | [RocketSim RLConst.h](https://github.com/ZealanL/RocketSim/blob/main/src/RLConst.h) comments describe a Bullet raycast-vehicle analogue | Low-medium; reverse-engineered model | MiMITA uses cached wheel contact sweeps and analytic tire forces; compare measured contact behavior, not implementation labels |
| Throttle and brake | Drive torque 288,000; brake torque 10,500; drive-speed curve: −1,400→0.1, 0→1, 1,400→0.1; idle brake factor 0.15 | Simulator torque units; UU/s → normalized scale | [rl.source.gs driving values](https://rl.source.gs/physics/), build 25914621, updated 2026-11-04 | Medium; engine scales and curve interpolation are simulator-specific | MiMITA throttle/brake are drivetrain data in `car_sedan.json`; compare acceleration, coast-down, and stopping traces, not raw torque |
| Steering versus speed | Wheel angle curve: 0→35°, 500→20°, 1,000→11°, 1,500→6.25°, 1,750→5°, 3,000→2°; powerslide curve 0→25°, 2,500→7.5° | UU/s → degrees | [rl.source.gs driving curves](https://rl.source.gs/physics/), retrieved 2026-11-04 | Medium; extracted curves, interpolation details not specified | MiMITA steering uses `maxAngleDeg` and `speedFalloff`; compare sampled angle curve over the same speeds |
| Tire lateral and longitudinal grip | Lateral curve: input 0→1, 1→0.2. Handbrake lateral: 0→0.1; longitudinal: 0→0.5, 1→0.9. Without handbrake, longitudinal multiplier is 1 in RocketSim | Normalized curve input/output | [rl.source.gs](https://rl.source.gs/physics/) and [RocketSim Car.cpp](https://github.com/ZealanL/RocketSim/blob/main/src/Sim/Car/Car.cpp), retrieved 2026-11-04 | Medium-low; curve input interpretation is simulator-specific | Sedan uses `mu=2.0`, peak slip ratio 0.14, peak slip angle 0.11, friction circle; no direct scalar conversion. Compare force-versus-slip sweeps |
| Powerslide ramp and grip | Analog value 0–1; rises 5/s, falls 2/s. Blends steering toward handbrake curve; reduces lateral grip and changes longitudinal grip by its own curves | s⁻¹; normalized grip | [RocketSim RLConst.h](https://github.com/ZealanL/RocketSim/blob/main/src/RLConst.h) and [RocketSim Car.cpp](https://github.com/ZealanL/RocketSim/blob/main/src/Sim/Car/Car.cpp), retrieved 2026-11-04 | Medium; community reverse-engineered | MiMITA handbrake/tire behavior: no Rocket League baseline mapping yet; record input and slip/force response during drift tests |
| Jump and held-jump | Immediate impulse 52,500; sustained jump force 262,500 for at most 0.2 s; minimum hold 0.025 s | RocketSim engine impulse/force units; seconds | [rl.source.gs](https://rl.source.gs/physics/) and [RocketSim RLConst.h](https://github.com/ZealanL/RocketSim/blob/main/src/RLConst.h), retrieved 2026-11-04 | Medium for constants; simulator units | MiMITA jump parameters: unset for Vehicle Arena; compare jump height and velocity trace rather than raw force |
| Second jump / dodge window | Second-jump impulse 52,500; maximum delay 1.25 s after jump ends. Dodge torque time 0.65 s; input threshold 0.5 | Engine impulse units; s; normalized input | [rl.source.gs](https://rl.source.gs/physics/) and [RocketSim RLConst.h](https://github.com/ZealanL/RocketSim/blob/main/src/RLConst.h), retrieved 2026-11-04 | Medium; community reverse-engineered | MiMITA double-jump/dodge rules: unset for arena; measure valid window and impulse response |
| Boost amount, force, and drain | Capacity 100; standard spawn 33.3; consumption 33.3/s (3 s full tank); force 178,500 simulator units; ground acceleration 991.7, air 1,058.3 | Normalized points; simulator force units; UU/s² | [rl.source.gs](https://rl.source.gs/physics/) and [RocketSim RLConst.h](https://github.com/ZealanL/RocketSim/blob/main/src/RLConst.h), retrieved 2026-11-04 | Medium; community reverse-engineered | MiMITA boost: unset for arena; compare acceleration and depletion over a timed full-throttle run |
| Air control, damping, recovery | Pitch/yaw/roll torque 130/95/400; damping 30/20/50. Auto-recovery force 100, torque 80; other flip-over timing/impulse constants are listed in RocketSim | Simulator torque/damping units; seconds for timing | [rl.source.gs](https://rl.source.gs/physics/) and [RocketSim RLConst.h](https://github.com/ZealanL/RocketSim/blob/main/src/RLConst.h), retrieved 2026-11-04 | Medium-low; simulator constants and interpretation | MiMITA air control/recovery: unset for arena; compare angular acceleration, damping, and time to wheels-down |
| Ball visible and collision radius | Visual radius 95; Soccar collision radius 91.25 (rest height 93.15 includes mesh margin) | UU (0.95 m; 0.9125 m; 0.9315 m) | [rl.source.gs](https://rl.source.gs/physics/) and [RocketSim RLConst.h](https://github.com/ZealanL/RocketSim/blob/main/src/RLConst.h), retrieved 2026-11-04 | Medium; keep visual and collision radii distinct | MiMITA ball visual/collision radii: not specified; author separately and measure contact onset |
| Ball mass, friction, restitution, drag, and cap | Mass 30; max speed 6,000; RocketSim ball friction 0.35 and restitution 0.6; car-ball friction 2.0 and restitution 0.0; drag 0.03 | Community mass units; UU/s; engine coefficients | [rl.source.gs](https://rl.source.gs/physics/) and [RocketSim RLConst.h](https://github.com/ZealanL/RocketSim/blob/main/src/RLConst.h), retrieved 2026-11-04 | Medium-low; collision coefficient meanings differ by contact pair | MiMITA mode data has no selected ball values; compare roll-down, wall bounce, and car-ball contact separately |
| Car-to-ball impulse | Extra push forward scale 0.65, vertical scale 0.35, max relative speed 4,600; push factor curve: 0→0.65, 500→0.65, 1,400→0.60, 2,300→0.55, 4,600→0.30 | Normalized scale; UU/s | [rl.source.gs](https://rl.source.gs/physics/) and [RocketSim RLConst.h](https://github.com/ZealanL/RocketSim/blob/main/src/RLConst.h), retrieved 2026-11-04 | Medium; community extracted | MiMITA should retain ordinary shared contact; compare 50/50, centered hit, and off-center hit impulse/velocity outcomes |
| Kickoff/reset and match conditions | Soccar warmup 3 s, match 300 s; standard boost start 33.3/100. Car kickoff positions, ball initial state, and pad layout must be pinned to the chosen game build/map | Seconds; boost points; transforms/velocities unknown here | [rl.source.gs](https://rl.source.gs/physics/) and [RocketSim RLConst.h](https://github.com/ZealanL/RocketSim/blob/main/src/RLConst.h), retrieved 2026-11-04 | Medium for timers/boost; kickoff state needs measurement | MiMITA kickoff positions, reset delays, boost start, gravity, arena scale, and pad layout must be fixed in each comparison record |

Use a repeatable standard-Soccar comparison condition: identify the Octane
reference, simulator/source revision, map and arena scale, 60 Hz MiMITA fixed
tick, input sequence with timestamps, initial car/ball transforms and
velocities, boost amount, gravity, and reset state. RocketSim uses its own
simulation tick and engine scales; compare time-based outcomes and measured
trajectories, not raw per-tick impulses. Record the exact source URL and
retrieval date, source build/commit when known, MiMITA build identity, each
MiMITA parameter/deviation, and playtest outcome. For 50/50 tests, also record
contact point, approach velocities, and first-contact tick. Unknown or
conflicting fields remain `unknown` until measured; do not silently substitute
an estimate.

Officially published facts, extracted values, and community reverse-engineered
estimates must remain labeled as above. These values are tuning inputs, not
mode-specific physics branches. Arena tuning and 50/50 collision tests should
link their result to this baseline and state the deviation and playtest result.

## 10. Acceptance

1. A car can enter the arena and drive normally using the shared vehicle path.
2. The ball spawns, moves, collides with cars and walls, and resets after a goal.
3. A ball crossing the goal volume scores exactly once for the correct team.
4. Kickoff, score, timer, goal flash, resets, and results agree across two
   clients through a complete match.
5. A heavy and a light car produce visibly different ball contact without
   mode-specific physics code.
6. A contested 50/50 car-ball hit reconciles to one authoritative outcome on
   both clients, with no duplicate impulse or goal.
7. Replay playback preserves vehicle movement, ball contacts, goals, and match
   timing for the same compatible content.
8. Human playtesting accepts the arcade control feel; record control profile,
   tuning revision, build identity, playtest scenario, and outcome.
9. Missing arena data produces a visible diagnostic and no invented goal.
10. The mode remains coherent when a vehicle, the ball, or a client disconnects.

## 11. Arcade controls and boost (2026-11-05)

The mode selects a named data profile (`vehicle_profile`) from
`config/vehicle-profiles/`. The profile maps device inputs to the shared vehicle
input and physics owners; it does not add an arena-only car solver or an
`if (arena)` branch.

| Input | Ground | Air |
|---|---|---|
| `W` / `S` | throttle / brake-reverse | pitch forward / backward |
| `A` / `D` | steer left / right | roll left / right |
| `Left Shift` | powerslide, friction x 1/3 | hold to enable air roll |
| `Left Mouse` | boost | boost |
| `Right Mouse` | jump; after leaving a surface, next press is double jump/flip | same |
| `Space` | ball cam / car cam toggle | same |

ps4 contrller jorj 2026 12 03 1234 

r2 = throttle
l2 = brake/reverse

r1 = air roll + powerslide
l1 = boost

square = air roll left
circle = air roll right

left stick = steer and rotate car in air
right stick = look around camera

R3 stick in = look behind u 

triangle = ball cam/car cam switch 

free play mode:
left on d-pad = pass ball to me, further from ball = faster pass, closer = slower pass, predict my movement, pass to where i am gonna be, not where i am right now 

- Controls are car-relative, never camera-relative.
- The keyboard mapping in this table is data: each profile's `bindings` block in
  `config/vehicle-profiles/` maps the logical action to the key or mouse button,
  and the pad mapping lives in `config/input/gamepad.json`. The vehicle input
  path reads those two owners only; it never falls back to a hardcoded key, so a
  rebind always wins.
- Air control applies pitch, yaw, and roll torque from the profile `airControl`
  block. The horizontal stick is yaw; the free-air-roll modifier (Shift, or R1
  on the pad) remaps it to roll, and Square/Circle are directional air roll.
  Opposing yaw and roll cancel that axis immediately, which is the Rocket League
  stall.
- Diagonal air inputs combine; opposing inputs cancel that axis immediately while
  existing angular momentum damps.
- Air roll keeps angular momentum and decays with profile damping.
- The arena profile auto-starts the engine and uses automatic transmission.
- Boost is a separate meter from the engine turbo field. Its capacity,
  drain, and force are profile data. A full 100-point tank drains in 300 server
  ticks (5 s) at 60 Hz; this is a MiMITA choice, not the 3 s comparison baseline.
- Wall driving on the legacy path uses a data-driven adhesion force on
  near-vertical contacts and slides slowly under gravity. Ceiling contacts do not
  adhere, so gravity pulls the car off. **Exception:** a profile with
  `"rocketsimModel": true` follows the creator contract in
  `docs/specs/vehicles/rocketsim-parity.md` §1a instead: support comes from wheel
  contact and carried momentum, permanent adhesion/glue force is not allowed, so
  wall and ceiling support is brief unless momentum sustains it.
- Chassis contact uses shared restitution. Wheel-to-ball contact is much weaker
  than chassis-to-ball contact but still counts as a wheel surface for flip
  resets.
- A jump or flip reset requires all four wheels to touch any surface, including
  the ball.

### 11.1 Boost pads

Boost pads are authored map data, not mode code:

```json
"boost_pads": [
  { "id": "pad_big_1", "kind": "big", "position": [0,0,0],
    "radius": 2.0, "rechargeTicks": 600, "enabled": true },
  { "id": "pad_small_1", "kind": "small", "position": [10,0,0],
    "radius": 1.0, "rechargeTicks": 240, "enabled": true }
]
```

- A small pad adds 12 boost, clamped to the profile maximum.
- A big pad sets boost to the profile maximum.
- Pads use cooldown timers and are visible in the world with a recharge timer.
- A pad is drawn as one sphere, never a text label. The visible radius is
  small **0.5 m** and big **1.0 m**, independent of the authored pickup
  `radius`; the sphere centre sits one visual radius above the authored
  position so it rests on the floor.
- Pickup distance is the visible radius plus 0.6 m, so a car collects the pad
  it visibly drives over instead of grabbing from metres outside the sphere.
- A depleted pad is grey and carries a world-anchored countdown above the
  sphere. The server sends depleted pad state at 10 Hz; the client counts the
  remaining seconds down locally between packets so the display is monotonic.
  `BoostPadStatePacket` carries 64 entries because arena2 authors 34 pads.
- The server owns pad availability; clients may predict pickup and reconcile.
- Client prediction: the local predicted car grants **12** (small) or the
  profile maximum (big) on the entry edge, marks the pad locally depleted so it
  greys immediately with a countdown, and logs `arena.boostpad.predicted`. The
  server's 10 Hz pad packet reconciles the cooldown. The predicted car owns its
  boost meter; server vehicle snapshots do not overwrite it, so boost drains
  normally after a pickup.
- Pad collection is logged as `arena.boostpad.collected` with pad id, kind,
  boost before/after, and tick.

**Measured 2026-11-28, generation 834, run `20261128_212813`:** `pad_small_0`
collected; the client logged `arena.boostpad.state` index 6 with 4.00 s
remaining, which is the state that draws the grey sphere and countdown. The same
run logged `vehicle.penetration 0` and `vehicle.out_of_world 0`. Generation 833
run `20261128_211911` collected two small pads and landed with `wheel_mask 15`,
`up_dot 1.0`, and zero penetration. A big-pad pickup and a human visual glance
at the spheres/timers are still unmeasured.

### 11.2 Device backends and trigger conventions (2026-12-03)

The same logical trigger has two observed wire conventions. They must not be
guessed from live input.

| Backend | Detection | Axes | Released | Pressed | Normalization |
|---|---|---|---:|---:|---|
| GLFW standard mapping | `standard_mapping=true`, device id >= 0 | 4/5 | -1.0 or 0.0 | +1.0 | resolved once: signed `(raw + 1) / 2` or axis01 `raw` |
| Raw DualShock 4 HID | device id -2, `hidDs4Parse` | 4/5 | 0.0 | 1.0 | `clamp(raw, 0, 1)` |

- `rest` is the released value. Latch it only while the trigger is released;
  never update it from a live pressed sample.
- Raw DS4 HID always uses `axis01`. A GLFW standard mapping may pass the
  documented -1..1 trigger through, but some mappings (observed on a Bluetooth
  DS4) pass the raw 0..1 axis. Resolve the standard convention once per
  controller from the released extreme of axes 4/5 (the lower of the two is
  released, so one held trigger cannot hide it) and never revise it from live
  travel. If both triggers are pressed at selection, report 0 until one is
  released rather than guessing.
- Keep backend selection and calibration sticky for the same physical
  controller. A raw-HID/GLFW flip must not learn a new rest or blank throttle.
  Switch backends only after sustained read failure.
- Use deadzone 0.02, upperDeadzone 0.85, and a release snap at <= 0.03.
  `deadzone`, `upperDeadzone`, `triggerReleaseSnap`, and
  `triggerCalibrationFrames` are loaded from `config/input/gamepad.json`; C++
  holds only the backend-to-convention choice.
- `input.gamepad.state` must log backend, raw axes 4/5, latched rest, hi/lo,
  and normalized throttle/brake at least once per second.
- A released pad must log `throttle=0` and `brake=0`; a full R2/L2 press must
  log `1.0` for that channel.
- Regression evidence: run `20261203_173022` raw HID axis 5 reached 1.0 while
  normalized throttle stayed 0.0; run `20261203_170530_01` logged raw axes 0.0
  with throttle=brake=0.5783132314682007. Run `20261203_194029` (generation
  992) showed the same GLFW-standard 0.578 pair before the raw-HID backend
  took over, which is why the standard convention is resolved from a released
  sample instead of assumed signed. The detail record is
  `docs/regressions/vehicles/vehicle-trigger-calibration-REG-2026-12-03.md`.

### 11.3 Control ownership and coverage (2026-12-03)

Every logical control must name its binding owner, its runtime consumer, and a
proof event. A text match is a candidate consumer, not proof that the correct
owner was reached.

| Control group | Binding owner | Intended runtime consumer | Proof |
|---|---|---|---|
| throttle, brake, reverse | vehicle profile + `config/input/gamepad.json` | `VehicleSystem::readLocalInput` | `vehicle.input.local` |
| steer, pitch, yaw, roll | vehicle profile + `gamepad.json` | `VehicleSystem::readLocalInput` | `vehicle.input.local` |
| jump, boost, powerslide, air roll | vehicle profile + `gamepad.json` | `VehicleSystem` jump/boost/air-control path | `vehicle.input.local` |
| ball cam | vehicle profile + `gamepad.json` | `pollLocalBallCam` | `vehicle.ballcam` |
| R3 look behind | `gamepad.json` | `src/engine/engine-tick-camera.cpp` | `vehicle.camera.applied` |
| right-stick swivel | `gamepad.json` + `config/cameras/vehicle-camera.json` | `src/engine/engine-tick-camera.cpp` | `vehicle.camera.applied` |
| D-pad left freeplay pass | `gamepad.json` button 14 | `VehicleSystem::pollLocalPass` -> `requestArenaBallPass` | `vehicle.ballpass.request`, `arena.ball.pass` |

- The generic coverage contract is
  `docs/specs/dev-loop/search-and-reference-coverage.md`.
- Run `python devscripts/check-control-coverage.py` after changing a binding,
  action, or consumer. It must report every item as consumed or as a declared
  known gap with an issue id.
- The freeplay pass reuses the existing server predictive throw; the client
  owns only the press edge and request.
- Before saying a control is missing, follow the search record in the coverage
  spec: recursive search over `src`, `config`, and `docs`, plus a positive
  control. R3 is camera-owned; throttle is vehicle-owned.

### 11.4 Focus and capture (2026-12-03)

- Local visible freeplay uses `capture_mode="always"` so clicking another
  window does not silently kill the car. The shared config default stays
  `"focused"`; launch mode 60 sets `MIMITA_INPUT_CAPTURE=always` for that run
  only, so networked clients are unchanged.
- Networked clients keep `capture_mode="focused"`, but must show a visible
  `INPUT MUTED - click the game window` state and log
  `input.gamepad.muted` / `input.gamepad.resumed`.
- Focus loss must zero the axes and not leave a stuck throttle, but the muted
  state must be visible before the player thinks the controller is broken.

### 11.5 Vehicle freeplay spawn and seat contract (2026-12-03)

- In `vehicle_arena` and `vehicle_freeplay` the server spawns the pilot at an
  enabled arena kickoff (the car spawn), offset beside the authored car and
  ground-settled. The generic map spawnpoint/probe path must never return a
  point above the map `bounds_max.z`; `rl_arena` previously spawned the pilot at
  `z=23.52` with a `z_max` of `21.75`, which looped dead/respawn.
- Freeplay seats the pilot once per life. The first Active spawn auto-seats
  into the nearest free car; after an exit the pilot stays on foot until F is
  pressed near a car or a new life begins. Match modes keep normal auto-seat.
- F is the vehicle in/out key. On foot it enters the nearest car inside that
  vehicle's configured interaction radius; seated it exits, and the exit is
  not undone by auto-seat.
- `va_car_spawn` spawns one authoritative `octane_rl` (or the map's enabled car
  template) at the nearest free arena kickoff, with no driver and no team. It
  marks the requester's seat policy consumed so F, not auto-seat, enters the
  new car. The runtime spawn is replicated by the existing vehicle spawn event.
- The isolated mode-60 test path must reach an Active, seated car that emits
  `vehicle.input.local`; a run that only connects is not a playable test.
- Mode 60 sets `MIMITA_NPC_NAV_PREWARM=0` as a test-scoped workaround for the
  startup stall tracked by `issue-285dfe0720b5`. The default prewarm behavior is
  unchanged in every other mode; remove the override when the root cause is
  fixed.
- The enter/exit prompt default is profile data: `exitPrompt` in the vehicle
  profile (`true` for `rl_soccar_freeplay`). The console
  `vehicle_exit_prompt on|off` still overrides it for the session. F works
  whether or not the prompt is visible.
- `vehicle.prompt.state` logs why the prompt is visible or hidden (no target,
  off screen, camera too far) and `vehicle.seat.key` / `vehicle.interaction.enter`
  / `vehicle.seat.request.*` / `vehicle.seat.server_enter` trace every F
  enter/exit attempt so a silent popup or failed entry is attributable.

## 12. Arena authoring (2026-11-05)

Arena geometry, ball spawn, goals, kickoffs, and boost pads are authored through
the map editor into `config/maps/<mapId>.json`. Blender is not required.

- Blocks carry a `shape`. `box` is the rectangle primitive; `profile`,
  `cylinder`, `cone`, `sphere` and `wedge` are curved primitives. One tessellator
  feeds render and collision, so the visible surface and the physics surface are
  the same triangles (`src/map/map-authored-geometry.cpp`).
- `profile` is the measured geometry primitive: a 2D polyline in the plane
  perpendicular to `profile_axis`, extruded along `size[profile_axis]`. A curved
  wall ramp is 8 or 9 measured points, not an invented radius. Points are in
  metres relative to the block position. `profile_flip` reverses the winding, and
  the normal is auto-oriented toward the playfield.
- `cylinder` (radius, `arc_degrees`, `convex`, `segments`) covers fillets, post
  rounding and the goal back. `cone` (`radius_top`), `sphere` (dome) and `wedge`
  cover tapered transitions, caps and plain ramps.
- Editor: `mapeditor add block [id] [shape]`, `block_shape <shape>`,
  `block_profile <u1> <v1> <u2> <v2> ...`, and
  `block_shape_param <arc|segments|convex|axis|radius_top|flip> <value>`.
- There is no Bezier path/ribbon/tube implementation. An earlier version of this
  section claimed one; the maps in the repository only ever used boxes.
- Curves are tessellated into the shared triangle collision mesh; there is no
  analytic quarter-sphere collider.
- Optional `mapeditor bake_glb` writes a derived `assets/maps/<mapId>.glb`.
  The JSON remains authoritative.
- Missing ball spawn or goal data fails closed with a diagnostic and never
  creates a default scoring zone.
- The arena map must expose at least one world spawn point (the kickoff marker
  is the first implementation). The shared match runtime rotates away from a
  map with no spawn points; that rotation must not silently replace `arena1`.
- Launching the mode must verify the effective `map=arena1`,
  `mode=vehicle_arena`, `gamemode=vehicle_arena`, `weapon_set=1`, and
  `npcs=0`. A mismatch is a launch-identity failure, not a playable arena
  session.

## 12a. arena2 (2026-11-26): generated from the measured Rocket League mesh

`config/maps/arena2.json` is generated by `devscripts/gen-arena2.py` from
`assets/maps/rl/pitch.obj`, the standard Soccar collision mesh (4,384 vertices,
8,028 triangles, Unreal units). The reference record is
`config/reference/arena2-geometry.json`; every value is labelled DOCUMENTED,
MEASURED, DERIVED or ESTIMATED, and the mesh itself is never shipped or loaded.

Plan dimensions are **documented** (81.92 x 102.40 m, ceiling 20.48 m, 45 degree
corner cuts with `|x|+|y| = 80.64`, goal mouth 17.8551 x 6.42775, goal depth
8.80, net back at 60.00). Curvature is **measured** from the mesh:

| Profile | Measured points (metres, inward offset u from the wall plane, z) |
|---|---|
| Lower ramp | (-2.560, 0.000) (-2.044, 0.052) (-1.564, 0.201) (-1.129, 0.438) (-0.750, 0.750) (-0.438, 1.129) (-0.201, 1.564) (-0.052, 2.044) (0.000, 3.550) |
| Upper ramp | (-6.243, 20.440) (-4.089, 20.376) (-3.128, 20.077) (-2.259, 19.605) (-1.501, 18.979) (-0.875, 18.221) (-0.403, 17.352) (-0.104, 16.391) |

The lower ramp starts 2.56 m inside the wall plane, so the flat floor is
inscribed; the upper ramp spans 6.14 m horizontally from y = 34.72 to the wall,
which is why the ceiling curve matters for wall and ceiling play. Both ramps are
`profile` blocks on every straight wall and every diagonal corner, with the ramp
stopped at the goal mouth (no ramp across the opening).

Floor and ceiling are tiled at 10 m rather than one field-sized slab: a single
quad pair dropped the ball through the floor (run `20261126_231000`, ball resting
at z = -1.31).

2026-11-27 wall gap fix: `gen-arena2.py` built the straight long walls with span
`2*corner_plane - 2*half_length = 58.88 m`, which ended at `x=±29.44` while the
corner walls begin at `x≈±39.99`. That left a ~10 m opening on each long wall;
the ball escaped through it at `x≈30, y≈-40.9` at only ~7 m/s (runs
`20261127_080709`, `20261127_080920`). The span is now the playfield corner cut,
`2*(corner_plane - half_width) = 79.36 m`, so the long wall reaches the corner.

The arena declares materials per surface (`grass` floor, `wallv2` walls,
`wallv4` ceiling and goal) with tints above 1, because arena1's blocks had
`material: ""` and rendered untextured. arena1 now declares `grass`, `wallv2` and
`wallv4` as well.

## 13. Arena events (2026-11-05)

```text
arena.config.loaded
arena.ball.spawned
arena.ball.contact
arena.goal.detected
arena.goal.reset
arena.boostpad.collected
arena.boostpad.predicted
arena.prediction.divergence
arena.presentation.goal_flash
arena.presentation.vfx
arena.hud.snapshot
arena.freeplay.throw
arena.ball.pass
arena.ball.render
vehicle.npc.kickoff
vehicle.npc.recover
vehicle.camera.applied
vehicle.jump
vehicle.jump.double
vehicle.surface.reset
vehicle.boost
vehicle.powerslide
vehicle.airroll
vehicle.ballcam
vehicle.landing
vehicle.attitude
vehicle.aircontrol.mismatch
vehicle.penetration
vehicle.rest
vehicle.rest.tilted
vehicle.settle
vehicle.settle.roll
vehicle.infboost
vehicle.render.local
vehicle.jitter
```

Diagnostics are categorized, bounded, and rate-limited where they can repeat.

Arena test commands:

- `va_infboost [1|0]` keeps the seated car's boost at the profile maximum on
  the client and server and logs `vehicle.infboost`.
- `va_ball_pass` throws the authored arena ball at the caller's car: horizontal
  aim, ballistic lift at the chassis, side spin, and speed rising with distance
  (capped at 45 m/s). It logs `arena.ball.pass` with distance, speed, lift, and
  spin.

Landing and orientation proofs read these fields:

- `vehicle.landing` carries `up_dot_world_up`, `tilt_deg`, `wheel_mask`,
  `wheels_contact`, `settled_on_wheels`, `impact_speed_mps`, `impact_vz`,
  `angular_speed`, `pitch_rate_local`, `roll_rate_local`, and
  `max_penetration_m` at the touchdown tick. A flat landing is
  `up_dot_world_up > 0.97` with `wheel_mask` at its full value.
- `vehicle.attitude` is a 10 Hz sample of `grounded`, `wheel_mask`,
  `up_dot_world_up`, `tilt_deg`, `pitch_rate_local`, `yaw_rate_local`,
  `roll_rate_local`, the decoded `pitch_input`/`yaw_input`/`roll_input`, and
  `max_penetration_m`. `yaw_rate_local` and `roll_rate_local` are signed so
  positive is always the driver's right, which makes "intent sign equals
  rotation sign" a direct assertion.
- `roll_meaningful`/`yaw_meaningful` gate that comparison to samples where the
  input and the response are both significant and the other axis is quiet.
  `vehicle.aircontrol.mismatch` fires when a meaningful sample disagrees, so
  its absence plus a meaningful sample proves the direction contract.
- `vehicle.penetration` carries `max_penetration_m` from the contact solver for
  the car's real collision shape. A compressed suspension is not penetration.
- `vehicle.rest.tilted` is emitted instead of `vehicle.rest` when a body sleeps
  out of the upright band; the vehicle never sleeps while tilted, so any
  occurrence is a regression.

## 14. Historical RL ground-attitude proposal (2026-11-26; not active for `rocketsimModel`)

This older proposal is retained for history only. The active Rocket League
handling contract is `docs/specs/vehicles/rocketsim-parity.md` §1a: gravity and
momentum govern support, recovery comes from the accepted input/contact path,
and vehicle-only attitude correction is not a target. Do not tune the RL model
to the rules below.

A Rocket League car is rigid on the ground. Tyre and suspension forces are
applied at the contact patch, which produces weight-transfer pitch and roll that
the real game does not have; that also let a car freeze on a corner. The
profile's `ground.attitude` block owns the rule:

- `attitudeLock` (default false, enabled by the Rocket League profiles): while
  all four wheels are grounded, not flipping, and not resting on the ball, the
  chassis keeps only its yaw rate and its up axis follows the averaged wheel
  contact normal at `alignRateDegPerSecond`. It is skipped when the car is not
  roughly upright, so a torso pose is never snapped back.
- No other code pitches or rolls a grounded car. The old per-wheel angular
  damping is gone; only vertical bounce damping remains for a four-wheel stance.
- A body may not sleep while `up.z <= 0.90`, so a half-finished tip can always
  finish instead of being recorded as a resting pose.
- The collision box is the car's whole envelope and its bottom face is the
  wheel contact plane (`collisionCenter` in the vehicle template), so the
  wheels cannot sit below the surface at rest and the wheel mesh follows
  suspension travel instead of sinking into geometry.

### 14.1 Historical settle and collision proposal (2026-11-28; not active RL acceptance)

- The client-predicted chassis copies the full vehicle template (mass, density,
  centre of mass, friction, restitution, damping, angular cap, rolling
  resistance, and sleep thresholds) through one helper shared by the server
  spawn, the client mirror, and the local prediction switch.
- A chassis may sleep only when `|up.z| >= cos(10 degrees)` (0.985): wheels or
  roof. An in-between pose never sleeps.
- At `speed <= 0.5 m/s` on a support, an in-between chassis rolls toward
  wheels (`up.z >= 0`) or roof (`up.z < 0`); the righting is throttle
  independent and resets the sleep timer.
- World restitution for the chassis is 0. Car-ball contact still uses the
  ball's 0.6 restitution and the shared car-to-ball impulse curve.
- `vehicle.rest.tilted` is emitted only for a true in-between rest; a roof rest
  is `vehicle.rest`.
- While an upright car (`up.z > 0.7`) has wheels on a floor-like surface,
  upward-normal chassis contacts are filtered from the shared contact solve.
  The wheel suspension owns floor/slope support; the chassis box keeps wall,
  ceiling, corner, and belly contacts. On a wall or inverted corner seam the
  box keeps every contact, so it cannot be pushed under the surface. This
  removes the double-support oscillation on slopes without weakening corner
  collision.
- The arena floor is `z = 0`. Arena containment treats `p.z < 0` as out of the
  field even when `x`/`y` are inside the playfield, and projects the car to a
  safe `z = 0.35` with non-downward velocity. The void kill plane remains a
  separate lower authority. Kickoff and `va_car_reset`/`va_spawn` resets use the
  same 0.35 m chassis-centre clearance so the wheels are never born inside the
  floor slab.
- The grounded attitude lock follows a low-passed wheel support normal owned by
  the vehicle system's external surface-filter map, not the raw per-tick average. Wheel
  normals are low-passed and only hard-reset on a real surface change. A raw
  normal step above ~20 degrees logs a bounded `vehicle.jitter` sample.
- `jitter_probe <seconds>` samples interpolation, actor, vehicle chassis,
  camera, and HUD; `jitter.vehicle`/`jitter.camera` in `jitter.window` and
  `jitter.verdict` are the slope/wall smoothness evidence.

## 15. Presentation preferences (2026-11-26)

Three local-seat presentation elements are console-toggled and **disabled by
default**. Defaults are written once at startup as `vehicle.preferences`
(`hud_speed=false`, `hud_car_assist=false`, `vehicle_exit_prompt=false`,
`exit_key=F`) so a missing element is explained by the journal instead of looking
broken.

| Preference | Command | Default | Effect when on |
|---|---|---|---|
| Speed / rpm readout | `hud_speed on\|off` (no argument toggles) | off | Draws `43 km/h   1234 rpm` |
| Engine / gear / diff readout | `hud_car_assist on\|off` (no argument toggles) | off | Draws `ENGINE ON/OFF  AUTO/MANUAL  GEAR n  DIFF x` above the speed line |
| Enter/exit vehicle prompt | `vehicle_exit_prompt on\|off` (no argument toggles) | profile `exitPrompt` (freeplay `true`) | Shows the `enter seat` / `exit vehicle` prompt |

- **F enters the nearest car when on foot and exits when seated**, independently
  of the prompt. It logs `vehicle.seat.key` with the action, distance, and
  prompt state so the behaviour is visible.
- Each change logs `vehicle.preference` with the preference name, the new value,
  and the compiled default.
- Turning a preference on is presentation only; it never gates driving,
  possession, or the exit action.

## 16. Ground steering, dodge and match evidence (2026-11-26)

### 16.1 Grounded steering owns the yaw rate

Historical for `rocketsimModel` profiles (2026-12-02): this 2026-11-26
scripted-yaw rule belongs to the legacy arcade path. The Rocket League model
derives yaw from lateral friction at the contact patch
(`docs/specs/vehicles/rocketsim-parity.md` §5.2), and the active handling
contract is §1a. Generic non-RL profiles may still use the rule below.

A car cannot rotate in place. While a car is grounded and upright, the steering
input sets the yaw rate directly:

```text
targetYawRate = steer * ground.maxYawRateRadPerSecond
                * clamp(speed / 1.5, 0, 1)
yawRate += clamp(targetYawRate - yawRate, -ground.yawAccelRadPerSecond2 * dt, ...)
```

- `ground.maxYawRateRadPerSecond` (default 3.4) and
  `ground.yawAccelRadPerSecond2` (default 14) live in the vehicle profile.
- Rocket League's turn rate is roughly constant with speed, so full rate is
  reached at 1.5 m/s rather than a long ramp.
- Residual rates below 0.02 rad/s are zeroed: a parked car does not creep.
- Before this, contact friction decided the yaw and integrated a tiny
  asymmetric ground torque into **4 degrees of drift while parked** and **225
  degrees of curve over 9 s while driving** (measured log `slip_deg 0.08`). A
  straight drive now holds `yaw_deg = 0.00` from `x = -39` to `x = +32`
  (run `20261126_190324`).
- The lateral-velocity bleed is skipped while powersliding: the slide is the
  point of a powerslide.

### 16.2 Normal grip versus powerslide grip

`bodyFriction` 0.65 and `bodyWallFriction` 0.30 are normal driving. Powerslide
remains `powerslide.gripScale` 0.10. The previously slippery feel is now the
powerslide feel; ordinary driving grips.

### 16.3 Dodge is a full turn, and cancelling stops the turn

- The dodge's angular limit is the profile `flip.maxAngularVelocity`, and the
  vehicle template's `maxAngularSpeed` must be at least as large (24). The
  template clamp used to cap every dodge at 5.5 rad/s (about 205 degrees).
- Flip torque stops once `flipRotationRad` reaches 2*pi, so a dodge is 360
  degrees every time: `rocket_dodge_360_v1`, `rotation_deg_total = 359.85`,
  `cancelled = false`.
- Pushing the stick opposite the dodge direction cancels it. Cancelling removes
  the flip-axis angular velocity, not just the torque, so the body stops
  rotating instead of coasting: `rocket_dodge_cancel_v1`,
  `cancelled = true`, rotation stops at 162 degrees.
- `vehicle.flip` reports `rotation_deg_total`, `cancelled`, `flip_limit`,
  `air_limit` and `flip_seconds`, so a future clamp regression is attributable.

### 16.4 Match clock and goal attribution

`config/gamemodes/vehicle_arena.json` owns `time_limit_seconds: 300`. The limit
is enforced and observed:

```text
arena.match.clock        every 30 s and at the limit
arena.match.over         reason = time_limit | score_limit, winner_team, scores
arena.goal.detected      goal_id, goal_team, scoring_team, scorer_vehicle_id,
                         scorer_team, scorer_driver_id, match_seconds,
                         remaining_seconds, server_tick, scores
arena.goal.received      client observation of the same score change:
                         score_a, score_b, server_tick, client_tick
```

- `match_seconds` and `remaining_seconds` are match-relative, not process-relative.
- A goal is a ball that **touches** the goal volume: the test subtracts the ball
  radius, because the ball's centre stops one radius short of the back net. A
  centre-only test let a shot into the net rest 0.6 m outside the volume and
  score nothing.
- The scorer is the car that **last touched** the ball
  (`PhysicalEntity.lastTouchedVehicleNetworkId`, set by the entity pair
  contact), not the car nearest the goal line when the ball arrives.
- `arena.match.over` with `reason = time_limit` ends the match: the higher score
  wins, and a goal after the whistle does not count or change the score.

Full run `20261126_185723` (mode 66, `MIMITA_ARENA_BOT_VS_BOT=1`): clock 0 to
300.0 s, five goals from both bots, final 3-2, `arena.match.over`
`reason = time_limit` at `server_tick` 18974, and all five score changes
observed by the client with `client_tick`. Twelve landings, all twelve on the
wheels, zero `vehicle.rest.tilted`.

### 16.5 The ball keeps rolling

The ball has **one** decay constant. `angularDamping` used to be 0.4/s while
travel decayed at `linearDamping` 0.03/s; contact friction converted the missing
spin into a 0.25 m/s^2 linear drag and a 3.6 m/s roll died in 14 s. Spin and
travel now decay together at the ball's own drag constant.

### 16.6 Bot controller (probe only)

`MIMITA_ARENA_BOT_VS_BOT` seats a second bot on the other team so two NPCs play
each other with no human. The controller aims at a point **behind** the ball
relative to the opponent goal, reverses toward a target that is behind it, and
reverses out of geometry when it has throttle applied but is not moving. It is a
probe: it is how the 1v1 evidence is produced, not a production AI.

## 17. Aerial play, saves and probe evidence (2026-11-26)

### 17.1 The aerial program

`MIMITA_ARENA_BOT_VS_BOT` also drives an aerial: when a ball is above the car
(> 2.0 m, or > 1.1 m while defending) within 18 m and the bot has boost, it

1. plants the car and jumps (`vehicle.jump`, `jump_count = 1`),
2. points the nose at the ball with a **body-rate** controller and boosts
   (`vehicle.boost` with the car airborne),
3. air-rolls on the climb while the ball is still more than 10 m away
   (`vehicle.airroll`),
4. dodges through the ball inside the double-jump window (`vehicle.dodge`).

An attacking aerial only starts from **behind** the ball relative to the target
goal; flying at it from the goal side headed the ball into the bot's own net.

### 17.2 Aerial goal evidence

Launch mode 67 (`MIMITA_ARENA_BALL_KICK="0,0,0,42,0,5"`) places the ball at 5 m
over the orange goal. One run, `20261126_195128`:

| time | event | field |
|---|---|---|
| 0.28 s | `vehicle.npc.aerial` | phase start, `ball_height_m = 5.0` |
| 0.28 s | `vehicle.jump` | `jump_count = 1` |
| 0.49 s | `vehicle.boost` + `vehicle.airroll` | airborne boost, roll |
| 0.74 s | `vehicle.dodge` | the NPC dodged |
| 0.93 s | `arena.ball.contact` | car touched the ball |
| 1.79 s | `arena.goal.detected` | `aerial = true`, `scorer_ball_height_m = 2.74`, `scorer_vehicle_id = 2`, `scorer_team = 0`, `server_tick = 98` |

`arena.goal.detected` gains `aerial` and `scorer_ball_height_m`; the aerial flag
is taken from the ball height at the scoring touch
(`PhysicalEntity.lastTouchedHeightM`).

### 17.3 Aerial save evidence

A save is computed from real state, never declared: the ball's previous velocity
must point at the toucher's own goal at more than 5 m/s, the ball must be within
16 m of that goal, and the touch must turn it away (dot to the goal below 0.35).
`arena.save` carries the goal, team, vehicle, speed before and after, distance,
both dots, the touch height and `aerial`.

Launch mode 68 (`MIMITA_ARENA_BALL_KICK="8,0,0,36,0,3"`) lobs a shot at the
orange goal. Run `20261126_194927`:

```text
arena.save goal_id=orange_goal team=1 vehicle_id=2
           ball_speed_before_mps=8.34 ball_speed_after_mps=7.05
           distance_to_goal_m=12.53 aimed_at_goal=0.93 still_at_goal=-0.55
           ball_height_m=2.58 aerial=true
```

The ball was turned from aimed-at-goal (0.93) to heading away (-0.55) by a car
whose touch happened 2.58 m above the floor.

### 17.4 Spin changes the bounce (measured)

`ball_set` and `MIMITA_ARENA_BALL_KICK` accept a spin
(`ball_set <x> <y> <z> [vx vy vz [wx wy wz]]`; the probe takes three, six or
nine values). Dropping the ball straight down with opposite spin about y:

| run | spin about y | bounce velocity |
|---|---|---|
| `20261126_201529` (mode 69) | +60 rad/s | (+0.62, +0.59, 11.53) |
| `20261126_201615` (mode 70) | -60 rad/s | (-0.62, -0.59, 11.53) |

Same vertical rebound, mirrored horizontal deflection: spin changes the bounce
direction.

Re-confirmed 2026-11-27 on generation 786 after the exact-radius/zero-slop
sphere change. Mode 69 run `20261127_074747` and mode 70 run `20261127_074833`
both start with a -8.67 m/s vertical impact and rebound at +5.47 m/s
(restitution 0.63). Horizontal deflection is exactly mirrored: `+5.10` and
`-5.10` m/s. The contact change did not remove the spin response.

### 17.5 Roof or wheels, proven by the fuzz probe

Historical probe result (2026-11-26; not current RL acceptance): this predates the
2026-12-01 creator contract, does not prove that recovery comes from player
input/contact, and is not authorization for automatic righting. The active target
is `docs/specs/vehicles/rocketsim-parity.md` §1a.

Launch mode 65 (`MIMITA_VEHICLE_FUZZ=7`) throws the car with random velocity and
spin every few seconds; `vehicle.fuzz.report` classifies each settle just before
the next kick. `rocket_settle_fuzz_v1` (run `20261126_201305`) passes:

```text
kicks=55 wheels_landings=52 tilted_rests=0 worst_settled_up_dot=1.0
settled_up_dot=0.99999 settled_wheel_mask=15
```

A body thrown onto a corner or its side always finished on all four wheels. No
scripted righting rule is involved; the low centre of mass does it.

### 17.6 The probe bot is not a production AI

It exists to produce evidence. It aims at a point behind the ball, reverses when
the target is behind it, reverses out when it has throttle applied without
moving, self-rights with air control when its up axis is off vertical, and
aerials as described above. Its team comes from the car it actually occupies
(`VehicleState::origin` is the zero vector before the first tick), so a bot never
attacks its own goal.

Full 5-minute bot-vs-bot run `20261126_200435` on generation 729: clock 0 to
300.0 s, 7 goals, final 4-3, `arena.match.over reason=time_limit`
`winner_team=0` at `server_tick` 19047, all 7 score changes observed by the
client with `client_tick`, 23 aerials, 2 dodges, 91 air rolls, 34 landings with
28 on wheels and 0 tilted rests.

### 17.7 Historical settling proposal (2026-11-27; not active RL acceptance)

The rules and values below were an earlier RocketSim-derived proposal. They
are preserved as implementation history only and do not override the creator
contract in `docs/specs/vehicles/rocketsim-parity.md` §1a. In particular, its
auto-roll, auto-flip, sticky-force and no-input side-rest rules are not current
requirements; do not add or tune vehicle-only forces to satisfy them.

A body is **settled** when its speed is below 0.5 m/s and its angular speed is
below 0.5 rad/s. Wheels (`up_dot_world_up > 0.95` with the full wheel mask) and
roof (`up_dot_world_up < -0.90`) are the only accepted settled poses. A body may
not sleep in any other pose; sleep is gated by the accepted-pose test, not by
`up.z <= 0.90`.

The mode uses the RocketSim model, not a scripted righting rule:

- **Auto-roll** runs only while throttle is applied and the car has partial wheel
  contact (1-3 wheels) or chassis contact. It uses the contact normal, not world
  up:
  - `groundUp = normalize(sum grounded wheel contact normals)` or the body
    contact normal,
  - force `-groundUp * autoRollForceMps2 * mass * dt` (`1.0 m/s^2`),
  - torque toward wheels about the two surface-relative axes
    (`autoRollAngularAccel`, 7.68 rad/s^2).
  It is not triggered by boost alone, matching Rocket League.
- **Auto-flip** runs when jump is pressed while touching a floor-like surface
  (`normal.z > 0.7071`) with `|roll| > 2.8 rad`:
  - impulse `-up * 2.0 m/s`,
  - forward-axis torque `50 rad/s^2` for `0.4 s` scaled by `|roll| / pi`.
- **Sticky force** runs when any wheel contacts:
  - `scale = 0.5`, plus `1 - |upwards.z|` when throttle or forward speed is
    present (up to `1.5 g` into a wall/ceiling),
  - impulse `upwards * scale * gravity * mass * dt`.
- **Non-sticky wheel friction**: with no throttle, tire friction is scaled by
  `0.1` on a wall, `0.5` at 45 degrees, `1.0` on the floor, so roof/wall sliding
  does not catch.
- **Body friction** is the Rocket League car-world value `0.3`, restitution
  `0.3`. Tire grip remains in the separate tire model.
- **Boost** always acts along the car's local forward axis, independent of
  orientation, so upside-down boost thrusts forward.

The old manual righting impulse is retained in code but disabled in the RL
profiles (`settle.manualRightingEnabled=false`). A guaranteed no-input
side/front/back rest correction is a later option, not current behaviour; Rocket
League itself allows a no-input side rest.

The fuzz probe kicks with random velocity, random spin, random roll/pitch/yaw,
random dodge (jump then second jump), random boost on/off, and a late random
throttle window so auto-roll has input after landing. It classifies only after a
supported settle has held for 0.5 s (30 updates). Acceptance with throttle:
`side_rests == 0`, `nose_rests == 0`, `tail_rests == 0`, `tilted_rests == 0`,
`wheels_landings + roof_rests == kicks`, and every escape is logged.

`vehicle.fuzz.report` carries `wheels_landings`, `roof_rests`, `side_rests`,
`nose_rests`, `tail_rests`, `tilted_rests`, `worst_settled_up_dot`, and
`escapes`. `vehicle.drop.fuzz` records `boost_on`, `throttle_on`,
`jump_at_tick`, and `dodge_at_tick`.

## 18. Presentation contract (2026-11-27)

Presentation is a client-only consumer of replicated state and authoritative
events. It never decides a goal, score, boost amount, or contact outcome.

### 18.1 One arena HUD, debug off by default

- While a local player is seated in `vehicle_arena`, the arena HUD replaces the
  combat HUD. Health, ammo, crosshair, hitmarker, damage numbers, killfeed, and
  the generic `Speed: n m/s` line are not drawn. The same rule applies to
  `vehicle_freeplay`, which is the practice surface for the mode.
- The arena HUD reads one client snapshot: phase, score A/B, match start tick,
  server tick, time limit, goal value, local team, boost charge, ball-cam state.
- Layout and strings live in `config/gui/gamemode-meta-gui.json` under a
  `vehicle_arena` section. The generic overlay owner draws it; a second score
  model is not allowed. A missing section is a visible HUD failure, not a reason
  to invent a default scoreboard.
- Debug readouts are console commands and default off. The km/h + rpm line is
  controlled by `hud_speed on|off` (no argument toggles), default **off**. The
  engine/gear line remains `hud_car_assist`, also default off (§15).
- Every toggle writes `vehicle.preference` with the name, new value, and compiled
  default.

### 18.2 Scoreboard, clock, phase, goal flash

- Top centre: `BLUE 0 - 0 ORANGE` from the mode's ordered team names, with the
  left team matching the blue goal owner.
- Under it: the authoritative match clock in `MM:SS`, counting down from
  `time_limit_seconds`. It freezes at 0 and never runs backwards. It is derived
  from `serverTick - matchStartTick`, not from a local wall clock.
- Phase banner: `INTERMISSION`, `GET READY`, `GO!`, `ACTIVE`, `MATCH OVER`.
  Countdown is the generic `countdownText` path.
- Goal flash: a client-observed score change shows the scoring team's name and
  the new score for 2.0 s. It is deduplicated by `(duelId, serverTick, scoreA,
  scoreB)` so a duplicated packet cannot flash twice. It logs
  `arena.presentation.goal_flash` with the observed score and client tick.
- Results: winner, final score, and `reason` from `arena.match.over`.

### 18.3 Boost meter and ball cam

- Boost is a gauge, not text: a circular/segmented meter in the bottom-right
  screen corner, with the numeric value inside it. It reads replicated
  `boostCharge / profile.boost.max`.
- Empty, normal, and full states are visually distinct. A full meter does not
  pulse forever; it marks full once.
- Ball cam has a small icon next to the meter (`BALL CAM` / `CAR CAM`), driven by
  the replicated `ballCam` flag. The pad toggle remains the input owner.
- Neither element is drawn on foot or when the local player is not seated.

### 18.4 World presentation

- Boost pads: authored pad position, kind (small/big), radius, and availability.
  Ready pads are bright; recharging pads are dim and show the remaining fraction.
  Pad availability is server-owned and replicated; the client may predict a
  local pickup for immediate feedback but reconciles to the server mask.
- Nametags: reuse the existing player-nameplate owner, projected at the car body.
  They show the driver name and team colour, never a health bar.
- Goal volumes are authored and match the scoring volume; the visual net may be
  larger. A missing goal or ball definition fails closed with a diagnostic.

### 18.5 Tick VFX

All markers are one-tick, alpha 0.5, presentation-only, and rate-limited per
source. They are consumed from a replicated presentation event (sequence-numbered,
exactly once) or a local vehicle-state transition; a client-only proximity guess
is not used for ball contact.

| Cue | Colour | Size / anchor | Source |
|---|---|---|---|
| Ball touch | red | 0.1 m at contact point | `arena.ball.contact` (server) |
| Boost | yellow | 0.3 m at exhaust | local `vehicle.boost` transition |
| Powerslide | dark purple | 0.3 m under the car | local `vehicle.powerslide` transition |
| Dodge | bright pink | 0.3 m at car centre | `vehicle.flip` / `vehicle.dodge` |
| Jump | turquoise | 0.3 m above the roof | `vehicle.jump` |

The server event packet carries `kind`, `tick`, `vehicle_id`, `team`, `point`,
and a monotonically increasing `serial`. The client drops a serial it has
already rendered and never replays an old serial after reconnect.

### 18.6 Camera

One file, `config/cameras/vehicle-camera.json`, owns the vehicle camera. Combat
camera settings do not apply while seated in the arena. Values use Rocket League
units converted to metres/degrees:

| Setting | Value |
|---|---|
| Distance | 2.20 m |
| Height | 0.90 m |
| Pitch | -7 deg |
| FOV | 110 deg |
| Stiffness | 1.0 (0.0-1.0, see below) |
| Swivel speed | 10.0 (scaled to deg/s in the file) |
| Transition speed | 10.0 |
| Ball-cam snap | 0.5 |
| Look-behind | 180 deg |

**Stiffness semantics (Rocket League).** Stiffness is the trailing distance the
camera allows behind the rigid chase pose at the profile top speed, measured in
Octane body lengths (1.18 m each):

| Stiffness | Extra trailing at 23 m/s | Behaviour |
|---|---|---|
| 0.0 | 7.08 m (6 car lengths) | Loose, maximum lag |
| 0.5 | 3.54 m (3 car lengths) | Half lag |
| 1.0 | 0 m | 1:1, no trailing lag, no sway/jitter |

The implementation is a first-order follow of the chase target with time
constant `tau = (1 - stiffness) * stiffnessLagMaxM / topSpeedMps`, so the
steady-state extra distance is `speed * tau`. `stiffnessLagMaxM` is 6 x 1.18 m =
7.08 m and `topSpeedMps` is 23.0 from `rl_soccar.json`. Collision push is kept
rigid so the stiffness value owns all lag and 1.0 cannot acquire a hidden spring.
A jump larger than 20 m (respawn, teleport, replay seek) snaps the follow target.
`vehicle.camera.follow` samples every 3 s with the effective `stiffness`,
`lag_tau_s`, `speed_mps`, `extra_distance_m`, and `expected_extra_m`.

The camera path applies these values for the local seated vehicle only. It logs
`vehicle.camera.applied` once per load with every effective value. Ball cam eases
toward the ball; car cam follows momentum, not the nose. Swivel returns to
centre when the stick is released.

### 18.7 Audio

- Goal: a short whistle/explosion cue, once per confirmed goal.
- Ball touch: impact volume and pitch scale with relative speed, rate-limited to
  one cue per 100 ms per pair.
- Boost, jump, dodge, powerslide: reuse the vehicle audio owner; do not create a
  second engine/RPM scheduler.
- All cues are client-side. A missing asset logs once and disables that cue; it
  never blocks gameplay.

### 18.8 Debug views

- `hud_speed on|off`: km/h + rpm line, default off.
- `hud_car_assist on|off`: engine/mode/gear/diff line, default off.
- `vehicle_hitbox [on|off]`: per-face colours front red, back blue, right green,
  left yellow, top white, bottom magenta, plus a forward arrow. Local vehicle
  only, default off.
- Debug views never change the collision shape or the physics tick.

## 19. NPC opponents (2026-11-27)

The probe bot in §16.6/§17 is an evidence tool. An opponent must be able to
finish a 1v1 against a human without the probe's reverse-into-geometry escape
being its main strategy.

### 19.1 Ladder

| Step | Behaviour | Acceptance |
|---|---|---|
| N1 | Kickoff: drive to the ball from the authored kickoff point, hit it toward the opponent goal | `vehicle.npc.kickoff` with a first touch inside 2.5 s of GO |
| N2 | Ground rotation: attack from the ball side facing the opponent goal, recover to the own half when the ball is behind | 3 minutes of 1v1, no own-goal from a goal-side approach, zero stuck ticks over 2 s |
| N3 | Closed-loop aerial: target position + target velocity + brake, not nose-at-target | `rocket_aerial_arrive_v1`, final distance to the target < 1.0 m, vertical overshoot < 1.5 m |
| N4 | Freestyle reset: pop, track above the ball, four-wheel touch, dodge at goal | `vehicle.flip.reset` from an NPC, then `arena.goal.detected` with `freestyle=true` |

Freestyle progress 2026-11-27: the tracking phase now holds the jump for six
ticks, starts only from the ground, applies the aerial 0.25 boost floor, and
self-right no longer overwrites the freestyle input. Run `20261127_081833` on
generation 794 reaches car `z = 2.18` against a ball at `z = 1.18` (target above
the ball was ~2.16) and logs `vehicle.boost` during the climb. It still ends
`landed` with zero resets: the remaining gap is the reset/descent controller, not
the climb.
| N5 | Defense: meet a shot from the goal side, do not fly through the ball into the net | `arena.save` from an NPC, own-goal rate below 10 percent in a 5-minute run |

### 19.2 Controller rules

- The NPC uses the same `VehicleInput` surface as a human. No second vehicle
  solver.
- Aerial control is a position/velocity controller: compute the desired velocity
  from `(target - position) / timeToArrive`, clamp it, compute the body-rate error
  from the velocity error, and brake when closing fast. The old nose-at-target
  law overshot to 7 m above a 1 m ball (`issue-1ffbfffaefa0`).
- Aerials only start from behind the ball relative to the target goal. Starting
  from the goal side is an own-goal path.
- The NPC may reverse out of geometry only after it has throttle applied and has
  not moved for 45 ticks, and it must log `vehicle.npc.recover` with the reason.
- Team identity comes from the occupied car's `communityTeams` entry, never from
  spawn order.

### 19.3 Roster

1v1 is the first opponent slice. 2v2/3v3 remain data-driven rosters that reuse the
same controller; no per-slot AI code.

## 20. Physics parity matrix (2026-11-27)

Each row is a scenario and an acceptance value. A build is not evidence; the
named scenario's journal is. Values are compared with the §9.1 baseline and the
deviation is recorded.

| # | Scenario | Measurement | Acceptance |
|---|---|---|---|
| P1 | `rocket_ball_roll_v1` (mode 74, clean roll) | fitted late-roll `k` over >= 6 s, no wall contact | 0.030 +/- 0.003 /s |
| P2 | `rocket_ball_rest_v1` | rest centre height and z stability | radius +/- 2 mm, no sawtooth > 1 mm |
| P3 | `rocket_ball_bounce_v1` | floor and wall rebound at 20 m/s | restitution 0.6 +/- 0.05 on each surface |
| P4 | `rocket_ball_50_50_v1` | opposing cars, simultaneous approach | one authoritative first-contact tick and one ball outcome on both clients |
| P5 | `rocket_ball_hit_v1` | car-to-ball impulse at ~5 and ~23 m/s | follows the 0.65 -> 0.55 push curve, no double impulse |
| P6 | `rocket_ball_dribble_v1` | ball carried on the car roof | ball stays within 0.5 m of the roof for 1.5 s at > 8 m/s |
| P7 | mode 73 cruise | throttle + boost for 60 s on arena2 | no jitter, no fall-out-of-world, only wheels/roof settlements |
| P8 | `rocket_settle_fuzz_v1` | 55 random kicks | `side_rests == 0`, wheels landings dominate |

Rules:

- One decay constant for the ball: linear and angular damping are both the
  authored 0.03/s. Contact friction may not add rolling drag.
- The sphere contact uses the authored radius and zero positional slop. The
  shared depenetration solver's `penetration + slop` target is an actor rule and
  must not lift a sphere.
- A 50/50 is resolved by the server; the client never applies a confirmed
  impulse twice.
- Re-measure every row after a contact, ball, or vehicle-physics change and
  append the run ID. A stale row is unproven.

Diagnostic status (2026-12-02): the P1–P8 rows are measurement targets, not
creator-approved handling gates. In particular P7/P8's "no jitter" and
`side_rests == 0` results are proposed limits that must be reviewed with the
creator before enforcement, per `docs/specs/vehicles/rocketsim-parity.md` §1a
and §8. Automated rows follow repeated creator acceptance; they do not establish
novel handling on their own.

## 21. Free play and command surface (2026-11-27)

- Mode 60 is free play on the launch mode's arena map (`rl_arena` for the
  dev-loop freeplay mode). D-pad left throws the ball at the local car:
  `speed = clamp(12 + 0.35 * distance, 12, 50)`, aimed at the car's nose. It logs
  `arena.freeplay.throw` with the distance, speed, and tick.
- `va_car_spawn` spawns one driverless, teamless arena car at the nearest free
  kickoff so a carless pilot can press F and drive. It logs
  `vehicle.server.spawned` with `authored_id="va_car_spawn"`.
- `ball_set <x> <y> <z> [vx vy vz [wx wy wz]]` is server-authoritative. A
  client-side placement is overwritten; the command belongs on the server.
- `ball_status` logs one `arena.ball.status` sample on request.
- `hud_speed on|off`, `hud_car_assist on|off`, `vehicle_hitbox on|off`,
  `vehicle_cam_reload`, and `vehicle_profile` are presentation/configuration
  commands. None changes the physics tick.
- The free-play HUD is the arena HUD without score/clock (no match) plus the
  boost meter and ball-cam indicator.

## 22. Evidence ledger (2026-11-27)

| Area | Scenario / run | Required evidence | State |
|---|---|---|---|
| Ball clean roll | mode 74 | `arena.ball.state`, fitted `k` | pending build |
| Ball rest | mode 74 | `arena.ball.state` z stability | pending build |
| Spin bounce | modes 69/70 | mirrored horizontal deflection | proven (prior build) |
| Dodge 360 | `rocket_dodge_360_v1` | `rotation_deg_total`, `cancelled` | proven |
| Landing | `rocket_landing_flat_v1` | `up_dot`, `wheel_mask`, penetration | proven |
| Settle fuzz | mode 65 runs `20261127_165709`, `20261127_171939`, `20261127_180452`, `20261127_185140` | `side_rests`, `wheels_landings`, `upright_partial_rests` | proven with throttle recovery: gen 805 run `20261127_185140` 51/51 kicks on wheels, side/nose/tail/tilted 0, upright_partial 0, worst settled up_dot 1.0. Run `20261127_180452` found the one real rest (up_dot 0.399) that motivated the 2 s throttle recovery window. |
| NPC vs NPC | mode 66 | clock, goals, `arena.match.over` | proven (prior build) |
| NPC aerial | mode 67 | jump, boost, air roll, dodge, aerial goal | proven (prior build) |
| NPC freestyle | mode 72 run `20261127_081833`, gen 794 | `vehicle.flip.reset`, freestyle goal | partial: car reaches `z=2.18` above a `z=1.18` ball and boosts, but ends landed with 0 resets |
| Arena HUD | mode 60 run `20261127_080234`; mode 67 run `20261127_080258` | `vehicle.hud hud_mode=arena`, `arena.hud.snapshot` with phase/score/clock | HUD active and scoreboard data present; goal flash pending a scored goal |
| Speed/rpm default | mode 60 run `20261127_080234` | `vehicle.preferences hud_speed=false`; `vehicle.preference` on command; `vehicle.hud hud_speed=true` after | proven |
| Camera | mode 60 run `20261127_182931` (stiffness 1.0); mode 65 run `20261127_183456` (stiffness 0.0) | `vehicle.camera.follow`: `lag_tau_s`, `speed_mps`, `extra_distance_m`, `expected_extra_m` | 1.0 proven: lag_tau 0.0 and extra 0.000 m at 11-12 m/s. 0.0 proven: lag_tau 0.3078 s, extra 1.29 m at 4.23 m/s (expected 1.30). 0.5 has the measured tau 0.1539 s but still needs a moving sample. |
| Client car netcode | mode 60 run `20261128_073416` (gen 812); two-client run `20261128_080510` (gen 814) | `vehicle.prediction.enabled`, `vehicle.pose.accepted` (`source=input`), client-02 `vehicle.pose.relayed` | local ownership + no snaps proven; remote relay proven on client-02 (17+ relayed samples, owner player 1, speed 17.56 m/s) |
| Ball cam | mode 60 run `20261128_073416` | `vehicle.camera.ballcam` `ball_found=true`, `ball_network_id=1` | proven |
| Vehicle proximity fade | mode 60 run `20261128_074000`, gen 813 | `camera.proximity_fade.world` only before the seat, none after | proven off while seated |
| Wall containment | mode 65 run `20261128_081709`, gen 816; gen 817 fuzz | `vehicle.out_of_world` | 0 clamps over 17 kicks; wall band flush at 4.55, invisible backstops, containment only beyond 43/53 |
| Landing stability | mode 65 run `20261128_084634`, gen 817 | `vehicle.fuzz.report`, `vehicle.autoroll` | 16/16 kicks on wheels, 0 tilted; auto-roll gated to the roof; damping 1900 and 3 cm chassis clearance |
| Boost pads / axes | gen 819 (user visual) | pad orbs, grey recharge timer, boost trail, axis arrows | implementation + packet; pending user visual confirmation |
| Tick VFX | mode 60 | one event per cue, rate limit | not started |

## 23. Historical boost-only wall/ceiling loop proposal (2026-11-29; not an active requirement)

This earlier loop goal is retained for history/instrumentation only. Its
boost-only roof-first climb, randomized heading, and 60-second pass limits were
not reaffirmed by the creator. The current behavior contract is
`docs/specs/vehicles/rocketsim-parity.md` §1a; do not tune implementation to
this old proposal.

The Rocket League car must be able to hold **boost only** (no throttle) and
loop indefinitely: cross the field, climb any wall, drive onto the arena
ceiling on the wheels, fall off naturally, land on the car's roof, keep
boosting roof-down, climb the opposite wall **roof-first**, and repeat.

- Randomization: a ±10° heading change every 300–900 ticks (5–15 s), only
  after wall/ceiling contact; no randomization during the approach.
- The roof-first climb is a required outcome of the base model; **no
  dedicated boost-tangent, contact-redirect or roof-drive rule** may be added.
- Proof: one 60 s continuous boost run with **≥ 2 full loops**, loop period
  ≤ 20 s, supersonic speed on straights, no stopping, no jitter, no
  out-of-world, no random/unexplained collisions, and every client correction
  named.
- The full model contract, good/bad events and numeric bounds are in
  the historical loop entry in `docs/specs/vehicles/rocketsim-parity.md` §10c.
  This is not a current mode-level acceptance gate.

## Related specifications

- [Vehicles](../vehicles/vehicles.md)
- [Gamemodes](gamemodes.md)
- [Objective and round HUD](objective-hud.md)
- [Moving physical objects](../moving-physical-objects/moving-physical-objects.md)
- [Networking](../networking/networking.md)
- [Replay](../replay/replay.md)
- [Destructible World](../destructible-world/destructible-world.md)

## Bot matchups and freestyle target — 2026-11-28

> “1v1 me vs npc”
>
> “3v3 me with npcs vs npcs all elite ssl level”
>
> “1v1 vs freestyle bot”
>
> “maube import rlbot ssl bot ? into this idk”

Interpretation: the desired practice set includes human-versus-NPC 1v1, a human plus two NPC teammates against a three-NPC team, and a separate 1v1 against a high-skill freestyle opponent. “Elite SSL level” and “most flashiest bot ever” describe the aspirational quality bar, not demonstrated current ability or a measurable rank mapping. Acceptance should compare repeatable match outcomes and authored freestyle maneuvers through the same `VehicleInput` control path used by players.

RLBot/SSL bot import is an investigation option only. First establish the native input, match, replay, and determinism contracts; then compare a versioned adapter/import path with a native NPC. Do not make an external bot runtime a prerequisite for ordinary arena play.

## Decision log

### 2026-12-08 — Rocket League boost-visual readability

Decision: tune the boost visual that is obscuring the arena toward alpha
0.2–0.3; the user first said 0.5, then suggested 0.2 or 0.3 because the
effect makes the world hard to see through. Verify in `rl_arena` which boost
visual (pad or effect) is meant before changing its owner. Keep available and
depleted states distinguishable, and preserve the underlying arena view.
Acceptance: a visible `rl_arena` review confirms the boost visual remains
recognizable while the arena geometry behind it is readable at the selected
alpha. This is a design target, not a verified visual result.
Evidence/context: `ctx-667268510dd9`; `issue-76c1a6c2ff82`.

### 2026-11-30 — Human-first Rocket League behavior baseline

Decision: use Rocket League references as hypotheses; have the human establish
and accept unfamiliar driving/collision behavior in live play before narrow
automated regression becomes the primary repeat check. Review one user-visible
behavior slice at a time. Keep `runtime_proven` separate from
`human_accepted`.
Rationale: passing event assertions have not established that throttle driving,
flat landings, wall adhesion, or recovery feel correct to the player.
Evidence/context: `ctx-ac600809297f`; `issue-e5a086b0a441`;
`docs/specs/vehicles/rocketsim-parity.md` §2b;
`docs/workflows/runtime-scenario-validation.md`.

### 2026-12-08 — Goal scoring volumes are visible and editable in the Map Editor

Decision: expose each authored Vehicle Arena goal scoring volume in the Map
Editor so the creator can see and edit the same team-owned center, dimensions,
facing, and enabled state used by server scoring. Save/reopen must preserve the
authored values, and the server must continue to score from that same record.
Good events: `map-editor.goal_volume.applied` identifies each visible goal
overlay and its authored values/revision; `map-editor.transform.committed` with
`kind=goal_volume` records an edit; after save/reopen, the values match the map
data; `arena.goal.detected` still proves scoring from the edited volume.
Bad events: an authored goal has no overlay, the overlay differs from the
scoring data, a rejected edit changes the map, or save/reopen changes goal
ownership or geometry. The exact round-trip check is equality of the persisted
goal fields and the reloaded fields for each goal id.
Rationale: the creator needs to inspect and adjust scoring geometry directly
instead of guessing its location from the visible net. Keep the net mesh and
the scoring volume distinct.
Evidence/context: `ctx-acaa88771f13`; `issue-76c1a6c2ff82`.


### 2026-12-02 — Rocket League legacy-rule status

Decision: mark the 2026-11-26 ground-attitude proposal, 2026-11-27 settling
proposal, and 2026-11-29 boost-only loop as historical for Rocket League
`rocketsimModel` profiles. The active target is
`docs/specs/vehicles/rocketsim-parity.md` §1a.
Rationale: the creator selected gravity/momentum support, throttle-driven roof
recovery, no boost-only righting, and avoidance of vehicle-only rules; the older
proposals conflict with those choices.
Evidence/context: `ctx-db6aa4a7aa3e`; `issue-e5a086b0a441`.

### 2026-12-03 - Controls freeze: explicit trigger convention and run-scoped capture

Decision: trigger normalization is selected from the active backend (raw DS4
HID 0..1, GLFW standard -1..1); no live "rest" is learned for either. The
keyboard/pad merge drops pad channels when the pad is disconnected or muted.
Local visible freeplay gets `MIMITA_INPUT_CAPTURE=always` from launch mode 60
only; the shared `gamepad.json` default stays `"focused"` for networked
clients.
Rationale: live rest tracking learned a pressed R2 as rest and collapsed held
throttle to 0; auto-convention guessing produced the inverse 0.578-at-rest bug.
A run-scoped override keeps network capture rules intact.
Evidence/context: `ctx-b733b693c201`; `ctx-dc1acbeeaece`;
`issue-4b39c4193cd7`; `issue-e5a086b0a441`; run `20261203_173022`.

### 2026-12-03 - Freeplay D-pad left reuses the predictive server pass

Decision: D-pad left (button 14) is `passBall`; the client owns only the press
edge and calls one shared `VehicleSystem::requestArenaBallPass`, which sends
the existing `va_ball_pass` server command. The server keeps leading the car's
velocity. A negative `vehicle_input` throttle is mapped to the brake channel so
reverse is injectable through the existing drivetrain clamp.
Rationale: one pass owner serves the terminal, pad, and tests; the predictive
throw already existed server-side.
Evidence/context: `ctx-b733b693c201`; `issue-e5a086b0a441`;
`docs/specs/gamemodes/vehicle-arena.md` section 21.

### 2026-12-03 - Freeplay spawn, seat-once, and va_car_spawn

Decision: vehicle-mode pilots spawn at the arena car kickoffs, not at generic
map probes. Freeplay auto-seats once per life and then F owns entering and
exiting; match modes keep auto-seat. `va_car_spawn` creates a driverless,
teamless car at the nearest free kickoff for the no-car case. The isolated
freeplay test path must reach a seated, input-producing car.
Rationale: run `20261203_194527` spawned the pilot above the `rl_arena`
ceiling and looped dead/respawn; run `20261203_194937` spawned alive but the
isolated client never sent `SpawnAck`, so auto-seat was gated out. The user
requires rl_arena, F in/out, and an agent-testable mode.
Evidence/context: `ctx-b733b693c201`; `issue-e5a086b0a441`;
`issue-5874787922c2`; runs `20261203_194527`, `20261203_194937`.

### 2026-12-03 - Controls frozen after runtime acceptance

Decision: freeze keyboard/controller controls as working on generation 1007
(run `20261203_220633`). Drive, reverse, steer, air axes, seat in/out, R3 and
right-stick swivel are accepted by the user. The freeplay enter/exit prompt is
on by default through the profile's `exitPrompt: true`, with the console toggle
as override; F works even when the prompt is hidden. Add prompt/seat tracing and
stop control changes here.
Rationale: the user confirmed driving and reverse and asked to keep this state.
Remaining ball position divergence is a physics/replica issue, not controls.
Evidence/context: `ctx-b733b693c201`; `issue-4b39c4193cd7`;
`issue-e5a086b0a441`; run `20261203_220633`.
