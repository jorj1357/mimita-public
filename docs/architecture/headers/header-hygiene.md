# Header hygiene and fan-out budget

## R-HEADER-USAGE-01 — Header usage analysis

Decision 2026-12-25, `issue-196c3045b4cb`. Pilot the removal of
`physics-types.h` from `debug-visuals.h`. Its two physics types occur only
in reference parameters, so forward declarations preserve the function
signatures. Include the definitions in the implementation. The baseline
compiler graph reports 338 physics dependents and 138 debug-visuals dependents.
The expected reduction is limited to consumers with no other path to the
physics header. Verify the rebuilt dependency graph and DLL link before
claiming a reduction. Existing wire structs and object layouts stay unchanged.

Decision 2026-12-25, `issue-196c3045b4cb`. Review the Debug facade's
`structured-log.h` include as the next tranche. The facade's declarations use
no structured logging types. The project include graph predicts 162 sources
could lose that dependency, with six apparent direct structured API users
requiring explicit includes. Move those includes to their users and retain
all existing function signatures and logger definitions. This is a broad
one-time rebuild. Validate the full DLL link and actual compiler depfiles;
lexical analysis cannot establish all transitive requirements.

Decision 2026-12-25, `issue-196c3045b4cb`. Narrow
`community-match-client.h` to forward declarations of its three packet
reference parameters. Include the gamemode schema in the implementation.
The umbrella currently reaches 201 sources and this header reaches 28.
Verify packet fanout after compilation. Packet definitions, packing and IDs
remain unchanged.

Build 838eec exposed that the community header also stores
`ProceduralWorldNetworkState` by value and uses `DUEL_PHASE_WAITING`.
Include the gamemode schema there, with its current snapshot and combat
assertion prerequisites. The narrower dependency is verified by the next build.

Attempt 0f84df also exposed player packet size assertions in the gamemode
schema. Include `packet-player.h` before the gamemode schema. All external
`sizeof` references in that schema have been checked against their owners.

Decision 2026-12-26, `issue-25f5d7eea1d8` (owner `header-fanout-impl`).
Implement the safe header fan-out program and measure it on compiler depfiles
instead of lexical includes. Chosen option: remove the unused
`debug-log.h` -> `config.h` edge and `map_common.h` -> `map-mesh-types.h` edge;
narrow hub headers (`terminal-state.h`, `resident-state-module.h`,
`multiplayer-context.h`, `server.h`, `world.h`, `camera.h`, replay/duel/weapon
headers) with forward declarations and direct includes at actual consumers;
split vocabulary headers into one-concept headers (`collision-constants.h`,
`collision-primitives.h`, `collision-owner-kind.h`, `collision-mesh-types.h`,
`physics-body-types.h`, `chunk-size.h`, `actor-final-pose-state.h`,
`weapon-definition.h`, `weapon-runtime-types.h`, `weapon-bounce-mode.h`,
`avatar-cosmetic-types.h`, `chat-state.h`, `audio-buffer-analysis.h`); and
move packet IDs and top-level structs out of `packets.h` into
`packet-ids.h`, `packet-header.h`, `packet-player.h`, `packet-combat.h`, and
`packet-session.h`, leaving `packets.h` as an umbrella with zero active
dependents. Rejected options: splitting wire structs or changing enum
underlying types/layouts to make more types forward-declarable was rejected
because it changes protocol/layout/ABI contracts for a compile-time metric;
duplicating declarations or creating parallel owners was rejected because it
breaks one-owner and can drift; moving includes by lexical scans alone was
rejected because compiler depfiles are the authority. Retained floors are
real by-value and API users (for example `collision-primitives.h` 300,
`map-mesh-types.h` 292, `physics/movement/movement-types.h` 282,
`vip/vip-appearance.h` 270, `avatar-rig.h` 266, `actor-body.h` 258,
`debug-log.h` 248, `structured-log.h` 243; `pch.h` 697 is forced include).
Measured before/after compiler graph for generation 1594 build
`game-dll-20261226T031152568014Z-468149`: `physics-types.h` 308 -> 0
(`collision-primitives.h` new floor 300), `weapon-types.h` 289 -> 0
(`weapon-runtime-types.h` new floor 235, `weapon-definition.h` new floor 161),
`config.h` 280 -> 65, `debug-log.h` 272 -> 248,
`weapon-collision-config.h` 250 -> 6, `actor-final-pose.h` 250 -> 7,
`avatar.h` 262 -> 40, `chat-bubble.h` 256 -> 23, `map_common.h` 218 -> 158,
`map-mesh-types.h` 305 -> 292, `physics/config.h` 231 -> 117, `packets.h`
176 -> 0, `replay-factory.h` 128 -> 22, `replay-camera.h` 126 -> 6,
`weapon-viewmodel.h` 128 -> 31, `duel.h` 102 -> 27, `replay.h` 153 -> 70,
`game-host-abi.h` 170 -> 121, `world.h` 179 -> 140, `camera.h` 160 -> 125.
Falsifiable check and result: dependent compiler counts must fall without
changing packet IDs, wire sizes, or runtime join/snapshot behavior. Generation
1594 compiled 101/695 skipped in 168.852 s (published 2026-12-26T03:15Z); the
generated `packet-registry-v1.h` is byte-identical (89 packets) and
`packet_registry_codegen.py --check` passes; 39 focused Python tests pass;
isolated run `20261226_032041` (EXE SHA-256
`bc65184e...0ada6b`, pinned generation 1594, hot-swapped to published 1595)
joined, applied 6934 snapshots with 0 missed, and completed a client terminal
command. Remaining ranked opportunities are queued in `issue-25f5d7eea1d8`:
move by-value cold state behind handles (VIP/rig/body/animation/input), split
physics primitives by value/reference use, narrow packet player/snapshot common
headers after multiplayer queues are pimpl'd, and consolidate the remaining
audit-only `debug-log`/logger floor.

Decision 2026-12-26, `issue-25f5d7eea1d8` (owner `player-fanout`), Player
hybrid boundary phase 2. Investigation of `class Player` found that its
by-value members, not unused includes, are the dominant remaining fan-out
transmitter: `physics-body-types.h` 233, `animation-clip-types.h` 235,
`weapon-bounce-mode.h` 233, `avatar-cosmetic-types.h` 245, `chat-state.h` 233,
`avatar-rig.h` 266, `vip-appearance.h` 270, `actor-body.h` 258,
`weapon-runtime-types.h` 235, `map-mesh-types.h` 292, `movement-types.h` 282,
`collision-primitives.h` 300. Chosen option: keep hot simulation fields
(position, velocity, movement/jump/dash/ground/contact state, input) by value;
move cold/configuration and presentation-only state out of the Player header
without changing gameplay or network contracts:
1. move the animation configuration vocabulary (`AvatarStateMap`,
   `AvatarAnimationSet`, `WeaponPoseConfig`, `LayeredAnimConfig`,
   `PoseOverlayConfig`, `DashPoseConfig`, `FreezePoseConfig`,
   `PlayerProceduralConfig`) to `entities/player-animation-types.h`; Player
   keeps only a forward-declared `const AvatarAnimationSet*` pointer;
   `player-avatar-animations.h` and `player-animation-config.h` include the new
   owner instead of `player.h`;
2. move `PendingPlayerModel` (and its `tinygltf`/JSON dependency) to
   `entities/player-model-load.h`, which only the loader implementation
   includes; `player.h` keeps a forward-declared `shared_ptr<PendingPlayerModel>`;
3. store cosmetic slots in an immutable shared vector behind the existing
   `getCosmetics`/`setCosmetics` methods plus `clearCosmetics`, so `player.h`
   only forward-declares `CosmeticSlot`;
4. wrap `ActorChatState` and `WeaponCollisionRuntimeDebug` in opaque value
   handles with deep-copy semantics and accessors/operators, moving their
   definitions to `gui/hud/chat-state.h` and
   `combat/weapon-collision-debug.h`; Player copy/move behavior must remain
   value-equivalent (deep copy on Player copy, no shared mutable state);
5. store the immutable per-avatar `AvatarRig` as a shared immutable value
   behind `avatarRig()`/`setAvatarRig()` (the same lifetime model already used
   by Player's `animationSet` pointer into `AvatarAnimationRegistry`), so
   `player.h` only forward-declares `AvatarRig`.

Rejected options: moving type definitions into another header while keeping
the same by-value Player members was rejected because the new header simply
inherits the same 233-300 dependent fan-out; putting hot simulation fields
behind pointers was rejected because it adds hot-loop indirection for no
header win; splitting wire structs or changing packet layouts was rejected
because network and ABI contracts stay unchanged; duplicating declarations or
adding parallel owners was rejected because they drift. Falsifiable check:
after a shared approved DLL build, compiler depfiles must show reduced fan-out
for the split headers without changing packet IDs, wire sizes, Player copy
semantics, or runtime join/snapshot behavior. Specifically expected compiler
reductions relative to the generation-1603 graph: `animation-clip-types.h`
235 -> only animation/avatar/editor consumers; `avatar-cosmetic-types.h`
245 -> ~40; `chat-state.h` 233 -> ~23; `weapon-bounce-mode.h` 233 -> ~6;
`avatar-rig.h` 266 -> ~107; `player.h` must not include any of those headers
and `player-avatar-animations.h`/`player-animation-config.h` must no longer
depend on `player.h`. Validate with a full approved build, dependency graph,
packet registry check, focused tests, and a pinned isolated join/snapshot run.
Rollback is per-change: restore the by-value member/include and remove the new
header include from affected consumers.

Measured result (2026-12-26, generation 1610, build
`game-dll-20261226T181013677916Z-bc19cf`, revision
`cced25bf5bbfc0ed8c30041571c39e1d379f08557bdf159048ac95e2858a66a0`; compiler
depfiles: 861, 715 sources, 718 headers, 0 stale). Actual before -> after:
`avatar-cosmetic-types.h` 245 -> 41, `chat-state.h` 233 -> 25,
`weapon-bounce-mode.h` 233 -> 12, `avatar-rig.h` 266 -> 117,
`animation-clip-types.h` 235 -> 36, `vip-appearance.h` 270 -> 157,
`actor-body.h` 258 -> 92, `actor-final-pose-state.h` 233 -> 98,
`player.h` 233 -> 228; new headers `player-animation-types.h` 34,
`weapon-collision-debug.h` 9, `player-model-load.h` 1. `player.h` no longer
includes any of `animation-clip-types.h`, `avatar-cosmetic-types.h`,
`chat-state.h`, `weapon-bounce-mode.h`, `avatar-rig.h`, `actor-body.h`,
`actor-final-pose-state.h`, `vip-appearance.h`, `tinygltf/tiny_gltf.h` or
`nlohmann/json.hpp`. `config/header-fanout-allowlist.json` was ratcheted to the
measured maxima for these headers; six pre-existing growth entries were not
raised (`pch.h`, `movement-types.h`, `structured-log.h`, `ui-system.h`,
`terminal.h`, `game-state.h`). Build 1610 compiled 122/674 skipped in 308.475s
(compile 284.184s, link 5.410s); earlier convergence attempts failed only on
direct complete-type errors exposed by the removed hub includes (`player.cpp`
aggregate value-init, `aim-commands.cpp` incomplete Player,
`multiplayer-tick.cpp` VIP accessor, `main-menu-command-module.cpp` incomplete
ActorChatState, `player-animation.cpp` rig scope, `main-systems.cpp` incomplete
AnimationSet). Verification: packet registry check `ok packets=89` with no
generated header diff; 45 focused Python tests pass; isolated run
`20261226_181713` pinned EXE `2026-12-26T03:38:38.587791Z` and generation 1610
loaded `game-g1610.dll` on server and client (SHA-256 `6c1cf889...`), accepted
client join, applied 6752 snapshots with 0 missed, and completed command
`agent.snapshot` at tick 2567. Remaining Player by-value floors are
`collision-primitives.h` 298, `map-mesh-types.h` 287, `movement-types.h` 280,
`physics-body-types.h` 228, `weapon-runtime-types.h` 231, `vip-appearance.h`
157, `avatar-rig.h` 117, `actor-final-pose-state.h` 98 and `actor-body.h` 92;
reducing them further needs the model/weapon-runtime/movement ownership
changes listed in `issue-25f5d7eea1d8`.

The dependency graph tool should report which declarations in a selected
header are mentioned by files that directly include it. Report source and
header consumers separately, alongside the compiler-derived affected-source
count and stale-dependency coverage. This lexical analysis identifies candidates
for review. It cannot establish that an include is safe to remove.

Use `python devscripts/dependency_graph.py --usage src/entities/player.h` for
the summary and `--usage-json` for the consumer details. Scan project sources
and headers under `src`. Preserve the existing graph and gate behavior.

Use `--usage-top 20` to rank and summarize multiple headers from one scan.
Use `--usage-top 0` to include all headers in the dependency graph.
The JSON form includes consumer details for each selected header.

Good evidence is a direct include with its source location and observed
declaration names. Bad evidence is an automatic removal based solely on a
missing name, since macros, inferred types and transitive dependencies may
require the include. Validate proposed changes through the root dev-loop.

### Decision log

2026-12-22, `ctx-7845ffacf7f6`, `issue-196c3045b4cb`. Extend the existing
dependency graph with a read-only usage report. A separate scanner would
duplicate the dependency inventory. Measure the player header and repeat the
report on other high-fan-out headers to check its usefulness.

The first separation moves the existing animation clip declarations into
`src/entities/animation-clip-types.h`. The animation sampler includes that
header directly. `player.h` continues to expose the declarations to existing
consumers. This preserves their source compatibility while removing the
sampler's dependency on the full player definition. The initial move causes
a one-time rebuild of existing player consumers.

Status: active architecture rule; NPC/FCS tranche in progress, broader split
tracked by `issue-196c3045b4cb`.

## Purpose

Reduce edit-to-evidence time by making a header change rebuild as few
translation units as practical. Hot game-DLL reload is one accelerator; this
rule also covers config/data reload, smaller translation units, warm runtimes,
and offline journal analysis.

A successful build is not behavior proof. Header work is compile-latency work
and must stay behavior-neutral unless a separate behavior proof exists.

## Measure first

Use the compiler-generated dependency graph, not intuition:

```text
python devscripts/dependency_graph.py --top 50
python devscripts/dependency_graph.py --affected <header>
python devscripts/dependency_graph.py --dependents <header>
```

Record the affected-source count in the build note for any header edit.

## Baseline (2026-11-23)

Direct fan-in from `devscripts/dependency_graph.py`:

| Header | Fan-in | Classification | First action |
|---|---:|---|---|
| `src/pch.h` | 456 | Precompiled header, third-party only | Keep stable; never add project headers. |
| `src/debug/structured-log.h` | 355 | Resident logging interface | One-time cold split after NPC tranche; ABI review. |
| `src/physics/physics-types.h` | 313 | Physics/collision vocabulary | Split by concept (later tranche). |
| `src/physics/movement/movement-types.h` | 293 | Movement vocabulary | Split command/state/config/contact. |
| `src/combat/weapon-types.h` | 287 | Weapon definition/runtime | Split ids/definition/runtime/recoil. |
| `src/vip/vip-appearance.h` | 287 | Cosmetic types | Remove from broad aggregates. |
| `src/map/map-mesh-types.h` | 285 | Map/collision/render types | Split collision from render mesh types. |
| `src/config.h` | 284 | Global debug flags | Split by domain; NPC flags first. |
| `src/entities/avatar-rig.h` | 281 | Rig/capability types | Split identity from render/movement data. |
| `src/debug/debug-log.h` | 276 | Debug macros | Keep thin; split formatting if needed. |
| `src/entities/actor-body.h` | 271 | Actor body state | Split body/collision/animation. |
| `src/avatar/avatar-autosave.h` | 255 | Autosave types | Keep out of generic actor headers. |
| `src/avatar/avatar.h` | 255 | Avatar types | Include only in avatar owners. |
| `src/gui/hud/chat-bubble.h` | 244 | HUD type | Remove from non-HUD includes. |
| `src/combat/weapon-collision-config.h` | 243 | Collision config | Split from generic weapon types. |
| `src/entities/player.h` | 243 | Player aggregate (958 lines) | Hybrid split after NPC tranche. |
| `src/physics/movement/actor-final-pose.h` | 243 | Final-pose state/solver | Split state from solver interface. |
| `src/physics/config.h` | 228 | Global dimensions/movement constants | Extract `player-dimensions.h`. |
| `src/map/map_common.h` | 210 | Map common | Narrow includes. |
| `src/network/packets.h` | 187 | Packet aggregate | Per-family schema includes only. |
| packet schema headers | 182 each | Network schema aggregates | Include only in network owners. |
| `src/host/abi/game-host-abi.h` | 180 | Cold ABI | Change only with EXE/ABI review. |
| `src/npc/npc.h` | 143 | NPC aggregate (464 lines) | First active tranche. |
| `src/npc/npc-utility.h` | 147 | Utility types/actions | Split pure types from executor. |
| `src/npc/npc-behavior.h` | 145 | Behavior tuning | Split types from profile execution. |

Observed build cost: changing `src/npc/npc.h` affected 143 sources and the
gen568 whole-game build took 1,756.786 s across 642 sources.

## Header classes

Every header states its purpose, owner, and one class:

- **POD/type header** — no behavior, no heavy includes, safe to include widely.
- **Owner interface** — declares one owner; forward-declares other owners.
- **Implementation detail** — included only by that owner's `.cpp` or a narrow
  detail header.
- **Cold ABI** — `src/host/abi/**`; changing it requires EXE/ABI review.
- **PCH** — third-party and system only; no project headers.

## Rules

1. One concept per header. Do not append unrelated types to a common header.
2. Public headers forward-declare unless the interface needs the complete type.
3. Include only what the declaration needs; move includes to the `.cpp`.
4. Include direction is one-way: `*-types.h` → owner interface → orchestration.
   Never include a higher layer from a lower layer.
5. No project headers in `src/pch.h`.
6. A new cross-owner call uses a narrow interface header with plain data, not a
   full mutable owner class.
7. Prefer composition of small state sub-structs over one large mutable class.
   Hot simulation fields stay by value; cold animation/network/render/cosmetic
   state may move behind pointers or separate headers (hybrid boundary).
8. Header-only changes are behavior-neutral. Do not mix them with gameplay
   changes in the same build.
9. Split large translation units along owners when practical so one edit
   compiles less.
10. Prefer JSON/config/data for tuning; compile only for structural behavior.

## Fan-out budget

For a changed header, use `dependency_graph.py --affected`:

| Affected sources | Requirement |
|---:|---|
| 0–20 | Normal header edit. |
| 21–50 | State the count in the build note and keep the change narrow. |
| 51–100 | Write a short fanout plan in the issue/build note before editing. |
| >100 | Human/root review before editing; prefer splitting first. |

No new common header above 100 affected sources. Existing high-fanout headers
are reduced in tranches, not by adding more to them.

## Workflow

1. Run `dependency_graph.py --affected <header>`.
2. If over budget, split into type/interface/detail headers before adding.
3. Use an edit lease for each header.
4. Build header-only changes separately from behavior changes; request one
   batch build through the root dev-loop after the split is coherent.
5. Re-run the dependency graph and record the before/after affected counts and
   build time.
6. Update the feature record or issue with the measurement.

## Tooling

- `devscripts/dependency_graph.py` — report-only fan-in and affected sets.
- `devscripts/cold_change_guard.py` — `HEADER_REVIEW`, `COLD_ABI`, and owner
  classification before a build.
- `devscripts/build-note.py` — include the affected-source count for header
  edits.
- Planned `header_budget_check.py` — report-only first, then warn/fail on
  changed headers over budget.

## Tranches

1. **NPC/FCS bubble (current):** `src/npc/**`, `src/entities/player.h`,
   `src/entities/actor-body.h`, `src/physics/movement/actor-final-pose.h`,
   `src/physics/config.h`, `src/config.h` NPC debug flags.
2. **Physics/movement/weapon/map/avatar types.**
3. **Network packet aggregates.**
4. **Cold headers** (`structured-log.h`, `game-host-abi.h`) only with a measured
   reason and EXE/ABI review.

Broad tracking issue: `issue-196c3045b4cb`.

## Acceptance

- `src/npc/npc.h` affected sources: 143 → target <50.
- `src/entities/player.h`: 243 → target <80.
- A single NPC debug flag or player-dimension change: <20 affected sources.
- One narrow header edit: target <60 s build.
- Before/after dependency-graph and real build-time evidence recorded.
- No behavior change in a header-only build.
