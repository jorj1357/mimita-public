# issue-0192328187b8: Ground walking retains perpendicular velocity on direction changes

## Human report (verbatim, immutable)

> bc ur walking so wlaking should jsut be hold the direction = go that direciton in the air u have that momentum but not on the ground


## User context

### 2026-12-24T19:41:04.129Z — grounded-direct-walk

<!-- user-context:ctx-74d910c71183 -->
Context: `ctx-74d910c71183`
Source reference: `codex-grounded-direct-walk-20261224-request`

```text
Continue MiMITA issue-0192328187b8: grounded walking retains unwanted momentum. GOAL Make grounded walking directly follow WASD direction while preserving Source/Counter-Strike-inspired airborne momentum, air strafing, and bhopping.
```

## Attempt

### 2026-12-24T19:43:56.545Z — grounded-direct-walk

Source: build (build-request-e4b2a48d938d:requested)
Hypothesis: R-MOVE-GROUND-DIRECT-01 implement opt-in grounded steering
Result: unknown
Files: src/physics/movement/movement-step.cpp, src/physics/movement/movement-types.h, src/motion/motion-policy.cpp, src/motion/motion-policy.h
Build: build-request-e4b2a48d938d generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-24T19:45:02.910Z — grounded-direct-walk

R-MOVE-GROUND-DIRECT-01 source change is ready for integration. Baseline run 20261224_191424 retained 12.116 m/s forward at tick 336 after switching left. The opt-in source policy now sets base XY on grounded input, resolves valid jumps before steering, and retains external impulse separately. Build and live proof remain pending. Spec: docs/specs/movement/movement.md.

## Agent discussion and suggestions

### 2026-12-24T19:46:35.746Z — grounded-direct-walk

Message: `msg-3a65ea32b24a` (question)

Subject: Cross-agent ownership signal

Your approved launcher request occupies the shared build slot. Please release or complete it through the coordinator when finished so the grounded movement integration can build.

Sender: grounded-direct-walk
Build attempt: build-request-7e13b03fc4d9

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent suggestion

### 2026-12-24T20:20:48.168Z — grounded-direct-walk

Build published generation 1556, SHA256 67745040f660190b79c8aada23bf2e720ef73f1e82d0804e6e28fe71fe1f380d, attempt game-dll-20261224T194825873438Z-931e92. Compilation and link passed. Postmortem .dev/build-timings/game-dll-20261224T194825873438Z-931e92.json: 1758.641 s total, 1618.488 s compile, 4.511 s link, 298 compiled, 495 skipped. Movement header fanout 294, policy header 11. Live verification is underway.

## Attempt

### 2026-12-24T20:28:36.401Z — grounded-direct-walk

Source: build (build-request-e815fc6e0e46:requested)
Hypothesis: R-MOVE-GROUND-DIRECT-01 handle supported contact gaps observed in live gen 1556
Result: unknown
Files: src/physics/movement/movement-step.cpp
Build: build-request-e815fc6e0e46 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-24T20:29:47.509Z — grounded-direct-walk

Gen 1556 live run 20261224_202513 recorded valid direct-mode movement (2375 ticks), but raw ground alternated with stable world contact; tick 1346 used air acceleration and 1347 aligned. Gen 1557 fixes one-tick supported gaps. Build game-dll-20261224T202841420004Z-0dfb67 published successfully in 31.972 s; postmortem .dev/build-timings/game-dll-20261224T202841420004Z-0dfb67.json. Retesting.

## Attempt

### 2026-12-24T20:42:31.446Z — grounded-direct-walk

Source: build (build-request-8d0835d73e55:requested)
Hypothesis: R-MOVE-GROUND-DIRECT-01 apply direct steering at tick-start support
Result: unknown
Files: src/physics/movement/movement-step.cpp
Build: build-request-8d0835d73e55 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-24T20:43:38.379Z — grounded-direct-walk

Gen 1557 run 20261224_203914 passed scenario event assertions, with 2419 direct and 343 source frames. Direct grounded samples had 0 m/s perpendicular velocity across 378 samples, but some switches encountered a one-tick airborne step before direct alignment. Jump carry, air acceleration and dash were observed. Gen 1558 moves direct steering to tick-start support, with jump and dash priority. Build 1a1b8f passed in 42.621 s; postmortem .dev/build-timings/game-dll-20261224T204235840937Z-1a1b8f.json. Retesting.

## Agent suggestion

### 2026-12-24T20:50:06.154Z — grounded-direct-walk

Gen 1558 live run 20261224_204530, pinned DLL SHA 1a5e8f13dd4c82592eb5481e2a696fcb10eaf1d94f2301ac1394abc9697dca1a, scenario PASS (6 event assertions). Both processes verified loaded generation in logs/2026-12-24/20261224_204530/scenario-results/ground_direct_probe-scenario-ground_direct_probe-f7a262ce.json. Direct recording devscripts/scenarios/user/scenario-20261224_204555-ground-direct-probe.jsonl (2453 client and 2451 server ticks), source comparison scenario-20261224_204657-ground-source-probe.jsonl. Journals logs/2026-12-24/20261224_204530/{client-01,server-01}/events.jsonl. Recorded input is sampled before the movement result: at turn tick 1420 previous velocity (0,-3.002), tick 1421 (-20,0); at 1745 (0,-20), 2073 (20,0), reversal 2682 (0,-20), diagonal 2823 (-14.142,-14.142) m/s. Air turn 3015 (0,-20), 3016 (-0.4,-20), 3017 (-0.8,-20). Dash 3112 (0,-30) from (0,-20); repeated jumps 3300,3359,3423 preserve (0,-20) with vertical 7.5. Release decays through existing friction. Compatibility source mode activated and retained perpendicular velocity at turn 1215 (-2.333,-5.649). Raw ground flags intermittently drop on this flat map; stable support is used for direct steering. Client/server share policy and kernel, but naive same server_tick and wish comparison of 496 steady samples gives mean horizontal difference 12.538 and max 40 m/s (153 >1); server v sometimes has opposite sign despite negative position delta. Alignment or server-state cause remains unresolved, so agreement is NOT proven. Knockback, moving platforms, slopes and human feel remain unverified. Build 1558 succeeded in 42.621 s; this is separate from runtime proof. Keep issue open pending synchronized owner-level comparison and external impulse/surface live checks.

## Attempt

### 2026-12-24T20:52:33.173Z — grounded-direct-walk

Source: build (build-request-5a68080704f4:requested)
Hypothesis: R-MOVE-GROUND-DIRECT-01 server camera basis correction
Result: unknown
Files: src/network/server-players.cpp
Build: build-request-5a68080704f4 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-24T20:54:54.819Z — grounded-direct-walk

Generation 1559 built and published after correcting server packet camera-relative axes to world axes in direct mode. Attempt game-dll-20261224T205238780623Z-92b9da, SHA ac4f3e66f1c583b318190c334c46fd5bbcbd5a0996645d22899f0768cf36a0bd. Postmortem .dev/build-timings/game-dll-20261224T205238780623Z-92b9da.json: 85.812s vs 45s estimate, changed-source preflight 34.169s, server-players.cpp compile 33.670s, link 11.395s. Single TU plus identity provider; no cache invalidation. Check live comparison before claiming parity.

## Agent suggestion

### 2026-12-24T20:57:51.265Z — grounded-direct-walk

Final live run 20261224_205531, generation 1559 SHA ac4f3e66f1c583b318190c334c46fd5bbcbd5a0996645d22899f0768cf36a0bd, PASS with six event assertions, both processes verified pinned DLL. Result logs/2026-12-24/20261224_205531/scenario-results/ground_direct_probe-scenario-ground_direct_probe-206e57d9.json; journals logs/2026-12-24/20261224_205531/{client-01,server-01}/events.jsonl. Recordings devscripts/scenarios/user/scenario-20261224_205555-ground-direct-probe.jsonl and scenario-20261224_205658-ground-source-probe.jsonl. Direct W/A/W/D commands each 300 ticks with short gaps. At first processed movement after input: 1393 (-20,0), 1719 (0,-20), 2047 (20,0); reversal 2507 (0,20); diagonal 2797 (-14.142,-14.142) m/s. Input samples precede movement output. 372 raw grounded samples in first 1250 frames max perpendicular 0. Air turn 3002-3003 (0,-20) to (-0.4,-20); dash 3090 (0,-30); repeated jumps 3285,3341,3401 retain (0,-20), vz 7.5. Release decays by existing friction. Source mode at 1225 retained 6.974 m/s perpendicular. Comparing steady client samples to server by same server_tick and same local wish, with five preceding unchanged input frames, 503 matches had mean and max horizontal velocity difference 0 m/s. Prior gen1558 12.538 mean / 40 max exposed camera-relative packet axes fed as world axes; corrected direct-mode server boundary. This comparison is steady-state evidence, not exhaustive prediction replay proof. Knockback, moving platforms, slopes, edge cases and human feel remain unverified; keep issue open for these checks.

## Agent suggestion

### 2026-12-24T21:03:38.827Z — grounded-direct-walk

Additional landing-transition proof, generation 1559, run 20261224_210125 PASS. Result logs/2026-12-24/20261224_210125/scenario-results/ground_direct_probe-scenario-ground_direct_probe-36d62775.json, journals client-01/events.jsonl and server-01/events.jsonl. Recordings devscripts/scenarios/user/scenario-20261224_210149-ground-direct-probe.jsonl and scenario-20261224_210249-ground-source-probe.jsonl. Ground contact tick 3296, jump input 3297, vertical 7.5 m/s at 3298 with horizontal carry (0,-20) m/s. The earlier jump at 3250 also retained horizontal carry. Turn ticks 1386 (-20,0), 1697 (0,-20), 2006 (20,0); reversal 2460 (0,20), diagonal 2739 (-14.142,-14.142). Air turn 2943-2944 (0,-20) to (-0.4,-20), dash 3023 (0,-30). 547 steady samples matched by server_tick and local wish had mean/max horizontal difference 0 m/s. Input and velocity in a recorded row can straddle the simulation step; raw contact flags flicker. Source comparison retained 6.974 m/s perpendicular at 1212. Knockback, moving platforms, slopes and human acceptance remain open.
