# Issue workflow verification — 2026-12-21

Status: implemented and verified against a temporary isolated coordination root
using the real `devscripts/agent-coord.py` and `devscripts/issue-research.py`
commands. This document records evidence separately from human acceptance.
No game build or live game process was started for this tooling change.

## Scope

Implemented in the shared checkout without a parallel issue database:

- `devscripts/agent_coord.py`: `workflow_stage`, append-only `issue_findings`
  and `issue_finding_checks`, `issue intake`, `issue finding add/list`,
  `issue research check/complete/status`, `issue stage`, `issue render`,
  related-context report entries, ambiguous recurrence surfacing, stage-aware
  readiness, cold brief/prompt structured sections, and Gate 1/Gate 2 checks.
- `devscripts/issue-research.py`: verified lead collection with verbatim quote,
  commit, UTC time, per-file dirty status, file/line hashes, enclosing-function
  heuristic, JSON output, issue-doc matches, overwrite refusal, and explicit
  collection-versus-conclusions sections.
- `devscripts/quality/test_issue_workflow.py`: focused workflow tests.
- Specs/workflow updated: `issue-research-packets.md`, `agent-issue-contract.md`,
  `agent-context-contract.md`, `agent-coordination.md`,
  `agent-proof-and-verification.md`, and `issue-intake-and-triage.md`.

## Tests run

```text
python -m unittest devscripts.quality.test_issue_workflow devscripts.quality.test_user_context_recurrence devscripts.quality.test_agent_context_recurrence -v
```

Result: **20 tests passed** (6 new workflow tests + 14 existing context tests).

```text
python -m unittest devscripts.quality.test_agent_coord
```

Result: **61 passed, 3 failed** in tests unrelated to this change:

- `test_build_auto_approves_under_idle_host_pressure`
- `test_build_no_response_after_two_asks`
- `test_review_scheduler_respects_pause_and_halt`

Those failures are in existing build-approval/review-scheduler policy paths; the
current working tree already had unrelated uncommitted changes in
`devscripts/agent_coord.py` around build attempt IDs, and this change did not
modify build-policy or scheduler logic. They are recorded here as pre-existing
compatibility gaps rather than claimed as fixed.

## Temporary-root end-to-end demonstration

Artifacts:

- Root: `.dev/tmp/issue-workflow-demo-20261221T204317Z/`
- Coordinator DB/events: `.dev/tmp/issue-workflow-demo-20261221T204317Z/coord/`
- Full exact argv/stdout/stderr logs:
  - `demo-commands.json` (33 commands)
  - `verify-commands.json` (24 commands)
- Summary files:
  - `demo-summary.json`
  - `verify-summary.json`
- Rendered readable Markdown:
  - `editor-readable.md`
  - `network-readable.md`
- Research packets:
  - `editor-research.md`, `editor-research.json`
  - `network-research.md`, `network-research.json`

Representative commands (all run through the real CLIs with `--root` set to the
isolated coordinator root):

```text
python devscripts/agent-coord.py --root <tmp>/coord --agent demo-editor begin --task "..."
python devscripts/agent-coord.py --root <tmp>/coord --agent demo-editor issue intake "<title>" --quote "<verbatim report>" --source-ref demo:editor:report-1 ...
python devscripts/issue-research.py --quote-file <tmp>/editor-quote.txt --term createAuthoredRope --term syncRuntime --term correctRope --term editor.rope.sample --term WeaponGodball --out <tmp>/editor-research.md --json-out <tmp>/editor-research.json
python devscripts/agent-coord.py --root <tmp>/coord --agent demo-editor issue finding add <issue> --section current_code --status observed --body "..." --data '{"path":"src/mapeditor/map-editor.cpp","line":9096,"function":"MapEditor::createAuthoredRope",...}'
python devscripts/agent-coord.py --root <tmp>/coord --agent demo-editor issue research check <issue>
python devscripts/agent-coord.py --root <tmp>/coord --agent demo-editor issue research complete <issue> --summary "..."
python devscripts/agent-coord.py --root <tmp>/coord --agent demo-editor issue brief <issue> --cold
python devscripts/agent-coord.py --root <tmp>/coord --agent demo-editor issue brief <issue> --prompt
python devscripts/agent-coord.py --root <tmp>/coord --agent demo-editor issue render <issue> --out <tmp>/editor-readable.md
```

### Editor demonstration (real MiMITA issue)

- Source quote/context: existing `issue-1fde7fee00b1` verbatim human report,
  captured in temp issue `issue-c13d620d7ced` with context
  `ctx-a23c98d202f2` and source reference `demo:editor:report-1`.
- Research packet terms: `createAuthoredRope`, `syncRuntime`, `correctRope`,
  `editor.rope.sample`, `WeaponGodball`.
- Structured findings recorded: authoring (`MapEditor::createAuthoredRope`),
  runtime sync (`creative-authoring.cpp` `syncRuntime`), physics
  (`constraint-system.cpp` `correctRope`), separate Godball owner
  (`weapon-godball-movement.cpp` `WeaponGodball::updatePhysics`), rendering
  (`MapEditor::renderWorld`), selection (`MapEditor::selectOnly`), persistence
  (`MapConfigRegistry::save`, `loadFromStream`, `MapEditor::save` /
  `WorldProjectStore::saveVersion`), events `editor.rope.sample` and
  `editor.runtime.spawned`, and existing scenarios
  `creative_agent_bridge_v1.json` / `creative_agent_bridge_reopen_v1.json`.
- Finding result: **editor ropes use the shared `ConstraintSystem` rope owner,
  not the Godball weapon-local rope clamp**. Both owners were inspected and
  recorded; the Godball comparison is explicitly marked as a separate owner.
- `issue research check`: `valid=12`, `stale=0`, `missing=0`, `moved=0`.
- `issue research complete`: stage advanced to `implementation`; readiness
  `ready=true`, `missing_evidence=[]`.
- Cold prompt checks: contains owners (`createAuthoredRope`/`updateRope` path),
  `discriminating_check`, `editor.rope.sample`, `ORIGINAL USER REPORTS`, and
  `NEXT ACTION`.
- Readable render: original user report appears first in a fenced verbatim
  block, followed by related issues, all structured sections, gate status,
  missing evidence, and history.

### Networking demonstration (real MiMITA issue)

- Source quote/context: existing `issue-5938333d84c0` verbatim human report,
  captured in temp issue `issue-ba2445fde847` with context
  `ctx-7effd8f0ca49` and source reference `demo:network:report-1`; left
  unowned.
- Research packet terms: `network.client.transport.ready`,
  `network.client.hello.sent`, `network.client.join.request_sent`,
  `network.server.join.received`, `handleJoinRequest`, `validate_initial_joins`.
- Structured findings recorded: client transport ready (`mpInit`), client
  hello/join send (`mpTick`), server join handling (`handleJoinRequest`,
  `logJoinStage`), join trace validator (`validate_initial_joins`), expected
  event chain and failure values, hypothesis with discriminating check, and
  existing headless tests (`test_network_trace.py`,
  `test_server_join_regression.py`).
- Finding result: the user-visible stall corresponds to
  `ConnectionState::WaitJoinAccept` / `waiting for server acceptance`; the next
  discriminating check is a pinned host/client run validated by
  `validate_initial_joins` for `first_missing_stage` and `outcome`. No live
  runtime proof was claimed.
- `issue research check`: `valid=9`, `stale=0`, `missing=0`, `moved=0`.
- `issue research complete`: stage advanced to `implementation`; readiness
  `ready=true`, `missing_evidence=[]`; owner remained empty (unowned intake).
- Cold prompt checks: contains `handleJoinRequest`, `discriminating_check`,
  `network.client.transport.ready`, and next action.

### Context, correction, and staleness verification

From `verify-summary.json` (real CLI against the same temporary root):

- Replaying the editor quote with the same `source_ref` returned the same
  `ctx-a23c98d202f2` with `created=false`; no duplicate context/link/doc entry.
- Linking that context as `related` to a second issue
  (`issue-3a813172cb18`) made the full multiline quote appear verbatim exactly
  once in both issues' readable reports.
- A distinct later message with identical text and a new `source_ref` created
  `ctx-c06d3ff2d88d`; after linking twice it appeared once; the editor report
  showed two original reports (initial + later).
- `context move` to the second issue recorded a correction, deactivated the old
  link, and changed readable quote counts to 1 (editor) and 2 (related issue).
- A temporary fixture file was recorded as a `current_code` finding, then
  edited: readiness became `false` with
  `stale_source:finding-881bf3f0f126`, `issue research check` reported
  `stale=1`, and superseding with `finding-3d157d56cd15` restored
  `ready=true` while keeping the old finding in append-only history.
- `context lint` returned the `ambiguous` review bucket.

## Gate behavior

Covered by `test_gate1_requires_technical_review_and_gate2_human_review`:

- Gate 1 refuses without a passing `technical_review` finding covering
  evidence, coverage, duplication, regressions, and efficiency.
- With verified Level 1 runtime evidence, passing regression attempt, and
  technical review, Gate 1 records and advances to `gate2`.
- Gate 2 refuses an agent reviewer (`workflow-agent`) and requires a distinct
  human reviewer (`human-owner`); acceptance records a `human_review` finding
  with the pinned runtime evidence, run, generation, and observed note.
- Closing a workflow behavior issue requires Gate 2 unless a reasoned proof
  exemption applies.

## Remaining gaps and pending human review

- **Human review (Gate 2) remains pending** for both representative issues; the
  demonstration recorded research and implementation-ready cold briefs only.
- No live host/client or Map Editor runtime proof was produced in this session;
  the editor and networking demos are source-investigation + workflow
  demonstrations. Existing scenario/test references are recorded as leads and
  proof plans, not new runtime proof.
- The research script's enclosing-function detection is heuristic; agents must
  inspect and can supply the exact function. External references remain
  agent-supplied and are not fetched or verified by the script.
- Gate 2 enforces an explicit named human reviewer distinct from known agent
  identities, but the coordinator cannot cryptographically prove a human typed
  the review.
- Historical append-only `docs/issues/...` detail files were not rewritten; the
  readable view is generated on demand (or via `--publish`) from the brain.
- Related-issue titles/states in the temporary-root readable views showed
  `(unknown issue)` because those existing issues were not seeded into the
  isolated root; the IDs and relations were preserved, and a real brain lookup
  resolves titles/states.
- The three pre-existing `test_agent_coord.py` failures noted above remain
  outside this change's scope.
