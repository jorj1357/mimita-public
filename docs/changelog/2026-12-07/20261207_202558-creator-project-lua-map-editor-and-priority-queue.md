# Creator workspace, Luau, Map Editor, and ranked queue

# Task

- Task ID: session-fd9932dca616
- Session ID: session-fd9932dca616
- Owner: codex-lua-map-spec
- Focus: specification and roadmap
- Summary: Updated the desired creator workflow for one Local AppData project folder, VS Code and in-game editing, event-driven Luau reload through a reviewed C++ capability registry, general map-object transforms, and issue-level ranking/dependency semantics. Captured the ranking clarification in the existing roadmap-sort issue. No code, config, build, or runtime behavior changed.
- Status: desired contracts recorded; implementation/runtime proof pending
- Date, time, timezone: 2026-12-07T20:25:58Z
- Branch: codex/creative-studio
- Base commit: 85edd64bb811f53c4cd04ce12a2ecf770c0998be
- Final commit: 85edd64bb811f53c4cd04ce12a2ecf770c0998be

# Pre-existing changes

- Exact status output: The shared tree already contained other agents' changes in `devscripts/blender-ai`, several 2026-12-07 changelogs, the issue index, performance/creator/Rocket League issues, and an end-to-end reliability issue. These files and active game processes were preserved. Coordination also appended this session's suggestions to `issue-5534074d9309` and `issue-4392f56334ef` and refreshed the generated issue index.
- Files not created or modified by this session: all source and config files; existing game/runtime artifacts; the live Rocket League server/client pair; prior unrelated issue and changelog work.

# Requested behavior

User contexts `ctx-f83b660f8d0a` and `ctx-9cc8f58f9aeb`: use the spec as the desired behavior, edit the same local project files in-game and in VS Code, compose reviewed C++ capabilities from Luau, fully transform map objects with a live preview, and keep one ranked project queue whose order can change when new evidence changes what unlocks the most work. Use “Deferred” only for a dated hold; keep unscheduled ideas in backlog and explicitly drop ideas we decide not to build.

# Decision record

## Change: Specify the shared creator workspace and rapid script/map editing

- Problem and observed evidence (run/issue link): source has `WorldProjectStore` with a project working `map.json`, versioned project scripts, and an in-game Luau scratchpad. Its current data root is `%LOCALAPPDATA%\Mimita\WorldProjects`; direct VS Code workspace sync, Create/Save/Open Folder UX, external file-change handling, engine gameplay bindings, and authoritative script reload were not demonstrated. The entity-editor spec explicitly deferred GLB rotation/scale persistence; existing animation-editor gizmos do not establish ordinary map-object rotation.
- Options considered:
  1. Keep project scripts only in the internal content store and leave VS Code, live script activation, and map-object transform edits as undated future work - rejected because this does not provide the requested create/edit/preview workflow.
  2. Let Lua call arbitrary C++ symbols and directly access arbitrary files - rejected because it bypasses capability, authority, project integrity, and owner boundaries.
  3. Use one visible project workspace validated and versioned by `WorldProjectStore`; route Luau only through a versioned capability registry; use file-change events, candidate validation, bytecode compilation, and safe-boundary activation; specify general Map Editor transforms - chosen.
- Why this option: it keeps project history and gameplay authority under their existing owners while allowing script-only edits to avoid a C++ DLL build when the needed capability already exists.
- Falsifiable check: from a live MiMITA process, create and reveal a project, edit its `.luau` and map files in VS Code, observe valid changes in the same-process preview, and save/reopen with matching hashes. A malformed script/path must preserve the last valid preview. Map object move/rotate/scale must undo/redo and survive save/reopen/playtest with matching render and collision revisions.
- Rollback: revert only this session's spec/roadmap text; issue-discussion entries are append-only and should receive a correction instead of deletion.

## Change: Make issue ranking evidence-responsive and date-based

- Problem and observed evidence: `ROADMAP.md` already has one authoritative numbered list with five product priorities; issue review `issue-4392f56334ef` already says not to create a second priority system. The user identified the missing issue-level rank, reason, dependency/unlock links, and a way to debate order changes as new information arrives.
- Options considered:
  1. Create a second priority board - rejected because it would compete with `ROADMAP.md`.
  2. Keep only broad priorities and informal issue ordering - rejected because tasks' rank and leverage remain unclear.
  3. Keep the Roadmap as sole authority, require issue rank/rationale/dependency/unlock/evidence fields, and define backlog/deferred/dropped separately - chosen.
- Why this option: new hot-edit evidence can justify moving creator tooling earlier when it shortens iteration across several downstream modes, while issue discussion retains objections and evidence.
- Falsifiable check: the next ranking review shows one numbered issue order with links to the five Roadmap priorities, an explicit why/dependency/unlock/next-proof record for every ranked item, and no “Deferred” item without a target/review date.
- Rollback: restore the Roadmap paragraph only if the user rejects the workflow; append a counter-decision to `issue-4392f56334ef` rather than erase its debate.

# Specification alignment

- Current specification paths: `docs/specs/creator-tools/code-editor.md`, `docs/specs/mods/luau-scripting.md`, `docs/specs/world-projects/world-projects.md`, `docs/specs/entity-editor/entity-editor.md`, `docs/architecture/naming/canonical-names.md`, and `ROADMAP.md`.
- Exact requirements: a creator-facing `map.json` / `project.json` / `assets/` / `scripts/` workspace under Local AppData; in-game Create, Save, Open Folder, optional Open in VS Code; file-change event validation and safe live reload; registered C++-owned Lua capabilities; map-object move/rotate/scale and live preview; one evidence-responsive ranked issue queue.
- Why the change follows the specification: the existing `WorldProjectStore`, Luau runtime, editor transform, and issue/roadmap owners are retained. New evidence events are explicitly desired contracts, not claims that source already emits them.
- Conflicts or decisions: `WorldProjectStore` currently defaults to `WorldProjects`; the new `Creations\3D` path is desired and requires a hash-verified migration. User-level priority method is recorded in `issue-4392f56334ef`; current product priority order remains unchanged pending that review.

# Exact implementation changes

## File: `ROADMAP.md`

- Lines/functions/headings: `Issue-level ranked queue` and its decision log.
- Old content or behavior: the five product priorities had no shared issue-level ranking fields or explicit backlog/deferred/dropped definitions.
- New content or behavior: the Roadmap remains the single authority; issue ranks require rationale, prerequisites, unlocks, evidence and next proof; new evidence can reorder items through issue debate; Deferred requires a date; unranked and dropped work are distinct.
- Reason: make the order inspectable and adaptable without introducing a second list.
- Why unrelated behavior is preserved: the existing five product priorities are unchanged.

## File: `docs/specs/creator-tools/code-editor.md`

- Lines/functions/headings: P0.4 and decision log.
- Old content or behavior: no complete same-folder VS Code and in-game editing workflow.
- New content or behavior: Create/Save/Open Folder/Open in VS Code, validated external changes, Ctrl+S ownership by focused editor, measured event-driven `.luau` activation, and same-project save/reopen acceptance.
- Reason: define the requested end-to-end creator loop.
- Why unrelated behavior is preserved: `WorldProjectStore` remains the project/version owner; no second writer or arbitrary Lua filesystem API is added.

## File: `docs/specs/mods/luau-scripting.md`

- Lines/functions/headings: status, fast authoring and capability registry, `R-LUAU-EDIT-01`, decision log.
- Old content or behavior: status implied editor UI and project script persistence did not exist; no integrated gameplay API or safe external-file reload contract.
- New content or behavior: accurate bounded-harness status, C++ owner-backed capability registry, NPC/weapon/effect composition rules, event-based source updates, compile-to-bytecode boundary, safe activation, and p95 latency budget.
- Reason: state what Lua may call and why script-only edits skip DLL builds only after native APIs exist.
- Why unrelated behavior is preserved: no arbitrary C++ reflection or script-owned simulation/authority is authorized.

## File: `docs/specs/world-projects/world-projects.md`

- Lines/functions/headings: Local AppData editable workspace and `R-WORLD-PROJECT-WORKSPACE-01`.
- Old content or behavior: internal working/version stores existed without the requested directly discoverable creator folder contract.
- New content or behavior: desired `Creations\3D\<project-id>` tree with map, project manifest, assets, and scripts; verified migration and external-edit integrity requirements.
- Reason: make the same project editable outside and inside the game.
- Why unrelated behavior is preserved: immutable revisions and validation remain owned by `WorldProjectStore`.

## File: `docs/specs/entity-editor/entity-editor.md`

- Lines/functions/headings: Ctrl+S focus precedence; GLB override target; `R-MAP-EDITOR-TRANSFORM-01` and live-preview acceptance.
- Old content or behavior: GLB rotation/scale overrides were explicitly described as the next slice; Map Editor Ctrl+S always saved the map; ordinary object transform coverage was not a full rotate/scale contract.
- New content or behavior: focused script editor owns Ctrl+S; general map-object rotate/scale, GLB delta overrides, live render preview, collision handoff, undo/save/reopen/playtest evidence are required.
- Reason: match the user's weapon/map authoring workflow and make the former “next slice” a specified behavior gap.
- Why unrelated behavior is preserved: the shared render, collision, undo, and save owners remain authoritative.

## File: `docs/architecture/naming/canonical-names.md`

- Lines/functions/headings: Creator Studio canonical event domains.
- Old content or behavior: no declared external-change event family or Map Editor transform event family.
- New content or behavior: register `code_editor.external_change.*` and `map-editor.transform.*` / `.scene.*` domains.
- Reason: keep newly specified evidence names canonical.
- Why unrelated behavior is preserved: existing event ids are not renamed.

## Issue forum records

- `issue-5534074d9309`: appended the shared creator workspace / C++-Lua capability / map transform proposal; linked `ctx-f83b660f8d0a`.
- `issue-4392f56334ef`: appended the ranked issue queue, unlock/dependency, date-bound deferral, and backlog/drop proposal; linked `ctx-9cc8f58f9aeb`.
- `docs/issues/README.md`: regenerated by the coordinator for the issue discussion changes.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `ROADMAP.md` | five product priorities only | issue-level queue rules added | rank/why/unlock/date semantics | restore this section only |
| `docs/specs/creator-tools/code-editor.md` | no shared VS Code workspace contract | P0.4 plus evidence and decision | creator workflow | revert this session's additions |
| `docs/specs/mods/luau-scripting.md` | P0-only status and no gameplay API/reload proof | capability registry and live-edit target | Lua authoring | revert this session's additions |
| `docs/specs/world-projects/world-projects.md` | internal project store contract | Local AppData creator workspace target | accessible project files | revert this session's addition |
| `docs/specs/entity-editor/entity-editor.md` | rotation/scale deferred; map Ctrl+S always won | full transform target and focus ownership | build/edit weapons in Map Editor | revert this session's edits |
| `docs/architecture/naming/canonical-names.md` | no new event domains | creator external-change and map transform domains | canonical names | restore only these rows/entry |
| issue `4392f56334ef` | prior roadmap sorting debate | new queue method proposal | user priority clarification | append correction; do not erase |
| issue `5534074d9309` | creator planning discussion | new creator editor proposal | user workspace requirement | append correction; do not erase |
| `docs/issues/README.md` | generated issue index | refreshed index | coordinator output | regenerate from issue store |

# Contract / ABI changes

- Contract: desired behavior only; no C++ API or packet was added.
- Version bump: none.
- Compatibility: preserve old project IDs/hashes through explicit verified migration.
- Reverse: no runtime contract shipped.

# State / schema changes

- Domain: desired creator project working folder.
- Old schema: internal `WorldProjects/<id>/working` plus content-addressed immutable revisions.
- New schema: user-visible `Creations/3D/<id>/{map.json,project.json,assets/,scripts/}` workspace.
- Migration: not implemented; target requires verified hashes before switching.
- Reverse: retain old project copy until the verified migration is accepted.

# Deleted paths

- Path: none.
- Before: none.
- Why: no deletion.
- Reverse: not applicable.

# Diagnostics

- Owner/category: desired code-editor and map-editor evidence.
- Input: project file save, transform gesture, script candidate.
- Decision: validate/path-check/hash, stage, apply at safe boundary or reject.
- Output: source/preview revision and bounded latency/transform events.
- Failure or rejection reason: invalid source/path/capability/transform retains last valid state.
- Rate limiting: one transform commit per gesture; API use sampled; edit events on change boundaries.

# Validation

- Focused skill paths and results: `docs/skills/documentation-checker-v1.md` reviewed; specs link to existing owners.
- Tests and exact commands: no game tests requested or run. Documentation checks: `python devscripts/spec-lint.py --changed --json` (0 errors; warnings list desired events not yet emitted by source); `python devscripts/check-reference-coverage.py` (28/28 consumed, 0 missing); `git diff --check` (exit 0).
- Build status: no build requested or run; dev-loop reports `published_stale`.
- Runtime or hot-reload evidence: no new proof. Read-only live run `20261207_190347_01` is Rocket League Free Play, launched from build `2026-12-06T19:03:00.569282Z`; no saved 240/60 gate report was read for it. Processes were left untouched.
- Output files: issue proposals and this changelog.

# Measured evidence

- Before values: no current run gate report captured in this task.
- After values: not measured; no runtime behavior changed.
- Timestamps: source run last event observed `2026-12-07T20:05:26Z`.
- Tick/frame/network measurements: not captured by this documentation-only task.

# Regression review

- Regression entry appended: no.
- Why this is or is not a confirmed regression: no gameplay behavior changed; editor and script behaviors remain implementation gaps, not confirmed runtime regressions.
- Related regression paths: none added.

# Human acceptance

- Visual review: not performed.
- Gameplay review: not performed.
- Multiplayer review: not performed.
- Still unverified: workspace creation/open, external edit, Lua API/reload, map transform UI, and runtime performance gates.

# Agent handoff context

- Owner: future Creator Studio / Map Editor implementation issue owner.
- Focus: implement the new staged contracts in Roadmap order.
- Files to check: the six specifications and issue threads linked above.
- What another agent should not redo: initial owner/path audit, prior-implementation explanation, and queue-semantics decision.
- Next exact step: review the rank proposals in `issue-4392f56334ef`, then claim the first ready implementation issue; do not build until its normal approval protocol is satisfied.

# Automatic evidence

- Branch/base/final: `codex/creative-studio` / `85edd64bb811f53c4cd04ce12a2ecf770c0998be` / same.
- Git status: shared checkout has unrelated other-agent edits; preserved.
- Diff stat: six specifications/roadmap/name documents plus two issue threads and generated index; no source/config changes.
- Build identity: published stale; latest successful build id `2026-12-06T19:03:00.569282Z:932e6f5d13b5e7eb074e3fa18d83c02a8a72de1b80bf014ce6ef738165faed2f`.
- Generation: 1092 was present in current metadata; this session did not build it.
- Artifact: existing `.dev/current`; not launched by this session.
- Journal path: `logs/2026-12-07/20261207_190347_01/client-01/events.jsonl` (read-only process inspection).
- Session ID: `session-fd9932dca616`.

# How to reverse

- Uncommitted source file: not applicable; no source changed.
- Documentation: revert only the authored additions listed above; preserve other sessions' edits.
- Issue history: append corrections rather than deleting discussion.
- Generated issue index: regenerate from the issue store.

# Related feature record

- Feature path: `docs/specs/creator-tools/code-editor.md`, `docs/specs/entity-editor/entity-editor.md`, `docs/specs/mods/luau-scripting.md`.
