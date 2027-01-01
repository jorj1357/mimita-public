# issue-20cff49865e3: TDM full Luau pose ownership and uneven animation updates

## Human report (verbatim, immutable)

> aniamatiosn jittering back adn forth betewen  old c++ and new lua  can u make it so the old anims are total disabled and total controlled thru lua no snapping/jittering


## Attempt

### 2026-12-31T19:32:53.221Z — tdm-lua-animation

Source: build (build-request-e34c54f3a7a3:requested)
Hypothesis: R-TDM-LUAU-RIG-01 suppress legacy remote animation for claimed Luau poses
Result: unknown
Files: src/network/multiplayer-interpolation.cpp
Build: build-request-e34c54f3a7a3 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T19:33:48.200Z — tdm-lua-animation

Source: build (build-request-6ee7511fc04b:requested)
Hypothesis: Fix initial replica entry point link failure and verify Luau ownership guard
Result: unknown
Files: src/network/multiplayer-interpolation.cpp
Build: build-request-6ee7511fc04b generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T19:35:08.087Z — tdm-lua-animation

Source: build (build-request-5543405b82df:requested)
Hypothesis: R-TDM-LUAU-RIG-01 remove legacy pose and gait contribution
Result: unknown
Files: src/network/multiplayer-interpolation.cpp, src/entities/player-animation.cpp
Build: build-request-5543405b82df generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-31T19:35:16.759Z — tdm-lua-animation

Source: build (build-request-6ee7511fc04b:rejected)
Hypothesis: build build-request-6ee7511fc04b reached rejected
Result: fail
Build: build-request-6ee7511fc04b generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Attempt

### 2026-12-31T19:37:27.205Z — tdm-lua-animation

Source: build (build-request-0d3f638b6862:requested)
Hypothesis: R-TDM-LUAU-RIG-01 reset unlisted rig nodes after generation 1763
Result: unknown
Files: src/entities/player-animation.cpp
Build: build-request-0d3f638b6862 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-31T19:41:30.399Z — tdm-lua-animation

Visible run 20261231_193825, DLL 1764: live script reload at tick 4933 accepted (12 ms, 0 rejections), 11 full Luau claims with legacy_contribution=0. Client receives six-limb mode-5 poses. Diagnostic anim.pose.snap still reports step_over_budget, so visual continuity remains unverified. Journals logs/2026-12-31/20261231_193825/{server-01,client-01}/events.jsonl.
