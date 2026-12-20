# Code-first live editor authoring for agents

Issue `issue-da1892ae15d6` belongs to Creative Platform `issue-7fa82d2dcce5` and relates to Map Editor `issue-565902eed8a7`. This is a proposed implementation contract and proof plan. No implementation or runtime acceptance is claimed here.

## User outcome

An external agent receives a natural-language request, discovers the available commands, reads the open project and unsaved code, writes Luau or submits typed editor operations, and the user sees the changes in the running game. The agent gets actual results, errors and IDs back. The user can edit the same document, undo changes, save and reopen the project. The same operation owners serve GUI and code callers.

Example acceptance scene

* Create an anchored sphere at a specified world position.
* Create an unanchored sphere below it with density 100000 kg/m³ and connect the two with a 20 m rope.
* Inspect object IDs, positions, anchor states, density, rope endpoints and length. Observe the lower body respond to gravity and the rope constrain separation in Play Test.
* Edit the Luau in the open editor through the agent, visibly update the text and reload the running world where applicable. Save the project, restart and reopen it with the objects, constraint and script intact.

The original request wrote “100000kg^3 density”. This plan interprets physical density as kg/m³. Record the engine unit conversion and measured mass from shape volume. Report any supported numeric range or simulation containment explicitly.

## Existing owners and observed baseline

* `docs/specs/creator-tools/code-editor.md` describes GUI/terminal/agent parity and shared editor automation. `docs/specs/mods/luau-scripting.md` owns context, capabilities and script lifecycle.
* `src/mapeditor/map-editor-commands.cpp` registers `mapeditor` operations including add, selection, position, size, block shape and attachment commands. `MapEditor::addBlock`, `createAttachment`, `setAttachmentAnchored` and `setSelectedAttachmentProperties` live in `src/mapeditor/map-editor.cpp`. Existing attachment creation creates a child block. Its anchor flag is not proof of a physical rope.
* `src/mapeditor/world-edit-commands.cpp`, `src/worldproject/world-edit-session.*`, `src/gamemode/map-edit-applier.*` and the creative kernel provide existing edit operations and revision handling. Trace their real persistence and undo paths before extending them.
* `src/luau/luau-code-editor.cpp` owns the open buffer and save/reload UI. `src/mapeditor/map-editor-projects.cpp` and `WorldProjectStore` own project documents and revisions. The external working-script reconciliation path and last-valid runtime handling already exist.
* `src/luau/luau-script-host.cpp` binds `entity.spawn_part` and `part.set_physics` for server runtime parts, including shape, density and anchored. These transient server operations do not establish persisted editor creation or rope constraints.
* `src/main-systems.cpp` registers `agent.terminal`; the host-owned command queue and `devscripts/dev-loop.py --command` already deliver commands. Live run `20261220_063138` recorded `terminal.command.completed` for `mapeditor status`. Its journal also recorded `luau.script.print` with `message=hi` for `cmdtest/main`. No world mutation was made during this check.
* The Output pane currently scans a bounded journal tail in `refreshOutput`. Busy journals can evict a message from view. The agent cannot inspect the unsaved `gSource` buffer through saved files alone.

## Contract and proposed API

Names below are illustrative until the implementing agent checks the capability registry and canonical naming. Document the final names and examples in the owning specs before implementation.

```lua
local anchor = editor.create("Sphere", {
    position = {0, 30, 0}, anchored = true
})
local ball = editor.create("Sphere", {
    position = {0, 10, 0}, density = 100000, anchored = false
})
editor.connect("Rope", {from = anchor, to = ball, length = 20})
```

* Provide an explicit editor context with an approved capability list, separate from server world scripts. Supply stable IDs and typed property schemas. Create, inspect, enumerate, set transform/material/physics properties, rename, parent/unparent, delete and connect/disconnect through existing owners. Specify units, coordinate convention, parent local/world transform behavior, cycle handling and invalid ID errors.
* Inventory every existing GUI action in the targeted editor into a command-to-owner matrix. Include unsupported actions explicitly with follow-up tasks. GUI buttons, command bar and agent requests invoke the same operation owner. No GUI-only implementation for an action declared supported.
* Discovery returns command names, schemas, permissions, examples and supported properties. A bounded request carries request ID, project ID, base revision, capability grant and operations. Return completion, structured errors, changed IDs, resulting revision and undo transaction ID. Reject unknown operations, invalid values, wrong project and stale revisions without partial mutation.
* Preview a batch before committing; commit atomically on the editor owner thread as one undoable transaction. Record inverse operations and restore selection on failure. Save is explicit. Support redo and project save/reopen through the existing store.
* For the open document, expose read of project/script ID, text, dirty flag, buffer revision and content hash. Accept bounded edits with expected buffer revision/hash and explicit replacement range or full text. Apply on the UI owner thread, update visible text/caret/undo immediately, reject conflicts with human typing and return current revision. Never silently replace unsaved text. Distinguish editing the buffer, saving the project document and activating a running script.
* Support save/reload with existing validation. A malformed revision displays file/line/column/reason and leaves the last valid runtime active. The agent can read script-specific output by request ID and revision without losing messages when unrelated journal traffic grows. Reuse canonical journals and a bounded in-memory view.
* Restrict agents to the explicitly selected project and granted actions. No arbitrary C++, shell, filesystem or network access. Include request identity, timeouts, size/operation limits, audit events and cancellation. Keep local authorization distinct from remote multiplayer permissions.
* A rope is a physics constraint with two stable endpoints and a maximum length in meters. Audit the physical simulation owner before adding one. Define anchors in local coordinates, slack/tension behavior, deletion and persistence. If the engine lacks this primitive, implement and prove it through the physical owner first. A rendered line or rigid parent relationship alone does not pass.

## Ordered implementation tasks

1. **Contract and inventory** — Update the code-editor and relevant physics/world-project specs with rule IDs, operation schemas, capability/GUI parity matrix, ownership, failure paths and event contracts. Audit current source and existing tests. Define the units, rope semantics and limits. Record baseline run and missing events. Do not change shared authority implicitly.
2. **Command discovery and transport** — Extend the existing host command path in `src/main-systems.cpp` and `src/engine/whole-game-entry.cpp` with scoped requests and correlated results. Reuse the dev-loop command delivery and capability registry in `config/luau/capabilities.json`. Test unknown, stale, unauthorized and oversized requests, and request ordering.
3. **Live code document** — Add revision-checked read/edit operations to the existing code editor owner, using its normal edit/undo path. Connect save via `src/mapeditor/map-editor-projects.cpp` and existing Luau reload. Show edits immediately in the visible editor and return revision/hash. Reject stale requests and preserve human unsaved changes.
4. **World operations** — Extract/reuse shared editor operations from the map editor and world-edit owners. Create and inspect objects by stable ID; set position, size, anchor, density and other inventoried properties; implement parenting and safe deletion. Route GUI and Luau through those operations. Add scoped preview/commit/undo/redo and durable project serialization as needed.
5. **Physical constraint** — Audit existing physics/attachment owners and extend the authoritative simulation if required. Connect rope endpoints by ID, validate finite positive length, enforce constraint, expose inspection, clean up on deletion and persist/reload. Cover mass/units, anchor behavior and bounded solver error.
6. **Command bar and UI parity** — Expose approved Luau editor operations in the in-game code editor/command bar with discovery, results and errors. Complete the action matrix for the targeted GUI, or explicitly track remaining gaps. A local agent and human use the same operations. Provide copyable examples.
7. **Live proof and recovery** — Run the full scene and code-edit workflow in a pinned real game. Exercise malformed Luau, stale revision, denied operation, missing endpoint, invalid length and failed batch. Verify no partial changes and previous valid script stays active. Save, stop, restart and reopen; inspect actual world state and visible editor.
8. **Acceptance and handoff** — Record build postmortem, exact generation/SHA, run IDs, journals, screenshots or visible human review, timings and mutation results. Run linked regressions. Keep parent open until required runtime proofs and human visual acceptance are recorded.

## Proof contract

Propose event names in task 1 and register them with the existing structured logger. Reuse existing events where possible. Every event must include request ID, project ID, operation/transaction ID and relevant revisions.

* Discovery returns the schema used by the next successful request. Unknown and unauthorized requests reject without world or buffer mutation.
* Agent edit accepted → visible buffer revision changes → save persists exact hash → reload activates that hash → script emits a unique message. Assert causal order and equality across events. Invalid syntax reports line and column and retains the previous active hash.
* Human edits between read and write → stale agent edit rejects with current revision and unchanged human text. Retry after reread succeeds. Undo restores previous text.
* Create/commit → IDs in object explorer → inspect values match within documented numeric tolerance → physics ticks show anchored body fixed and dynamic body moving under gravity → rope endpoint distance stays within length plus documented solver tolerance. Measure units, sample count and bounds after startup.
* Reject invalid endpoint/length and cyclic parenting, then confirm no partial objects or constraints. Undo/redo restores the whole transaction. Check save/reopen in a fresh process and inspect the same IDs, properties and script hash.
* Compare GUI and command operations on equivalent objects through the same owner and check equivalent persisted data. Test an actual GUI click and visible code change. A successful build, source inspection or command dispatch alone does not prove this.
* Deliberately break one operation or assertion in an isolated proof run, show the relevant check fails, restore it and rerun. Record linked regression results and any human acceptance separately.

## Execution notes

Use the shared checkout and approved root dev-loop build path described in `AGENTS.md`. Read the routed specs, use coordination leases and queue DLL notes before compiler inputs. Pin isolated runs to the published artifact and preserve user-owned sessions. Record the largest build cause from the postmortem. Do not close a behavior task without verified runtime proof or a documented exemption.

First discriminating check — read an open unsaved document through an agent request, then attempt a stale edit after a human change. The request must reject without changing the buffer. This distinguishes a real editor bridge from disk-only file editing.

## Coordination and proof checklist

The issue contains the following unowned tasks in dependency order. Claim the issue and then claim the next eligible task with the coordination tools.

| Task | Required output |
|---|---|
| `creative-agent-contract` | Owner and GUI action inventory, final schemas and proof contract |
| `creative-agent-transport` | Discovery and scoped request/result delivery |
| `creative-agent-buffer` | Open buffer read/edit, conflict rejection, save/reload |
| `creative-agent-world` | Shared object operations, IDs, undo and persistence |
| `creative-agent-rope` | Real constraint and measured physical behavior |
| `creative-agent-commandbar` | Visible Luau command bar and GUI parity |
| `creative-agent-live-proof` | Pinned end-to-end run, negative controls and mutation |
| `creative-agent-acceptance` | Evidence review and human acceptance record |

Start by inspecting `MapEditor::addBlock`, `MapEditor::createAttachment`, the selection-based commands and the actual world-edit applier. Identify any operations that mutate only selection or transient runtime state. Move their reusable work behind an ID-based owner before routing GUI and code callers to it. Audit the rest of the Map Editor and code editor GUI actions individually. Track other Creative Platform editors in the parent action matrix with explicit owner and follow-up tasks.

For the existing transport baseline, the read-only command
`python devscripts/dev-loop.py --command "mapeditor status" --expected-run-id <run-id>`
must report delivery and `terminal.command.completed`. The new protocol must additionally return the requested data and distinguish command dispatch from successful mutation. Capture the actual request ID and journal path. Use `python devscripts/evidence-watch.py list --json` to identify runs without taking over a user session.

The final acceptance run should use a dedicated test project. Start with the visible editor open, type an unsaved change, read it through the agent, apply a matching-revision edit, and observe the text change. Save and verify the script's unique output in the same run. Then build the example scene through the command bar, inspect the IDs and physical state, undo/redo, save, and reopen in a fresh process. Compare persisted values and observe the reopened simulation. Record screenshots or human review for the visible change, and keep human acceptance open until it is actually recorded.
