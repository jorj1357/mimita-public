# Bounded operator + primitive-part actor integration proof (2026-12-31)

## Scope

Continued `issue-d5ea6b6b7baf` (bounded autonomous operator), `issue-e449b56a4e8b`
(primitive-part authored actor) and `issue-e69e3db5d882` (evidence packets).
The operator creates one primitive-part actor from editable Parts through the real
Map Editor UI, inspects the Explorer hierarchy, edits Part fields with typed UI
input and a negative rejection, attaches and edits an attached Luau animation
script in the code editor, saves and reopens the project, starts Play Test with
the tracked UI button, records sampled frames, moves in Play Test and returns.
The saved project is then launched in a two-client sandbox run and synchronized
client screenshots, bind events and pose samples are compared.

## Build and source evidence (compiled separately from runtime)

- Final runtime proof used shared integration generation **1775**
  (`build/game/generation-1775/game-g1775.dll`, SHA-256
  `213f729ed15c5c15926ae7d559a3a36e8cb5ab24e1354a753e5180a6048d2705`,
  attempt `game-dll-20261231T210940409736Z-9e5e2b`, request
  `build-request-c9ef8ca1b9fd`). Its `changed_sources` includes
  `src/mapeditor/map-editor.cpp`, which carries the inspector field commit/focus
  and Add Script route fixes.
- Earlier builds from this activation: generation 1767 (attempt
  `game-dll-20261231T203304232832Z-8d8426`) added Map Editor Part Actor UI,
  script attachment editing/sync, agent text input and operator/evidence/clip
  multi-client support; generation 1771 (attempt
  `game-dll-20261231T205104365278Z-e67bf0`) fixed actor field commit prefix
  (10→11 chars) and sibling field blur; generation 1773 (attempt
  `game-dll-20261231T205725040557Z-25c5ac`) fixed design-coordinate placement of
  new actor inspector buttons.
- Postmortems were recorded on `issue-e449b56a4e8b`; generation 1767 compiled
  86.771 s dominated by `map-editor.cpp` (86.343 s), generation 1775 compiled on
  a shared build (slowest TU `map-editor.cpp` 189.772 s).
- EXE artifact stayed `2026-12-31T07-40-12.041170Z` (SHA-256
  `D0284707DD94B823377769DCF112C5EB173DE01B7491EBBFB2BC5F740DD4556C`).

## Single-client bounded operator proof

Run `20261231_221119`, generation 1775:
- Operator report: `docs/evidence/primitive-actor/20261231_221119-operator.json`
  (raw `logs/2026-12-31/20261231_221119/evidence/operator.json`), status
  **complete**, packet summary **35/35 steps evidenced, 0 failed**.
- Real UI through `agent.mouse_click` / `agent.gui_button` / `agent.input text`:
  root context menu → Add Object → search `Part Actor` → `mapeditor_add_object_PartActor`
  created an authored actor with 6 editable `ActorPart` children
  (`map-editor.actor.primitive.spawned` `part_count=6`).
- Explorer hierarchy dumps (`map-editor.actor.model.dump`) before save and after
  reopen contain `ActorObject`, `InventoryEntry`, 6 `ActorPart` children and one
  `Script` child.
- UI field editing committed `size_x` 0.680→0.400, `color_r` 0.200→0.900, and
  collision ON→OFF→ON (`map-editor.actor.model.field.changed` ×4). Negative
  input `size_y=0` produced `map-editor.actor.field.rejected` reason
  `invalid_size` with no mutation. Inspector scrolling exposed the collision
  toggle without clearing selection.
- Add Script button emitted `map-editor.actor.script.added`; Open Script opened
  the attachment's project script in the code editor; `editor` `buffer.replace`
  wrote the 2300-byte Luau script (declared capabilities include `npc.set_move_input`);
  `buffer.save` persisted the project script and emitted
  `map-editor.actor.script.synced`; editor close emitted
  `code_editor.script.document.closed`.
- Save and reopen: `editor.project.saved`, `world-project.opened`; reopened
  `actor_dump` shows actor position `[6.0, 0.0, 2.13]` and the `Script` attachment
  value still contains `operator.actor.rig` source (persisted, not stale).
- Play Test via tracked `mapeditor_playtest_button` emitted
  `map-editor.playtest.started`. Server script events: `operator.actor.rig`
  (`node_count=6`, nodes `head,leftArm,leftLeg,rightArm,rightLeg,torso`),
  `operator.actor.claim` (`rev=1`, `negative_rev=0`, `negative_rejected=1`) and
  38 `operator.actor.pose` events (`part_count=6`). Play Test movement
  `agent.move 1 0 90` evidenced displacement **29.358 m** (ticks 805→894), and
  `mapeditor return` emitted `map-editor.returned`.
- Screenshots: 44 PNG frames in `logs/2026-12-31/20261231_221119/client-01/screenshots/`
  (editor hierarchy, field edits, rejection, script inspector, code editor,
  saved/reopened project, Play Test view/move, returned editor).
- Clip: `logs/2026-12-31/20261231_221119/evidence/clips/observe_playtest_actor.mp4`
  (10 sampled framebuffer frames, manifest copied to
  `docs/evidence/primitive-actor/20261231_221119-clip-manifest.json`, output
  SHA-256 `c52f15ea2bcf0f28ca163b26e77228bc686f59a1117b0086e7429f7550e6b679`).
  Clip frames are sampled framebuffer PNGs, not continuous desktop capture.
- Evidence packet: `logs/2026-12-31/20261231_221119/evidence/packet/packet.json`.

## Two-client replication proof (saved project)

Run `20261231_221858`, generation 1775, profile `operator-actor-proof`
(launch mode 53, map `operator_actor_mp_proof` built from the saved operator
project working map/scripts):
- Result: `docs/evidence/primitive-actor/20261231_221858-two-client-result.json`
  (raw `logs/2026-12-31/20261231_221858/evidence/two_client_result.json`), status
  **complete**, `errors=[]`.
- Server script: `operator.actor.rig` node_count 6, claim `rev=1`,
  `negative_rejected=1`, `operator.actor.pose` repeated; auth actor id
  `actor_c39d8dc64aef8b8e5d0e8e9167f5cc02`.
- Both `client-01` and `client-02` emitted `client.npc.primitive.bind` with
  `avatar=primitive_actor`, `model_loaded=true`, `part_count=6` (no avatar
  fallback).
- Shared pose `source_tick` samples across both clients: **96**. Example common
  tick part comparison: quaternion difference 0.0000° for 4 limbs, 0.0355° head,
  0.0163° torso; translation difference 0.00142 m. Clean max angular rate:
  client-01 **371.71°/s**, client-02 **311.83°/s** (sample counts 244 / 130).
- Synchronized screenshots captured from both clients:
  `logs/2026-12-31/20261231_221858/client-01/screenshots/operator_two_client_c1.png`
  and `logs/2026-12-31/20261231_221858/client-02/screenshots/operator_two_client_c2.png`
  (both show the shared world; client-02 frame shows the boxy primitive actor
  with the edited magenta torso color).

## Evidence-packet and operator changes validated

- `devscripts/dev_loop/operator.py`: incremental per-file journal cache with
  rotation-aware reset/merge, multi-client/step `client` targeting,
  `visible_clients` and `record_clients`, fast queue enqueue through the existing
  dev-loop command queue (avoids O(journal) rescans per command), and resume
  support in `devscripts/agent-operator.py`.
- `devscripts/dev_loop/evidence_packet.py`: reads rotated `events-*.jsonl`
  segments before active `events.jsonl` with monotonic combined line ordering
  and file line metadata; maps new Map Editor/ code-editor widgets and
  `actorfield_*` focus events; supports multiple client screenshots.
- `devscripts/agent-clip.py`: optional `--client` frame filter and manifest
  client field.
- `python -m unittest devscripts.quality.test_agent_evidence`: 4 tests pass.

## Decision record

- Problem/evidence: the operator could click UI but could not create a primitive
  actor, type Part values, attach a script or survive journal rotation. Direct
  runs exposed real defects: `Part Actor` was below the Add Object menu fold;
  `commitActorFieldInput` stripped 10 of 11 `"actorfield:"` characters so typed
  values never committed; clicked upper fields left lower fields focused;
  screen-space inspector buttons were passed as design coords, clearing
  selection; Add Script rejected `AuthoredActor` parents; rotated 100 MB journals
  hid correlation events; dev-loop/operator rescanned giant journals per command.
- Rejected alternatives: adding a separate actor authoring/automation stack
  (duplicates existing Map Editor/operator owners); bypassing the UI with only
  terminal `actor_field`/`actor_primitive_spawn` (does not prove the real
  editor); synthetic screenshots or ignoring rotated journal segments (would
  hide failures).
- Chosen: fix the existing UI/script routes in place, extend the existing
  operator/evidence/clip with multi-client and incremental journal handling, and
  prove via real UI/Play Test plus a saved-project two-client sandbox run.
- Falsifiable check: `Part Actor` UI creates 6 parts; typed fields commit/reject
  with owner events; script attachment persists across save/reopen; Play Test
  emits rig/claim/pose and movement displacement; two clients share bind and
  pose source ticks with near-identical parts. All observed above.

## Limitations

- Human visual acceptance is **not claimed**; screenshots are sampled frames and
  the Play Test frame was partly obstructed by the local avatar. Editor preview,
  hierarchy and two-client client-02 frames show the primitive actor clearly.
- `collision=false` runtime consumption remains deferred; >6 parts are rejected by
  claim; shared Ragdoll fallback is tracked separately (`issue-c3e55bcb26e8`).
- The Play Test NPC moved from its authored position in the RPG Grasslands
  Play Test run while rotating limbs (observed pose x/y drift); the two-client
  sandbox proof exercised the same saved actor pinned at `[6,0,2.3]`. This is
  recorded as a limitation/follow-up, not silent acceptance.
- `avatar.cache.pending-or-failed` log spam can rotate client journals at 100 MB
  in long runs; rotated-segment evidence now works, but the spam itself is
  follow-up tech debt.
- No new human deployment/website change was made.
