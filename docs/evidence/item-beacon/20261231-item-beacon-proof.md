# Inspectable Model/Tool item with client and server Luau scripts — runtime proof

Date: 2026-12-31 UTC
Agent: `creator-authoring`
Parent issue: `issue-df8a47013261`
Related regression/defect: `issue-55883d1dde58` (host Play Test crash after peer timeout)

## Pinned build and scope

- Published generation **1778**, attempt `game-dll-20261231T215824992192Z-121ead`, build request `build-request-85bc06f277f2`.
- Game DLL: `build/game/generation-1778/game-g1778.dll`, SHA-256 `fe58ca8438f266e3d75d78df1eefea1e589ef8d95773908ec798f5f25f4d5914`.
- Changed source: `src/luau/luau-script-host.cpp` (attachment scripts load only in the project that owns the current map; fixed duplicate `updater-ui-runtime` VM observed on generation 1777 in run `20261231_215150`).
- Generation 1777 (request `build-request-f4c9e4b7b98f`) added `Model`/`Tool` child types in `src/mapeditor/map-editor.cpp` (`normalizeChildType`) and `Item -> Model/Tool` Add Object entries.
- Specs: `docs/specs/entity-editor/entity-editor.md` (`R-MAP-EDITOR-ITEM-01`, `R-MAP-EDITOR-SCRIPT-01` decision/scoping) and `docs/specs/tools/tools.md` (authored Tool object).
- Postmortems: generation 1778 single-TU compile of `luau-script-host.cpp` 225.5 s, total 344.0 s; generation 1777 single-TU compile of `map-editor.cpp` 486.8 s, total 654.0 s. Both recorded on `issue-df8a47013261`; no new code build was needed after the proof fixes.

## Item project and hierarchy

Project `creator_item_beacon_proof_v3` lives at
`C:\Users\guita\AppData\Local\Mimita\WorldProjects\creator_item_beacon_proof_v3`.

Working map hierarchy persisted after save/reopen:

- block `item_pedestal` (Restoration Beacon Pedestal, cylinder, position `[0,-8,1.1]`, size `[1.6,1.6,1.2]`, color `[0.15,0.85,0.55,1.0]`)
  - `item_model` type `Model` parent `block:item_pedestal` value `{"kind":"restoration_beacon_model","label":"Restoration Beacon"}`
    - `item_tool` type `Tool` parent `attachment:item_model` value `{"tool_id":"restoration_pulse","kind":"restoration_pulse","heal_amount":15,"heal_interval_ticks":60,"wound_pulse":40,"radius_m":64}`
    - `item_script_server` type `Script` parent `attachment:item_model`, working document `scripts/attach_item_script_server.luau`
    - `item_script_client` type `Script` parent `attachment:item_model`, working document `scripts/attach_item_script_client.luau`

Working files:

- `working/scripts/attach_item_script_client.luau`: 1171 bytes, SHA-256 `a7a2f4e996c31608658cab10362f0537313efd3214c1005b4216707ba1830312`.
- `working/scripts/attach_item_script_server.luau`: 1975 bytes, SHA-256 `b9052deb98547f2e23dfca6c01d9f970027e29474655c4e4db12e215f4dcf142` (after live edit, `local HEAL_AMOUNT = 25`).
- Server attachment inline value persisted at the pre-live-edit save: SHA-256 `21eea380a0805bee876c3ac83807b5fcc966bf0bc8f9f8c9e6f82ba1d98af214` (`HEAL_AMOUNT = 15`). Working project scripts are the single source; runtime reload and remote client delivery used the working document hash `b9052deb...`.

## Operator proof A — creation, Explorer interaction, live edit, Play Test

Plan: `devscripts/operator-plans/item_beacon_operator_v1.json` (39 steps).
Run: **`20261231_221110`**, generation 1778, profile `rpg-grasslands`.
Report: `docs/evidence/item-beacon/20261231-221110-item-authoring-operator.json` — **status complete, 39/39 steps evidenced**.

1. `creator_template creator_item_beacon_proof_v3 gizmo-playground` created the project (`map-editor.create.applied`).
2. `editor.request` `world.create` created the pedestal block and four `world.create_child` requests created `Model`, `Tool`, and two `Script` attachments (`map-editor.object.spawned` for each; `editor.request.rejected` count 0).
3. Real pointer interaction in Object Explorer:
   - clicked search field `(820,157)` and typed `item_` (object_count 12 -> 5; `map-editor.outliner_layout`),
   - scrolled the outliner to the item with `agent.mouse_scroll 820 280 -6` (`ui.scroll.wheel` before 0 after 128 max_scroll 128),
   - real left clicks selected block `item_pedestal`, `item_model`, `item_tool`, `item_script_server`, and `item_script_client` rows with screenshots:
     - `screenshots/click_model_row-explorer_model_selected.png`
     - `screenshots/click_tool_row-explorer_tool_selected.png`
     - `screenshots/click_server_script_row-explorer_server_script_selected.png`
     - `screenshots/explorer_client_script_selected` in the run journal/screenshot set.
   - Operator limitation: the operator has no double-click primitive, so document opening used the in-game command `worldproject script-open <project> attach_<id>` after the Explorer row selection; Explorer row selection and the hub script properties were observed through real pointer clicks. The earlier property-panel Copy Source button blocked for 33 s in a clipboard call in run `20261231_220458`, so the proof avoided that button.
4. Script editing through the in-game Luau editor bridge:
   - `attach_item_script_server` opened (`code_editor.script.document.opened`, source hash `c9f0f8...` placeholder adopted), replaced via `buffer.replace` with full server source (hash `21eea380...`, 1975 bytes), saved via `buffer.save` (`code_editor.script.document.persisted`, `map-editor.actor.script.synced`).
   - `attach_item_script_client` opened, replaced with full client source (hash `a7a2f4e9...`, 1171 bytes), saved (`persisted`, `synced`).
   - Screenshots: `screenshots/replace_server_buffer_v1-server_v1_edited.png`, `screenshots/save_server_buffer_v2_live-live_server_v2_reloaded.png`, and run screenshots for client edits.
5. Save and reopen:
   - `project.save` emitted `editor.project.saved`; `project.reopen` emitted `world-project.opened`.
   - `world.inspect` requests for `item_model`, `item_tool`, `item_script_server`, `item_script_client` all returned persisted types/parents/values, including the full saved script source for both Script attachments.
   - Screenshots: `screenshots/reopen_project-project_reopened.png`, `screenshots/rescroll_after_reopen-reopened_hierarchy_scrolled.png`, `screenshots/open_reopened_server_script-reopened_server_script_open.png`.
6. Play Test from the code editor Run/Play Test button (`agent.gui_button code-editor.run click`) emitted `map-editor.playtest.started` with `project_id=creator_item_beacon_proof_v3`, `playtest_port=1357`, `room_code=LOCAL-JYSW`, `project_revision=14`.
7. Live edit while Play Test was running:
   - replaced editor buffer with server source v2 (`HEAL_AMOUNT = 25`, hash `b9052deb...`), saved through `buffer.save`.
   - observed `luau.script.reloaded` for `attach_item_script_server` context server: `from_hash=21eea380...`, `to_hash=b9052deb...`.
   - Plugin/runtime budget: no `luau.script.failed`, `luau.api.denied`, `luau.script.event.rejected`, `luau.authority.attempt`, or `creative.capability.denied` in client-01 or client-02 journals.
8. Gameplay events proving authoritative server behavior (run 221110, client-01 journal, listen server in process):
   - Before live reload: `luau.world.actor_damaged actor_id=1 amount=40 health_after=60` (staging pulse from item script), `luau.actor.heal actor=1 kind=player amount=15 health_after=75`, `item.beacon.heal {actor=1, before_health=60, after_health=75, amount=15, distance_m=9.82}`, then heal amount 15 from 75 to 90.
   - After live reload: `luau.actor.heal actor=1 kind=player amount=25 health_after=100`, then another wound 40 and heals amount 25: health 60->85 and 85->100. Same script id `attach_item_script_server`, new source hash.
   - Script events `item.beacon.wound` and `item.beacon.heal` emitted by `mimita.log.event`.
9. Client script presentation:
   - `luau.script.loaded` / `luau.script.started` for `attach_item_script_client` context client world `creator_item_beacon_proof_v3`; earlier generation 1777 had also started it under `updater-ui-runtime`; on gen 1778 only `update-settings` starts under `updater-ui-runtime` and the attachment starts only in the owning project (fix verified).
   - `gui.rendered` for widgets `beacon_panel` (panel, rect 24,110,340,78), `beacon_title` (label, 38,122,310,24), `beacon_subtitle` (label, 38,152,310,22), script id `attach_item_script_client`, app `restoration-beacon`.
   - `item.beacon.client_ui` events carry title `Restoration Beacon - ONLINE`, subtitle `Tool: Restoration Pulse`.
   - Screenshot: `screenshots/close_editor_in_playtest-playtest_gameplay_with_beacon_hud.png` (top-left Restoration Beacon panel visible).
10. Clip frames: step `move_in_playtest_clip` recorded 10 frames (`move_in_playtest_clip-frame_00..09.png`); player moved from `[12.16,-12.0,2.31]` to `[12.16,-26.31,2.31]` during the 45-tick move (displacement 14.31 m); assembled into `docs/evidence/item-beacon/20261231-221110-item-beacon-playtest.mp4`.

## Two-client verification

### Run `20261231_221110` (first join and authoritative second-player heal)

- Client-02 `Item Client B` added with `--start-test-client`; `agent.join 127.0.0.1:1357` moved it to the host Play Test listen server.
- Client-02 journal (`logs/2026-12-31/20261231_221110/client-02/events.jsonl`):
  - `luau.remote_project.received` project `creator_item_beacon_proof_v3`.
  - `luau.script.started` world `creator_item_beacon_proof_v3` script `attach_item_script_client` context client.
  - `gui.rendered` for `beacon_panel`, `beacon_title`, `beacon_subtitle` from `attach_item_script_client`.
  - 21 `item.beacon.client_ui` events with title `Restoration Beacon - ONLINE`.
  - Screenshot: `screenshots/client_b_beacon_present-client_b_beacon_hud.png` (client-02 HUD visible; bottom label `Item Client B`).
- Host listen server inside client-01 journal:
  - `luau.session.joined` player 2 name `Item Client B`.
  - `luau.world.actor_damaged actor_id=2 amount=40 health_after=60`.
  - `luau.actor.heal actor=2 kind=player amount=25 health_after=85` then `amount=25 health_after=100`; matching `item.beacon.heal` sequence 4 and 5.
- Later in this run (22:13:47.888Z client-02 journal stopped; host peer timeout 22:13:50.486Z; host `process.crash` 22:13:51.133Z) the host crashed with ACCESS_VIOLATION. Crash report copied at `docs/evidence/item-beacon/20261231-221110-host-crash.txt`; see separate issue `issue-55883d1dde58`. The item events above occurred before the crash and remain valid; the crash is not claimed as item acceptance and is not blended into the pass claim.

### Run `20261231_221620` (clean two-client operator verification)

- Fresh isolated run on generation 1778; project `creator_item_beacon_proof_v3` opened with `mapeditor open`; Play Test started with real UI click `agent.gui_button mapeditor_playtest_button click` (`map-editor.playtest.started`, port 1357, room `LOCAL-VHB5`, revision 5).
- Client-02 added with `--start-test-client`, joined `127.0.0.1:1357`; its journal shows `luau.remote_project.received` project v3, `luau.script.started attach_item_script_client`, 3 `gui.rendered` widgets, and 21 `item.beacon.client_ui` events.
- Operator plan `devscripts/operator-plans/item_beacon_two_client_v1.json` (4 steps) report `docs/evidence/item-beacon/20261231-221620-two-client-operator.json`: **status complete, 4/4 evidenced**.
  - `two_clients_beacon_hud` on client-01 with `visible_clients=[client-01, client-02]` captured both clients; both screenshots show `Restoration Beacon - ONLINE` / `Tool: Restoration Pulse`; client-01 chat shows `Item Client B joined the game`; client-02 bottom label `Item Client B`.
  - `client_b_move_in_playtest` moved client-02 20 ticks (start `[-12.048,-0.0000047,2.31]` to end `[-12.048,-5.976,2.31]`, displacement ~5.98 m) with visible screenshots on both clients and 6 recorded frame pairs.
  - `client_a_beacon_hud` and `client_b_beacon_hud` after the move both evidenced with separate screenshots.
- Clip frames from the two-client move: assembled into `20261231-221620-two-client-move-client-a.mp4` and `20261231-221620-two-client-move-client-b.mp4` (6 frames each, manifests in `docs/evidence/item-beacon/`).
- In this run client-02 joined at 22:17:01.399Z; the item script wounded actor 2 at 22:17:01.436Z before server spawn activation completed (spawn reset health to 100), so no second-player heal event occurred in this run; the authoritative second-player heal is proven in run 221110. Host player 1 heals in this run: amount 25, 85 and 100.
- Run was stopped cleanly with `--stop-test-run 20261231_221620`; no crash recorded.

## Verification commands

```powershell
python devscripts/agent-clip.py --run-id 20261231_221110 --step move_in_playtest_clip --client client-01 --fps 4 --out docs/evidence/item-beacon/20261231-221110-item-beacon-playtest.mp4
python devscripts/agent-clip.py --run-id 20261231_221620 --step client_b_move_in_playtest --client client-02 --fps 5 --out docs/evidence/item-beacon/20261231-221620-two-client-move-client-b.mp4
python devscripts/agent-clip.py --run-id 20261231_221620 --step client_b_move_in_playtest --client client-01 --fps 5 --out docs/evidence/item-beacon/20261231-221620-two-client-move-client-a.mp4
```

## Resource cleanup and gaps

- Before the pinned proof, four synthetic isolated runs with manifest agent `dashboard-launch-check` (`20261231_204214`, `20261231_204914`, `20261231_210341`, `20261231_211512`) were still live with 600-850 MB journals and no coordination activity owner; they were stopped through `--stop-test-run`. The anim-luau-owner live TDM run `20261231_212341` was preserved. Details were appended to `issue-df8a47013261`; the dashboard-launch leak remains a tooling follow-up.
- Not claimed: human visual acceptance (Gate 2), automated double-click timing proof (operator lacks sub-0.4 s double-click primitive), Add Object menu clicks for `Item -> Model/Tool` (created through `world.create_child`; menu entries are in code), and the intermittent host Play Test peer-timeout crash tracked separately in `issue-55883d1dde58`.
