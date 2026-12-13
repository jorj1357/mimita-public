# Direct RocketSim backend integration

**Status:** TARGET CONTRACT — user-authorized selectable backend; implementation
and runtime proof are in progress. The existing MiMITA backend remains available
until all required verification gates pass.
**Owner:** vehicle physics, collision, ball, networking, build system.
**Reference:** RocketSim `c2baacb8f4b441dd8505e63c2aeb5a1679b60b02`; bundled
Bullet Physics 3.24.
**Companions:** [`rocketsim-parity.md`](rocketsim-parity.md),
[`rl-freeplay-1to1.md`](rl-freeplay-1to1.md),
[`bullet-vs-mimita-parity-audit.md`](bullet-vs-mimita-parity-audit.md),
[`vehicles.md`](vehicles.md),
[`agent-lanes-build-authority.md`](../dev-loop/agent-lanes-build-authority.md).
**Issue:** `issue-e5a086b0a441`.

## Purpose

Use the pinned RocketSim implementation directly as an alternative authoritative
physics backend for Rocket League freeplay. This prevents MiMITA from continuing
to manually reproduce behavior already present in RocketSim. The MiMITA backend
stays selectable for controlled comparisons and rollback until verification is
complete.

## Scope

In scope: one-player `rl_arena` freeplay, its car and ball, semantic inputs,
arena collision, fixed 120 Hz simulation, output-state adaptation, events,
scenarios, and A/B measurements.

Out of scope for the initial proof: replacing physics in other gamemodes,
removing MiMITA's backend, NPC or multi-car production support, changing
rendering/networking/audio/replay/Lua public interfaces, and changing the
approved vehicle behavior contract.

## Evidence contract

| Evidence | Good result | Bad result |
|---|---|---|
| Backend ownership | Each authoritative RL car and ball is stepped by exactly one selected backend per tick. | MiMITA and RocketSim both change the same entity state, or neither does. |
| Backend selection | Run identity and bounded events record backend, dependency revision, generation and 120 Hz tick identity. | An unpinned or implicit backend runs. |
| State bridge | Input and output pose, linear/angular velocity, jump/flip state, boost, ball spin and contact results have defined unit conversions and stable entity IDs. | Unmapped state is silently reset, duplicated or interpreted in the wrong units. |
| Arena conversion | Every authoritative `rl_arena` collision triangle is represented with the same coordinates, winding, transform and collision role in RocketSim's Bullet world. | Geometry is absent, duplicated by default arena geometry, or differs beyond declared mesh-conversion tolerance. |
| Runtime scenarios | Each listed freeplay scenario runs against both backends with pinned build/run/journal identity and records expected/actual values. | A scenario passes without observing its required event or after fallback to the other backend. |
| Performance and determinism | Matched 120 Hz server-tick, client-FPS, CPU, memory and replay-hash measurements are recorded for both backends. | Results are unmatched, unpinned or omit a backend transition. |
| Interface preservation | Existing render, networking, audio, replay and Lua consumers receive the same MiMITA-owned entities and state interfaces. | Public behavior or packet/API shape changes solely because backend selection changed. |

The existing events and scenario runner are reused. Additional backend events,
if existing events cannot prove a rule, must first be assigned canonical names
and emitted as bounded change-edge or sampled events. Per-operation tracing is
limited to explicit short experiment windows and must include tick, operation
order, input/output state and causal IDs when the logger supports them.

### R-RL-BACKEND-OWNER-01 — One backend owns each authoritative entity

| Status | Applies | Owner | Supersedes | Last reviewed |
|---|---|---|---|---|
| active | Rocket League freeplay car and ball | `src/vehicles/rocketsim-backend.cpp`; `VehicleSystem::update` selects the island backend | - | 2026-12-13 |

For every authoritative RL car and ball, exactly one selected physics backend
may change its position, orientation, linear velocity, angular velocity, jump,
flip, boost or contact state during a 120 Hz tick. Backend selection, state
handoff and failure are explicit and recorded. A failed RocketSim step never
causes MiMITA to step the same entity in that tick.

Numbers: environment selector `MIMITA_RL_PHYSICS_BACKEND` (`mimita` or
`rocketsim`) is the current proof-of-concept control; default is `mimita`.
Promote it to run metadata/profile configuration after the initial playable
session is proven. Fixed 120 Hz simulation tick from `rl-freeplay-1to1.md`.

Good events: `vehicle.physics.backend.selected` with backend and entity IDs;
`vehicle.physics.backend.sampled` with `duplicate_owner_count=0` and expected
step count for the sampled tick interval.

Bad events: `vehicle.physics.backend.ownership_conflict`; any
`vehicle.physics.backend.fallback` not requested at a tick boundary with a
complete state transfer.

Falsifier: a recorded authoritative tick in which two writers mutate one
entity, no backend advances an owned entity, or replayed backend/entity state
hash differs for identical initial state, inputs, mesh and build.

Pending: `issue-e5a086b0a441` (adapter, event producers and dual-backend proof).

## Current facts and blockers

- RocketSim is pinned at
  `C:\mimita-reference\rocketsim`, revision
  `c2baacb8f4b441dd8505e63c2aeb5a1679b60b02`.
- RocketSim's `LICENSE` is MIT, copyright ZealanL, 2022.
- Bundled Bullet 3.24 `LICENSE.txt` grants use, modification and redistribution
  under the zlib license. The notice must accompany redistributed binaries.
- RocketSim's upstream `CMakeLists.txt` creates a `RocketSim` library target and
  sets `CXX_STANDARD 20`. MiMITA's game compiler uses `-std=c++17`. A bounded
  source scan found no uses of `std::span`, `std::numbers`, `std::bit_cast`,
  `std::format`, `std::ranges`, language concepts, or `requires`; this is not a
  compiler-compatibility proof. The actual MinGW build remains required.
- MiMITA's pinned toolchain is configured in `build/game/progress.json` as
  `C:\important\msys64\mingw64\bin\g++.exe`; the shell does not have `g++` on
  PATH. Build execution remains owned by the root dev-loop.
- RocketSim `Arena::_AddStaticCollisionShape` accepts a Bullet collision shape;
  `Arena::Create(GameMode::THE_VOID, ..., 120)` creates the empty Bullet world
  without RocketSim default arena geometry. The in-progress adapter converts
  `World::collisionMesh.triangles`, swaps MiMITA right/forward axes to RocketSim
  forward/right, reverses triangle winding, keeps `btTriangleMesh` backing
  objects alive, and uses Bullet-space meters. Runtime geometry/contact parity
  is not yet proven.
- Upstream RocketSim source is outside the MiMITA checkout. Its exact revision
  and source-tree hash must be part of the independent-library cache identity.
- Another active RL task reported overlap on
  `src/vehicles/vehicle-system.cpp`, `src/vehicles/vehicle-render.cpp`,
  `config/vehicles/octane_rl.json`, `config/cameras/vehicle-camera.json`, and
  `docs/specs/vehicles/rl-freeplay-1to1.md`. A coordination signal requested a
  disjoint entry point before any shared-owner edits.

## Existing owners / reuse map

| Concern | Existing owner |
|---|---|
| Vehicle state, inputs and fixed tick | `src/vehicles/vehicle-system.cpp`, `VehicleSystem::update`, fixed tick registration near `VehicleSystem::registerFixedTick` |
| Vehicle profile selection | `src/vehicles/vehicle-profile.h/.cpp`, `VehicleProfile::rocketsimModel` |
| Ball state and drag | `src/gamemode/arena-ball.cpp`, `ArenaBall::update` |
| Physical entities, world contacts and stepping | `src/physics/physical-entity.cpp`, `PhysicalEntitySystem::advanceKinematics` |
| RL map mesh | `World::collisionMesh.triangles`, assembled by existing map/collision loading path |
| Existing visible car, camera and debug shapes | `src/vehicles/vehicle-render.cpp`, `src/camera.cpp`, vehicle camera config |
| Scenario execution and regression | `devscripts/rl-regression.py`, `devscripts/scenarios/suites/rl_gold_baseline_v1.json`, `devscripts/scenarios/rocket_*.json` |
| Reference simulation | pinned RocketSim `Arena`, `Car`, `Ball`, `CarControls`, `CarConfig`; bundled Bullet world owned by RocketSim `Arena` |
| Independent library build/cache | `devscripts/rocketsim_dependency.py`, invoked only by `game_build_worker.py`, compiles a separately cached `libRocketSim.a` through the root dev-loop callback when the adapter is in the build manifest. First compile attempt failed at 80/105 sources because it used C++17; retrying the independent dependency with C++20. |

## Design

1. Add an explicit RL backend selector with stable values `mimita` and
   `rocketsim`. Default remains `mimita` until the integration proof is
   complete. Selection is recorded in run metadata and applied only to the
   authoritative RL simulation island.
2. Build RocketSim plus its bundled Bullet sources as an independent static
   library using MinGW GNU C++20 mode. Keep MiMITA and the adapter
   boundary on C++17; the archive boundary may expose only the stable backend
   interface. Cache key includes RocketSim revision and source hash, Bullet source
   hash, MinGW compiler and archiver identities, target architecture, compile
   flags, dependency-build driver version and relevant definitions. Unrelated
   MiMITA edits must not rebuild this target. The root dev-loop remains the only
   process permitted to invoke compilation. The upstream checkout remains
   unmodified. The available toolchain has `ar.exe` but no CMake executable was
   found on PATH or in the configured MSYS2 locations, so an independent
   dev-loop-owned C++ compile/archive step is the current candidate, not an
   assumed CMake build.
3. Keep the adapter behind a MiMITA-owned C++17 interface. Do not expose
   RocketSim or Bullet types through network packets, Lua bindings, render APIs,
   audio, replay formats or public MiMITA headers beyond the backend boundary.
4. Create one RocketSim `Arena` per authoritative `rl_arena` world at 120 Hz.
   Build its static collision world from the already loaded MiMITA triangle
   mesh. Use `THE_VOID` or another verified mode that adds no duplicate default
   arena, then add converted MiMITA static collision shapes. Retain each
   `btTriangleMesh` backing object until the RocketSim arena is destroyed.
5. Bridge semantic controls into `CarControls` once per 120 Hz tick. Seed the
   adapter from existing car/ball states on backend activation, step RocketSim
   once, then copy the resulting authoritative state into the existing MiMITA
   entities before replication and presentation consume it.
6. At the backend ownership boundary, suppress MiMITA vehicle forces, ball
   integration and car/ball/world collision response for entities owned by
   RocketSim. Do not suppress unrelated world/entity physics. If an interaction
   crosses the island boundary, route it through one explicit owner or reject it
   with a diagnostic; never double-step.
7. Clients continue to consume existing server snapshots/interpolation and do
   not create a second authoritative RocketSim simulation. A client prediction
   mode is outside the first proof unless existing networking already requires
   and can prove one single local prediction owner.
8. Backend switching is allowed only at a quiescent tick boundary. Serialize
   the complete mapped state, transfer ownership atomically, and emit one
   transition event. Switching must not reset ball/car state, inputs, boost,
   jump/flip availability or replay tick numbering.

## Units and ordering

RocketSim uses Rocket League units; MiMITA's vehicle/ball bridge uses meters and
meters per second. Convert positions, distances, linear velocity and impulses
using RocketSim's named conversion constants, and angular velocity in radians
per second without a linear scale. Verify mass, inertia, orientation basis,
ball spin and force units in `Math.h`, `RLConst.h`, `PhysState.h`, and
`CarConfig.h` before implementing conversion. One MiMITA authoritative 120 Hz
simulation tick maps to exactly one `Arena::Step(1)` call. Do not substep one
backend independently or advance the other backend for the same entity.

## Failure modes

- Missing/unpinned dependency or a cache-key mismatch: fail backend selection
  visibly; never silently fall back while reporting `rocketsim`.
- C++17/MinGW compile or link incompatibility: fail the dependency build before
  publishing the game DLL; record the first compiler/linker error and cache
  identity.
- Empty or incompatible arena mesh: refuse to start the RocketSim backend and
  identify the mesh hash, triangle count, unit scale and first invalid triangle.
- State bridge rejects invalid quaternion/vector, out-of-range control or stale
  entity ID: record a bounded event and stop that backend tick; do not let the
  second solver take over in the same tick.
- Restart or backend switch: seed once at a tick boundary and preserve entity
  identity and replay continuity; reject partial state transfers.
- Multiplayer ownership ambiguity: authoritative server owns RocketSim state;
  clients render replicated state. Do not apply client contact impulses to the
  authoritative ball.

## Decision log

### 2026-12-13 — Dependency include dirs are searched after the standard headers

Decision: the pinned RocketSim and Bullet include dirs are passed with
`-idirafter` (and `-idirafter` alone) instead of `-I` in
`devscripts/game_build_worker.py`; the adapter's own includes
(`<RocketSim.h>`, `<BulletCollision/...>`, `<Sim/...>`) still resolve because
they have no standard-header counterpart.
Rationale: the pinned Bullet root contains a `VERSION` file whose content is
`3.24`; NTFS is case-insensitive, so an `-I` of `libsrc/bullet3-3.24` made
`#include <version>` (pulled by nlohmann through `avatar.h` -> `player.h`)
resolve to that text file. Attempt `game-dll-20261213T181532195498Z-ce3c05`
failed in `src/debug/debug-visuals-scene.cpp` with
`bullet3-3.24/version:1:1: expected unqualified-id before numeric constant`
and compiled 0 of 13 changed sources; no MiMITA TU was at fault.
Rejected alternatives: editing the pinned checkout (it is hash-checked and must
stay clean), removing the Bullet include dir (the adapter includes
`BulletCollision/...` directly), and applying the dependency dirs only to the
adapter TU (more moving parts for the same result).
Falsifiable check: with the change, `debug-visuals-scene.cpp` and every other
ordinary TU compile, and the first build with a solved dependency phase reaches
the MiMITA link instead of failing on a `version` file.

### 2026-12-13 — `--luau-project` crosses the resident boundary through the environment

Decision: resident `src/network/server.cpp` must not call the game-owned
`LuauScriptHost`; it sets `MIMITA_LUAU_PROJECT` from `--luau-project` and the
game-owned server runtime consumes it when its project override is empty
(`src/luau/luau-script-host.cpp`).
Rationale: `config/source-owners.json` marks `server.cpp` resident and the Luau
host game-owned, so the direct call produced
`undefined reference to LuauScriptHost::setProject` in cold EXE
`exe-build-20261213T134047-c8b802ed` (issue-79cacd8c85d9 class) and ran before a
generation was loaded anyway. The dev-loop already exports the same variable
for every launch, so behavior is unchanged.
Rejected alternatives: adding a host ABI field (an EXE/host-contract change for
one string), and removing `--luau-project` support (would drop the pin for
human-launched servers).
Falsifiable check: the cold EXE links with no game-owned Luau symbol, and a
launch with `--luau-project survive_the_disasters` still loads that project on
the server.

## Acceptance and migration

### Phase 0: dependencies and build

- Verify both license notices and pin the exact RocketSim/Bullet source hashes.
- Add an independent static-library target through the root dev-loop and prove
  a second unrelated MiMITA edit reuses the dependency artifact.
- Compile/link a minimal MiMITA C++17 adapter translation unit against the
  library using the configured MinGW toolchain.

### Phase 1: state and geometry adapter

- Add/remove one car and ball, map states and controls, convert all `rl_arena`
  triangles, and produce a geometry inventory/hash comparison.
- Run isolated collision-shape and round-trip state probes; no gameplay backend
  switch is published until its ownership guard proves no double update.

### Phase 2: playable RocketSim freeplay

Run a visible `rl_arena` freeplay session with RocketSim authoritative. Verify
driving, boosting, wall driving, powersliding, jumping/dodging, front- and
rear-wheel-first landing, car/ball collision, ball drag, and flip availability.
Human handling review remains separate from event assertions.

### Phase 3: controlled comparisons

- Run the existing RL regression suite against both backends on the same source,
  map mesh hash, scenario inputs and measurement windows.
- Record expected and actual states, causal events, frame time/client FPS,
  authoritative tick rate, CPU/RAM, deterministic replay hashes and
  client/server synchronization.
- For every confirmed issue, define and run five meaningful fault mutations
  that break the relevant owner and show the associated assertion failing.
- Retain MiMITA backend until required scenarios pass and the user accepts the
  visible RocketSim run. Do not remove it under this specification.

### Phase 4: decision

Only after phases 0–3 may a separate reviewed proposal consider changing the
default backend or removing the MiMITA implementation. Neither is authorized
here.

## Open blockers

1. Direct compiler evidence: RocketSim/Bullet fail under C++17 at
   `src/CollisionMeshFile/CollisionMeshFile.cpp`; the first diagnostics show
   `std::endian` absent and RocketSim's `constexpr Vec` constructor rejected.
   Strict `-std=c++20` passed that point but then `src/Math/Math.cpp:80`
   failed because `M_PI` is hidden. Retry with `-std=gnu++20`, which enables
   MinGW/GNU extensions, and keep MiMITA C++17. Verify this mixed-standard
   archive boundary in the next approved build. Do not patch the pinned checkout.
2. Need verify the checked-in `rl_arena` collision mesh's coordinate scale,
   winding, trigger filtering, internal edges and duplicate arena shapes against
   RocketSim Bullet's static triangle mesh path.
3. Need resolve tick order against `PhysicalEntitySystem::advanceKinematics`,
   `ArenaBall::update`, replication and contact ownership, including ball and
   car integration exclusions.
4. Need obtain the active RL task owner's response and a disjoint source-file
   plan before editing shared vehicle/system/config owners.
5. Existing baseline is historical and contains known failures/unstable tests;
   latest both-backend scenario results are unavailable until builds/runs occur.

## Review checklist

- `docs/specs/vehicles/rocketsim-parity.md`
- `docs/specs/vehicles/rl-freeplay-1to1.md`
- `docs/specs/vehicles/bullet-vs-mimita-parity-audit.md`
- `docs/specs/vehicles/vehicles.md`
- `docs/specs/physics/` and `docs/architecture/collision/collision.md`
- `docs/specs/networking/networking.md`, `contact-authority.md`, and
  `replicated-entity-pose.md`
- `docs/specs/replay/replay.md`, audio and Luau public-interface specs
- `docs/specs/dev-loop/agent-build-queue.md` and
  `docs/operations/build-and-exe/build-and-exe.md`

## Decision log

### 2026-12-13 — Add a direct RocketSim backend

Decision: implement a selectable RocketSim backend for RL freeplay, preserve
MiMITA as the comparison backend, and do not remove existing physics until the
requested verification is complete.

Rationale: the user explicitly directed direct reuse of the existing pinned
implementation wherever possible, with exactly one backend owning each car and
ball and a playable freeplay proof before any replacement decision. This
supersedes the earlier conditional wording in `rocketsim-parity.md` that library
integration would be considered only after matched evidence establishes its
benefit; the implementation is now user-authorized, while compatibility and
runtime acceptance remain to be proven.

Evidence/context: user request in this task; issue `issue-e5a086b0a441`;
RocketSim revision above; licenses verified from dependency files; current
source/build and ownership blockers are enumerated in this spec.

Agreed by: user for target scope; implementation owners review technical
conversion and build details during the staged work.

### 2026-12-13 — Keep upstream C++20 isolated

Decision: compile the independent pinned RocketSim/Bullet static archive with
`-std=gnu++20` and keep MiMITA translation units and the adapter boundary on
C++17.

Rationale and evidence: attempt
`game-dll-20261213T173354571740Z-a7d865` used strict C++17 and failed at
`src/CollisionMeshFile/CollisionMeshFile.cpp` after 80/105 dependency sources
on `std::endian` and RocketSim's constexpr vector constructor. Attempt
`game-dll-20261213T175030999030Z-13652b` used strict C++20, passed those errors,
then failed at `src/Math/Math.cpp:80` because `M_PI` was hidden. Both attempts
failed before archive creation and MiMITA adapter compilation.

The `gnu++20` retry is a hypothesis based on the observed missing GNU math
constant under strict `c++20`; compilation has not yet verified it.

Falsifiable check: the next approved build must create a hashed
`libRocketSim.a`, compile the adapter/Game DLL under MiMITA C++17, and link the
published DLL. A follow-up build must report a cache hit for the identical
RocketSim source/toolchain/flags key.
