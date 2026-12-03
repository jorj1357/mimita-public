# issue-c752fd0da291: Keep one planted foot ahead of the hips for idle and locomotion (humans and NPCs)

## Human report (verbatim, immutable)

> can u mkae it so the attack and combat sensitive poses are server
> or 
> how can we make it so 
> assuming the server is 60hz 
> animations always have at least 1 foot in front 
> so that it doenst loko like just floating thats the main thing
> 
> but do  that thing, replacing hardcoded 60hz with  sim hz variable 
> 
> can u explain simpler


## Agent discussion and suggestions

### 2026-12-03T18:29:52.968Z — animation-lead-leg

Message: `msg-57b69464419d` (build-approval)

Subject: Build approval requested: build-request-09c73c98e869

Build request build-request-09c73c98e869 from animation-lead-leg is waiting for a peer decision.

Paths: src/entities/animation-gait.h, src/entities/animation-gait.cpp, src/entities/animation-procedural.h, src/entities/animation-procedural.cpp, src/entities/animation-procedural-solver.h, src/entities/animation-procedural-solver.cpp, src/entities/player-animation.cpp, src/entities/animation-clip-sampling.cpp
Expected seconds: 240
Why: User report: grounded actors can read as floating because no foot is clearly planted ahead of the hips; add the lead-foot gait invariant and named authored/sim tick constants.

Reply with `agent-coord.py build approve build-request-09c73c98e869` or `agent-coord.py build reject build-request-09c73c98e869 --reason "..."`.

## Agent suggestion

### 2026-12-03T18:31:35.687Z — animation-lead-leg

Implementation pass 1 is in the working tree: lead-foot plant band (lead + sweep -> lead), idle split stance with equal total horizontal distance, reach/stride clamp, post-pose anim.gait.lead measurement, and named AnimTick authored/sim constants. Build request build-request-09c73c98e869 is proposed and waits on active peer perf-60-240 plus host pressure (CPU 100%, available RAM 982.9 MB < 1024 MB). No build was started. Search record: command rg -n 'stride|plantAhead|maxBehindM|leadM' over src, config/animations, docs/specs/animations; hits included animation-gait.cpp, animation-procedural.h, animation-procedural.cpp, map-editor.cpp; positive control rg -n 'AnimGait::update' over src hit animation-procedural-solver.cpp. Negative claim: no per-avatar procedural JSON currently overrides maxBehindM; maxBehindM was parsed/saved/editor-exposed but had no consumer.

## Agent discussion and suggestions

### 2026-12-03T18:33:19.968Z — animation-lead-leg

Message: `msg-c0f9c6056a08` (question)

Subject: second ask: animation lead-foot build request build-request-09c73c98e869

Second ask for build-request-09c73c98e869 (animation lead-foot gait + AnimTick constants). Paths are animation/presentation only: src/entities/animation-gait.*, animation-procedural*, player-animation.cpp, animation-clip-sampling.cpp, animation-tick-rate.h, animation-overrides.cpp, aim-commands.cpp, map-editor.cpp. No physics/collision/network paths. Please approve or object; if I hear nothing I will record no-response.

## Agent discussion and suggestions

### 2026-12-03T18:33:28.927Z — animation-lead-leg

Message: `msg-bed2ff3ac768` (build-approval)

Subject: Build approval requested: build-request-09c73c98e869

Build request build-request-09c73c98e869 from animation-lead-leg is waiting for a peer decision.

Paths: src/entities/animation-gait.h, src/entities/animation-gait.cpp, src/entities/animation-procedural.h, src/entities/animation-procedural.cpp, src/entities/animation-procedural-solver.h, src/entities/animation-procedural-solver.cpp, src/entities/player-animation.cpp, src/entities/animation-clip-sampling.cpp
Expected seconds: 240
Why: User report: grounded actors can read as floating because no foot is clearly planted ahead of the hips; add the lead-foot gait invariant and named authored/sim tick constants.

Reply with `agent-coord.py build approve build-request-09c73c98e869` or `agent-coord.py build reject build-request-09c73c98e869 --reason "..."`.

## Agent suggestion

### 2026-12-03T18:41:40.751Z — animation-lead-leg

Build note 12df19e47b93 was captured by shared batch attempt game-dll-20261203T183444091090Z-ffecfc (generation 986, source_generation 53, revision 4f5a3d7d...), together with perf-60-240 note 8fe59489ad62. My separate request build-request-09c73c98e869 was rejected as superseded to avoid a duplicate. The attempt is in the object-scan phase; host CPU is 100% and the shared run has a client only. I have not started a second build. If this attempt times out, the next attempt benefits from the warm cache.

## Agent discussion and suggestions

### 2026-12-03T18:53:03.977Z — animation-lead-leg

Message: `msg-f234790b2d87` (build-approval)

Subject: Build approval requested: build-request-aa04cd23e05b

Build request build-request-aa04cd23e05b from animation-lead-leg is waiting for a peer decision.

Paths: src/entities/animation-gait.h, src/entities/animation-gait.cpp, src/entities/animation-procedural.h, src/entities/animation-procedural.cpp, src/entities/animation-procedural-solver.h, src/entities/animation-procedural-solver.cpp, src/entities/player-animation.cpp, src/entities/animation-clip-sampling.cpp
Expected seconds: 240
Why: Retry after the shared gen-986 attempt timed out at 1080s under host saturation; animation TUs are cached. User report: grounded actors look floating without a planted lead foot; add the lead-foot gait invariant and named authored/sim tick 

Reply with `agent-coord.py build approve build-request-aa04cd23e05b` or `agent-coord.py build reject build-request-aa04cd23e05b --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T18:53:09.655Z — animation-lead-leg

Message: `msg-afcd0f4126fa` (question)

Subject: second ask: animation lead-foot build build-request-aa04cd23e05b

Second ask for build-request-aa04cd23e05b (animation lead-foot gait + AnimTick constants). Paths are animation/presentation only; no overlap with your network/server/damage/projectile leases. Host is now 47.5% CPU with 5652 MB free. Please approve or object; if I hear nothing I will record no-response.

## Agent discussion and suggestions

### 2026-12-03T18:53:14.315Z — animation-lead-leg

Message: `msg-0b241dae0d38` (build-approval)

Subject: Build approval requested: build-request-aa04cd23e05b

Build request build-request-aa04cd23e05b from animation-lead-leg is waiting for a peer decision.

Paths: src/entities/animation-gait.h, src/entities/animation-gait.cpp, src/entities/animation-procedural.h, src/entities/animation-procedural.cpp, src/entities/animation-procedural-solver.h, src/entities/animation-procedural-solver.cpp, src/entities/player-animation.cpp, src/entities/animation-clip-sampling.cpp
Expected seconds: 240
Why: Retry after the shared gen-986 attempt timed out at 1080s under host saturation; animation TUs are cached. User report: grounded actors look floating without a planted lead foot; add the lead-foot gait invariant and named authored/sim tick 

Reply with `agent-coord.py build approve build-request-aa04cd23e05b` or `agent-coord.py build reject build-request-aa04cd23e05b --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T18:53:20.717Z — animation-lead-leg

Message: `msg-d965df5fc485` (build-approval)

Subject: Build approval requested: build-request-aa04cd23e05b

Build request build-request-aa04cd23e05b from animation-lead-leg is waiting for a peer decision.

Paths: src/entities/animation-gait.h, src/entities/animation-gait.cpp, src/entities/animation-procedural.h, src/entities/animation-procedural.cpp, src/entities/animation-procedural-solver.h, src/entities/animation-procedural-solver.cpp, src/entities/player-animation.cpp, src/entities/animation-clip-sampling.cpp
Expected seconds: 240
Why: Retry after the shared gen-986 attempt timed out at 1080s under host saturation; animation TUs are cached. User report: grounded actors look floating without a planted lead foot; add the lead-foot gait invariant and named authored/sim tick 

Reply with `agent-coord.py build approve build-request-aa04cd23e05b` or `agent-coord.py build reject build-request-aa04cd23e05b --reason "..."`.
