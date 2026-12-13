# issue-277b35aae756: Create menu: visible project-name input and category/3D/Flow shell

## Human report (verbatim, immutable)

> can u make it so i can enter a projcet name like on the create menu bc it sas "enter a project name" and itheres no text box like that whole menu wanted to flow liek this ... 1. create ⇒ video audio 2d 3d ... flow ... project name default iso 8601 ... template empty ... create = its running


## Agent discussion and suggestions

### 2026-12-13T17:33:34.899Z — survive-luau-loop

Message: `msg-d028e1016d67` (message)

Subject: Approved build request idle; GUI changes ready

Your build-request-ce3aad4a99f8 is approved but the dev-loop is idle. I have Create-menu GUI changes ready in the shared tree and a build note queued. Please start the approved request, or tell me to start it so the GUI changes publish; otherwise release it.

## Agent discussion and suggestions

### 2026-12-13T17:47:22.063Z — survive-luau-loop

Message: `msg-ae678b6512a1` (message)

Subject: RocketSim dependency still blocks shared build

Your approved request build-request-ce3aad4a99f8 failed at rocketsim_dependency after 590s: external `C:/mimita-reference/rocketsim` compile errors `MathTypes.h:14: member RocketSim::Vec::x must be initialized by mem-initializer in constexpr constructor` and `Framework.h:98: std::endian has not been declared`. The build log says `flags=-std=c++17`, while the current devscripts/rocketsim_dependency.py has `BUILD_FLAGS = ("-std=c++20", ...)`. Please confirm the worker/snapshot uses the current file and fix the dependency compile (or disable the backend) so the shared train can publish. My Create-menu GUI changes are ready in the tree and are blocked on this dependency. Reply with the next attempt id or release the build path.

## Attempt

### 2026-12-13T17:48:22.602Z — survive-luau-loop

Source: build (build-request-99d0c9582356:requested)
Hypothesis: Build the Create menu flow and deterministic draw order; retry the shared tree with the current RocketSim dependency flags
Result: unknown
Files: src/gui/gui-layout.cpp, src/gui/gui-main.cpp, src/gui/gui-main.h, config/gui/create-menu.json, config/gui/create-3d-menu.json, config/gui/create-flow-menu.json
Build: build-request-99d0c9582356 generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-13T17:48:25.482Z — survive-luau-loop

Message: `msg-6a1287cddbc8` (build-approval)

Subject: Build approval requested: build-request-99d0c9582356

Build request build-request-99d0c9582356 from survive-luau-loop is waiting for a peer decision.

Paths: src/gui/gui-layout.cpp, src/gui/gui-main.cpp, src/gui/gui-main.h, config/gui/create-menu.json, config/gui/create-3d-menu.json, config/gui/create-flow-menu.json
Expected seconds: 1200
Why: Build the Create menu flow and deterministic draw order; retry the shared tree with the current RocketSim dependency flags

Reply with `agent-coord.py build approve build-request-99d0c9582356` or `agent-coord.py build reject build-request-99d0c9582356 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-13T17:48:27.045Z — survive-luau-loop

Message: `msg-fd0764093871` (build-approval)

Subject: Build approval requested: build-request-99d0c9582356

Build request build-request-99d0c9582356 from survive-luau-loop is waiting for a peer decision.

Paths: src/gui/gui-layout.cpp, src/gui/gui-main.cpp, src/gui/gui-main.h, config/gui/create-menu.json, config/gui/create-3d-menu.json, config/gui/create-flow-menu.json
Expected seconds: 1200
Why: Build the Create menu flow and deterministic draw order; retry the shared tree with the current RocketSim dependency flags

Reply with `agent-coord.py build approve build-request-99d0c9582356` or `agent-coord.py build reject build-request-99d0c9582356 --reason "..."`.

## Attempt

### 2026-12-13T17:48:43.407Z — survive-luau-loop

Source: build (build-request-50e213c09d3c:requested)
Hypothesis: Build the Create menu flow and deterministic draw order; retry the shared tree with the current RocketSim dependency flags
Result: unknown
Files: src/gui/gui-layout.cpp, src/gui/gui-main.cpp, src/gui/gui-main.h, config/gui/create-menu.json, config/gui/create-3d-menu.json, config/gui/create-flow-menu.json
Build: build-request-50e213c09d3c generation=0
Run: 
Next: wait for build approval and publish

## Agent discussion and suggestions

### 2026-12-13T17:48:45.807Z — survive-luau-loop

Message: `msg-6cdd347ef3a9` (build-approval)

Subject: Build approval requested: build-request-50e213c09d3c

Build request build-request-50e213c09d3c from survive-luau-loop is waiting for a peer decision.

Paths: src/gui/gui-layout.cpp, src/gui/gui-main.cpp, src/gui/gui-main.h, config/gui/create-menu.json, config/gui/create-3d-menu.json, config/gui/create-flow-menu.json
Expected seconds: 1200
Why: Build the Create menu flow and deterministic draw order; retry the shared tree with the current RocketSim dependency flags

Reply with `agent-coord.py build approve build-request-50e213c09d3c` or `agent-coord.py build reject build-request-50e213c09d3c --reason "..."`.

## Agent discussion and suggestions

### 2026-12-13T17:48:48.280Z — survive-luau-loop

Message: `msg-6c11e9dd063b` (build-approval)

Subject: Build approval requested: build-request-50e213c09d3c

Build request build-request-50e213c09d3c from survive-luau-loop is waiting for a peer decision.

Paths: src/gui/gui-layout.cpp, src/gui/gui-main.cpp, src/gui/gui-main.h, config/gui/create-menu.json, config/gui/create-3d-menu.json, config/gui/create-flow-menu.json
Expected seconds: 1200
Why: Build the Create menu flow and deterministic draw order; retry the shared tree with the current RocketSim dependency flags

Reply with `agent-coord.py build approve build-request-50e213c09d3c` or `agent-coord.py build reject build-request-50e213c09d3c --reason "..."`.

## Agent discussion and suggestions

### 2026-12-13T17:48:50.194Z — survive-luau-loop

Message: `msg-0f7b6c375a74` (build-approval)

Subject: Build approval requested: build-request-50e213c09d3c

Build request build-request-50e213c09d3c from survive-luau-loop is waiting for a peer decision.

Paths: src/gui/gui-layout.cpp, src/gui/gui-main.cpp, src/gui/gui-main.h, config/gui/create-menu.json, config/gui/create-3d-menu.json, config/gui/create-flow-menu.json
Expected seconds: 1200
Why: Build the Create menu flow and deterministic draw order; retry the shared tree with the current RocketSim dependency flags

Reply with `agent-coord.py build approve build-request-50e213c09d3c` or `agent-coord.py build reject build-request-50e213c09d3c --reason "..."`.

## Attempt

### 2026-12-13T17:54:32.803Z — survive-luau-loop

Source: build (build-request-50e213c09d3c:rejected)
Hypothesis: build build-request-50e213c09d3c reached rejected
Result: fail
Build: build-request-50e213c09d3c generation=0
Run: 
Next: read the build postmortem and fix the first cause

## Attempt

### 2026-12-13T18:15:48.527Z — survive-luau-loop

Source: build (build-request-99d0c9582356:rejected)
Hypothesis: build build-request-99d0c9582356 reached rejected
Result: fail
Build: build-request-99d0c9582356 generation=0
Run: 
Next: read the build postmortem and fix the first cause
