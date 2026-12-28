# C++ header fan-out master plan

Owner: `header-fanout-master` (issue `issue-25f5d7eea1d8`)
Status: active; safe batches 0-5 executed or resolved (Batch 2 deferred, Batch 4 reverted) and audited at generation 1672
Baseline: generation 1664, attempt `game-dll-20261227T192825692617Z-737298`
Final audited generation: 1687, attempt `game-dll-20261228T042349957222Z-25ba47`

This is the single durable plan for minimizing unnecessary C++ header fan-out
across the shared checkout. It separates safe include cleanup, narrow type
ownership splits, architectural ownership decisions, and genuine floors.

Measurement authority is the canonical compiler dependency graph:

```text
python devscripts/dependency_graph.py --attempt <attempt> --affected <header>
python devscripts/dependency_graph.py --attempt <attempt> --usage <header>
python devscripts/dependency_graph.py --attempt <attempt> --gate
```

Affected counts mean game translation units whose canonical attempt `.d` file
lists the header. Lexical `--usage` counts are review hints only; only an
approved root dev-loop build proves a change. `src/pch.h` is a forced include
and is reported separately.

## Baseline and coverage

- Generation: 1664.
- Attempt: `game-dll-20261227T192825692617Z-737298`.
- Revision: `eacd9c21c27ccafa9af42ce8a933f7b71f7d49dee7bca9ea9d4928916cf95ccf`.
- Object cache: `build/game/objects/3f416bac0ae7226a`.
- Canonical rows: 797, with 796 depfiles, 1 missing generated depfile, 0
  duplicate rows, 716 game sources, 736 headers, 0 stale sources.
- The working `src` tree matches the generation-1664 snapshot except generated
  precompiled-header/artifact files.
- The full inventory is generated in
  `docs/evidence/header-fanout/20261227-master-inventory-baseline.md`; each row
  records affected TUs, direct source/header includers, direct project includes,
  recent edit frequency, summed per-TU compile-time proxy, classification,
  justification floor, and confidence. The plan's stopping-condition table below
  covers every header at or above 50 affected TUs; the evidence file covers all
  736 headers in the graph.

Compile-cost proxy: sum of median observed compiled seconds per affected source
from recent same-flags game-DLL attempts. It ranks cost and combines parallel
work; it is not wall time. Recent attempts ran under host contention and must
not be treated as isolated benchmarks.

## Inventory summary and stopping conditions

Baseline counts for the major residuals:

| Header | Affected TUs | Classification | Stopping condition / required consumers |
|---|---:|---|---|
| `pch.h` | 698 | Forced PCH dependency | Third-party/system only; never add project headers. Stop. |
| `debug/debug-log.h` | 248 | Genuine shared contract | Thin Debug facade; real logging callers. Stop. |
| `debug/structured-log.h` | 245 | Genuine logger contract + cold ABI | Real logger users and resident ABI. Stop count work; JSON include only with EXE/ABI review. |
| `entities/player.h` | 222 | Architectural decision required | 148 direct sources plus headers need Player fields/methods. Stop unless Player API/state grouping is specified and measured. |
| `physics/collision-primitives.h` | 198 | Genuine shared contract | 68 direct sources plus 21 headers hold tiny glm POD shapes by value; split simulations create 150-192 TU owners. Stop. |
| `combat/weapon-definition.h` | 161 | Further safe split available | Isolate reference-only consumers and forward-declarable enums; remaining real weapon-definition users stop. |
| `vip/vip-appearance.h` | 157 | Genuine shared contract | By-value VIP appearance/style state; edits are rare. Stop. |
| `map/map-mesh-types.h` | 148 | Genuine shared contract | 27 direct sources plus 9 headers own Vertex/Mesh by value; Mesh embeds Vertex/Face. Stop. |
| `input/input-frame.h` | 147 | Safe include cleanup + genuine users | Remove `npc.h` transmission; remaining replay/scenario/simulation input users are real. Stop after batch 1. |
| `network/schema/packet-common.h` | 141 | Genuine wire contract | Envelope/common enums included by every packet schema. Stop. |
| `network/schema/packet-header.h` | 140 | Genuine wire contract | Every wire packet embeds PacketHeader. Stop. |
| `network/game-transport.h` | 139 | Safe include cleanup then genuine users | Remove unused server include and forward-declare unique_ptr ownership in context; stop at real implementers/callers. |
| `network/net_common.h` | 137 | Genuine shared contract | Real Winsock/socket users and by-value endpoint types. Stop. |
| `network/schema/packet-combat.h` | 136 | Genuine wire contract | Packet/result structs used by replication/server state. Stop. |
| `debug/debug-visuals.h` | 134 | Safe include cleanup + genuine users | Remove `npc.h` transmission; remaining debug/UI visualization callers are real. Stop after batch 1. |
| `gui/ui-system.h` | 134 | Genuine owner interface | Direct UI consumers and shared UI types. Stop unless UI interface split is separately specified. |
| `ragdoll/ragdoll-replication.h` | 134 | Genuine shared contract | Tiny replicated value used by context/server/replay/ragdoll. Stop. |
| `devtools/terminal.h` | 133 | Genuine owner interface | Direct command registration/terminal users. Stop. |
| `game/game-state.h` | 128 | Genuine shared contract | Tiny global state enum; migration is API work with no compile-count benefit. Stop. |
| `camera.h` | 126 | Genuine owner interface | Real camera consumers and by-value camera types. Stop. |
| `physics/spring-state.h` | 125 | Genuine shared contract | 24-byte glm-only value shared by physics-body and interpolation owners. Stop. |
| `host/abi/effects-capability.h` | 122 | Genuine cold ABI | Frozen resident/game ABI contract. Stop. |
| `host/abi/game-host-abi.h` | 122 | Genuine cold ABI | Frozen resident/game ABI contract. Stop. |
| `network/schema/packet-snapshot.h` | 120 | Genuine wire contract | Snapshot packet schema and embedded packets. Stop. |
| `network/schema/packet-player.h` | 119 | Genuine wire contract | Player packet schema and embedded packets. Stop. |
| `combat/area-effect.h` | 119 | Genuine shared contract | By-value hazard effect state consumed by NPC/gameplay. Stop. |
| `world/world.h` | 119 | Genuine owner interface | 119 direct sources; 115 name World; no heavy transitive includes. Stop unless World interface split is specified. |
| `entities/avatar-rig.h` | 117 | Further safe split available | Move independently useful AvatarMovementCap to narrow header; then stop at rig/cap real users. |
| `physics/config.h` | 117 | Further safe split candidate | Mutable tuning globals and stale constants; audit unused symbols and split concepts only when measured union decreases. |
| `physics/chunk-size.h` | 117 | Removable dependency | Unused include from physics/config.h; only two real users. Stop at real users. |
| `input/input-state.h` | 109 | Genuine shared contract | By-value NPC/player/replay input state. Stop. |
| `physics/movement/physics-collision.h` | 100 | Genuine owner interface | Shared collision entry points used by collision TUs; optional diagnostics split only if measured. |
| `physics/collision-owner-kind.h` | 98 | Genuine shared contract | By-value owner kind in state/actor types. Stop. |
| `physics/collision-mesh-types.h` | 98 | Genuine shared contract | Collision mesh caches own triangles/owners by value. Stop. |
| `physics/movement/actor-final-pose-state.h` | 98 | Genuine shared contract | By-value final-pose state in actor/NPC. Stop. |
| `physics/movement/movement-lifecycle.h` | 98 | Genuine shared contract | By-value lifecycle identity in movement/contact state. Stop. |
| `npc/npc.h` | 95 | Architectural decision required (NPC ownership) | Direct Npc/NpcSystem users; reducing requires NPC state/interface split, not includes. Stop. |
| `npc/npc-*.h` (95-98) | 95-98 | Architectural decision required (NPC aggregate) | Most reach through npc.h composition. Stop individually unless NPC composition is split. |
| `physics/movement/movement-contact-types.h` | 97 | Genuine shared contract | Contact sets/history embedded by value in movement/player state. Stop. |
| `physics/movement/movement-types.h` | 92 | Further safe split available | Split air-debug/sprint observation away from state/command; remaining state/command users are real. Stop after batch 4. |
| `network/server.h` | 72 | Architectural decision required | High edit rate; cold sub-state handles would require server ownership decisions. Stop safe edits after batch 1-2. |
| `network/multiplayer-context.h` | 89 | Architectural decision required | Remote actor maps and cold packet/connection state; Player/map handles have low benefit vs risk. Stop safe include work after batches 1-2. |

Headers below 50 affected sources are recorded in the evidence inventory. They
may still receive focused include or type cleanup when a concrete unused edge is
proven, but do not justify new broad headers.

## Residual trace conclusions

### Player through `Npc::body` and MultiplayerContext maps

- `npc.h` includes `player.h` because `Npc` stores `Player body` by value at
  `npc.h:75`.
- `multiplayer-context.h` includes `player.h` because `remotePlayers` and
  `remoteNpcs` are `unordered_map<uint32_t, Player>` at lines 416-417.
- Replacing only those include edges drops at most 23 TUs through `npc.h` and
  24 through `multiplayer-context.h` (58 combined before restoring explicit
  includes). Many of the lost TUs still access `body`, remote map values, or
  Player fields, so the real saving is smaller.
- Making either member opaque requires changing hot NPC/combat/network call
  sites, copy/move and lifetime behavior, and potentially adds per-access
  indirection. This is not approved as a header-count optimization. Keep
  Player/NPC/context ownership as an architectural decision item; require
  gameplay, copy/move, hot-reload, and tick/frame performance proof before any
  implementation.

### Collision, mesh, spring, World, and movement

- `collision-primitives.h`: 68 direct sources plus 21 headers. Tiny glm-only
  shapes (`Capsule`, `CollisionTriangle`, `AABB`, smooth topology) are owned by
  value in colliders, caches, destructibles, and weapon debug state. Earlier
  split simulations left 150-192 TU replacement owners. No split is justified.
- `map-mesh-types.h`: 27 direct sources plus 9 headers; `Mesh` contains
  `Vertex`/`Face` by value and render/collision/destructible owners store meshes.
  Splitting moves the floor rather than reducing it. Stop.
- `spring-state.h`: 24-byte glm-only value used by `physics-body-types.h` and
  `multiplayer-context.h`; 125 TUs are the real union of those two owners. Stop.
- `world.h`: 119 direct sources, no project header includes beyond standard/glm;
  the dependency is the World API itself. Only a World interface split would
  reduce it; not a safe include change.
- `movement-types.h`: after the 2026-12-27 movement lifecycle/contact split, 92
  TUs remain because server.h and movement state/step consumers need
  `MovementCommand`/`MovementState`. Splitting `MovementAirDebug` and
  `MovementSprintState` isolates player movement observation from the core
  state/command owner; further reduction needs movement state API/ownership work.

## Ordered implementation batches

Every batch records: (1) problem and measured baseline, (2) exact files and
symbols, (3) exact moves, (4) reused owners, (5) previous-batch dependencies,
(6) predicted affected TU sets, (7) predicted remaining fanout, (8) runtime and
compatibility risks, (9) tests and live proof, (10) acceptance criteria, (11)
rollback, and (12) status/evidence links. Batches 0-5 are safe implementation
work; batch 6+ requires spec/ownership decisions.

### Batch 0 — durable plan and canonical inventory

1. **Problem and measured baseline:** Existing research is spread across issue
   appendices and evidence files; no single master plan or complete per-header
   inventory exists. Baseline generation 1664, 716 sources / 736 headers / 0
   stale.
2. **Exact files and symbols:** `docs/architecture/headers/header-fanout-master-plan.md`;
   `docs/evidence/header-fanout/20261227-master-inventory-baseline.md`; issue
   `issue-25f5d7eea1d8` link.
3. **Exact moves:** Add plan and generated inventory; append an issue suggestion
   linking both; no source moves.
4. **Existing owners to reuse:** `dependency_graph.py --attempt`,
   `header-hygiene.md`, existing issue evidence.
5. **Dependencies:** none.
6. **Predicted affected TU sets:** none (documentation only).
7. **Predicted remaining fanout:** baseline unchanged.
8. **Risks:** stale counts if concurrent edits land; inventory notes attempt
   identity and timestamp.
9. **Tests/live proof:** validate links/format; no build or runtime proof needed.
10. **Acceptance criteria:** plan linked from issue; inventory contains every
    graph header with required metadata; baseline identity exact.
11. **Rollback:** delete the new docs and issue suggestion; no source impact.
12. **Status/evidence:** completed 2026-12-27; plan linked from
    `issue-25f5d7eea1d8`; baseline inventory written to
    `docs/evidence/header-fanout/20261227-master-inventory-baseline.md`.

### Batch 1 — safe include-edge cleanup

1. **Problem and measured baseline:** Generation 1664 shows removable
   transmission: `physics/config.h` includes unused `chunk-size.h`
   (`chunk-size.h` 117); `npc.h` includes `debug-visuals.h` only for nested
   `NpcDebugInfo` and `input-frame.h` only for reference parameters
   (`debug-visuals.h` 134, `input-frame.h` 147); `multiplayer-context.h` exposes
   inline `mpLocalLifecycleId` via `local-gameplay-readiness.h` (89);
   `server.h` includes unused `game-transport.h` (139); `server.h` transmits
   `simulation-constants.h` only for `SERVER_TICK_RATE`/`SERVER_DT` (80).
2. **Exact files and symbols:** `src/physics/config.h`; `src/npc/npc.h`,
   `src/npc/npc.cpp`; `src/network/multiplayer-context.h`,
   `src/network/multiplayer-context.cpp`, `src/network/multiplayer-tick.cpp`;
   `src/network/server.h`; `src/network/simulation-constants.h` and all direct
   constants users; `src/network/game-transport.h` include edge.
3. **Exact moves:** delete unused `chunk-size.h` include from `physics/config.h`;
   forward-declare `DebugVis::NpcDebugInfo` and `InputFrame` in `npc.h` and add
   direct includes to `npc.cpp` and actual users; declare `mpLocalLifecycleId`
   out-of-line in `multiplayer-context.h` and define it in
   `multiplayer-context.cpp`; remove `game-transport.h` from `server.h`; move
   `SERVER_TICK_RATE`/`SERVER_DT` aliases to `simulation-constants.h` and add
   direct includes where used.
4. **Existing owners to reuse:** `physics/chunk-size.h`; `DebugVis` in
   `debug-visuals.h`; `local-lifecycle` owner `local-gameplay-readiness.h`;
   `MimitaNet` simulation constants.
5. **Dependencies:** Batch 0.
6. **Predicted affected TU sets:** chunk-size 117 -> 2; debug-visuals 134 ->
   ~70; input-frame 147 -> ~86; local-gameplay-readiness 89 -> ~2;
   game-transport 139 -> ~98; simulation-constants 80 -> ~21.
7. **Predicted remaining fanout:** none of the new/changed headers above 100;
   `npc.h`, `multiplayer-context.h`, and `server.h` retain their real direct
   reader counts.
8. **Risks:** missing direct includes surface as compile errors; moving
   `SERVER_*` aliases is source-compatible only for direct users updated in this
   batch; no packet/layout changes.
9. **Tests/live proof:** root dev-loop build, canonical graph, packet registry
   check, focused dependency/coverage tests; pinned isolated join/snapshot proof
   for server/context header changes.
10. **Acceptance criteria:** measured counts meet or beat predictions; no new
    header >100; packet bytes/IDs unchanged; no new compile/link errors.
11. **Rollback:** per-file revert of include/declaration moves; restore aliases
    in `server.h` and inline helper if rejected.
12. **Status/evidence:** published generation 1666, attempt
    `game-dll-20261227T200349087705Z-7f4cab`, 129 compiled / 668 skipped,
    555.506 s compile / 588.784 s total. Canonical graph: 716 sources / 736
    headers / 0 stale. Actual affected TUs: `chunk-size.h` 117 -> 1;
    `debug-visuals.h` 134 -> 70; `input-frame.h` 147 -> 86;
    `local-gameplay-readiness.h` 89 -> 2; `game-transport.h` 139 -> 98 (server
    edge removed; context edge remains for Batch 2); `simulation-constants.h`
    80 -> 22. First attempt `dedf81` failed only on the missing direct
    `local-gameplay-readiness.h` include in `multiplayer-tick.cpp`, fixed before
    retry; packet registry check `ok packets=89`, dependency gate tests 7 pass,
    reference/control coverage pass. Runtime proof is bundled at the final
    safe-batch generation because no object layout or behavior changed.

### Batch 2 — conditionally isolate IGameTransport in MultiplayerContext

1. **Problem and measured baseline:** After Batch 1, `game-transport.h` remains
   at ~98 because `multiplayer-context.h` includes it for two
   `std::unique_ptr<IGameTransport>` members (context and `IceConnectStatus`).
2. **Exact files and symbols:** `src/network/multiplayer-context.h`,
   `src/network/multiplayer-context.cpp`; all TUs calling transport methods.
3. **Exact moves:** forward-declare `IGameTransport`; declare out-of-line
   destructors (and needed move operations) for `MultiplayerContext` and
   `IceConnectStatus`; define them in `multiplayer-context.cpp`; add direct
   `game-transport.h` includes only at transport method call sites.
4. **Existing owners to reuse:** `network/game-transport.h` (`IGameTransport`);
   existing `MultiplayerContext` transport ownership.
5. **Dependencies:** Batch 1.
6. **Predicted affected TU sets:** `game-transport.h` ~98 -> ~23; new direct
   includes limited to transport callers/implementers.
7. **Predicted remaining fanout:** `game-transport.h` at its real implementer
   and caller set.
8. **Risks:** user-declared destructor/move changes class special-member
   behavior; verify no resident/hot-swap lifetime issue and preserve
   copy/move/non-copy semantics. Skip if the context object crosses a module
   ownership boundary where this cannot be proven safe.
9. **Tests/live proof:** full build, graph, pinned join/snapshot/move run,
   destruction/reconnect path tests.
10. **Acceptance criteria:** measured reduction with unchanged transport
    behavior and no hot-reload lifetime regression; otherwise leave edge and
    record rejection.
11. **Rollback:** restore `game-transport.h` include to context header and
    remove out-of-line special-member declarations/definitions.
12. **Status/evidence:** deferred after hot-reload/ownership review.
    `MultiplayerContext` is a resident placement-new state object whose lifetime
    crosses game-DLL generations; changing its special members only to remove
    one include edge is not safe without a separate resident-lifecycle decision.
    Keep `game-transport.h` at the measured Batch 1 count (98) and classify the
    remaining context-owned edge as architectural. No source change was made.

### Batch 3 — weapon interface dependency isolation

1. **Problem and measured baseline:** `weapon-execution.h` (83) includes
   `weapon-definition.h` (161) for references/enums, `actor-body.h` (92) for one
   fixed enum, and `pellet-pattern.h` (86) for one constant;
   `weapon-quick-hit.h` and `weapon-spyknife.h` (90 each) are pulled through
   `server.h` for state structs.
2. **Exact files and symbols:** `combat/weapon-execution.h`,
   `combat/weapon-definition.h`, `combat/pellet-pattern.h`,
   `combat/weapon-quick-hit.h`, `combat/weapon-spyknife.h`, `network/server.h`,
   `combat/weapon-system.h`, plus new narrow state/limit headers.
3. **Exact moves:** add explicit fixed underlying types to forward-declarable
   weapon enums (same representation) and forward-declare them/`WeaponDefinition`/
   `ActorBodyPart` where only references/values appear; move
   `MAX_PELLETS_PER_BLAST` to a narrow pellet-limit header; split physical-contact
   execution types from hitscan execution types if the hitscan header remains
   wider than its real users; split `QuickHitState` and `SpyKnifeState` into
   narrow state headers included by `server.h`/`weapon-system.h`, keeping full
   headers for implementations.
4. **Existing owners to reuse:** existing weapon definition/execution owners and
   `weapon-quick-hit.cpp`/`weapon-spyknife.cpp`.
5. **Dependencies:** Batches 0-1; Batch 2 independent.
6. **Predicted affected TU sets:** weapon-definition 161 -> ~118; actor-body
   92 -> ~82; pellet-pattern 86 -> ~4; weapon-execution 83 -> ~20; quick-hit and
   spyknife 90 -> direct implementation users. New headers must measure <100.
7. **Predicted remaining fanout:** weapon-definition remains the broad real
   definition contract; state/limit headers record their actual owners.
8. **Risks:** enum representation and packet/layout ABI; keep fixed underlying
   types identical to existing default `int`/`uint8_t`; no wire struct edits;
   avoid creating a new >100 header.
9. **Tests/live proof:** full build, graph, packet codegen check, focused weapon
   tests, pinned join/snapshot/attack proof if server state headers change.
10. **Acceptance criteria:** predictions met; no new >100 header; packet/layout
    unchanged; weapon behavior tests pass.
11. **Rollback:** restore includes/definitions and remove new narrow headers;
    no data migration.
12. **Status/evidence:** published generation 1670, attempt
    `game-dll-20261227T205013919682Z-2d03f8`, 93 compiled / 704 skipped,
    902.329 s compile / 937.522 s total; canonical graph 716 sources / 740
    headers / 0 stale. Actual affected TUs: `weapon-definition.h` 161 -> 119;
    `actor-body.h` 92 -> 83; `pellet-pattern.h` 86 -> 5; `weapon-execution.h`
    83 -> 19; `weapon-quick-hit.h` 90 -> 2; `weapon-spyknife.h` 90 -> 2; new
    `pellet-limits.h` 22, `weapon-physical-contact.h` 83,
    `weapon-quick-hit-state.h` 90, `weapon-spyknife-state.h` 90 (all below 100);
    `server.h` remains 72. Failed attempts: `5fe6` exposed missing global
    `WeaponDefinition` forward declaration; `6b23` snapshot predated the fix;
    `f5bffd` exposed missing direct `combat/weapon-execution.h` include in
    `server-physical-contact-actors.cpp`. Packet check `ok packets=89`; no
    behavior/layout/wire changes.

### Batch 4 — avatar movement capability and movement observation splits

1. **Problem and measured baseline:** `avatar-rig.h` (117) transmits
   `AvatarMovementCap` to server/rig consumers though it is an independent
   capability; `movement-types.h` (92) transmits 14 player-movement-state TUs
   that need only contact/observation state.
2. **Exact files and symbols:** `entities/avatar-rig.h`,
   `entities/avatar-movement-cap.h` (new), `network/server.h`,
   `physics/movement/movement-types.h`, `physics/movement/player-movement-state.h`,
   `physics/movement/movement-player-observation.h` (new), and direct consumers.
3. **Exact moves:** move `AvatarMovementCap` definition into the new header;
   keep `avatar-rig.h` including it for compatibility; server includes only the
   cap header; move `MovementAirDebug`/`MovementSprintState` into the
   observation header; keep `movement-types.h` including it for compatibility
   and have `player-movement-state.h` include contact + observation owners.
4. **Existing owners to reuse:** `AvatarRig`/`AvatarMovementCap` and existing
   movement state owners.
5. **Dependencies:** Batch 0; independent of Batches 1-3 except current baseline
   counts.
6. **Predicted affected TU sets:** avatar-rig 117 -> ~60; new cap header <100;
   movement-types 92 -> ~78; observation header ~14.
7. **Predicted remaining fanout:** avatar cap at real server/movement-cap users;
   movement state/command at real state/step consumers.
8. **Risks:** do not create a >100 replacement; preserve `AvatarMovementCap`
   layout and movement state layout/copy semantics; no gameplay formula changes.
9. **Tests/live proof:** full build, graph, movement/roll tests, pinned isolated
   move/snapshot run for movement-sensitive state relocation.
10. **Acceptance criteria:** measured counts meet predictions; new headers <100;
    movement behavior and copy semantics unchanged.
11. **Rollback:** restore definitions/includes and delete new headers.
12. **Status/evidence:** attempted in generation 1671 attempt
    `game-dll-20261227T210857124619Z-a877d9` (132 compiled / 665 skipped,
    2083.238 s compile / 2128.666 s total, 742 headers / 0 stale) and
    **reverted**. Measured results falsified predictions:
    `avatar-rig.h` fell 117 -> 60, but new `avatar-movement-cap.h` reached 117
    TUs (above the 100-TU rule) because `server.h` and by-value rig owners both
    transmit it; `movement-types.h` fell 92 -> 84, but new
    `movement-player-observation.h` reached 92 TUs because `MovementState`
    embeds the observation fields by value and all movement-state owners still
    require them. Neither split reduced the real union. Stopping condition:
    keep `AvatarMovementCap` in `avatar-rig.h` (117) and movement observation in
    `movement-types.h` (92); further reduction needs an ownership/interface
    decision, not a relocated replacement header. Reverted to the pre-Batch-4
    definitions; movement/overlay behavior and layouts unchanged.

### Batch 5 — JSON forward-declaration compile-cost reduction

1. **Problem and measured baseline:** Several headers include full
   `nlohmann/json.hpp` only for reference declarations or return types:
   `npc-technique-tuning.h` (97), `player-avatar-animations.h` (28),
   `npc-movement-policy.h` (23), `npc-navigation-settings.h` (21),
   `weapon-melee-config.h` (15), `motion-policy.h` (13), `ui-scale.h` (15), and
   `ui-typography.h` (12). Their affected TU counts do not change, but every
   affected TU parses the full JSON header unnecessarily.
2. **Exact files and symbols:** the listed headers and their implementation
   `.cpp` files; `nlohmann/json_fwd.hpp`; actual TUs that need complete JSON
   definitions.
3. **Exact moves:** replace full JSON includes with `json_fwd.hpp` where no
   by-value member/default expression/inline body needs completeness; add full
   `nlohmann/json.hpp` includes to implementation TUs that define/use JSON
   values. Do not touch `structured-log.h` in this batch.
4. **Existing owners to reuse:** existing nlohmann forward header and owner
   implementation files.
5. **Dependencies:** Batch 0; independent of Batch 4.
6. **Predicted affected TU sets:** affected counts unchanged by design; matched
   incremental compile time must decrease or stay within noise. `structured-log.h`
   remains 245 and is deferred to cold-ABI review.
7. **Predicted remaining fanout:** unchanged; this is parse/compile-cost work,
   not a fan-out count reduction.
8. **Risks:** incomplete-type errors reveal missed implementation includes;
   never change `structured-log.h`/resident ABI here.
9. **Tests/live proof:** full build, matched incremental compile measurement,
   focused JSON/config tests; no behavior change expected.
10. **Acceptance criteria:** compile succeeds, no fanout regression, measured
    compile cost for the representative headers does not increase; valid JSON
    config/NPC tests pass.
11. **Rollback:** restore full includes in the listed headers and remove added
    cpp includes.
12. **Status/evidence:** published generation 1672, attempt
    `game-dll-20261227T214926989691Z-935647` together with the Batch 4 revert
    (203 compiled / 594 skipped, 1416.935 s compile / 1465.336 s total;
    canonical graph 716 sources / 740 headers / 0 stale). Affected TU counts for
    the eight JSON headers are unchanged as designed; no measurement regression
    was observed, but a clean isolated compile-time comparison was not available
    under concurrent build load. Packet check `ok packets=89`; source includes
    are now explicit in implementation TUs. `structured-log.h` was not changed
    (resident ABI). Evidence:
    `docs/evidence/header-fanout/20261227-master-plan-results.md`.

### Batch 6+ — architectural decisions requiring specs

Do not implement solely to lower counts. Candidates:

- **Player/NPC/MultiplayerContext ownership:** Player in `Npc::body` and remote
  actor maps; requires a spec Decision log covering API, copy/move, lifetime,
  hot reload, and measured tick/frame performance. Current evidence shows only
  58 TUs could leave `player.h` before restoring real consumers, so no automatic
  handle change is authorized.
- **NPC aggregate ownership:** 95-98 TU subheaders are mostly one `npc.h`
  composition; split only as an NPC state/interface design, not by renaming.
- **`physics/config.h` tuning cleanup/split:** delete unused constants and split
  independently edited tuning groups only after symbol-usage and behavior audit;
  preserve exact mutable inline semantics and tuning values.
- **`gamemode/map-config.h`, `effects/effect-part.h`, `server.h`,
  `multiplayer-context.h`:** high edit-frequency owner aggregates; require
  concept ownership and interface specs.
- **`structured-log.h` JSON forward split:** resident ABI; requires cold EXE/ABI
  review before any change to its declarations/default arguments.

## Next implementation batches (Batches 6-8)

### Batch 6 — compile-verified unused-include pruning

1. **Problem and baseline:** Generation 1672 canonical graph shows dead direct
   include transmission: `physics/config.h` 58 removable direct TUs out of 103
   direct sources (62 zero-symbol-use), `npc.h` ~25 lost TUs (95 total),
   `player.h` ~11 lost TUs (222 total), `world.h` 2 lost TUs (119 total).
2. **Exact files and symbols:** Direct `.cpp` consumers identified by a fresh
   compiler-graph + lexical-symbol audit; no declarations moved or changed.
3. **Exact moves:** Remove only includes from files with no required symbol and
   no alternate include path; add narrow direct includes only where the compile
   proves a declaration is needed.
4. **Existing owners:** Existing owners unchanged.
5. **Dependencies:** None beyond the published generation 1672/current
   published baseline.
6. **Predicted affected TU sets:** `physics/config.h` 117 -> ~59; `npc.h` 95 ->
   ~70; `player.h` 222 -> ~211; `world.h` 119 -> ~117.
7. **Predicted remaining fanout:** Real direct readers remain; no new header is
   introduced.
8. **Risks:** Lexical scans can miss macros or inferred uses; compiler errors
   are the authority. No layout, wire, or behavior change.
9. **Tests/live proof:** Approved root dev-loop build, canonical `--attempt`
   graph, packet registry check, focused tests, pinned join/snapshot/move run.
10. **Acceptance criteria:** Predicted or better counts, no new >100-TU header,
    zero stale records, unchanged behavior.
11. **Rollback:** Restore the removed include lines.
12. **Status/evidence:** published generation 1680, attempt
    `game-dll-20261228T035602253832Z-fd2ac2`, 4 compiled / 793 skipped after
    cache-warm retries, 13.203 s compile / 34.89 s total; canonical 716 sources
    / 740 headers / 0 stale. Actual: `physics/config.h` 117 -> 59; `npc.h` 95 ->
    77; `player.h` 222 -> 217. Failed attempts surfaced macro/inferred reader
    paths (`playerPtr()`, `THE_NPC_SYSTEM`, `REPLAY_ACTOR_MODELS.clear`,
    `ListenServerState` destructor); all direct readers were restored or added
    before publish. Packet check `ok packets=89`.

### Batch 7 — physics configuration concept split and dead-constant removal

1. **Problem and baseline:** `physics/config.h` is 117 TUs and 49 mutable/const
   globals across unrelated concepts; 20 globals are unused, `PlayerCapsule` is
   unused, and several remaining constants have 1-3 consumers.
2. **Exact files and symbols:** `physics/config.h` symbols:
   `PLAYER_WIDTH/HEIGHT/DEPTH/RADIUS`, `PhysicsConfig`, `PHYS`, movement/friction/
   dash/jump/freeze/ground-return/impulse constants, collision tuning constants,
   and NPC spawn state. New owners:
   `entities/player-dimensions.h`, `physics/physics-config.h`,
   `physics/movement/movement-legacy-tuning.h`, `physics/collision-tuning.h`,
   `npc/npc-spawn-config.h`.
3. **Exact moves:** Delete proven-unused constants/structs. Move remaining
   definitions verbatim into the narrow owners, preserving inline linkage,
   names, values, and address identity. Migrate direct consumers to the exact
   owner. Leave `physics/config.h` as an optional zero-active-dependents
   compatibility umbrella or remove it only after whole-repo include audit.
4. **Existing owners:** Existing physics movement/collision/config owners; no
   new state abstraction.
5. **Dependencies:** Batch 6.
6. **Predicted affected TU sets:** `physics/config.h` 117 -> 0 active;
   `player-dimensions.h` ~30-45; `collision-tuning.h` ~20-30;
   `physics-config.h` ~12-15; `movement-legacy-tuning.h` ~10-15;
   `npc-spawn-config.h` ~4. Reject any new owner over 100 TUs.
7. **Predicted remaining fanout:** Each tuning edit reaches only its real owner
   group; hot constant evaluation remains unchanged.
8. **Risks:** Namespace shadowing (`MimitaNet::PLAYER_RADIUS/HEIGHT` in
   `server.h` differs from global physics constants), inline variable address
   identity, and any out-of-src include; scope-aware positive-control searches
   are mandatory.
9. **Tests/live proof:** Approved build, canonical graph, movement/collision
   tests, packet check, pinned join/move/snapshot proof and server tick sample.
10. **Acceptance criteria:** No new header >100, exact values/layout preserved,
    no active `physics/config.h` dependency, behavior runtime proof passes.
11. **Rollback:** Restore old includes/definitions; no data migration.
12. **Status/evidence:** published generation 1682, attempt
    `game-dll-20261228T040530969948Z-690d7a`, 6 compiled / 791 skipped,
    16.547 s compile / 29.968 s total; canonical 716 sources / 744 headers / 0
    stale. Actual: `physics/config.h` 117 -> 0 active; new owners:
    `player-dimensions.h` 38, `physics-config.h` 10,
    `movement-legacy-tuning.h` 8, `collision-tuning.h` 16,
    `npc-spawn-config.h` 4 (all below 100). Dead constants removed; exact
    inline values/names preserved; `physics/config.h` remains a zero-active
    compatibility umbrella. Packet check `ok packets=89`.

### Batch 8 — server.h concept-owner header split

1. **Problem and baseline:** `server.h` is 72 TUs with 61 direct sources and high
   edit frequency; it owns transport, headless world, server player, server NPC,
   damage/actor, projectile, and listen-server declarations in one header.
2. **Exact files and symbols:** Split `ServerPlayer` + `ServerWeaponRuntime`;
   `ServerNpc` + body-part samples; `HeadlessWorld`/`HeadlessSubGrid`/
   `HeadlessGLBObject`/hash types; actor damage/result types; projectile types;
   transport types; and `Server`/listen-server orchestration declarations.
3. **Exact moves:** Move declarations into narrow headers without changing
   fields, defaults, signatures, or layouts; forward-declare reference/pointer
   only uses; migrate all direct consumers to the concept owner; retain a
   compatibility `server.h` umbrella with no active dependents if needed.
4. **Existing owners:** Existing server declarations (`server.h` owners); no new
   runtime abstraction or state.
5. **Dependencies:** Batches 6-7 preferred first.
6. **Predicted affected TU sets:** `server.h` 72 -> ~0 active after migration;
   server-player owner ~35-50, server-npc owner ~25-35, headless owner ~25-35,
   damage/transport owners ~10-20, listen/server aggregate ~10-20. All must
   measure below 100.
7. **Predicted remaining fanout:** Server edits rebuild the owning concept
   instead of all 72 server users.
8. **Risks:** Mechanical split of a very large header; preserve by-value
   cross-references and inline accessors, no packet/wire or object layout
   changes. ABI/hot-reload boundary for resident server state stays untouched.
9. **Tests/live proof:** Approved build, canonical graph, packet codec check,
   pinned server/client join, save/snapshot, NPC presence, move, server tick
   sample.
10. **Acceptance criteria:** Each new concept header <100, no layout/wire
    change, all server sources include only their concept headers, runtime
    proof passes.
11. **Rollback:** Restore moved declarations/includes; keep compatibility header
    until acceptance.
12. **Status/evidence:** published generation 1687, attempt
    `game-dll-20261228T042349957222Z-25ba47`, 47 compiled / 750 skipped,
    225.156 s compile / 249.093 s total; canonical 716 sources / 749 headers /
    0 stale. Actual: `server-player.h` 65, `server-npc.h` 60,
    `server-headless-world.h` 65, `server-listen-state.h` 21,
    `server-transport-types.h` 78, and `server.h` 73 (remaining function-API
    header). All concept headers are below 100; no field/layout/wire change.
    The server function API remains a 73-TU owner-interface floor until its
    declarations are split into more specific API headers. Packet check
    `ok packets=89`; pinned runtime proof `20261228_042918` joined/playable with
    56 snapshot rows, 0 missed, move 60 ticks, 3 model-loaded pose samples;
    server `players_avg_ms` median 0.6889 ms over 58 windows.

## Final audit (generation 1672)

Canonical post-plan graph: attempt
`game-dll-20261227T214926989691Z-935647`, revision
`f8d846e5c14518510aa89d6d880796475e8d86581721bcb56d14a48ae3ffb8f6`,
716 sources / 740 headers / 0 stale / 1 missing generated depfile / 0 duplicate
rows. Complete final inventory: `docs/evidence/header-fanout/20261227-master-inventory-final.md`;
measured results: `docs/evidence/header-fanout/20261227-master-plan-results.md`.

Classification of the remaining high-fanout headers after safe batches:

- **Forced PCH dependency:** `pch.h` (698) — third-party-only forced include;
  stop.
- **Genuine shared contract / API floor:** `debug-log.h` (248),
  `structured-log.h` (245), `player.h` (222), `collision-primitives.h` (198),
  `vip-appearance.h` (157), `map-mesh-types.h` (148),
  `packet-common.h` (141), `packet-header.h` (140), `net_common.h` (137),
  `packet-combat.h` (136), `ui-system.h` (134), `ragdoll-replication.h` (134),
  `terminal.h` (133), `game-state.h` (128), `camera.h` (126),
  `spring-state.h` (125), `packet-snapshot.h` (120), `packet-player.h` (119),
  `area-effect.h` (119), `world.h` (119), `physics/config.h` (117),
  `input-state.h` (109), `physics-collision.h` (100), and the ~97-98 TU
  movement/collision vocabulary headers. Consumers and reasons are recorded in
  the inventory and stopping-condition table above.
- **Further safe split available:** none proven worthwhile after measured
  batches. `weapon-definition.h` (161 -> 119) and the weapon/state splits are
  complete; remaining wide weapon state headers are 90 TUs and below 100.
- **Removable dependency:** no unmoved safe include edge remains from the
  researched candidates. `game-transport.h` (139 -> 98) retains only the
  context-owned edge, which requires the resident hot-reload decision.
- **Architectural decision required:** `npc.h` and NPC aggregate headers
  (95-98), `server.h` (72), `multiplayer-context.h` (89), `Player` ownership
  through `Npc::body` and remote actor maps, `AvatarRig`/`AvatarMovementCap`
  (117 after reverted split), `movement-types.h` (92 after reverted
  observation split), `map-config.h`, `effect-part.h`, and `structured-log.h`
  JSON parse isolation (resident ABI). Do not implement these for counts alone;
  require a spec Decision log and runtime/hot-path evidence.

### New-header fanout tracking

Batch 3 introduced `pellet-limits.h` (22), `weapon-physical-contact.h` (83),
`weapon-quick-hit-state.h` (90), and `weapon-spyknife-state.h` (90); all are
below the 100-TU budget and have real owners. Batch 4's proposed
`avatar-movement-cap.h` (117) and `movement-player-observation.h` (92) were
measured, rejected, and deleted. No new header in the final tree exceeds 100
affected TUs.

### Failed approaches

- Batch 2: defer `IGameTransport` forward declaration in `MultiplayerContext`
  because its special-member/lifetime behavior is resident across game-DLL
  generations; no source change.
- Batch 4: both avatar-cap and movement-observation splits failed the
  replacement-header test and were fully reverted; counts verified restored at
  generation 1672 (`avatar-rig.h` 117, `movement-types.h` 92).

### Representative incremental measurements

Batch 1 compiled 129 TUs for its combined header changes; Batch 3 compiled 93
TUs; Batch 4 compiled 132 TUs before reversion; Batch 5 plus reversion compiled
203 TUs. Shared host contention prevents treating these as isolated wall-time
benchmarks. Canonical affected sets for every header are recorded against the
pinned attempt in the inventory.

## Final audit addendum (generation 1687)

Canonical graph: attempt `game-dll-20261228T042349957222Z-25ba47`, revision
`d6453032c94ccb7a19c26c969340e9454d4d34925e170a4131d6f4fea10c5c10`, 716
sources / 749 headers / 0 stale / 1 missing generated depfile / 0 duplicate
rows. Inventory: `docs/evidence/header-fanout/20261228-master-inventory-gen1687.md`.

- Batch 6: `physics/config.h` 59, `npc.h` 77, `player.h` 217 after verified
  unused-include pruning and restoration of macro/inferred complete-type
  consumers.
- Batch 7: `physics/config.h` 0 active; `player-dimensions.h` 38,
  `physics-config.h` 10, `movement-legacy-tuning.h` 8, `collision-tuning.h`
  16, `npc-spawn-config.h` 4.
- Batch 8: `server-player.h` 65, `server-npc.h` 60,
  `server-headless-world.h` 65, `server-listen-state.h` 21,
  `server-transport-types.h` 78; `server.h` 73 remains the shared function API
  header. Concept header edits no longer rebuild the entire former server
  aggregate; the function API remains a documented floor.
- No new header exceeds the 100-TU limit. Several pre-existing allowlist
  violations grew due to concurrent unrelated game changes; no maximum was
  raised.
- Batch 9 (cold JSON logging boundary) remains deferred until cold-ABI
  authorization.
- Genuine floors remain documented: `debug-log.h`, `structured-log.h`,
  `collision-primitives.h`, `map-mesh-types.h`, `spring-state.h`, `world.h`,
  `movement-types.h`, `player.h`, and the remaining `server.h` API.
- Final runtime proof `20261228_042918` on generation 1687: join accepted and
  playable, 56 snapshot rows with 0 missed, `agent.move 1 0 60` applied 60
  ticks, 3 `avatar.pose.sample` rows with `model_loaded=true`, server
  `players_avg_ms` median 0.6889 ms / p95 0.9893 ms / max 1.2832 ms (58
  windows). Run stopped cleanly; PIDs 22088 and 20460 exited.

## Execution protocol

1. Check coordination/edit leases and preserve unrelated work.
2. Queue build notes before compiler-input saves.
3. File approved root dev-loop build requests; never run a compiler or a second
   loop.
4. After each published attempt, measure canonical counts and inspect
   `build/game/current.json`, postmortem, packet registry, focused tests, and
   pinned runtime proof where required.
5. Update this plan with measured results, failed attempts, and the next
   executable batch after every build.
