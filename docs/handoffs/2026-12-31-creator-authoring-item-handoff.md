# Creator authoring — inspectable item milestone handoff

Date: 2026-12-31 UTC (late evening)
Agent: `creator-authoring`
Parent issue: `issue-df8a47013261` (Prove end-to-end creator workflows and Physics Test V2 usability)
Previous handoff: `docs/handoffs/2026-12-31-creator-authoring-map-npc-handoff.md`

## Completed this pass: inspectable Model/Tool item

### Code and specification

- Generation **1778** published (`build-request-85bc06f277f2`, attempt
  `game-dll-20261231T215824992192Z-121ead`), DLL
  `build/game/generation-1778/game-g1778.dll`, SHA-256
  `fe58ca8438f266e3d75d78df1eefea1e589ef8d95773908ec798f5f25f4d5914`.
- Generation **1777** (`build-request-f4c9e4b7b98f`) included the Model/Tool
  child-type normalization and Item Add Object entries.
- `src/mapeditor/map-editor.cpp`
  - `normalizeChildType` accepts `Model` and `Tool`.
  - Add Object menu includes `Item -> Model` and `Item -> Tool` entries.
- `src/luau/luau-script-host.cpp`
  - Map attachment scripts now append only when the polling runtime's project
    matches the project owning the current map (or the server map's project
    id). Fixes duplicate client VM startup under `updater-ui-runtime` observed
    on generation 1777 run `20261231_215150`.
- Specs updated:
  - `docs/specs/entity-editor/entity-editor.md`:
    `R-MAP-EDITOR-ITEM-01`, `R-MAP-EDITOR-SCRIPT-01` ownership/scoping and
    decision log.
  - `docs/specs/tools/tools.md`: authored `Tool` object as inspectable item
    descriptor with behavior in sibling Luau Script children.

### Proof item and runtime evidence

- Item project `creator_item_beacon_proof_v3` persisted under
  `C:\Users\guita\AppData\Local\Mimita\WorldProjects\creator_item_beacon_proof_v3`.
- Hierarchy:
  - block `item_pedestal` (Restoration Beacon Pedestal)
    - `item_model` (`Model`)
      - `item_tool` (`Tool`, value carries heal/tick/radius/pulse config)
      - `item_script_server` (`Script`, server context)
      - `item_script_client` (`Script`, client context)
- Evidence document: `docs/evidence/item-beacon/20261231-item-beacon-proof.md`.
- Operator plan A: `devscripts/operator-plans/item_beacon_operator_v1.json`,
  run **`20261231_221110`** on generation 1778, report
  `docs/evidence/item-beacon/20261231-221110-item-authoring-operator.json`
  (complete, 39/39 steps evidenced).
  - Real Explorer search/typing, scroll, and pointer clicks selected pedestal,
    Model, Tool, and both Script rows; screenshots copied into
    `docs/evidence/item-beacon/screenshots/`.
  - Both scripts opened in the in-game Luau editor, replaced via
    `buffer.replace`, saved via `buffer.save`; save/reopen verified all four
    child objects with `world.inspect`.
  - Play Test started from code editor Run/Play Test button
    (`map-editor.playtest.started`, port 1357, room `LOCAL-JYSW`).
  - Live edit during Play Test changed `HEAL_AMOUNT` 15 -> 25; server script
    reloaded from hash `21eea380...` to `b9052deb...`.
  - Authoritative heals observed: amount 15 heals (60->75, 75->90) before
    reload; amount 25 heals (90->100, 60->85, 85->100) after reload.
  - Client HUD rendered `beacon_panel`, `beacon_title`, `beacon_subtitle`
    ("Restoration Beacon - ONLINE", "Tool: Restoration Pulse") in
    `gui.rendered` and `item.beacon.client_ui`.
  - No `luau.script.failed`, denied capability, or rejected editor request.
- Two-client verification run **`20261231_221620`** on generation 1778:
  - Project opened with `mapeditor open`, Play Test started with real GUI
    `mapeditor_playtest_button` click (room `LOCAL-VHB5`).
  - Client-02 joined host listen server at `127.0.0.1:1357`; received remote
    client project, started `attach_item_script_client`, rendered three HUD
    widgets, emitted 21 `item.beacon.client_ui` events.
  - Operator plan `devscripts/operator-plans/item_beacon_two_client_v1.json`
    report `docs/evidence/item-beacon/20261231-221620-two-client-operator.json`
    (complete, 4/4 steps evidenced), including simultaneous screenshots of
    both clients and a client-02 move recorded on both clients.
  - Earlier run `20261231_221110` also proved second-player authoritative
    healing: actor 2 wounded 40 (health 60) then healed +25 to 85 and +25 to 100
    with `luau.actor.heal` and `item.beacon.heal`.
- Clips (sampled framebuffer frames, not desktop capture):
  - `docs/evidence/item-beacon/20261231-221110-item-beacon-playtest.mp4`
    (10 frames, client-01 move in Play Test on run 221110).
  - `docs/evidence/item-beacon/20261231-221620-two-client-move-client-a.mp4`
  - `docs/evidence/item-beacon/20261231-221620-two-client-move-client-b.mp4`
- Proof record: `task-proof-c84504ffa182` for task
  `creator-item-beacon-inspectable-v1` verified `result=proven`
  (`luau.actor.heal` field `amount=25` in run 221110).

### Newly discovered defects / follow-ups

- `issue-55883d1dde58` (serious, unowned): host Play Test listen server
  crashed with ACCESS_VIOLATION at 22:13:50-51Z in run `20261231_221110`
  after client-02 disappeared (journal stopped 22:13:47.888Z, host stale peer
  timeout 22:13:50.486Z). Crash report is copied at
  `docs/evidence/item-beacon/20261231-221110-host-crash.txt`; image frames show
  `std::string` assign/replace and native server-thread frames. Client-02 has
  no crash report; whether it crashed or was externally terminated is unknown.
  Clean run `20261231_221620` repeated the join and passed operator 4/4, then
  stopped cleanly, so the fault is intermittent/timing-dependent.
  Duplicate intake `issue-2afb335c2cb3` was closed as duplicate.
- Operator/tooling gaps:
  - `devscripts/dev_loop/operator.py` was concurrently modified by another
    agent during this pass (incremental journal cache + direct queue path).
    The direct queue path has a 2 s correlation wait; a 33 s client stall from
    the Copy Source clipboard button caused a false `no_evidence_for_requested`.
    `_screenshot` also treats an existing sidecar from an earlier attempt as a
    fresh capture. Prefer unique step/screenshot names and avoid the Copy
    Source button in automated plans.
  - Operator still lacks a sub-0.4 s double-click primitive; Script documents
    were opened with `worldproject script-open` after real Explorer row
    selection. The product double-click row path in `map-editor.cpp` was left
    unchanged.
  - `Item -> Model/Tool` menu entries are compiled in, but proof creation used
    `world.create_child`; clicking the Add Object Item entries was not
    separately automated.
- Resource/tooling leak: four synthetic `dashboard-launch-check` isolated runs
  (`20261231_204214`, `_204914`, `_210341`, `_211512`) were found alive with
  600-850 MB journals and no coordination activity owner; new isolated servers
  failed `logger.started` while they ran. They were stopped via
  `--stop-test-run`; anim-luau-owner's live TDM run `20261231_212341` was
  preserved. Precedent for this recurring leak is in
  `docs/issues/capability/20261222-luau-procedural-player-and-npc-animation-with-pl-issue-00cc93774728.md`.
  Track the dashboard-launch leak under a dev-loop dashboard issue; do not
  re-litigate it as an item bug.
- Working-file nuance: after the live edit to `HEAL_AMOUNT=25`, the working
  script doc is hash `b9052deb...`, while the saved attachment inline value
  from the pre-live-edit project save is still hash `21eea380...` in
  `working/map.json`; runtime and reopen use the working script document. A
  project save after live editing would refresh the inline value; not needed
  for this proof but worth checking if a future edit flow expects `map.json`
  alone to carry the newest source.

## Active ownership and environment at handoff

- No active `creator-authoring` leases remain intended; the two leases taken
  on `src/luau/luau-script-host.cpp` and `docs/specs/entity-editor/entity-editor.md`
  expired at 22:11 UTC; release/commit them if coordination still shows active.
- Only the anim-luau-owner live TDM pair run `20261231_212341` (PIDs 22412 /
  23944) is still running and must be preserved for human review.
- `game-authoring` is actively working from `issue-e449b56a4e8b`; recent
  primitive-actor proof artifacts are in `docs/evidence/primitive-actor/` and
  `docs/changelog/2026-12-31/20261231_222500-game-authoring-operator-primitive-actor.md`.
  Check coordination/leases before touching `src/mapeditor/*` or GUI/operator
  files; preserve their edits.
- Latest published generation is **1778**. No build is active for this agent.
- Repository worktree remains dirty with several agents' uncommitted changes;
  this session made no git commits. Do not revert unrelated changes.

## Remaining mission order

1. **Playable primitive actor** — inspect `issue-e449b56a4e8b` and
   `docs/evidence/primitive-actor/20261231-bounded-operator-primitive-actor-proof.md`
   first; reuse `game-authoring`'s primitive actor changes and evidence rather
   than redoing them. Remaining items from parent roadmap: player
   spawn/body binding, `collision=false`, >6 replicated parts, actor-child
   scripts, inventory and NPC reuse; verify what is already proven before
   implementing.
2. **Luau GUI slice** — Settings or TDM HUD over existing `LuauAppUi` and
   shared widgets, requiring real pointer/keyboard navigation, live edit and
   runtime proof. Search existing issues linked to `issue-df8a47013261` before
   opening new work; preserve the shared widget/layout owners.
3. **Integrated TDM demonstration** — normal menu launch, two clients, round,
   map switch, live script edit and replication with operator packets, clips
   and dev-loop viewer. Reuse:
   - project map contract in `docs/specs/gamemodes/luau-authored-teamdeathmatch.md`,
   - two-client map proof run `20261231_204522` / evidence under
     `docs/evidence/tdm-map-npc/`,
   - item proof run `20261231_221620` / evidence under
     `docs/evidence/item-beacon/`.
4. **Track crash** `issue-55883d1dde58` and the dashboard launch-check leak;
   do not claim two-client host stability from the short clean run without a
   longer idle/disconnect soak.

## Immediate verification commands

```powershell
# Inspect item proof artifacts
Get-Content docs/evidence/item-beacon/20261231-item-beacon-proof.md
python -m json.tool docs/evidence/item-beacon/20261231-221110-item-authoring-operator.json | Select-Object -First 40
python -m json.tool docs/evidence/item-beacon/20261231-221620-two-client-operator.json | Select-Object -First 40

# Check live coordination and current build before next work
python devscripts/agent-coord.py --agent creator-authoring sync
python devscripts/dev-loop.py --status
```

### Suggested next activation

Start a fresh top-level OpenCode chat with this handoff via
`python devscripts/agent-wake.py --adapter opencode` after the item milestone
commit/evidence pass, then continue with milestone 2 (playable primitive actor)
using `issue-e449b56a4e8b` / `issue-df8a47013261`.

Wake status at handoff: the `agent-wake.py` manual request was attempted with
dedupe key `creator-authoring-item-handoff-20261231`, but the wake queue is
**paused indefinitely by user request** (`agent-wake.py run --once` returned
`paused indefinitely by user request`). The request was not forced/resumed.
A human or the next activation should resume wakes or start a new top-level
OpenCode chat manually with this handoff path.
