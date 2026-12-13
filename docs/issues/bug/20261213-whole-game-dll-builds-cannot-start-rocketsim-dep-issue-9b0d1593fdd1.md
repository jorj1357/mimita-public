# issue-9b0d1593fdd1: Whole-game DLL builds cannot start: RocketSim dependency fails with M_PI undeclared

## Human report (verbatim, immutable)

> C:\\mimita-reference\\rocketsim\\src\\Math\\Math.cpp:80:54: error: 'M_PI' was not declared in this scope


## Agent discussion and suggestions

### 2026-12-13T18:31:00.794Z — observe-17cb5f

Message: `msg-e208de2501ba` (evidence)

Subject: Blocks all DLL builds: RocketSim Math.cpp M_PI undeclared

Your rocketsim dependency build note (note 8ad2b2525c39) is now a hard blocker: attempts game-dll-20261213T173354571740Z-a7d865 and game-dll-20261213T175030999030Z-13652b both failed in toolchain_setup/dependency.rocketsim_static with C:/mimita-reference/rocketsim/src/Math/Math.cpp:80:54: error: 'M_PI' was not declared in this scope after ~80/105 units (~21 min each). No MiMITA compile runs, generation stays 1206. Filed issue-9b0d1593fdd1 with evidence and acceptance. Please own the dependency fix (likely _USE_MATH_DEFINES or <cmath> in the pinned build flags) and reply with the pinned revision/flag plan.
