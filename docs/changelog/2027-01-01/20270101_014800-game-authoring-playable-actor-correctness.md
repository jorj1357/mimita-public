# Game authoring — playable primitive actor correctness (collision=false, rig order, server part hitboxes, 16-part rig replication)

## Task

Finish the playable primitive-part actor correctness gaps on
`issue-e449b56a4e8b` / `issue-95ed539d592d`: make authored `collision=false`
work for runtime parts, make client and server use matching authoritative part
collision/picking bounds, fix primitive rig slot-to-part mapping, support more
than six replicated parts through the existing rig/replication owners, clear
legacy avatar cosmetics on primitive bind, and verify through autonomous
single- and two-client operator runs.

## Changes

- `src/entities/actor-part-transforms.h/.cpp`
  - Shared `collectPrimitiveSpecs` owner for `buildPrimitiveRig` and new
    `primitiveRigLayout` (same depth/attachment-id order and hash as the built
    `Player` skeleton) plus `findPlayerCharacterPrimitive`.
  - `collision=false` keeps render mesh/bounds/sample points but clears
    collision triangles; colliding body colliders are only added for
    `collision=true` parts.
  - `buildPrimitiveRig` calls `Player::clearCosmetics()`.
  - `buildPlayerCharacterPoseBoxes` derives server hit boxes from authored part
    definitions + owned Luau pose + rewound root, excluding
    `collision=false`.
- `src/entities/luau-rig-replication.h/.cpp` (new): mode-5 Luau rig chunk
  assembly (`PacketHeader::reserved` chunk index, `count` total parts) and
  server-tick two-sample interpolation up to 16 parts.
- `src/entities/luau-animation-authoring.h`, `src/entities/player-animation.cpp`
  - Server player claims and `describeRig(nullptr)` use the authored primitive
    layout/hash; claim cap raised from 6 to 16 parts with owned-mask bits up to
    16.
  - New `replicatedRigPose` / `applyReplicatedRigPose`; legacy
    `replicatedPose` wraps the new full pose for six-slot callers.
- `src/network/server-gamemode.cpp`: mode-5 Luau pose broadcast emits one
  chunk for ≤6 parts (wire-identical) or up to three chunks for >6 parts.
- `src/network/multiplayer-tick.cpp`, `src/network/multiplayer-interpolation.cpp`:
  assemble mode-5 chunks, keep chunk 0 legacy ownership/first-six path, apply
  full-rig sampled pose on the shared render tick.
- `src/network/server-packet-handlers.cpp`: relay mode-5 chunks without
  clamping `count` or overflowing six-limb history; extension chunks are
  presentation-only.
- `src/network/server-attack.cpp`, `src/network/server-contact.cpp`: playable
  primitive character hit boxes use authored rig + pose + rewound root and
  emit bounded `map-editor.actor.primitive.server_boxes`.
- Collision/hit consumers skip triangle-empty parts:
  `src/combat/weapon-fire-raycast.cpp` (aim/beam/target traces),
  `src/combat/melee-client.cpp`, `src/combat/revolver-system.cpp`,
  `src/combat/weapon-quick-hit.cpp`, `src/combat/weapon-godball-movement.cpp`,
  `src/combat/weapon-rocket-launcher.cpp`, `src/combat/weapon-spyknife.cpp`,
  `src/combat/weapon-swordsword.cpp`, `src/combat/weapon-hafs.cpp`,
  `src/combat/weapon-system.cpp`, `src/network/server-npcs.cpp` (samples,
  diagnostics), `src/network/server-physical-contact-actors.cpp`,
  `src/network/multiplayer-projectiles.cpp`, `src/ragdoll/ragdoll-mode.cpp`,
  `src/physics/movement/physics-collision-body.cpp`,
  `src/physics/movement/actor-triangle-solver.cpp`.
- `config/hot-reload/packet-ledger.json` regenerated with canonical
  `devscripts/packet_registry_codegen.py` (line numbers only; no packet struct
  or protocol version change).
- `devscripts/operator-plans/actor_correctness_v1.json` (42 steps) and
  `actor_correctness_two_client_v1.json` (11 steps).
- Specs: `docs/specs/networking/replicated-entity-pose.md` extended
  `R-ENTITY-POSE-08` + decision log for chunked 16-part Luau rig pose;
  `docs/specs/animations/animations.md` replication note. `entity-editor.md`
  primitive section update is pending the active `plan-parts-live` lease; the
  behavior is recorded in this changelog and the evidence record.

## Changed paths

See `git diff --stat` for exact files:
`src/entities/actor-part-transforms.{h,cpp}`, `luau-rig-replication.{h,cpp}`,
`luau-animation-authoring.h`, `player-animation.cpp`,
`src/network/{server-gamemode,multiplayer-tick,multiplayer-interpolation,server-packet-handlers,server-attack,server-contact,server-npcs,server-physical-contact-actors,multiplayer-projectiles}.cpp`,
`src/combat/{weapon-fire-raycast,melee-client,revolver-system,weapon-quick-hit,weapon-godball-movement,weapon-rocket-launcher,weapon-spyknife,weapon-swordsword,weapon-hafs,weapon-system}.cpp`,
`src/ragdoll/ragdoll-mode.cpp`,
`src/physics/movement/{physics-collision-body,actor-triangle-solver}.cpp`,
`config/hot-reload/packet-ledger.json`,
`devscripts/operator-plans/actor_correctness*.json`,
specs and evidence docs.

## Evidence

- Build gen 1783: `d224a040159e942e285520c9eaeab779889d9fe435efd55304ab420e54273196`
  (attempt `game-dll-20270101T011857641495Z-83ba16`, request
  `build-request-da494288a22a`). Postmortem measured 569.0s actual vs 180s
  expected: compile 520.0s dominated by parse/preprocess of heavy combat TUs
  (`melee-client.cpp` 93.2s, `weapon-rocket-launcher.cpp` 85.4s,
  `weapon-fire-raycast.cpp` 83.8s); peak CPU 100%, min free RAM 400 MB;
  recorded in `issue-e449b56a4e8b`.
- Build gen 1784 (same tree after 1783, plus concurrent changes):
  `94777eebbe2ffc69a3e0a71e9f7eeb8cbd03397fb159ed72f179c34301ebf164`,
  attempt `game-dll-20270101T012909419917Z-dbd295`.
- Build gen 1785 (yaw-degree fix for server primitive pose boxes):
  `fdf3577a9588cb8c0f53fde3c7bd755bff114f68084d8b823ec75430c3f74140`,
  attempt `game-dll-20270101T014944672524Z-1d5867`, request
  `build-request-8ba68a6788e2`.
- Single-client run `20270101_013103` (gen 1783): **42/42** operator steps.
  8-part character `antenna,ghost_hat,head,leftArm,leftLeg,rightArm,rightLeg,torso`
  (ghost_hat collision=false); claim node_count=8 rig_hash `8aac5c082f0f5687`;
  55 extended 8-part pose events; correct named torso/head/antenna/ghost_hat
  channels; cosmetic renders stop before primitive bind; tool wound/heal
  applied; limb animation keeps position stable for 15s (only 0.16 m recoil
  shift at attack ticks).
- Two-client run `20270101_020804` (gen 1785): **11/11** operator steps;
  client-02 joined the host's actual fallback Play Test port 24567; both
  clients bind 8 parts; server boxes `box_count=7` excluding `ghost_hat` and
  including `antenna`; pose agreement max 0.036° / 0.0 m on 51 matched server
  ticks; 4 authoritative tool wound/heal events for both players; HUD 31/24
  both clients. Earlier run `20270101_014154` (gen 1784) passed 11/11 with the
  same checks before the yaw-degree conversion fix. Run `20270101_020323` was
  discarded because client-02 joined another active run's port 1357 and failed
  map load; port collision is documented in the proof record.
- Evidence record:
  `docs/evidence/playable-character/20270101-actor-correctness-proof.md`,
  metrics JSON, operator JSONs, screenshots under both run directories, clips
  `20270101-013103-8part-pose.mp4`, `20270101-020804-two-client-tool-a.mp4`,
  `20270101-020804-two-client-move-b.mp4` (and earlier
  `20270101-014154-two-client-*.mp4`).

# Decision record

- Problem and observed evidence: playable primitive characters ignored
  `collision=false` (all parts collided/hit), server hit validation used the
  static humanoid template instead of the authored parts, server player claims
  used virtual canonical slot order while the client rig sorted by attachment
  id (so torso rotation landed on head), >6 parts failed claim, and legacy
  avatar hair could remain on primitive bind.
- Options considered:
  (a) Add a `collisionEnabled` field to `PhysicalBodyPart` and touch all
  collision consumers — rejected for fanout/duplicate flag; instead encode
  collision=false as a bounds-preserving part with empty collision triangles,
  reusing the existing "no collision triangles = no collision" contract of
  `collectActorBodyCollisionMeshes` and guarding all AABB hit/raycast loops.
  (b) Grow `RagdollStatePacket` limbs to 16 or add a new packet type — rejected
  because it changes `packet-combat.h`/protocol version and rebuilds ~166
  sources; instead chunk the existing mode-5 packet through the reserved header
  byte so ≤6-part wire bytes stay identical.
  (c) Replicate full-rig poses over reliable `LuauSnapshotPacket` — rejected
  because reliable retries are wrong for 15–30 Hz continuous pose presentation.
  (d) Let server hit validation keep the standard humanoid template — rejected
  because it contradicts authored part shapes and `collision=false`.
- Chosen option: authored primitive layout helper shared by build/claims/server
  boxes; triangle-empty collision=false parts; chunked mode-5 Luau rig pose up
  to 16 parts with client assembly/interpolation; explicit `clearCosmetics` on
  primitive bind.
- Why: preserves existing owners and six-part behavior, keeps server/client
  part definitions and order identical, and adds the required >6-part path
  without packet-schema fanout.
- Falsifiable check: an 8-part character with a collision=false accessory
  binds/poses all 8 named parts on both clients with matching names and
  channels, excludes the accessory from server hit boxes while keeping it
  visible/posed, and preserves the existing 6-part tool flow. All observed in
  runs `20270101_013103` and `20270101_014154`.

## Remaining

Human visual acceptance unclaimed; dedicated client raycast exclusion event for
a collision=false part not separately automated; NPC drift under limb rotation
needs a dedicated NPC run; host crash `issue-55883d1dde58`, Luau GUI migration,
integrated TDM acceptance, and entity-editor spec append still open.
