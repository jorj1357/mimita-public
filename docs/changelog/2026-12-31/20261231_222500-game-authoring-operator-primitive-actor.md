# Game authoring — bounded operator creates, edits, scripts and play-tests an editable primitive-part actor

## Task

Integrate the proven primitive-part actor (`issue-e449b56a4e8b`) with the bounded
autonomous operator (`issue-d5ea6b6b7baf`) and evidence packets
(`issue-e69e3db5d882`): let the AI create one character from editable Parts in
the real Map Editor, inspect its Explorer hierarchy, edit Part fields with real
UI input, attach/edit a Luau animation script, save/reopen, Play Test, capture
screenshots and a sampled frame clip, and verify two-client replication of the
saved character.

## Changes

- `src/mapeditor/map-editor.cpp`: added root Add Object `Part Actor` entry
  (`mapeditor_add_object_PartActor`), primitive `ActorPart` inspector fields
  (shape/size/color/offset/collision) with tracked text inputs, fixed actor field
  commit prefix (`"actorfield:"` length 11) and sibling-field blur/commit, fixed
  design-coordinate placement for new inspector buttons (collision, Add Script,
  Open Script), Script child inspector (source bytes/preview/Open Script), script
  attachment support for `AuthoredActor` parents, and tracked Play Test button.
- `src/mapeditor/map-editor-commands.cpp`: decode escaped text for
  `mapeditor actor_field`.
- `src/mapeditor/map-editor-projects.cpp`: saving an `attach_<id>` project script
  syncs the MapEditor `Script` attachment value and emits
  `map-editor.actor.script.synced`.
- `src/gui/ui-text-input.cpp`: track text input widgets with `uiTrackWidget` so
  `agent.gui_scan` / `agent.gui_button` can address them.
- `src/main-systems.cpp`: added `agent.input text <text>` (bounded char injection
  with `\n`/`\t`/`\s` escapes) through the existing `handleGameInputChar` owner.
- `src/luau/luau-code-editor.cpp`: emit `code_editor.script.document.closed` on
  close for bounded click evidence.
- `config/gui/map-editor.json`: added `map-editor.playtest` layout element.
- `devscripts/dev_loop/operator.py`, `devscripts/agent-operator.py`: multi-client
  step `client` targeting, `visible_clients` / `record_clients`, incremental
  rotation-aware journal cache, queue-through-existing-dev-loop command send,
  `--resume` evidenced-step continuation.
- `devscripts/dev_loop/evidence_packet.py`: read rotated `events-*.jsonl`
  segments before active `events.jsonl` with monotonic combined line ordering,
  map new Map Editor/code editor/actorfield widgets, support multiple client
  screenshot images.
- `devscripts/agent-clip.py`: optional `--client` frame filter and manifest
  client field.
- `devscripts/operator-plans/primitive_actor_operator_v1.json`: 35-step bounded
  operator plan (UI create → hierarchy → typed edits/rejection → collision toggle
  → Add/Open Script → Luau buffer replace/save → close → save/reopen → Play Test
  UI → observe/move/return).
- `docs/evidence/primitive-actor/20261231-bounded-operator-primitive-actor-proof.md`,
  `20261231_221119-operator.json`, `20261231_221858-two-client-result.json`,
  `20261231_221119-clip-manifest.json`: durable evidence and limits.
- `docs/specs/entity-editor/entity-editor.md`, `docs/specs/dev-loop/dashboard.md`:
  decision log and operator/evidence contract updates.

## Changed paths

| Path | Role |
| --- | --- |
| `src/mapeditor/map-editor.cpp` | Part Actor UI, inspector fields, script attach/open, field commit/focus, Play Test button |
| `src/mapeditor/map-editor-commands.cpp` | escaped actor_field text |
| `src/mapeditor/map-editor-projects.cpp` | attachment script save sync |
| `src/gui/ui-text-input.cpp` | tracked text inputs |
| `src/main-systems.cpp` | `agent.input text` |
| `src/luau/luau-code-editor.cpp` | script document closed event |
| `config/gui/map-editor.json` | Play Test button layout |
| `devscripts/dev_loop/operator.py`, `agent-operator.py` | multi-client, incremental journals, resume |
| `devscripts/dev_loop/evidence_packet.py` | rotated segments, widget mappings, multi-image |
| `devscripts/agent-clip.py` | `--client` filter |
| `devscripts/operator-plans/primitive_actor_operator_v1.json` | bounded operator scenario |

## Evidence

- Build evidence (separate from runtime): generations 1767, 1771, 1773 built the
  UI/focus/button fixes; final proof used shared generation **1775**
  (`build/game/generation-1775/game-g1775.dll`, SHA-256
  `213f729ed15c5c15926ae7d559a3a36e8cb5ab24e1354a753e5180a6048d2705`,
  attempt `game-dll-20261231T210940409736Z-9e5e2b`, request
  `build-request-c9ef8ca1b9fd`, changed_sources includes `src/mapeditor/map-editor.cpp`).
  Postmortems recorded on `issue-e449b56a4e8b`.
- Single-client operator run **`20261231_221119`**, generation 1775: status
  **complete**, **35/35 steps evidenced** (`evidence/operator.json`). Real UI
  created a 6-part primitive actor, Explorer dumps show 6 parts + Script child,
  typed UI edits committed `size_x` 0.68→0.40 and `color_r` 0.20→0.90,
  collision toggled OFF→ON, negative `size_y=0` rejected `invalid_size`, script
  attached/opened/edited/saved/synced, project saved and reopened with script
  source intact at actor position `[6,0,2.13]`, Play Test started via tracked
  button, script emitted rig (`node_count=6`), claim (`rev=1`,
  `negative_rejected=1`) and 38 pose events, move displaced **29.358 m**
  (ticks 805→894), return succeeded; 44 screenshots and sampled clip
  `logs/2026-12-31/20261231_221119/evidence/clips/observe_playtest_actor.mp4`
  (10 frames, output SHA-256 `c52f15ea2bcf0f28ca163b26e77228bc686f59a1117b0086e7429f7550e6b679`).
- Two-client saved-project run **`20261231_221858`**, generation 1775: status
  **complete**, `errors=[]`; both clients bound `primitive_actor` 6 parts;
  96 shared pose `source_tick` samples; example quaternion diff 0.0000° limbs /
  0.0355° head / 0.0163° torso, translation diff 0.00142 m; clean max angular
  rate 371.71°/s (client-01) and 311.83°/s (client-02); synchronized screenshots
  from both clients captured (client-02 frame shows the edited boxy primitive
  actor).
- Unit tests `python -m unittest devscripts.quality.test_agent_evidence`:
  4 passed. Python compile checks passed.

# Decision record

- Problem and observed evidence: the bounded operator could not demonstrate the
  authoring loop through real UI. Direct evidence exposed: `Part Actor` was
  below the Add Object menu fold without search; `commitActorFieldInput`
  stripped 10 of 11 `"actorfield:"` chars so typed values never committed;
  clicking an upper field left lower fields focused; screen-space inspector
  buttons were treated as design coords and cleared selection; Add Script
  rejected `AuthoredActor`; rotated 100 MB journals hid command/evidence events;
  dev-loop/operator rescanned huge journals per command causing 15-minute runs.
- Rejected alternatives: a new actor/operator abstraction was rejected because duplicating existing Map Editor and operator owners adds no proof; terminal-only actor commands were rejected because they do not prove the real UI; synthetic screenshots or ignoring rotated journal segments were rejected because hiding failures defeats evidence.
- Chosen option: patch the existing Map Editor UI/script routes and extend the existing operator/evidence/clip owners in place.
- Why this option: the smallest fixes preserve one owner per concept and produce a reproducible 35-step UI proof plus two-client saved-project verification.
- Falsifiable check: UI Part Actor creates 6 parts; typed fields commit/reject with owner events; Add/Open Script edits persist across save/reopen; Play Test emits rig/claim/pose and movement; two clients share bind and pose source ticks. These were observed in runs 20261231_221119 and 20261231_221858; falsifying missing events in intermediate runs were fixed and recorded.

# Remaining limits

Human visual acceptance is unclaimed (sampled screenshots/clip, Play Test frame
partly obstructed). `collision=false` runtime consumption, >6 parts, shared
Ragdoll fallback (`issue-c3e55bcb26e8`), Play Test NPC position drift under
rotating limbs, and `avatar.cache.pending-or-failed` log spam/rotation remain
follow-ups.
