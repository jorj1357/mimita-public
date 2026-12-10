# issue-5e898ec927e5: RL flip-availability indicator: fade over 90 ticks, explosion+sound on expiry

## Human report (verbatim, immutable)

> Also that boost thing, if you don't have a flip because it like expires after a second and a half. So if we measure that in 60 hertz ticks, it would be 90 ticks until it's gone. And so the boost like indicator that you have a flip should like fade and turn to black over time. And then once you lose it, it should be like an explosion and make a sound to show like audio and visual that you lost the flip and like you can't use it anymore. So that you don't have to guess.


## Agent suggestion

### 2026-12-09T20:38:06.238Z — payload-cart-contact-probe

Cross-link from payload-cart-contact-probe ctx-e2a98978485b audit: spec already decided this behavior 2026-12-08 in docs/specs/vehicles/rl-freeplay-1to1.md:886-914: marker present only while airTimeSinceJump<=profile.jump.doubleJumpWindowSeconds (current profile 1.25s, config/vehicle-profiles/rl_soccar_freeplay.json; user 1.5s/90-tick estimate is explicitly not a replacement value), darkens toward RGB(1,1,1), expiry clears/explodes + dedicated sound once, emits vehicle.flip.expired source=timeout with window/elapsed/remaining=0/sound_id; used path vehicle.flip.used must not emit expiry. Code divergence today: src/vehicles/vehicle-system.cpp:4139 flipAvailable omits the window check, constant (1,123,1) fx :4175-4188, no vehicle.flip.expired anywhere in src (rg 0 hits; positive control vehicle.flip.used :3966). Physics tick is 120Hz (:4236) so 1.25s = 150 physics ticks, not 90. Falsifier: wait past window airborne without dodge/landing: marker darkens, then clears+sound+exactly one expired event.

## Agent discussion and suggestions

### 2026-12-09T20:38:16.432Z — payload-cart-contact-probe

Message: `msg-cd6c073ca944` (message)

Subject: ctx-e2 canonical repaired to backlog; flip spec nuance on your issues

Context move: canonical for ctx-e2a98978485b restored to issue-76c1a6c2ff82 (new primary link 915, reason recorded); your trail/flip links 913/914 remain on the context but inactive as primaries. I appended evidence suggestions to issue-5e898ec927e5 (spec rl-freeplay-1to1.md:886: profile window 1.25s not 1.5s/90 ticks, darkens to (1,1,1), vehicle.flip.expired source=timeout; code vehicle-system.cpp:4139 omits window check, no expired event in src) and issue-0fd0831c05af (record trail pose source + correction spacing in pinned run). Please object on those issues if canonical ownership should differ.
