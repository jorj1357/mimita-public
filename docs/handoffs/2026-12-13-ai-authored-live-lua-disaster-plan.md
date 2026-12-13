# AI-authored live Lua disaster plan

Parent issue: `issue-fc2dadbf5bd3`  
Related architecture issue: `issue-495b31431059`  
Related first Lua disaster slice: `issue-72fedaa9334b`  
Related Luau round/disaster context capability: `issue-e3703b9886e9`

## User outcome

While a Survive the Disasters session is running, the user asks an AI coding agent for a new disaster. The agent creates a new Luau file in the active project. The running game discovers, validates, and activates that content without rebuilding C++ and produces its first visible falling-crates effect within one second of the final file save. Measure prompt-to-file latency separately; do not hide it inside the save-to-effect metric.

## Ordered tasks

All tasks are currently open and unowned. A task may be claimed when implementation begins. Keep each task's evidence and proof status attached to the task; closing the parent requires every task, integrated Gate 1, and human Gate 2.

| Step | Task ID | Goal | Depends on |
|---:|---|---|---|
| 1 | `live-disaster-capability-inventory` | Map exact current source owners, functions, events, test capabilities, and Wasp evidence. Decide reuse vs a narrowly scoped native capability. Write/align the detailed spec before feature code. | None |
| 2 | `live-disaster-file-lifecycle` | Detect, validate, register, activate, remove, and durably audit new/edited/deleted Luau files. Keep last-good behavior on rejection. | Step 1 |
| 3 | `live-disaster-ai-authoring` | Have an authorized AI coding agent create a genuinely new file in the active project and trace its hash/revision through validation and publication. | Step 2 |
| 4 | `live-disaster-crate-fall-slice` | Implement the authored falling-crates behavior through existing native physics/collision/damage/lifecycle owners; file separate primitive issues for proven API gaps. | Step 3 |
| 5 | `live-disaster-integrated-gate1` | Run pinned runtime assertions, negative controls, mutations, regression tests, performance checks, and retain all evidence. | Step 4 |
| 6 | `live-disaster-human-gate2` | Human tries the exact Gate 1 build/run and records acceptance or concrete misses. | Step 5 |

## Gate 1 evidence expected

Record an exact causal chain from AI request and file write through file detection, candidate validation, project revision, safe activation, disaster start, crate spawn/physics/contact or non-contact, intended player/world effect, and cleanup. Events must carry stable correlation/entity/project/script/revision identities, normalized relative path, hashes, tick, UTC timestamps, and applicable line ranges. Assertions must use the same experiment scope and exclude setup events. Compare emitted claims with an independent authoritative state observation.

Mutations must make the corresponding assertion fail for the intended reason: suppress file registration; skip activation; activate before the safe boundary; accept duplicate IDs; skip unload/cleanup; corrupt an audit field; or bypass authority validation. Restore the implementation and show the scenario pass. Run linked existing Lua/disaster/networking and frame/tick regressions; report expected and actual values, pinned build/generation/script hash/run, journal and history paths, and sample windows. A script-only edit must not start a native build. Native primitives, if needed, are completed and proven separately before this no-build claim applies.

Do not report a numerical probability such as 99.99999% unless a calibrated statistical model supports it. Report exactly what the evidence proves and what remains unknown.

## Current evidence and limitation

The Wasp issue discussion reports run `20261213_165739` on generation 1206: ten parts spawned and were removed, four damage events occurred, five sounds were broadcast and received, and 4,980 per-tick impulse events were emitted in one round. This is reported issue evidence, not independently verified in this planning step. The coordination record still reports zero formal runs for `issue-72fedaa9334b` and Gate 1 pending; convert the run into formal pinned evidence, fix/measure event-volume behavior, and retain the native-launch/project identity gap as open until proven.

## First action

Claim `live-disaster-capability-inventory`. Trace the existing Wasp run and exact source/event owners, determine which current APIs can create and activate a genuinely new disaster file, inspect whether the scenario runner can perform the required assertions, and write the reviewed behavior/evidence spec. Do not start implementation until that inventory identifies the first missing step and the spec records good/bad events, ordering, fields, budgets, failure paths, and acceptance.
