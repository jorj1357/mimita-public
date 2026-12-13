# RocketSim direct backend integration attempt

Date: 2026-12-13
Issue: `issue-e5a086b0a441`
Specification: `docs/specs/vehicles/rocketsim-backend-integration.md`

## Decision record

- Problem and evidence: MiMITA's Rocket League behavior is manually reproduced, while a pinned RocketSim checkout exists. The approved request `build-request-ce3aad4a99f8` was initially stranded while the daemon endpoint was unreachable. Watcher logs show process inventory failure (`WinError 31`), repeated authenticated-status failures, and ambiguous daemon identities, which caused the fail-closed duplicate protection to preserve the daemon. The request was later accepted by daemon PID 20300 on run `20261213_171649` at 17:33:50.046Z (control event `DEV_CONTROL_2026-12-13T17:33:50.046Z-b9c169bb`) and started attempt `game-dll-20261213T173354571740Z-a7d865`.
- Options considered: (1) invoke a compiler or second build loop directly, rejected because root dev-loop owns compiler invocation; (2) terminate an unverified PID, rejected because process inventory failed and watcher reported ambiguous identity; (3) make the approved request fail visibly when daemon readiness fails, selected and covered by `test_dev_loop_request_delivery.py`.
- Chosen option: Keep MiMITA as the default backend. Compile RocketSim/Bullet as an independent archive while retaining a MiMITA C++17 adapter boundary. The first real attempt used C++17 and failed at 80/105 sources: `std::endian` is unavailable and `RocketSim::Vec::Vec()` is not accepted as a C++17 constexpr constructor. The narrow retry changes only the dependency flags to C++20.
- Falsifiable check: The C++20 retry must create the content-addressed archive, compile/link MiMITA adapter TUs under C++17, publish the generation, and pass both backend scenario runs. A follow-up build must reuse the archive cache. These checks are not complete.
- Decision rationale: Direct compiler evidence rejects C++17 for the upstream dependency while preserving C++17 for MiMITA is still testable through the static archive boundary. No gameplay parity claim is made.

## Source changes prepared

- Added the RocketSim integration specification and canonical backend selection/ownership event names.
- Added `devscripts/rocketsim_dependency.py` to build a content-addressed RocketSim/Bullet static library through the existing root build worker.
- Added the C++ adapter, arena mesh conversion, opt-in backend selection, state synchronization, and external-physics ownership guards.
- Updated the MiMITA issue and upstream parity notes to track the integration decision.

## Verification status

- Python syntax checks and scoped whitespace checks passed.
- Approved request delivery regression: 1 test passed; watcher identity suite: 10 tests passed.
- Root dev-loop attempt `game-dll-20261213T173354571740Z-a7d865`: failed at 17:44:04.303Z, phase `rocketsim_dependency`, exit code 2 after 80/105 dependency sources.
- Actual compiler error: `C:\mimita-reference\rocketsim\src\Framework.h:98` reports `std::endian` undeclared; `src/Math/MathTypes/MathTypes.h:14` reports uninitialized `Vec` members in its constexpr constructor. Compiler was `C:\important\msys64\mingw64\bin\g++.exe`, flags `-std=c++17 -O2 -pipe`.
- No `libRocketSim.a` was produced. `build/game/last-attempt.json` has `postmortem_path: null`; timing evidence is `.dev/build-timings/game-dll-20261213T173354571740Z-a7d865.jsonl`.
- C++20 retry request `build-request-5f6928eb3507` was proposed but not approved/dispatched because another build was active and host CPU admission exceeded the 90% threshold.
- MiMITA EXE/DLL build: not run.
- RL regression scenarios: not run against either backend.
- Playable freeplay and driving/boost/wall/powerslide/jump/dodge/landing/ball/flip checks: not run.
- Deterministic replay, multiplayer sync, FPS, server tick rate, and performance: unavailable.
- Five fault mutations per confirmed issue: not performed; no behavior issue has been confirmed by runtime evidence.
- Temporary instrumentation: no gameplay instrumentation was added. Backend trace event calls are part of the proposed adapter and remain uncompiled/unverified.

## Blocking evidence

The daemon is currently able to accept requests, but the C++20 retry request is waiting behind another active build and resource-pressure policy. The previous RocketSim attempt failed before archive creation and produced no postmortem. Continue only through the root dev-loop after the active build is terminal and resource admission passes; then run both backend regressions and launch visible freeplay before claiming completion.
