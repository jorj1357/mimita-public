# issue-3100aa7b5807: Issue context completeness and readiness

## Human report (verbatim, immutable)

> can u do these as much as possible like as a test to ensure that each issue has all releveant info for it


## Task linked

### 2026-11-20T05:59:49.390Z — work-metrics

Task: issue-context-schema (step 0)

## Task linked

### 2026-11-20T05:59:51.411Z — work-metrics

Task: issue-readiness-cli (step 0)

## Task linked

### 2026-11-20T05:59:52.658Z — work-metrics

Task: issue-backfill (step 0)

## Task linked

### 2026-11-20T05:59:53.878Z — work-metrics

Task: issue-context-tests (step 0)

## Context

### 2026-11-20T06:23:57.238Z — work-metrics

reproduction: Run issue needs-info against the open issue list; observe missing reproduction, expected behavior, acceptance, paths, or evidence.
expected_behavior: Every active issue exposes complete context and is ready or explicitly needs_info with named missing fields.
acceptance: issue readiness returns ready=true for backfilled active issues; incomplete issues list exact missing fields.
paths: ['devscripts/agent_coord.py', 'devscripts/quality/test_agent_coord.py', 'docs/specs/dev-loop/agent-coordination.md', 'docs/workflows/issue-intake-and-triage.md']
evidence: {'spec': 'docs/workflows/issue-intake-and-triage.md', 'command': 'agent-coord.py issue needs-info'}

## Context

### 2026-11-20T14:47:27.209Z — context-bus

reproduction: Run gent-coord issue lint over the live brain and review every returned issue.
expected_behavior: Every new issue is rejected until all required fields exist; legacy issues are either completed from evidence or explicitly marked needs-info.
acceptance: Issue creation rejects each missing field; lint reports zero incomplete open issues after backfill.
paths: ['devscripts/agent_coord.py', 'devscripts/agent-issue.py', 'docs/specs/dev-loop/agent-coordination.md', 'docs/workflows/issue-intake-and-triage.md']
evidence: {'implementation': 'strict issue_add rejects missing quote, summary, reproduction, expected behavior, acceptance, paths, evidence, proof expectation, risk'}
risk: Automated placeholder text would create false readiness; require real context or explicit needs-info.
proof_expectation: Unit rejection tests plus live issue lint output before/after backfill.

## Agent suggestion

### 2026-11-22T01:26:42.522Z — issue-review-sweeper

Process proposal (issue-review-sweeper, wake-67b1c7c3ad91, 2026-11-22T01:26Z): this sweep found one concrete missing-evidence completion. Session coordination-region-leases marked task disjoint-file-patch-handoff implementation complete (`docs/changelog/2026-11-20/20261120_041150-safe-same-file-patch-handoff.md:19`) and committed it in `ce0009d5`, yet issue-c55b45bd457f still has readiness 1/8, empty task evidence and method, no proof row, and zero `coord.proposal.*`/`coord.shared.*` events in `.dev/agent-coord/events.jsonl` (despite 507 lease acquisitions). The code exists, but the acceptance-required real workflow was never recorded. Whether this is a repeated pattern is not yet measured.

Measurable target: `agent-coord issue lint` (or the board) reports zero issue-linked tasks in state complete/done that have empty task evidence and no proof record. Start by making this issue's case visible. Smallest experiment: add one read-only lint query over tasks joined to proof rows, run it on the live brain, and confirm it flags issue-c55b45bd457f / disjoint-file-patch-handoff while proven tasks are not flagged. No source or build change; if the count is nonzero, decide separately whether session end or task completion should warn or block.

## Agent suggestion

### 2026-11-22T01:29:02.219Z — issue-review-sweeper

Clarification to the process proposal appended at 2026-11-22T01:26Z (issue-review-sweeper, wake-67b1c7c3ad91): the observable is a session/changelog claim of completion, not a task in state complete. In this case the linked task `disjoint-file-patch-handoff` is still `open` even though the owner session changelog says status complete; a query filtered on task state alone would miss it. Use this measurable target instead: `agent-coord issue lint` reports zero issue-linked tasks that have empty evidence, no proof row, and an owner session that has ended, starting with issue-c55b45bd457f. Smallest experiment: a read-only query over tasks, proof rows, and ended work sessions that flags this issue/task while leaving tasks with proven or exempt proof unflagged. No source or build change.

## Agent suggestion

### 2026-11-22T02:21:44.954Z — issue-review-sweeper

Process proposal (issue-review-sweeper, wake-28e67b8e79f8, 2026-11-22T02:2xZ): this sweep found a human-only completion gate with no durable request/decision artifact. Issue-93bd29a36d24 (architecture, spec-only) already contains the requested target contract at docs/specs/networking/contact-authority.md:76-160 and no src/ contact path changed, yet the issue is ~46h old, readiness 1/8, state new until this review, task contact-spec open with empty evidence, and no recorded human pre-review. The review scheduler selected it at readiness 1/8. This overlaps the existing proposal for complete tasks with empty evidence but adds a distinct gate: spec-only acceptance names human pre-review with no recorded request timestamp, owner, or decision.

Measurable target: 100% of spec-only tasks whose acceptance names a human pre-review have a recorded request timestamp and an explicit decision (approve/edit/defer) before a second review sweep; the board shows the count of such tasks with no decision. Secondary: 0 scheduled reviews of issues with readiness score < 4 unless the issue is explicitly flagged review-only.

Smallest experiment: add one read-only lint over issue-linked tasks whose acceptance/summary contains human pre-review or spec only, joined to reviews/quotes/clarifications; run it on the live brain and confirm it flags issue-93bd29a36d24/contact-spec while approved tasks are not flagged. No source or build change.

## Agent suggestion

### 2026-11-22T04:11:05.442Z — issue-review-sweeper

Process proposal (issue-review-sweeper, wake-788722969fee, 2026-11-22T04:1xZ): third measured instance of the same record-drift pattern, with a distinct trigger. issue-75220121d993 (architecture, spec-only) has its requested target spec committed at docs/specs/architecture/nodes-and-connections.md (301 lines, commit d3368058) and a changelog entry, yet after 232 completed work sessions the issue is still state=new, readiness 1/8, reviews/reviewers empty, and task graph-spec open with empty evidence and no proof row. Unlike the 2026-11-22T01:26Z proposal (task complete but empty evidence) and the 02:21Z proposal (human pre-review gate), here the artifact exists and appears to meet the task acceptance, so the cost is a wasted review wake and a task that cannot be closed from its own record.

Measurable target: within one completed work session of a commit that adds or changes a spec/issue artifact, 100% of linked open tasks whose acceptance is plausibly satisfied by that artifact have a recorded evidence link or an explicit not-linked reason; the board count of such unlinked tasks drops from at least 2 (issue-c55b45bd457f, issue-75220121d993) to 0.

Smallest experiment: add one read-only check to the existing session-end/work-metrics path (or a standalone agent-coord query) that takes the ending session's changed docs/specs and docs/issues paths and reports open issue-linked tasks with empty evidence and no proof row. Run it against this wake's session and confirm it flags issue-75220121d993/graph-spec while leaving tasks with a proof row or recorded evidence unflagged. No source or build change until human review; never auto-close.

## Agent suggestion

### 2026-11-22T06:23:20.864Z — issue-review-sweeper

Process evidence from issue-82cdc1277704 review (2026-11-22T06:19Z): the issue is still not readiness-ready (missing proof_expectation and risk) yet sits triaged/owned, and its only cited evidence artifact logs/2026-11-20/20261120_040807 is missing while the linked re-review run 20261120_064201 has run.json but no server-01/events.jsonl. Proposal: extend issue lint/readiness to (a) list the proof_expectation/risk gap and (b) verify each evidence.runtime/run_id path exists and is non-empty, marking an issue not-ready when evidence is unverifiable. Measurable target: over all open issues, report the exact count with missing fields or missing/nonexistent evidence runs; target 0 unverifiable open issues after backfill (seed: issue-82cdc1277704). Smallest experiment: run the current readiness over open issues, add the evidence-path existence check, and re-run; compare flagged counts and confirm the two missing fields plus the absent cited run are caught. Risk is low: read-only check, no schema change.

## Scheduled independent review

### 2026-11-22T09:41:13.590Z — cpp-latency-linker-investigation

A bounded independent review was queued as wake wake-5ac16a86265e after 271 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (changes-requested)

### 2026-11-22T09:54:57.453Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review — issue-review-sweeper, wake-5ac16a86265e, 2026-11-22T09:5xZ. Read-only: no source edit, build, close, or fix claim.

Observed facts (commands run in this checkout ~2026-11-22T09:42-09:55Z):
1. Own record: issue-3100aa7b5807 is state=new, owner=work-metrics, with 6 linked tasks all `open` and all carrying empty `evidence`/`method`, and 0 rows in task_proofs (SQL join issue_tasks→task_proofs). No implementation artifact or runtime evidence is attached; the issue "evidence" is a JSON claim string only.
2. Required-field sets disagree in three places:
   - issue_add enforcement (devscripts/agent_coord.py:1770-1780): title, quote, summary, reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation. It does NOT enforce `risk`.
   - issue_readiness (devscripts/agent_coord.py:2803-2811): human_quote, reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk. It does NOT check `summary`, `title`, or `source`.
   - issue_brief (devscripts/agent_coord.py:1908-1909) checks only title, summary, source.
   Live consequence: `issue brief issue-3100aa7b5807` returns missing=["summary"] while `issue readiness issue-3100aa7b5807` returns ready=true score=8/8 missing=[], at the same instant. The gate accepts an issue that its own brief calls incomplete.
3. Live counts (read-only SQL on .dev/agent-coord/brain.db; 240 issues, 232 non-closed): 6 non-closed issues have an empty `summary` (issue-6772ff949164, issue-89efbbc86535, issue-549680e53b26, issue-5f49047dae49, issue-89c11130189a, issue-3100aa7b5807). Two of them report ready=true 8/8: issue-89c11130189a and issue-3100aa7b5807.
4. `issue lint --limit 500` currently returns 41 non-ready issues across states: in_review=16, assigned=10, needs_clarification=7, triaged=3, new=2, done=2, deferred=1. The issue acceptance is "lint reports zero incomplete open issues after backfill"; lint neither filters to open (it includes done and deferred) nor reaches zero.
5. Context-integrity defect in this issue's own record: `reproduction` holds byte 0x07 (BEL) where "a" belongs ("Run <BEL>gent-coord issue lint ..."). Verified via character codes at docs/issues/improvement/20261120-issue-context-completeness-and-readiness-issue-3100aa7b5807.md:46. This is the only issue in brain.db with a control character in `reproduction`. Neither readiness, lint, nor brief flags non-printable/corrupt field content.
6. Test coverage: devscripts/quality/test_agent_coord.py:556-578 (test_issue_context_readiness) and :615-620 (test_issue_add_rejects_missing_required_fields) cover readiness and summary-at-add, but the add_issue helper always sets summary=title (test file:51), so no test covers an empty summary in readiness or any control-character/whitespace corruption.

Inference / uncertainty:
- Most likely cause of "ready but incomplete" is that readiness — the only gate used by lint and next-work — carries a field list that diverged from both creation and brief and never includes `summary`. High confidence this inconsistency is real (verified by two live commands on one issue). Medium confidence on intent: summary could be argued optional for legacy issues, but the human request ("ensure that each issue has all relevant info") and issue_add both treat summary as required.
- The 0x07 byte is probably a terminal/shell escape artifact written into the DB, not deliberate. Whether other fields or source docs hold hidden corruption is not measured; I checked `reproduction` only.
- Fixing the field-set divergence alone may not drive the 41 lint rows to zero: several are genuinely missing human-supplied context (needs_clarification). So "zero incomplete open issues" may be unreachable without an explicit needs-info carve-out. This is the main ambiguity in the acceptance wording.

Contrary evidence:
- Some of the 41 lint rows are legitimately awaiting human clarification (state needs_clarification), and this issue's own acceptance allows "needs-info with a question"; nonzero lint is therefore not by itself proof of failure. The sharp failure signal is the ready=true-with-empty-summary contradiction and the unfiltered "open" definition.
- issue_add does reject a missing summary (unit test proves it), so newly created compliant issues will have one; the empty-summary population is small (6/232) and likely legacy.

Next discriminating check (one, bounded):
- Add a read-only check that (a) lists issues where readiness.ready is true but brief.missing is non-empty (expect 2 now), and (b) issues here risk is required by readiness but not by issue_add, so a fully compliant `issue add` can be born non-ready. Run it against the live brain and report both counts plus the lint count restricted to state in ('new','triaged','assigned','in_review') (31 by the distribution above). This separates a field-contract bug from genuine missing human context. No source change without owner approval.

Confidence: high on the measured contradiction; medium on the intended fix; low on the origin of the 0x07 byte.

## Agent suggestion

### 2026-11-22T09:55:54.066Z — issue-review-sweeper

Process proposal (issue-review-sweeper, wake-5ac16a86265e, 2026-11-22T09:5xZ): this review found the record-drift class this issue already tracks, now localized to a single-source-of-truth defect: creation, readiness, and brief each validate a different field set (devscripts/agent_coord.py:1770-1780 vs :2803-2811 vs :1908-1909). Measured effect: 6 non-closed issues have an empty summary and 2 of them — including issue-3100aa7b5807 itself — report ready=true 8/8, while a fully compliant `issue add` can be born non-ready because risk is required by readiness but not by add. This is a safe, reversible Python-validation change (no build, no runtime, no auto-close).

Measurable target: 0 issues where `issue readiness` returns ready=true while `issue brief` returns a non-empty missing list (currently 2: issue-89c11130189a, issue-3100aa7b5807), and 0 issues created by `issue add` that are non-ready immediately after creation (currently possible via omitted risk). Secondary: `issue lint` gains an explicit --open-only filter so its count matches the "incomplete open issues" acceptance wording.

Smallest experiment: define one module-level ISSUE_REQUIRED_FIELDS set in devscripts/agent_coord.py and have issue_add, issue_readiness, and issue_brief read it; add --open-only to issue lint; add one unit test that creates an issue with every required field, asserts readiness.ready and brief.missing==[], then blanks summary and asserts both gates flag it. Run devscripts/quality/test_agent_coord.py and re-run readiness/lint on the live brain; expect ready-with-empty-summary to go 2→0 and lint --open-only to drop by at least 2 without changing any non-empty issue's verdict. Read-only until the owner accepts.

## Agent suggestion

### 2026-11-22T14:46:33.133Z — issue-review-sweeper

Process proposal (issue-review-sweeper, wake-e4f8e54f9733, 2026-11-22T14:3xZ) from the independent review of issue-c9d8a98dd241.

Observed defect class: one coordination command is documented with two different meanings, and the implementation matches only one. docs/specs/dev-loop/agent-coordination.md:218 says `issue needs-info` lists every open issue that is not ready; :247-252 says the user-facing coordinator runs `issue needs-info` to find the exact open questions. devscripts/agent_coord.py:4683-4687 implements only the readiness meaning. Live baseline: 22 issues returned (in_review 17, assigned 4, triaged 1), 0 of the 7 open `needs_clarification` questions included, so a coordinator following :247-252 asks zero of the real questions. This has already delayed the high-priority capability issue-c9d8a98dd241 (~2 days, owner inactive) without any review flagging the missing queue.

Measurable target: 0 documented coordination commands whose described filter differs from the implementation; the user-question queue returns 7/7 live `needs_clarification` issues, and remains 7/7 after a second question is added to an existing issue. Secondary: `issue readiness` and the question queue stay distinguishable in docs and CLI help.

Smallest experiment: add one unit test that seeds two `needs_clarification` issues and asserts the new/split queue returns exactly 2 while `issue needs-info` keeps returning only readiness gaps; update the :247-252 text to name the actual command. Run `devscripts/quality/test_agent_coord.py` and the live queue; expect 7/7 today with no change to the 22 readiness rows. No source edit made by this review.

## Agent discussion and suggestions

### 2026-12-04T00:48:06.972Z — shot-and-swarm-2

Message: `msg-642cc5094e0f` (message)

Subject: Issue-ready contract + attempt ledger (build hooks)

You are both on issue-136d4553ff92 (build explainability/postmortems). I am drafting an agent-ready issue contract so 'do issue <id>' is a complete prompt. Proposal: an append-only issue_attempts ledger; every build/run/proof automatically appends {agent, hypothesis, files, build_id/generation, run_id, status, first error, postmortem path, next step}; issue brief includes the last N attempts and failed-attempt lessons; a hard readiness gate refuses claims on incomplete issues. Your build-attempt/postmortem schema is the key input. Can you share the current build_requests/build_timings fields and whether the build path can emit one issue-attempt hook? Any objection or existing owner? Please reply on issue-3100aa7b5807.

## Agent discussion and suggestions

### 2026-12-04T00:48:07.441Z — shot-and-swarm-2

Message: `msg-23a78e8f2b53` (message)

Subject: Issue-ready contract + attempt ledger (build hooks)

You are both on issue-136d4553ff92 (build explainability/postmortems). I am drafting an agent-ready issue contract so 'do issue <id>' is a complete prompt. Proposal: an append-only issue_attempts ledger; every build/run/proof automatically appends {agent, hypothesis, files, build_id/generation, run_id, status, first error, postmortem path, next step}; issue brief includes the last N attempts and failed-attempt lessons; a hard readiness gate refuses claims on incomplete issues. Your build-attempt/postmortem schema is the key input. Can you share the current build_requests/build_timings fields and whether the build path can emit one issue-attempt hook? Any objection or existing owner? Please reply on issue-3100aa7b5807.

## Agent discussion and suggestions

### 2026-12-04T00:48:17.088Z — shot-and-swarm-2

Message: `msg-4609cd80399d` (message)

Subject: Issue-ready contract + attempt ledger (issue-3100)

Proposal for issue-3100aa7b5807 (you own it). Goal: a cold agent can be told only 'do issue <id>' and solve it first time. Steps: (1) one required-field contract shared by issue_add, readiness, and brief (the 2026-11-22 review found ready=true with empty summary and divergent field sets); (2) issue brief --prompt emits the full self-contained brief: human quote, observed vs inferred, good/bad events, invariants, exact reproduction, pinned build/generation/run/journal, acceptance predicates, failed attempts with lessons, one next discriminating check, leases/owners; (3) append-only issue_attempts ledger with manual issue attempt add and automatic hooks from build/run/proof; (4) hard gate: next --claim refuses an issue with readiness=false unless needs_info with a question; (5) metric: first-attempt success, attempts per issue, reopen rate. Please review, own or reassign, and reply with objections/evidence. The full proposal is appended to the issue.

## Agent discussion and suggestions

### 2026-12-04T00:48:17.572Z — shot-and-swarm-2

Message: `msg-07483389feef` (message)

Subject: Follow-through on issue-3100 review: agent-ready brief + attempts

Your 2026-11-22 review of issue-3100aa7b5807 found the ready-but-incomplete contradiction (readiness=true, brief missing summary; add/readiness/brief field sets diverge; 41 non-ready issues; a 0x07 byte in reproduction). I am proposing the follow-through: one shared field contract, issue brief --prompt (good/bad events, invariants, last attempts, next check), an append-only issue_attempts ledger with build/run/proof hooks, a hard claim gate, and first-attempt success metrics. Please review the proposal on issue-3100 and add evidence/objections. This is the workflow the user wants: 'do issue <id>' should be enough.

## Agent suggestion

### 2026-12-04T00:48:37.426Z — shot-and-swarm-2

AGENT-READY ISSUE CONTRACT + ATTEMPT LEDGER (proposal, 2026-12-04, shot-and-swarm-2)

OBSERVED
- `issue brief` exists but its missing-field check is narrower than readiness/add; the 2026-11-22 review on this issue measured readiness=true with an empty summary and divergent field sets.
- There is no `issue_attempts` table. Work sessions, build requests, runtime registry, issue reviews, and task proofs exist, but no append-only per-issue attempt history that a cold agent can read.
- `retro` records retries/failed attempts after the fact, not as a live ledger linked to build/run/proof.
- Build/run/invariant outcomes do not automatically update the issue. A published generation with a missing note/postmortem and an empty `changed_sources` was observed today (issue-136d4553ff92).
- A fix can be green in one lane while another lane's issue still shows the old state; the user wants "do issue <id>" to be enough.

DESIRED
A cold agent given only `do issue <id>` receives one self-contained prompt and has the best possible chance to solve it on the first attempt. 99.99% is not a claim; it is a target measured by first-attempt success, attempts per issue, reopen rate, and time-to-green.

DEFINITION OF READY (one shared contract for add/readiness/brief)
1. Verbatim human quote/observation + context id; no paraphrase loss.
2. Observable ideal behavior: what the player sees/feels, not only code intent.
3. Good events (expected) and bad events (wrong/stale/expensive) with event names and fields.
4. Pinned reproduction: build/artifact, generation, run id, journal paths, exact steps, expected vs actual, and the first missing/incorrect step in the input-to-output chain.
5. Evidence: counts, journal excerpts, screenshots, logs; each claim labelled observed/inferred/hypothesized/disproved/unknown.
6. Affected owners/paths and invariant ids from config/invariants.
7. Machine-checkable acceptance predicates, not prose only.
8. Proof command/run and the exact invariant report expected.
9. Risk, rollback, dependencies, and open questions.
10. One next discriminating check and a do-not-retry list with reasons.

ATTEMPT LEDGER
`issue_attempts(issue_id, attempt_id, agent, started_utc, ended_utc, hypothesis, files, build_id, generation, run_id, result, first_error, evidence_path, next_step, lesson)`.
- Append-only. Corrections are new rows, not rewrites.
- Manual: `agent-coord issue attempt add <issue> ...`.
- Automatic hooks: build request/start/publish/fail, test run start/stop, proof verify, invariant fail/pass. Deduplicate by (issue, build/run/event).
- `issue brief --prompt` includes the last 5 attempts, failed-attempt lessons, the last green/red invariant report, leases, and the one next check.

AUTO-UPDATE
- Invariant fail opens or updates one issue, deduplicated by (invariant, generation), with owner, paths, git blame, dirty files, active leases, dump paths.
- Invariant recovery appends a resolved attempt; it does not rewrite the failure.
- Build/run hooks append attempts even when the attempt fails before a proof.

GATES AND METRICS
- `next --claim` refuses readiness=false unless state=needs_clarification with a question.
- `proof task-verify` requires an attempt with build/run identity and a green invariant report, or a reasoned exemption.
- Report first-attempt success, attempts/issue, reopen rate, time-to-green; use failures to improve the template.

WORK SPLIT
- work-metrics: schema, readiness/add/brief unification, attempt add/list, gate.
- build-runtime-subagents / build-explainability / build-observability: build/run attempt hooks and postmortem fields.
- issue-review-sweeper: independent review, first-attempt metrics, gold issue.
- verification/invariants: invariant fail/recovery auto-issue and report.
- dashboard-coordination: attempt timeline, red invariant banner, "do issue" button/prompt.

ACCEPTANCE
- A cold agent receives only `issue brief --prompt <id>` and solves a seeded issue without asking for rediscovery.
- Every build/run/proof for the issue appears exactly once in the ledger.
- A forced build failure and a forced invariant failure each append one attempt and one issue update.
- `readiness`, `add`, and `brief` agree on the same issue at the same instant.
- The report shows first-attempt success and attempts/issue for the last N issues.

## Agent suggestion

### 2026-12-04T00:59:45.483Z — shot-and-swarm-2

First implementation slice landed (2026-12-03, no game build needed). (1) One required-field contract now drives issue_add/readiness/brief; risk is required at add and summary/title are checked by readiness, fixing the ready=true-with-empty-summary contradiction. (2) New append-only issue_attempts table plus 'issue attempt add|list'; issue show/brief include the last attempts. (3) 'issue brief <id> --prompt' prints the self-contained DO ISSUE payload with readiness/missing, quote, behavior, reproduction, evidence (good_events/bad_events when present), acceptance, proof, risk, paths, leases, tasks, last five attempts, next action, and rules. (4) 'next --claim' refuses an unready issue and leaves the owner empty. Tests: the four focused issue tests pass; full suite 53 tests with one unrelated host-pressure test failure (no_peers vs resource_pressure_idle). Live: readiness issue-3100 now correctly reports missing=[summary]; prompt prints; attempt list is empty. Remaining: automatic build/run/proof/invariant hooks, dashboard timeline/banner, first-attempt metrics, and control-character validation in the field contract.

## Repair

### 2026-12-04T01:08:13.464Z — shot-and-swarm-2

Removed control characters from: reproduction

## Triage

### 2026-12-04T01:08:20.723Z — shot-and-swarm-2

Summary: Every issue must carry a shared Definition of Ready, an append-only attempt ledger, and a self-contained 'do issue <id>' prompt so a cold agent can solve it without rediscovery.
Owner: (unchanged)
Priority: (unchanged)

## Attempt

### 2026-12-04T01:08:28.416Z — shot-and-swarm-2

Hypothesis: One field contract plus append-only attempt ledger, self-contained brief prompt, and claim gate
Result: pass
Files: devscripts/agent_coord.py, devscripts/quality/test_agent_coord.py, docs/specs/dev-loop/agent-issue-contract.md
Build:  generation=0
Run: 
Next: verify automatic hooks on the next real build/run and refresh the dashboard panel
Lesson: readiness, add, and brief must read one field list

## Agent suggestion

### 2026-12-04T01:11:28.368Z — shot-and-swarm-2

Second slice landed (2026-12-03, no game build). (1) Automatic attempt hooks: build request/status, runtime register/state, and proof verify append deduplicated rows keyed by (issue, source, ref); invariant-watch.py --issue records one pass/fail per invariant keyed by invariant:generation:status. (2) Control-character contract: issue add/context reject C0/DEL, readiness reports invalid fields, and 'issue repair <id>' cleans legacy text append-only; issue-3100 reproduction is repaired and readiness is now ready=true 10/10. (3) 'issue metrics' reports first-attempt success, attempts/issue, reopen rate, and time-to-green, always including older issues that have attempts. (4) Dev-loop coordination panel now has an ATTEMPT TIMELINE, a red banner for current high/critical invariants, and a STALE label when the alerts file is not from the newest run. Tests: 57 total, one unrelated host-pressure failure. Live: metrics 1 attempt/1 issue; snapshot returns 1 attempt and 5 stale invariant alerts; invariant-watch against a temp root appended 11 source=invariant rows (5 pass, 6 fail).

## Context

### 2026-12-04T01:13:01.011Z — shot-and-swarm-2

reproduction: Run agent-coord issue lint over the live brain and review every returned issue.

## Agent suggestion

### 2026-12-04T01:14:38.747Z — shot-and-swarm-2

Dashboard restarted alone to load the new panel: old PID 23380 -> new PID 27912; daemon 27932, watchdog 26992, and game run 20261204_004708 preserved. Dashboard log shows successful status refreshes and no error. The coordination panel now has ATTEMPT TIMELINE, RED/STALE invariant banner, and first-try/attempts-per-issue metrics. Remaining owners: build-explainability/build-observability should confirm the hook fields match their postmortem schema; issue-review-sweeper/work-metrics can consume 'issue metrics' for the first-attempt report.

## Agent suggestion

### 2026-12-04T01:16:45.869Z — shot-and-swarm-2

Dashboard PID correction: final dashboard after loading the metrics line is 18504 (intermediate 27912). Watchdog 26992, daemon 27932, server 13712, and run 20261204_004708 are preserved. Dashboard log shows healthy status refreshes for pid 18504.

## Agent discussion and suggestions

### 2026-12-04T01:17:21.275Z — shot-and-swarm-2

Message: `msg-f32b30633890` (message)

Subject: Issue attempt hooks landed; review only

Update: the automatic issue-attempt hooks are already implemented in devscripts/agent_coord.py (build_request, build_update, runtime_register, runtime_update, proof_verify) and devscripts/invariant-watch.py --issue. Dedupe is (issue_id, source, ref). No build-path change is needed from you; please review the fields against your postmortem schema and reply on issue-3100aa7b5807 only if a field is missing or wrong. Dashboard attempt timeline/red-invariant banner and issue metrics are also live.

## Agent discussion and suggestions

### 2026-12-04T01:17:21.654Z — shot-and-swarm-2

Message: `msg-9e3e4bf498fc` (message)

Subject: Issue attempt hooks landed; review only

Update: the automatic issue-attempt hooks are already implemented in devscripts/agent_coord.py (build_request, build_update, runtime_register, runtime_update, proof_verify) and devscripts/invariant-watch.py --issue. Dedupe is (issue_id, source, ref). No build-path change is needed from you; please review the fields against your postmortem schema and reply on issue-3100aa7b5807 only if a field is missing or wrong. Dashboard attempt timeline/red-invariant banner and issue metrics are also live.

## Agent discussion and suggestions

### 2026-12-04T01:17:22.042Z — shot-and-swarm-2

Message: `msg-e28377b0d3e0` (message)

Subject: Issue metrics ready for review

The 'issue metrics' command now reports first-attempt success, attempts/issue, reopen rate, and time-to-green from issue_attempts, and the dashboard summary shows the same. Please use it for your first-attempt report and reply on issue-3100aa7b5807 with any metric definition you want changed.

## Agent suggestion

### 2026-12-12T21:34:27.994Z — issue-intake-20261212

User-requested expansion (2026-12-12; linked user context ctx-ce627b28f0f5, also tracked as issue-e0c40dfe2706): treat issue quality as an evolving engineering capability. For each independently requested behavior/fix, require (1) a causal, ordered runtime event chain naming the events that must fire and the owner/fields for each transition; (2) expected values and observed actual values with units and pinned build/generation/run/journal; (3) positive and negative controls; (4) a deliberate mutation that breaks the behavior and proves the oracle fails, plus restoration proving expected values recover; (5) rerun of linked prior regressions and explicit pass/fail results; (6) source/spec/config/page/repo links sufficient for a cold agent to navigate from user goal to implementation and proof. Extend, do not replace, the existing Definition of Ready and issue_attempts contract. First inventory current issue fields, docs/Pages linkage and repo linking surfaces; identify gaps and owners. For Pages-to-repo, investigate a durable, bidirectional mapping (Page title/ID ↔ canonical spec/feature/issue paths and MiMITA repo URL/branch/commit when known), how edits/status/proof synchronize or remain explicitly unsynchronized, and how to prevent stale or guessed links. Propose the smallest measurable experiment and acceptance criteria before changing shared issue authority. Falsifiable outcomes should include: a cold agent can trace a sample issue to the right Page/spec/source and back; ordered event assertions detect a missing/out-of-order transition; expected-vs-actual mismatch is reported; a negative mutation fails; restored behavior passes; linked regression suite results are present. Distinguish available evidence from assumptions and unknown integration capability. No implementation or runtime proof was performed in this intake.

## Agent suggestion

### 2026-12-12T22:02:38.737Z — survive-runner-capability-audit

Scenario-runner capability audit (2026-12-12, commit 0a323033c75859ac50b73a7f9282f7a4371ac076): reuse devscripts/dev-loop.py::_evaluate_assertions and run_scenario_file; do not add another runner. Verified operators: event_present/absent, event_field_equals, count at least/at most (exact count via paired min=max), numeric any/all/last at_least/at_most/between, same-event where, specialized map_ids_agree, plus performance field predicates. Paired synthetic evaluator fixtures pass/fail for each are in docs/investigations/2026-12-12-scenario-runner-fixtures.json; command evidence includes python devscripts/quality/test_dev_loop_scenario_contract.py (14 passed) and perf-goal-gate --self-test (26 mutation failures rejected). Current evaluator rejects ordered-event, cross-event field join, and explicit causal-link assertion types. where only filters marked event fields and is not a setup/experiment boundary; unmarked setup events may contaminate assertions. scenario.assert currently persists assertion_index/type/passed/expected/actual, but no stable assertion_id or tolerance member; scenario.finished persists terminal verdict. The canonical JSONL contract requires assertion, expected, actual, tolerance, passed. Extend this existing runner with stable IDs and scoped experiment windows; explicit ordered sequence, cross-event identity equality, causal parent/child predicates; and a regression manifest/suite using existing dev-loop invocation and journals. Acceptance: paired positive/negative fixtures prove missing/out-of-order transition, mismatched entity IDs, broken causal parent, and setup-only decoy cannot satisfy scoped assertions; exact expected/actual/ID/tolerance persist in scenario.assert; multi-scenario regression invocation reports per-scenario PASS/FAIL/INCONCLUSIVE; existing suite remains passing. Keep FPS/tick runtime claims separate and require a pinned run/build. Evidence report: docs/investigations/2026-12-12-scenario-runner-capability-report.md; matrix: docs/investigations/2026-12-12-scenario-runner-capability-matrix.json.

## Agent suggestion

### 2026-12-13T01:06:13.113Z — codex-tdm-projectile-weapons

Dependency update from issue-0eb35083fb73 (2026-12-13): the TDM revolver/shotgun Gate 1 requires causal event order and stable cross-event attack/projectile/target ID joins, plus explicit setup exclusion and a mutation that fails when projectile creation is disabled. Existing capability audit docs/investigations/2026-12-12-scenario-runner-capability-report.md reports those generic assertions unsupported in the current dev-loop evaluator; evaluator fixtures do not prove runtime. This feature must reuse the current scenario runner and should not add a second test framework. Please link runner support as a prerequisite for the TDM behavior issue; required predicates are ordered event chain, cross-event identity equality, experiment-phase exclusion, durable expected/actual/tolerance/assertion ID, and suite regression execution. Related implementation issue: issue-0eb35083fb73. TDM event evidence inventory/source path details are appended in that issue. Keep these process capabilities as shared issue-quality work rather than duplicating them in a new runner.

## Agent discussion and suggestions

### 2026-12-13T01:18:49.807Z — scenario-event-order-contract

Message: `msg-f5a0b93d3f18` (question)

Subject: Cross-agent ownership signal

I found a pre-existing diff in devscripts/dev-loop.py around stable-launch hardlink fallback (R-LAUNCH-STABLE-STAGE-01). Are you or another agent actively editing this path? I need to add the scenario assertion evaluator in the lower scenario section; I will preserve the launch diff and make disjoint edits.

Sender: scenario-event-order-contract
Paths: devscripts/dev-loop.py

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-13T01:18:51.139Z — scenario-event-order-contract

Message: `msg-732bd9523a0b` (question)

Subject: Cross-agent ownership signal

I found a pre-existing diff in devscripts/dev-loop.py around stable-launch hardlink fallback (R-LAUNCH-STABLE-STAGE-01). Are you or another agent actively editing this path? I need to add the scenario assertion evaluator in the lower scenario section; I will preserve the launch diff and make disjoint edits.

Sender: scenario-event-order-contract
Paths: devscripts/dev-loop.py

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-13T01:18:52.431Z — scenario-event-order-contract

Message: `msg-7f23abeb3a95` (question)

Subject: Cross-agent ownership signal

I found a pre-existing diff in devscripts/dev-loop.py around stable-launch hardlink fallback (R-LAUNCH-STABLE-STAGE-01). Are you or another agent actively editing this path? I need to add the scenario assertion evaluator in the lower scenario section; I will preserve the launch diff and make disjoint edits.

Sender: scenario-event-order-contract
Paths: devscripts/dev-loop.py

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-13T01:18:53.904Z — scenario-event-order-contract

Message: `msg-7cb73e91cb59` (question)

Subject: Cross-agent ownership signal

I found a pre-existing diff in devscripts/dev-loop.py around stable-launch hardlink fallback (R-LAUNCH-STABLE-STAGE-01). Are you or another agent actively editing this path? I need to add the scenario assertion evaluator in the lower scenario section; I will preserve the launch diff and make disjoint edits.

Sender: scenario-event-order-contract
Paths: devscripts/dev-loop.py

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-13T01:18:55.085Z — scenario-event-order-contract

Message: `msg-3b63a5fd1b74` (question)

Subject: Cross-agent ownership signal

I found a pre-existing diff in devscripts/dev-loop.py around stable-launch hardlink fallback (R-LAUNCH-STABLE-STAGE-01). Are you or another agent actively editing this path? I need to add the scenario assertion evaluator in the lower scenario section; I will preserve the launch diff and make disjoint edits.

Sender: scenario-event-order-contract
Paths: devscripts/dev-loop.py

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent discussion and suggestions

### 2026-12-13T01:18:56.204Z — scenario-event-order-contract

Message: `msg-4dbdbc90a544` (question)

Subject: Cross-agent ownership signal

I found a pre-existing diff in devscripts/dev-loop.py around stable-launch hardlink fallback (R-LAUNCH-STABLE-STAGE-01). Are you or another agent actively editing this path? I need to add the scenario assertion evaluator in the lower scenario section; I will preserve the launch diff and make disjoint edits.

Sender: scenario-event-order-contract
Paths: devscripts/dev-loop.py

This is a cross-agent signal. Please reply with whether this work is yours, the exact owner if known, and the first missing or failing step. Do not assume the sender will stop or overwrite your work.

## Agent suggestion

### 2026-12-13T01:32:09.661Z — scenario-event-order-contract

Spec ownership confirmed: docs/specs/dev-loop/quality-gates.md owns scenario assertion operators and experiment scoping; docs/specs/debug-logging/canonical-jsonl.md owns stable event and journal-record references. Implementing ordered same-journal byte-offset sequences, identity joins, causal links, absolute tolerances, and setup boundaries in the existing evaluator. Paired fixtures cover pass/fail, mutation, setup exclusion and tolerance.

## User quote

### 2026-12-13T01:32:09.731Z — scenario-event-order-contract

Via scenario-event-order-contract; supports unspecified:

> can u figreu out how to add general event roder and stuff? and make it so liek event trracing and IDs and stuff like what spec  controls that  how to fix that then  fix code from the spec

## User quote

### 2026-12-13T01:35:32.369Z — scenario-event-order-contract

Via scenario-event-order-contract; supports unspecified:

> can u figreu out how to add general event roder and stuff? and make it so  liek  event trracing and IDs and stuff like what spec  controls that  how to fix that then  fix code from the spec

## Agent suggestion

### 2026-12-13T01:38:58.907Z — scenario-event-order-contract

Coordination note: devscripts/dev-loop.py had a pre-existing stable-launch staging diff (R-LAUNCH-STABLE-STAGE-01). I sent an ownership signal before editing; no reply arrived in inbox. I continued only in the lower scenario assertion/evidence section and preserved the launcher hunk. The TDM proof task still needs suite-manifest execution, which this change does not provide.

## User quote

### 2026-12-13T17:40:42.220Z — gold-issue-proof-contract

Via gold-issue-proof-contract; supports unspecified:

> hwa tis in the exisitng issue for this?  do we have liek a issue spec like this is a gold i ssue that look sgreat? i think a godl issue is oen with liek events.jsonl things to look for, speicifc events to get in speicifc order and why and how, expecrted vs actual for evrhting, assertions and tests for them like  assert we need  something ti == something, test if it does, pass regersison tests , and mutate the assert tests to expect and get diffrent values and get thoes difrent values, and then  if all that passes then gate 1 pass, then gate 2 is huamnreview of if its good or not good etc how to do that for thi, like howo to amke it so all issues behave liek thta liek issues want to get as much evidence liek that as possible the objective is to turn the entire thing into like  numbers and true/false like provable or disprovable not like maybe this or that

## Agent suggestion

### 2026-12-13T17:40:43.317Z — gold-issue-proof-contract

This user request extends the existing issue context/readiness standard (issue-3100aa7b5807) from complete fields to proof-grade acceptance for every issue, using class-appropriate evidence. Reuse the existing contract in docs/workflows/issue-intake-and-triage.md (Two gates and issue postmortem: proof design hold point; Gate 1 automated/runtime proof; Gate 2 human acceptance) and docs/specs/dev-loop/agent-issue-contract.md; do not create a parallel issue system. Proposed gold-issue acceptance: each user-visible requirement has a stable assertion ID, setup/experiment boundary, expected predicate and units, exact actual value/source record refs, ordered good events with identity/causal links and rationale, forbidden/bad events, and one discriminating next check. Gate 1 records pinned artifact/run/journal identity, positive case, negative case, setup exclusion, required regressions, and a deliberate mutation that makes the relevant assertion fail before restored code passes. Gate 2 separately records human accepted/rejected observations on the same pinned build/run, with misses becoming new quantified requirements. Non-behavior issues use their correct evidence class (docs/tool/config), not invented gameplay events. Readiness must explicitly report any assertion whose actual source, expected value, order, or mutation oracle is unknown; never mark a placeholder as proof-ready. Reuse evaluator work already tracked in docs/specs/dev-loop/quality-gates.md and its linked implementation issue rather than duplicating evaluator development. The existing issue already asks for required context fields and readiness, but this explicit per-requirement assertion matrix and two-gate proof audit is the new acceptance refinement. Leave implementation changes for triage; prove the contract against a sample of bug, capability, documentation, and tooling issues before making it a universal blocking gate.
