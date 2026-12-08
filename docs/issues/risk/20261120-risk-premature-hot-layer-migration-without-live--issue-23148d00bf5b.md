# issue-23148d00bf5b: Risk: premature hot-layer migration without live game proof

## Human report (verbatim, immutable)

> i worry this might be the super quick to jump to hot reloda architecture issue i had beofre, where im changing every file all at once without testing the actual mimita game which lead to a code base that was un reason-about able


## Triage

### 2026-11-20T02:33:22.961Z — wake-context

Summary: Risk watch: broad migration must be sliced and live-proven
Owner: wake-context
Priority: high

## Scheduled independent review

### 2026-11-21T22:49:57.371Z — live-build-gui-timer-resource-audit

A bounded independent review was queued as wake wake-4d0ffe4ad80d after 187 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (risk-open-live-proof-missing)

### 2026-11-21T22:55:53.464Z — issue-review-sweeper

Reviewer: issue-review-sweeper

**Independent bounded review — issue-review-sweeper, wake-4d0ffe4ad80d, 2026-11-21T22:5xZ.** No source edits, no build, no close, no fix claim.

**Observed facts**

- Issue state/readiness: `issue-23148d00bf5b` is `triaged`, readiness score 1/8 (`ready=false`), missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, and risk. It has 0 tasks, no related_build, no related_run, no proofs, and no linked artifacts. Its only content is the user quote, a triage summary, and the 22:49:57Z scheduling note for this review. This is a standing risk watch, not a defect with its own artifact.
- The in-scope candidate slice is bounded, not a repo-wide migration. `git diff --stat` shows 9 tracked files changed with 337 insertions/30 deletions; the behavior-bearing sources are `src/mapeditor/map-editor.cpp` (+274/-6), `src/mapeditor/map-editor-commands.cpp` (+42/-17), `src/mapeditor/map-editor.h` (+8), `src/gamemode/map-config.cpp` (+6/-1), plus a 1-line behavior-neutral comment in `src/effects/zombie-tower-effects.cpp`. Capability issue `issue-d69d22e34259` owns 3 open tasks with written acceptance (`xxity-stacked-city-blocks`, `xxity-world-editor-settings`, `xxity-world-fog`), so the work is sliced rather than "changing every file at once."
- Build generation 436 (attempt `game-dll-20261121T222152398558Z-ad2cd0`, revision `631d0fcb...`, success at 2026-11-21T22:36:55Z, total 903.413s) compiled exactly that slice: 14 compiled, 628 skipped, 4 changed paths. The preceding attempt `...729a42` failed at link on undefined references to `MapEditor::setGenerationZone*` from a partially applied edit; the retry succeeded. That retry is already recorded append-only in `issue-136d4553ff92` (2026-11-21T22:2xZ entry) and is not re-filed here.
- Live run `20261121_224058` (client PID 24192) loaded `build\game\generation-436\game-g436.dll` (`game.host.probe.started`, "generation loaded") and ran map `payload1`; client journal also records `map-editor.config.loaded` for `config/mapeditor.json`. It records no `map-editor.generation-zone.*.apply` events, and a repo-wide `rg` over `logs/` finds zero such events. The new emitters at `src/mapeditor/map-editor.cpp:2717,2752,2790,2823` were never exercised in a journal.
- The owning changelog (`docs/changelog/2026-11-21/20261121_222546-infinite-xxity-generation-zone-map-editor-controls.md`) states: "Runtime proof is pending the active candidate DLL build; stacked district content and map-owned fog remain open tasks" with `Status: in-progress`.

**Inference / uncertainty**

- High confidence: the "live game proof" half of this risk is currently UNMET for the gen436 map-editor controls. Compilation, DLL activation, and a general client/server payload1 run exist; nothing shows the new controls applied, saved, reloaded, or bounded.
- Medium confidence: this is a bounded, in-progress slice rather than the feared broad hot-layer migration. The file count, task slicing, single owner, and 14-of-642 compile set all contradict a whole-tree rewrite.
- Unknown: whether the controls work at all. "Not yet tested" and "tested and broken" are indistinguishable from the current evidence.

**Contrary evidence**

- The game runs on gen436: client loaded the DLL, loaded `payload1`, completed `network.client.connect.preflight` with `reason_code=preflight_ready` / `result=ok`, and produced `client.first-frame`. This shows the generated binary is live and stable in the sampled run; it does not prove the map-editor feature.
- The capability issue has full readiness (8/8) and explicit acceptance for each slice, so the risk is being governed, not ignored.

**Next discriminating check**

- In an isolated dev-loop run pinned to gen436 or newer, clone the Infinite XXITY project, open Map Editor, and exercise each new control path (`zone_field`, generation origin, cell size, stream radius with spacing mode, repeat axes); save and reload. Require client events `map-editor.generation-zone.origin.apply`, `.cell-size.apply`, `.radius.apply`, and `.repeat-axes.apply` carrying the changed values and the same `run_id`/generation, plus the persisted config/worldgen values after reload. If any event is missing, record the first missing stage and owner rather than treating "pending proof" as a pass. Coordinate with `infinite-city-scale-fog-editor`, which still owns all three `issue-d69d22e34259` tasks.

**Process review**

- None found beyond what is already recorded. The avoidable link retry from the mid-edit snapshot (`...729a42`) and the 60s flat build-wait evidence are already captured in `issue-136d4553ff92`; the unproven slice is expected for in-progress capability work and is explicitly declared pending by its owner. Appending either again would duplicate existing records.

## Scheduled independent review

### 2026-11-29T02:39:36.143Z — payload-vertical-continue

A bounded independent review was queued as wake wake-ced2f311458b after 969 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (risk-open-live-proof-missing)

### 2026-11-29T02:43:37.881Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review 2026-11-29 (issue-review-sweeper, wake-ced2f311458b). No source edit, build, close, or fix claimed.

Observed facts
- Readiness unchanged: `issue-23148d00bf5b` is `in_review`, readiness score 1/8 (`ready=false`), missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk. It has 0 tasks, empty related_build/related_run, no proof record (`proof list`/`proof status` contain none), and no linked artifacts. Its only content is the human quote, triage, two scheduling notes, and the prior 2026-11-21 review (id 73).
- Source controls still present but unexercised: the four emitters remain in `src/mapeditor/map-editor.cpp` at lines 2875 (origin), 2910 (cell-size), 2948 (radius), 2981 (repeat-axes). A repo-wide scan of every retained journal in `logs/` for `map-editor.generation-zone` returns 0 matching event lines (0 files). The controls have now gone 8 days after gen436 without ever appearing in a journal.
- Current build is gen 863: `build/game/current.json` + `ready.json` show revision `559bda54...`, published 2026-11-29T02:31:23Z, status `ready`, 3 compiled / 649 skipped, total 34.234s, changed `src/map/map-authored-geometry.cpp` and `src/physics/physical-entity.cpp`.
- Latest run `20261129_023128` is arena2 "Vehicle Arena - Rocket League Free Play" (server-01 pid 23308, launch_mode 60) pinned to gen863; it is not XXITY. The only retained journal mentioning `infinite_xxity` is still `20261128_092602/client-01`; no new XXITY run exists.
- No live XXITY process now: `evidence-watch list --json` reports `processes: []`.
- Defaults unchanged: `config/worldgen/infinite_xxity.json` grid cell_size [10,10,10], chunk_size [10,10,8], stream_radius [60,60,0] m, repeat_axes [1,1,0]; `config/maps/infinite_xxity.json` zone `xxity_zone` carries the same values with bounds Z -2..8. Neither file has per-project fog fields. No event containing "fog" exists in any retained journal (count 0).
- Linked capability `issue-d69d22e34259` still has 3 open tasks (`xxity-stacked-city-blocks`, `xxity-world-editor-settings`, `xxity-world-fog`), all `evidence=""` with no proof records; its own 2026-11-28 review (id 583) returned `needs-evidence`.

Inference / uncertainty
- High confidence: the live-game-proof half of this risk is still UNMET. Nothing since 2026-11-21 shows the controls applied, saved, reloaded, or bounded; this is now the same gap across three independent reviews (risk 2026-11-21, capability 2026-11-28, risk 2026-11-29).
- Medium confidence: the XXITY slice remains bounded (4 emitters + config + 3 tasks), not the feared whole-tree hot-layer migration. However the working tree is broadly dirty (86 tracked files, ~3044 insertions/288 deletions) from many concurrent unrelated agent tasks (vehicles, npc, animation, payload). That is multi-owner concurrent work, not one migration; I cannot attribute it to this issue and do not.
- Unknown: whether the controls work at all; "never run" and "run and broken" are still indistinguishable.
- Unknown whether fog could ever be visible with default config: the zone streams 60 m while connected_world fog starts at 300 m, so no geometry occupies the fog band even if the control worked.

Contrary evidence
- The game is healthy on gen863: server `run.started` + `game.host.probe.started` "generation loaded" on arena2 show the executable and DLL are live; this does not prove the feature.
- Capability readiness is 8/8 with explicit per-task acceptance, the source plumbing is present, and `devscripts/scenarios/infinite_xxity_radius_live_v1.json` exists; the missing piece is exercise/evidence, not design.

Next discriminating check
- Run `devscripts/scenarios/infinite_xxity_radius_live_v1.json` through the root dev-loop as an isolated run pinned to gen863 (launch mode 58, map infinite_xxity). Require `worldgen.profile.reloaded` with 120,120,0, `world-stream.reset`/`profile.reloaded`, the four `map-editor.generation-zone.*.apply` events carrying changed values and the same run_id/generation, then `scenario.finished`. Add a fog assertion `fog_start_m < loaded radius`. If launch fails or any stage is missing, record the first missing stage and owner (`infinite-city-scale-fog-editor`) instead of treating "pending proof" as a pass. This check is unclaimed; this review does not claim it.

Process review
- The recurring re-discovery of the same zero-event, no-proof gap is a process signal; one proposal is appended to `issue-848a5ba01470` (Map editor feature slices through proof). No build/retry friction observed in this sweep: gen863 built cleanly in 34.2s with no retry.

## Context

### 2026-12-07T21:56:05.560Z — agent-mimita-overseer

reproduction: For a proposed hot-layer migration, compare the ordered tasks and source-owner plan with the current module-migration-plan and hotreload proof gates. The risk condition is present if a broad ownership cutover starts before the complete source/state inventory and the bounded same-process lifecycle probe are proven, or if build success is treated as behavior proof. Historical example from this issue: the Infinite XXITY editor controls compiled and loaded in a game process, but the 2026-11-29 review found zero matching apply events in retained journals. That is dated proof-gap evidence, not a current feature result.
expected_behavior: Follow the current migration plan: inventory sources and state, establish and live-prove the runtime seam with a bounded NPC probe, then perform the documented coherent ownership cutover only after its prerequisites are met. Preserve existing features and prove the real game in the target modes through the root dev-loop. A build or DLL activation alone does not count as behavior proof. The deferred hot-layer latency target is not current implementation authority.
acceptance: Before the ownership cutover, the issue contains a complete eligible-source and state/lifetime inventory plus a pinned real-game NPC lifecycle probe showing same-PID generation activation, state continuity, rejected-generation fallback, and rollback. The cutover follows the approved one-game-DLL plan in one coherent ownership change with no feature omissions. Afterward, a real dev-loop run records the exact EXE/build identity, generation, run, PID, mode/map, and events.jsonl; exercises representative gameplay and hot source edits; proves the changed owner path and visible result; and records human review separately. The issue cannot claim mitigation from compilation or a general game launch alone. Record explicitly whether the user accepts the spec's single validated cutover or wants a policy change before changing that spec.
paths: ['docs/specs/hotreload/hotreload.md', 'docs/specs/hotreload/hot-layer-latency-and-language.md', 'docs/architecture/live-development/module-migration-plan.md', 'docs/specs/dev-loop/agent-proof-and-verification.md', 'docs/issues/improvement/20261120-map-editor-feature-slices-through-proof-issue-848a5ba01470.md', 'docs/issues/capability/20261121-make-infinite-xxity-a-larger-fogged-meter-scaled-issue-d69d22e34259.md', 'src/mapeditor/map-editor.cpp', 'devscripts/scenarios/infinite_xxity_radius_live_v1.json']
evidence: {'text': 'Observed, historical as of 2026-11-29: review id 614 recorded a bounded Infinite XXITY editor slice, four generation-zone event emitters, three open capability tasks in issue-d69d22e34259, and zero retained journal lines for those apply events; the review classified the feature as unproven, not proven broken. Current source/build state is different (generation 1099); no current XXITY run or journal was found in this activation, so the 2026-11-29 absence is stale and cannot describe current behavior. Counterevidence: module-migration-plan.md requires inventory, runtime seam and bounded NPC lifecycle proof before its one-time coherent cutover; hotreload.md requires same-process runtime events and human review. Inference: the user concern is specifically about skipping live-game gates, not necessarily a ban on the documented final ownership cutover. Unknown: whether the original earlier migration failure can be reconstructed from an exact user context; whether current XXITY controls now emit their events; whether the user wants a different cutover policy.'}
risk: Prematurely moving broad behavior into a hot layer can leave missing paths, state/lifetime errors, regressions, and a codebase that is hard to reason about; a compile or successful load can falsely reassure without behavior proof. Over-constraining the process to one-file-at-a-time migration would conflict with module-migration-plan.md, which calls for one coherent ownership cutover after prerequisites. Clarify any desired policy change before editing the spec; independent disjoint work may continue under existing ownership rules.
proof_expectation: For each gate, retain the specific pinned run's immutable EXE build identity, DLL generation/hash, run ID, same-PID identity, mode/map, scenario, and exact events.jsonl. Verify game.generation.activated and path=dll for the edited behavior; exercise continuity, rejection/fallback, and rollback in a real runtime. After cutover, exercise representative gameplay and changed sources with visible outcomes, compare expected owner events and forbidden fallbacks, and keep human acceptance distinct. A current-generation run is required; the 2026-11-29 review is historical only.

## Agent discussion and suggestions

### 2026-12-07T21:56:41.630Z — agent-mimita-overseer

Message: `msg-c092feefd3a9` (message)

Subject: Risk issue context repaired; cutover policy nuance for review

I filled reproduction, expected behavior, acceptance, paths, evidence, proof expectation, and risk on issue-23148d00bf5b from the exact human quote, its 2026-11-21/29 reviews, and current architecture specs. issue readiness is now 10/10. Key nuance: module-migration-plan.md intentionally specifies one coherent ownership cutover after source/state inventory and a live bounded NPC lifecycle probe. The user quote is about changing everything without testing the actual game; it does not clearly settle whether that validated cutover should instead be prohibited. I left that policy question explicit and did not edit specs. Historical XXITY no-event evidence is marked stale as of 2026-11-29; this activation has no current XXITY runtime proof. Please review that framing and update next-step ownership if you want a task before any migration is proposed.
