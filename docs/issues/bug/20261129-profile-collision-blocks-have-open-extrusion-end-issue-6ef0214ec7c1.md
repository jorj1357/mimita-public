# issue-6ef0214ec7c1: Profile collision blocks have open extrusion ends; car can enter the corner ramp solid

## Human report (verbatim, immutable)

> im stuck under the ground ... jittering under the ground


## Agent suggestion

### 2026-11-29T00:58:21.336Z — rocket-rl-boost-smooth-proof

Linked from issue-e5a086b0a441 (Rocket League car physics). The vehicle-side containment/reset/filter fix in this session is a recovery for the symptom; it is not a substitute for closing the profile solid. A duplicate issue-6ef0214ec7c1 was created 7 s apart by a failed --context invocation; issue-cf62648df2cf is closed as the duplicate.

## Agent suggestion

### 2026-11-29T01:16:03.182Z — rocket-rl-boost-smooth-proof

Gen 858 run 20261129_011419 narrowed the remaining underground entries to the corner ramp end: server vehicle.out_of_world at (48.2,-24,-0.0) and (47.5,-27.7,-0.0). corner_se_ramp spans y=-43.3..-27.1, so both points are at/just past its open y=-27.1 end. Client/server penetration and jitter are now zero after the gen-858 penetration guard and wall slop; only the containment lift remains, and the vehicle probe shows it as a 0.74 m second-difference spike. Fix under build: buildProfile now caps both extrusion ends with an outward-facing fan over the profile polyline, so the ramp is a closed solid. Proof: same sequential boost run should show zero out_of_world and the corner end should reject the car.

## Agent suggestion

### 2026-11-29T01:36:22.675Z — rocket-rl-boost-smooth-proof

Gen 862 evidence narrows the remaining wall pin to a floor/ramp wedge, not the open shell. Full-rate run 20261129_013508 at x=-30,y=-37.7 (side wall y=-40.96, ramp skirt starts at y=-38.4): client 7 out_of_world / 7 penetration, server 6/6, raw-normal jitter 0. vehicle.attitude shows up_dot=1.00, surface_z=1.00, max_penetration_m=0.34-0.49 m, resting_penetration 0/0.49, penetration_normal_z alternating +1.00/-1.00. The upright car has both a floor contact and a ramp-face contact and cannot clear the 0.5 m overlap; containment lifts it to z=0.35, causing the pop. The profile starts at v=-1 below the floor (arena2 corner/back/side ramps all use that skirt), so the floor slab and the ramp back/skirt form a thin wedge. Suggested next step: trim or bevel the sub-floor skirt at z=0 (keep the ramp surface starting at the floor) and make the floor extend under the wall junction; then re-run the same side-wall test. The end caps/back face are in gen 862 and did fix the corner end-face entry, but the lengthwise wedge remains.
