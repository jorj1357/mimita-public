# Creator authoring: inspectable Model/Tool item with live client/server Luau scripts

- Task ID: creator-authoring
- Session ID: ses_d3252acb9ffeRQMudOVjOceKkH
- Owner: creator-authoring
- Focus: complete one inspectable MiMITA item (Model, Tool, client/server Lua) and prove it through the autonomous operator, live editing, Play Test, two-client verification, screenshots and clips
- Status: item milestone complete; remaining creator authoring milestones handed off
- Date, time, timezone: 2026-12-31T22:25:00Z, ISO 8601
- Branch: current shared checkout branch (no commits this session)
- Base commit: shared dirty checkout (pre-existing changes preserved)
- Final commit: none

# Pre-existing changes

- The worktree already contained uncommitted edits from `game-authoring`,
  `anim-luau-owner` and earlier creator-authoring work (`git status` shows many
  modified files, including `src/mapeditor/map-editor.cpp` with game-authoring's
  primitive-actor work and `scripts/modes/tdm/init.luau` with the earlier TDM
  map/NPC decision). This session did not revert or overwrite them.
- Other-agent paths not modified by this session include
  `devscripts/dev_loop/operator.py`, `src/network/server-physical-contact-actors.cpp`,
  `src/audio/audio.cpp`, animation files and `docs/specs/animations/animations.md`.

# Requested behavior

Build one complete inspectable MiMITA item with an editable Model, Tool and
client/server Luau scripts, accessible through Explorer, and prove it through
the autonomous operator with Explorer interaction, live script editing, Play
Test, two-client verification, screenshots and a short clip. Continue through
the remaining creator-authoring milestones without losing other agents' work.

# Decision record

**Problem and observed evidence.** Authored objects could only use existing
child types; `normalizeChildType` rejected `Model`/`Tool`, so an item could not
be grouped as Model -> Tool + Scripts through the shared object hierarchy. On
generation 1777 run `20261231_215150` (block item + Model/Tool/Scripts), the
first live client-script test showed `attach_item_script_client` started in
both the owning project `creator_item_beacon_proof_v1` and the unrelated
`updater-ui-runtime` because `appendAttachmentScripts` appended map attachments
to every runtime project poll. The script proof also needed real Explorer row
selection, live reload verification and two-client replication.

**Options considered.**
1. Add a separate C++ item registry/store with its own persistence and script
   owner. Rejected because duplicating ModelAttachment persistence, Explorer
   identity, save/reopen and Luau runtime owners, and would create a second
   source of truth for item configuration.
2. Keep only blocks and ad hoc scripts without Model/Tool child types.
   Rejected because requirements explicitly need an inspectable Model, Tool
   and client/server scripts; the child-object registry already owns
   parent validation, duplicate IDs, undo and save/reopen.
3. Filter attachment scripts by script context so the updater only loads
   server scripts differently. Rejected because updater-runtime role is
   client, so client-context attachment scripts would still start duplicate
   VMs and emit duplicate item events; rejected removing the updater runtime
   because it is the shared settings app owner.
4. Use the existing `MapAttachment` hierarchy: `Model` and `Tool` as normalized
   child types, `Tool.value` carries bounded item config, sibling `Script`
   children use existing `R-MAP-EDITOR-SCRIPT-01` project documents/runtime.
   Chosen. Scope `appendAttachmentScripts` to the project owning the current
   map (or the server map's project id) rather than every runtime project.
   Chosen.

**Why this option:** It reuses the existing Explorer, child registry,
project working script document, live reload, Play Test and remote
`client_project` snapshot owners, with one source of truth per quantity and no
second item store. The attachment scope fix keeps item scripts only in their
owning project runtime while leaving the updater settings app running.

**Falsifiable check:** In a pinned run on generation 1778, Explorer shows and
selects Model, Tool and both Script rows; editing the server Script live in the
in-game editor during Play Test changes `luau.script.reloaded` from hash
`21eea380...` to `b9052deb...` and `luau.actor.heal` amount changes from 15 to
25; the client Script starts once under the owning project and not under
`updater-ui-runtime`; both clients render the Restoration Beacon HUD after
client-02 joins the host Play Test; and save/reopen preserves all four child
objects.

# Specification alignment

- Current specification paths:
  - `docs/specs/entity-editor/entity-editor.md` (`R-MAP-EDITOR-ITEM-01`,
    `R-MAP-EDITOR-SCRIPT-01` and decision logs)
  - `docs/specs/tools/tools.md` (authored Tool object descriptor)
- Exact requirements: Model groups Tool and Script children; Model/Tool rows are
  discoverable/selectable/expandable with authored type; creation uses shared
  parent validation/duplicate ID/undo/save/reopen; Script children execute
  through the existing project document and world runtime, never a second item
  runtime; attachment documents do not load into unrelated runtime projects.
- Conflicts or decisions: Double-click Script row opening is existing product
  behavior but was not automated because the operator has no sub-0.4 s
  double-click primitive; real Explorer row selection plus explicit
  `worldproject script-open` was used. This is recorded as a tooling gap in the
  handoff, not a product claim.

# Exact implementation changes

- `src/mapeditor/map-editor.cpp`
  - `normalizeChildType`: accepted `model`/`tool` -> `Model`/`Tool`.
  - Add Object menu: added `Item` group with `Model` and `Tool` entries.
  - No second item store or runtime.
- `src/luau/luau-script-host.cpp`
  - `pollRuntime`: compute the owning project (current world project, or server
    project-map/current map project) and call `appendAttachmentScripts` only
    when the polled project matches it.
- `docs/specs/entity-editor/entity-editor.md`: added `R-MAP-EDITOR-ITEM-01`,
  updated `R-MAP-EDITOR-SCRIPT-01` bad events and decision log.
- `docs/specs/tools/tools.md`: documented authored Tool descriptors.
- `devscripts/operator-plans/item_beacon_operator_v1.json` and
  `item_beacon_two_client_v1.json`: bounded operator plans.
- `docs/evidence/item-beacon/`: evidence document, operator reports, clips,
  manifests and copied screenshots/crash report.
- `docs/handoffs/2026-12-31-creator-authoring-item-handoff.md`: continuation
  state.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `src/mapeditor/map-editor.cpp` | `Model`/`Tool` rejected by `normalizeChildType`; no Item menu entries | Model/Tool normalized; Item menu entries | Inspectable item hierarchy through shared MapAttachment owner | Revert only these hunks; preserve game-authoring edits |
| `src/luau/luau-script-host.cpp` | Attachments appended for every runtime project poll (including updater-ui-runtime) | Attachments appended only for owning map project | Prevent duplicate client VM/events in unrelated runtime | Revert scope hunk; keep TDM project-map changes |
| `docs/specs/entity-editor/entity-editor.md` | No item rule; script scope not explicit | `R-MAP-EDITOR-ITEM-01`, script scope decision | Durable behavior contract | Remove item rule and scope decision |
| `docs/specs/tools/tools.md` | Native tool data only | Authored Tool object descriptor | Durable item descriptor contract | Remove paragraph |
| `devscripts/operator-plans/item_beacon_operator_v1.json` | absent | 39-step operator proof plan | Reproducible proof | Delete |
| `devscripts/operator-plans/item_beacon_two_client_v1.json` | absent | 4-step two-client verification plan | Reproducible two-client proof | Delete |
| `docs/evidence/item-beacon/*`, `docs/handoffs/2026-12-31-creator-authoring-item-handoff.md` | absent | Evidence, clips, screenshots, handoff | Durable evidence and continuation | Delete new files |

# Contract / ABI changes

- None. New string child types `Model`/`Tool` are map data under existing
  attachment schema; no ABI/version bump.

# State / schema changes

- Existing map attachment JSON accepts `type: "Model"` and `type: "Tool"` with
  existing parent fields; no migration needed. Existing save/reopen preserves
  them.

# Diagnostics

- Existing `map-editor.object.spawned`, `code_editor.script.document.*`,
  `luau.script.loaded/started/reloaded`, `luau.actor.heal`,
  `luau.world.actor_damaged`, `gui.rendered`, `luau.script.event` and
  `map-editor.explorer.*` events were reused; no new diagnostics or runtime
  code path added beyond the attachment scope condition.

# Validation

- Focused skill paths and results: router/specs read for entity editor, tools,
  Luau scripting and creator workflows; no human acceptance claimed.
- Builds: generation **1777** published (request
  `build-request-f4c9e4b7b98f`, attempt
  `game-dll-20261231T213236691919Z-5daea0`); generation **1778** published
  (request `build-request-85bc06f277f2`, attempt
  `game-dll-20261231T215824992192Z-121ead`). Postmortems: map-editor.cpp
  single-TU 486.8 s (total 654.0 s), luau-script-host.cpp single-TU 225.5 s
  (total 344.0 s); both recorded on `issue-df8a47013261`. No source edits
  after the published gen-1778 build.
- Operator run `20261231_221110`: 39/39 steps evidenced; report
  `docs/evidence/item-beacon/20261231-221110-item-authoring-operator.json`.
- Operator run `20261231_221620` two-client: 4/4 steps evidenced; report
  `docs/evidence/item-beacon/20261231-221620-two-client-operator.json`.
- Proof task `creator-item-beacon-inspectable-v1` proof
  `task-proof-c84504ffa182` verified `result=proven` on `luau.actor.heal`
  `amount=25` in run 221110.
- Clips: `docs/evidence/item-beacon/20261231-221110-item-beacon-playtest.mp4`,
  `20261231-221620-two-client-move-client-a.mp4`,
  `20261231-221620-two-client-move-client-b.mp4` with JSON manifests.
- Journal checks: zero `luau.script.failed`, `luau.api.denied`,
  `luau.script.event.rejected`, `luau.authority.attempt` and
  `creative.capability.denied` in client-01/client-02 of run 221110.

# Measured evidence

- Live script reload: `luau.script.reloaded` `from_hash=21eea380a0805bee...`
  to `to_hash=b9052deb98547f2e...` for `attach_item_script_server`.
- Authoritative heal before reload: amount 15, health 60->75 and 75->90.
- Authoritative heal after reload: amount 25, health 90->100, 60->85 and
  85->100 (second sequence in run 221110).
- Two-client HUD: client-02 journal had `luau.remote_project.received`,
  `luau.script.started` for `attach_item_script_client`, 3 `gui.rendered`
  widgets and 21 `item.beacon.client_ui` events in run 221620; client-01 host
  recorded player 2 joined and both clients' screenshots show the Restoration
  Beacon panel.
- Movement: run 221620 client-02 moved 20 ticks from y ~0 to y `-5.976`
  (~5.98 m); run 221110 client-01 moved 45 ticks from y `-12.0` to `-26.31`
  (~14.31 m) in clip frames.

# Regression review

- Regression entry appended: no.
- Why: no confirmed regression from these code changes; a new observed host
  Play Test crash in long run 221110 was recorded as separate bug
  `issue-55883d1dde58` (with duplicate intake `issue-2afb335c2cb3` closed as
  duplicate). Root cause/ownership unknown; clean short run 221620 passed
  two-client operator 4/4.
- Related regression paths: none edited.

# Human acceptance

- Visual review: not claimed; screenshots and clips provided.
- Gameplay review: not claimed; runtime events prove scripted heal and HUD.
- Multiplayer review: automated two-client proof only; host crash follow-up
  required for long idle/disconnect soak.
- Still unverified: host Play Test peer-timeout stability, automated
  double-click opening, Add Object Item menu click path.

# Agent handoff context

- Owner: creator-authoring (inactive after this pass); continuation handoff
  `docs/handoffs/2026-12-31-creator-authoring-item-handoff.md`.
- Next exact step: continue milestone 2 (playable primitive actor) from
  `issue-e449b56a4e8b` and `docs/evidence/primitive-actor/`, then Luau GUI slice
  and integrated TDM demonstration; check coordination leases first and
  preserve anim-luau-owner live run `20261231_212341`.
- Other active work: `game-authoring` is editing map-editor/operator/GUI paths;
  none of its files were reverted or claimed here.

# Automatic evidence

- Generation: 1778
- Artifact: `build/game/generation-1778/game-g1778.dll` SHA-256
  `fe58ca8438f266e3d75d78df1eefea1e589ef8d95773908ec798f5f25f4d5914`
- Journals: `logs/2026-12-31/20261231_221110/client-01/events.jsonl`,
  `logs/2026-12-31/20261231_221110/client-02/events.jsonl`,
  `logs/2026-12-31/20261231_221620/client-01/events.jsonl`,
  `logs/2026-12-31/20261231_221620/client-02/events.jsonl`
- Session ID: ses_d3252acb9ffeRQMudOVjOceKkH

# Related feature record

- `docs/evidence/item-beacon/20261231-item-beacon-proof.md`
- `docs/specs/entity-editor/entity-editor.md`
- `docs/specs/tools/tools.md`
