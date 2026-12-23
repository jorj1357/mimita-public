# RPG creative authoring slices continuation handoff 3

## 1. Task and session identity

- Handoff author: `rpg-creative-cont` (session `session-b7135d7404b9`, work `work-bb13c99862c2`)
- Handoff written: 2026-12-22 UTC
- Checkout/branch: `C:\mimita-v9`, `codex/creative-studio` (shared dirty checkout)
- Latest published generation at handoff: `1505`
- Final changelog: `docs/changelog/2026-12-22/20261222_2045-rpg-creative-slices-reload-hierarchy-actors-animation.md` (validated)
- Predecessor handoff: `docs/handoffs/2026-12-22-rpg-creative-slices-continuation-2-handoff.md`

Read `AGENTS.md`, `docs/ROUTER.md`, this handoff, and the issue threads `issue-848a5ba01470`, `issue-b7a20b157571`, `issue-1dda9a0f7b11`, `issue-aba1be512746`, `issue-f671d8d149fd`, `issue-d73c3dfb4d78`, `issue-0c4715a0004c`, `issue-5810e023e925`, `issue-201c8e510864`, `issue-fbc3f97ac45e` before editing.

## 2. Current state

### Proven in pinned runtime (this activation)

- **Slice 2 reload continuity (valid swaps):** same-PID generation hot-swap `1500 -> 1502 -> 1503` in run `20261222_195528` (PID 18676, server 15384) preserved active session, unsaved draft, undo/redo counts, explorer project/expansion, animation-open/draft state, and project identity (`map-editor.session.attached`, `world-project.session-attached`, no `map-editor.session.created`). Schema mismatch fallback and invalid module-state rollback still need explicit live proof.
- **Slice 6 visibility policy:** per-category `depth_occlusion=true`, depth-tested vs through-wall line split, collision-ray label occlusion, shared `pick_px`/`gizmoWorldLength` consumers, valid/invalid config event snapshots with policy revision and material opacity fingerprint, manual overlay master survival. Selected-object fade applies to local actor capsule/weapon hitboxes and map entities plus selected NPC/remote actors via actor ID. Human visual proof of ordering/material-alpha independence remains open.
- **Slice 7 hierarchy/root authoring:** outliner-panel right-click opens world-root menu; root Add Object creates Block/Spawn Point/Monster Zone/Actor; `MapConfigRegistry::uniqueId` covers all authored collections; world-preserving reparent/unparent and cascading parent delete are runtime-proven. Folders/groups/actors/triggers tree rows, copy/paste child trees, and object-bound script runtime remain open.
- **Slice 8 authored actor placement + inspector fields:** durable `authored_actors` records (map-local `NpcPreset` references) survive save/reload; root Add Object Actor auto-binds first enabled preset; inspector cycles preset/behavior/avatar/enabled and edits name/position/yaw with validation, undo, and `map-editor.actor.field.changed` / `map-editor.entity.transform.applied` events. Preview body rendering, cosmetic hierarchy editing, richer preset authoring, and Play Test spawn binding remain open.
- **Animation slices 9-10 (partial):** deterministic editor transport in `MapEditor::tick` with pause/resume/speed/step/loop and `anim.editor.transport` samples, auto-key default ON with nudge rejection when off, `physicalBody.extraParts` in clip target list, timeline ruler/key markers/playhead, and a single Play/Pause button. Clip lifecycle/rename/duplicate/delete/assignment, key editing/undo, arbitrary rigs, and general property tracks remain open.
- **Slice 13 evidence (existing owner, no code change):** gen1505 run `20261222_203946` proved RPG shop profile sync, unknown-offer rejection, server-applied mace purchase (gold 1000 -> 600, revision 1167 -> 1168, item persisted in profile JSON), replayed request idempotency, and already-owned rejection via client `rpg.shop.request.sent`/`rpg.shop.purchase` and server `rpg.shop.purchase.*` events. Authored shop prompt was observed (`interaction.prompt.shown label Open Shop`), but panel-open/interact activation was not completed in this run. Project-scoped shop/items, persistent inspectable GUI objects, creator HUD level/gold/health/round time, full encounter->reward->shop->purchase->inventory chain, and two-client isolation remain open/owned elsewhere. Note: shared grasslands test profile `player26576.json` now has gold 600, revision 1168, mace owned.

### Previously proven / preserved

- Gen 1494-1497 work: starter world floor/single spawn, popup clamped scroll/fit/outside-click dismissal, UI-owner wheel suppression, fade policy reload and master survival (see predecessor handoff).
- Unrelated running session `20261222_160357` (mode 45, `dust2cyberiav4`) was not touched; dev-loop status still reports the stale previous runtime lifecycle separately from published gen1505.

### Still open (not complete)

- **Slice 2:** explicit invalid module-state/layout-mismatch candidate rejection live proof; full negative rollback matrix; inspect whether any editor transient state still resets.
- **Slices 3-5:** visual proof of depth/X-ray/material-opacity ordering; live transform alignment, primitives/scale/collision shapes, orthographic/XYZ view controls/click cycling (`issue-5810e023e925`).
- **Slice 6:** marker scaling consumers, material-alpha independence visual proof, human visual review and non-1024x768 checks.
- **Slice 7:** arbitrary nested folders/groups/models/actors/GUI/triggers rows, group/actor/trigger tree behavior, attachment copy/paste child trees, object-bound script editor/runtime.
- **Slice 8:** preview body rendering in viewport, editable origin/limb/cosmetic hierarchy, reusable actor preset editing UI/commands (e.g., movement_profile/weapon_set fields beyond `npc_template`), Play Test spawn binding through authoritative NPC/preset path.
- **Slices 9-12:** clip lifecycle/rename/duplicate/delete, reusable project clips, transport/auto-key UI markers already started, visible key editing/undo, rig authoring/joints/stable IDs, general property keyframes via existing `MimitaCreative::PropertyTrack`/`TimelineDocument`; human visual review.
- **Slice 13:** project-scoped shop/items, persistent inspectable GUI objects (coordinate with Luau GUI issues `issue-201c8e510864`/`issue-fbc3f97ac45e`), creator HUD level/gold/health/round-time, full encounter->reward->shop->purchase->inventory persistence and two-client isolation proof; shop panel visual acceptance.
- **Slice 14:** reusable item/interaction/inventory authoring plus bounded client cosmetic world-contact effects.

## 3. Evidence

### Builds (all use root dev-loop only; Gate 6 postmortems read and appended to `issue-848a5ba01470`)

- Gen 1500: request `build-request-9e3d48f5beb7`, attempt `game-dll-20261222T195049577031Z-d08ffe`, published 226.299 s (compile 203.844 s, link 4.510 s; 89/703; peak CPU 100%, min free RAM 10.0 MB), DLL `build/game/generation-1500/game-g1500.dll` SHA-256 `5A88832A1D94A82ACDC5B8B47C0035B8E10141847E5C35977B97E845095E5C7D`.
- Gen 1502: request `build-request-32f46545ac09`, attempt `game-dll-20261222T200245799514Z-8f6907`, published 247.101 s; DLL `build/game/generation-1502/game-g1502.dll` SHA-256 `AF058AAE730CE2F320CD9D97C519DBA805839A37D635BC469BDDFF05E105ADDA`.
- Gen 1503: request `build-request-ed0eeb005808`, attempt `game-dll-20261222T201528237389Z-14d75a`, published 63.374 s (44.206/2.946; 4/788), DLL `build/game/generation-1503/game-g1503.dll` SHA-256 `CDA7C72C1E3A5456A12771568EB323AE8B186B4A30F7764FF4F79CB212CF22E5`.
- Gen 1504: request `build-request-99390cec4dbd`, attempt `game-dll-20261222T202244158138Z-030e22`, published 197.431 s (89/703; slowest `src/mapeditor/map-editor.cpp` 44.3 s; fanout `map-config.h` 84, `map-editor.h` 17), DLL `build/game/generation-1504/game-g1504.dll` SHA-256 `6400DA3B984B384FEA2098848E71231B289DC52ED4E47C2529418AD74C6F1482`.
- Gen 1505: request `build-request-83e1ff0f95f3`, attempt `game-dll-20261222T203408580645Z-016ba4`, published 55.917 s (compile 44.103 s, link 2.593 s; 20/772; worker fanout `map-editor.h` 18; peak CPU 100%, mean 79.29%, min free RAM 160.5 MB; slowest `src/mapeditor/map-editor.cpp` 43.385 s with new `npc-behavior.h` include, next `engine-tick-camera.cpp` 25.952 s), DLL `build/game/generation-1505/game-g1505.dll` SHA-256 `91C7943121EB0E8FC651552F369F22EB5F368444B25A2C70C0738DB7C309B961`.
- Failed attempts `game-dll-20261222T194758808009Z-6c5fd6` (undefined local `editor`) and `game-dll-20261222T195957354433Z-6088ea` (`uniqueId` private) were fixed; no cache quarantine performed.

### Pinned runs (all own runs stopped cleanly; only own runs stopped)

- `20261222_195528` gen 1500->1502->1503 (PID 18676/server 15384) journal `logs/2026-12-22/20261222_195528/client-01/events.jsonl`: same-PID swaps with `game.generation.activated`, `map-editor.session.attached` preserving active/selection/undo/explorer/project/animation state; root reparent/unparent/cascade delete; valid/invalid visibility config snapshots restored to original hash `27CA79CDAA29FA071E1DAC6E5BEDEE0C2D5686EDE5461FC64F8E43490BDC0B39`. Stopped via `--stop-test-run`.
- `20261222_202801` gen 1504 (PID 23956) journal `logs/2026-12-22/20261222_202801/client-01/events.jsonl`: created project `slice8_actor_probe`, root Add Object Actor `actor_a5f5d32ba9d0dffcb958d517dbc7dd85`, saved `authored_actors` in `WorldProjects/slice8_actor_probe/working/map.json`, reload + select succeeded. Stopped cleanly.
- `20261222_203557` gen 1505 (PID 9064) journal `logs/2026-12-22/20261222_203557/client-01/events.jsonl`: presets `slice8_goblin`/`slice8_guard`; actor `actor_3cdeeea01551cadb52bd5eea08347b30` auto-bound `slice8_goblin`; inspector field events preset `slice8_goblin -> slice8_guard` (role `guard_grunt`, appearance `goblin`, animation `guard_idle`), behavior `'' -> elite_squad`, avatar `'' -> abusiveboy`, enabled `1 -> 0`; `mapeditor set_rotation 0 0 45`, `set_position 30 20 5`; saved map.json actor values persisted; reload + select position `[30,20,5]` revision 15; enabled click before `0` after `1`; undo restored false. Stopped cleanly.
- `20261222_203946` gen 1505 (client PID 27940/server 23768) journals `logs/2026-12-22/20261222_203946/{client-01,server-01}/events.jsonl`: profile revision 1167 gold 1000 xp 18000; unknown offer 9001 rejected; mace 9002 applied cost 400 gold 600 rev 1168, client result matches, disk profile persisted; replay 9002 `rpg.shop.purchase.replayed` no double debit; rocket_homing 9004 rejected `already owned`; shop prompt observed but shop panel activation not completed. Stopped cleanly.

### Human visual review remains required

All visual acceptance claims (popup/panel alignment at multiple resolutions, depth/X-ray ordering, material-alpha independence, actor preview body/cosmetics, animation timeline/rig, shop panel/HUD, RPG full loop and two-client isolation) remain separate and unclaimed.

## 4. Open items and ordered next steps

1. Run `agent-coord.py --agent <name> sync`, board/leases, `dev-loop.py --status`; inspect `git diff -- <files>`; preserve all unrelated dirty files. Coordination leases held by `rpg-creative-cont` were committed/released before handoff (no active leases expected).
2. Follow up Slice 2 negative proof: exercise invalid module selection/candidate state and layout-mismatch rejection live; confirm fallback logs `map-editor.session.rejected`/`map-editor.session.created` and leaves published valid map untouched.
3. Slice 6/4/5 visual/runtime work: marker scaling, material-alpha independent proof, depth/X-ray ordering screenshots/measurements, live transform/primitives/view controls (`issue-5810e023e925`), non-1024x768 checks.
4. Slice 7 folders/groups/actors/triggers tree rows, copy/paste child trees, script authoring/binding; coordinate with `rpg_creator`/other agents for shared `game-input-module.cpp`/script owners.
5. Slice 8 preview body rendering/cosmetics and Play Test binding; consider adding movement_profile/weapon_set support to `npc_template` or preset inspector if needed.
6. Slices 9-12 animation clip lifecycle/key editing/undo/rigs/property tracks; keep `R-ANIM-EDITOR-TRANSPORT-01` evidence updated.
7. Slice 13: align with Luau GUI issues (`issue-201c8e510864`, `issue-fbc3f97ac45e`) for persistent inspectable GUI objects, then project-scoped shop/items, creator HUD, and full encounter->reward->shop->purchase->inventory + two-client proof.
8. Slice 14 reusable item/interaction authoring and bounded client cosmetic contact effects.
9. Before requesting next build: queue build-note (gate 6) before compiler inputs; `map-editor.cpp` is a 43.4 s compile TU — split inspector/field logic into a smaller translation unit per gen1505 postmortem suggestion; `map-editor.h` measured fanout 18 (dependency_graph 19); `npc-behavior.h` include kept for behavior validation (103 sources affected if that header changes). Build via root dev-loop auto-approval and delegate wait to a subagent; read postmortem and append to issue.
10. Wake queue was paused previously; leave durable handoff/issue evidence, do not rely on wake timers.

## 5. File ownership

### Changed by `rpg-creative-cont` this activation

- `src/mapeditor/map-editor.cpp`, `src/mapeditor/map-editor.h`, `src/mapeditor/map-editor-module.cpp`, `src/mapeditor/map-editor-projects.cpp`
- `src/gamemode/map-config.cpp`, `src/gamemode/map-config.h`
- `src/host/abi/state-capability.h`, `src/game/map-editor-host-bridge.cpp`
- `src/debug/entity-visibility.cpp`, `src/debug/entity-visibility.h`, `src/debug/debug-visuals.cpp`, `src/debug/debug-visuals-lines.cpp`, `src/debug/debug-visuals-labels.cpp`, `src/debug/debug-visuals-scene.cpp`
- `src/entities/aim-commands.cpp`, `src/editor/creative-authoring.cpp`
- `config/entity-visibility.json` (intentional `depth_occlusion=true` policy; leave in place; temporary test edits were restored to hash above)
- `docs/specs/entity-editor/entity-editor.md`, `docs/specs/visuals/visuals.md`, `docs/specs/animations/animations.md`
- `docs/changelog/2026-12-22/20261222_2045-rpg-creative-slices-reload-hierarchy-actors-animation.md` (new)
- `docs/handoffs/2026-12-22-rpg-creative-slices-continuation-3-handoff.md` (new)

### Preserve unrelated dirty/untracked files

Many other modified/untracked files exist from other agents (`src/luau/*`, `src/entities/*`, `src/network/*`, `src/audio/*`, `config/*`, `docs/specs/*`, issues, scenarios, etc.). Do not revert or claim them. `src/npc/npc.cpp` and `src/debug/debug-visuals.h` leases held earlier were released; net debug-visuals.h edit was reverted; `src/npc/npc.cpp` has unrelated dirty changes from other work—do not overwrite.

## 6. Build and run instructions

- Never invoke a compiler/`build.py` directly; use root dev-loop only.
- Queue build note before compiler-input edits:
  `python devscripts/build-note.py --agent <name> --changes "..." --why "..." --files <path> --header-fanout N --expected-seconds S --risk "..." --proof "..."`
- Request one shared approved build:
  `python devscripts/agent-coord.py --agent <name> build request --auto --kind integration --why "..." --expected-seconds N --paths <paths...> --issue issue-848a5ba01470`
  then `python devscripts/dev-loop.py --request agent-build --build-request <id>`.
- Spawn a background subagent to observe request until terminal; do not wait/poll in main agent. Read `.dev/build-timings/<attempt>.json` embedded postmortem and append measured cause/suggestion to issue.
- Pinned isolated run:
  `python devscripts/dev-loop.py --start-test-run --test-profile rpg-grasslands --test-launch-mode 82 --test-game-generation <gen>`
  then `--run-id <id> --client client-01 --command "..."`; inspect `logs/2026-12-22/<run>/client-01/events.jsonl` and `server-01/events.jsonl`; stop own run with `--stop-test-run <run>`.
- Useful runtime controls on 1024x768: `agent.gui_scan` logs `agent.gui.scan` with widget IDs and screen rects; `agent.mouse_click x y left|right`; `mapeditor` commands (`set_rotation`, `set_position`, `select`, `save`, `reload`, `undo`); `npc_template create <id> <role> [avatar] [animation]`; `rpg_buy <offer> [requestId]`; `data_profile show`; `worldinteraction add/hold/release/list`.
- `agent.input key ...` sends key press/release events but not character events; verifying text-field typing may require a direct char path or command hook.

## 7. Coordination state

- No active edit leases expected for `rpg-creative-cont` (all committed before handoff).
- Own runs `20261222_195528`, `20261222_202801`, `20261222_203557`, `20261222_203946` stopped cleanly (`--stop-test-run`); unrelated run `20261222_160357` preserved untouched.
- Evidence/postmortems appended to `issue-848a5ba01470`, `issue-1dda9a0f7b11`, `issue-f671d8d149fd`; still consider adding Slice 13/Luau GUI issues updates if continuing that track.
- Build status is gen1505 published; dev-loop `lifecycle=post_build_verification_failed` refers to old run `20261222_160357` separately from published builds. Wake queue pause means no automatic continuation via `agent-wake.py`; rely on handoff/issue records.

## 8. Known limits / do not claim

- Do not claim full slice completion for slices 2-14. Only the single-PID valid reload continuity evidence, partial visibility/root/actor/transport proofs, and existing shop transaction regression evidence above are runtime-proven; no human visual acceptance is claimed.
- `config/entity-visibility.json` intentionally has `depth_occlusion=true`; do not restore the old hash from earlier handoffs (that was a temporary test state). Temporary test backups must be restored only to the current intentional policy.
- The shared RPG test profile `player26576.json` was legitimately mutated by the shop proof run (gold 600, revision 1168, mace owned); account for this in future shop tests.
- The gen1505 `map-editor.cpp` compile took 43.385 s; avoid piling more code into that TU without splitting, and account for `npc-behavior.h`/`map-editor.h` fanout in build notes.
