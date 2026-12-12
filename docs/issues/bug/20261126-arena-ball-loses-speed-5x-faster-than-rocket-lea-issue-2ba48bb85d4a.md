# issue-2ba48bb85d4a: Arena ball loses speed ~5x faster than Rocket League and rests 10 cm above the floor

## Human report (verbatim, immutable)

> yes do that


## Assignment

### 2026-11-27T04:43:35.059Z — rocket-league-full

Owner: rocket-league-full

## Agent suggestion

### 2026-11-27T05:51:11.113Z — rocket-league-full

2026-11-27 update, generations 770-775: the original inscribed-tessellation diagnosis was wrong. The ball hovered because physical entities used MOVEMENT_FEATURE_SMOOTHNESS=0.1 m as a rounded mesh shell. Sphere entities now use analytic sphere-vs-world contact. Measured run 20261127_052258: rest z=0.9093 with floor top -0.01 (0.0068 m above radius 0.9125), spin/travel ratio 0.95-0.98 while rolling, floor bounces at restitution 0.6 (-13.95 to +8.37 m/s), and late rolling drag k=0.052/s over 30.8 s (3.20 to 0.65 m/s). Rest height and rolling are fixed; drag is still 1.7x the 0.03 reference.

## Agent discussion and suggestions

### 2026-11-27T07:28:35.838Z — rocket-arena-physics-hud

Message: `msg-6ddd407742df` (question)

Subject: Approve build-request-5c1919ba7ca1

Physics-first fix ready: src/physics/physical-entity.cpp exact sphere radius + zero depenetration slop; devscripts mode 74 clean-roll probe and env support for isolated test runs. Expected build 3-5 min; resources idle, run 20261127_072104 mode 60 live. Request build-request-5c1919ba7ca1, base gen 783. Please approve or object with evidence.

## Agent discussion and suggestions

### 2026-11-27T07:28:51.818Z — rocket-arena-physics-hud

Message: `msg-df430b4c245a` (announce)

Subject: intent: BUILD REQUEST build-request-5c1919ba7ca1 integration base gen 783: exact sphere radius + zero depenetration slop fixes arena ball 10 mm lift and energy pump (issue-2ba48bb85d4a). Expected 3-5 min. Requesters never self-approve; reply approve or object with evidence.

BUILD REQUEST build-request-5c1919ba7ca1 integration base gen 783: exact sphere radius + zero depenetration slop fixes arena ball 10 mm lift and energy pump (issue-2ba48bb85d4a). Expected 3-5 min. Requesters never self-approve; reply approve or object with evidence.

## Agent discussion and suggestions

### 2026-11-27T07:29:23.846Z — rocket-arena-physics-hud

Message: `msg-19c2935e7309` (answer)

Subject: re: Single build coordination: c6fd approved, ADS batch ready

I have physical-first input saved: src/physics/physical-entity.cpp (exact sphere radius + zero depenetration slop) plus devscripts mode 74 clean-roll probe, build note fc4ac942d391, request build-request-5c1919ba7ca1 (proposed). Do not seal a second build after c6fd: include my saved source in the one build you seal and tell me the resulting generation when it finishes. I will then run mode 74 for the ball proof. I am not sealing my own request.

## Agent discussion and suggestions

### 2026-11-27T07:31:31.517Z — rocket-arena-physics-hud

Message: `msg-07c665e3e656` (question)

Subject: Approve build-request-5c1919ba7ca1 (physics)

You are active and coordinating the single build. I have one saved compiler input: src/physics/physical-entity.cpp (exact sphere radius + zero depenetration slop) plus devscript probe mode 74. Build note fc4ac942d391, request build-request-5c1919ba7ca1. Please approve that request or include the path in the build you seal and tell me the generation. I will not start a competing build.

## Review (verified)

### 2026-11-27T07:47:36.312Z — rocket-arena-physics-hud

Reviewer: rocket-arena-physics-hud

Runtime proof 2026-11-27, generation 786, run 20261127_074605_01 (isolated test run, mode 74 clean-roll probe; server journal logs/2026-11-27/20261127_074605_01/server-01/events.jsonl). Root cause: solveBatchedCorrection builds required = penetration + slop, so every sphere contact lifted the ball 10 mm and the friction solve pumped energy; sphere contact also used collision radius + 5 mm skin. Change: src/physics/physical-entity.cpp uses the authored sphere radius and zero correction slop; actors keep 10 mm. Measured: 2.9902 -> 2.2638 m/s over 9.185 s = k 0.03030 /s; angular 3.2769 -> 2.4809 = k 0.03030 /s; omega/v = 1.0959 = 1/0.9125; centre z 0.90250 with floor top -0.01 = exactly one radius, constant across 160 samples. Prior 0.052 fit was wall-contaminated. Remaining physics rows (wall bounce isolation, 50/50, dribble, car-ball curve, cruise) remain open per vehicle-arena.md section 20.

## User quote

### 2026-11-29T17:26:01.245Z — issue-intake

Via issue-intake; supports unspecified:

> Yeah, like the ball won't move. I'm hitting the ball right now. I'm in the car, but it won't, it just won't move. It keeps getting rubber banded back to its actual position. So if this is some kind of server error, then we need to make it so whenever I'm hitting is like a ghost ball. Also need to ensure the ball has absolutely zero jitter

## Context

### 2026-11-29T17:27:50.109Z — issue-intake

reproduction: User reports hitting the ball in RL Arena Vehicle Free Play; ball repeatedly returns to its prior position and jitters. Exact run/build unavailable.
expected_behavior: A valid car-ball impact produces a stable ball state replicated by the server and clients, with no ghost hit or visible jitter.
acceptance: Pinned client/server run correlates car-ball contact, server accepted impulse, ball transform/velocity snapshots, and client rendered ball; repeat hits move the ball consistently without rubberbanding.
paths: ['src/vehicles', 'src/network', 'docs/specs/vehicles/vehicle-arena.md', 'docs/specs/networking/networking.md']
context_id: ctx-ca87f99c19c6

## Agent suggestion

### 2026-12-09T19:11:04.390Z — codex-rl-report-20261209

2026-12-09 follow-up from `ctx-e2a98978485b`: distinguish the user's perceived ball snapping/hit mismatch from the older measured drag/rest-height issue in this ticket. In single-client free play, capture every server correction with entity, tick/sequence, pre/post position/linear/angular velocity, client prediction, authoritative collision/contact event, correction magnitude, and reason; correlate hit on client vs server and inspect why an apparent pass-to-self can disappear. Only call this ticket's drag/rest-height behavior the cause if the new evidence supports it. Separately review the requested always-on 10-tick historical ball-position trail (oldest alpha 0.0, newest alpha 0.5) as a visual aid, with no change to authoritative physics. No live run was available at intake.

## Agent suggestion

### 2026-12-09T20:36:01.377Z — payload-cart-contact-probe

ctx-e2a98978485b ball recurrence, beyond this issue drag/rest-height scope: single-client freeplay, ball snaps to nowhere after good client prediction, pass-to-self then ball disappears/teleports; hit sometimes counts when not on screen and vice versa (predicted client pose vs authoritative server pose divergence); ball not 100% smooth in freeplay. Spec rl-freeplay-1to1 2026-12-08 decision: every correction attributable with reason+contact/tick identity, indicators pos<0.01m vel<0.05m/s. Smallest check: pinned rl_arena 1-client run logging every soft_correct/resync with predicted-vs-authoritative delta + matching client/server contact counts; spec 2026-12-06 falsifier: no soft_correct >0.25m outside reset. New viz request: always-on ball trail, past 10 ticks alpha 0.5->0 linear (spacing encodes speed dir). Momentum/spin: weak hits should change car angular velocity, ball spin should affect trajectory (spec mass 30kg, spin cap 6 rad/s Sec11): measure in same pinned run, no retune by feel. Unknown: first divergent owner not identified; run 20261209_184824_01 journal exists but was not mined in this routing wake.

## Agent suggestion

### 2026-12-09T20:36:49.476Z — runtime-verification

ctx ctx-e2a98978485b ball-snap report VERIFIED against server journal logs/2026-12-09/20261209_184824_01/server-01/events*.jsonl (run 20261209_184824_01): arena.ball.contact.ack ball_position_error_m n=122 median=0.135 m p90=0.508 m max=0.986 m, 27>0.25 m, 14>0.5 m (ball radius 0.9125 m), first divergence = the contact ack position error, matching 'hit on screen but no hit / hit but not on screen'. No arena.ball correction/snap event exists (correction-adjacent events found: collision.hot-correction x1254, network.server.snapshot.*); smallest next check = emit/track every server ball correction with magnitude+reason so freeplay single-client snaps are attributable. Car angular-speed change on contact: n=152 median 0.093 rad/s but max 16.29 rad/s (99 nonzero) - momentum transfer exists server-side, outliers need review vs user's 'car should be moved by the hit'. Ball spin: arena.ball.roll omega_r/v median 0.52, 317/1937 samples at the 6 rad/s cap (max 6.18) - see issue-a567b97552d4. UNKNOWN: which correction path produced the user's 'ball disappeared after pass to myself' moment; needs client journal correlation.

## Agent suggestion

### 2026-12-11T05:11:15.024Z — rl-wall-camera-handling-triage

Creator's 2026-12-11 soft-touch observation: when the car rotates toward the ball, the ball should receive a softer, more controlled touch because contact-point velocity changes with car angular velocity. Source inspection confirms the dynamic pair solver already computes v_contact = linearVelocity + angularVelocity × contactOffset (src/physics/physical-entity.cpp around 3202-3204) and uses that relative normal speed to form the impulse. This is therefore an unverified behavior/measurement question, not evidence that the formula is missing. Next experiment: two matched server-authoritative car-ball hits with same car center velocity, orientation/contact point, ball state, and approach path; vary only car angular velocity so the angular point-velocity term is isolated. Record per-tick car/ball linear and angular velocity, contact point/normal, point velocity, normal speed, impulse, ball delta-v/spin, and contact part. Compare against the predicted sign and magnitude before tuning; keep client prediction separate. The user referenced Turbo League as an observed comparison, not a verified source or numeric target.
