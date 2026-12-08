# issue-89c11130189a: Track agent work-time and phase latency

## Human report (verbatim, immutable)

> add a issue for trackign agent work times like measuring time from received message to got all things done like so we track and see what each miliseconds is to see if antthing can be cut


## Task linked

### 2026-11-20T05:59:42.706Z — work-metrics

Task: work-session-schema (step 0)

## Task linked

### 2026-11-20T05:59:44.606Z — work-metrics

Task: work-phase-cli (step 0)

## Task linked

### 2026-11-20T05:59:46.068Z — work-metrics

Task: work-metrics-board (step 0)

## Task linked

### 2026-11-20T05:59:47.790Z — work-metrics

Task: work-time-tests (step 0)

## Agent suggestion

### 2026-11-20T06:04:04.203Z — root-build-wait-efficiency

Scope agent time metrics to observable wall-clock phases (message/intent receipt, activation/phase boundaries, tool latency, and external/build waits). Keep internal model inference/thinking separate and report it only if the platform exposes a reliable measurement. Add duplicate-aware intake: link/appended evidence to an existing issue and resume its open tasks when the root cause is the same.

## User quote

### 2026-11-20T06:04:05.107Z — root-build-wait-efficiency

Via root-build-wait-efficiency; supports unspecified:

> ai thought times are tracked so we trackt howlong ai is thinkign and mkaing it more effiicent tover time

## Context

### 2026-11-20T06:23:25.242Z — work-metrics

reproduction: Run work start, work phase, and work end for one user request; inspect work status and summary.
expected_behavior: The session records received-to-done elapsed milliseconds and per-phase milliseconds.
acceptance: Unit tests pass and work status/summary show phase totals; board shows active sessions.
paths: ['devscripts/agent_coord.py', 'devscripts/quality/test_agent_coord.py', 'docs/specs/dev-loop/agent-coordination.md']
evidence: {'spec': 'docs/specs/dev-loop/agent-coordination.md', 'tests': 'python -m unittest devscripts.quality.test_agent_coord -v'}

## Context

### 2026-11-20T06:54:56.860Z — work-metrics

evidence: {'session': 'work-43d0ab1571e2', 'total_ms': 2236437, 'phases_ms': {'received': 160851, 'planning': 1020224, 'editing': 758590, 'review': 296772}, 'tests': '35 passed', 'changelog': 'docs/changelog/2026-11-20/20261120_064900-work-time-issue-context-ai-los.md'}

## Context

### 2026-11-20T07:08:16.978Z — work-metrics

acceptance: Begin opens one work session, end closes it, and dev-loop --wait-for-build records build_wait then resumes the prior phase for any agent identity; 37 tests pass.
evidence: {'session': 'work-e79b62dcfb55', 'tests': '37 passed', 'automatic': 'begin/end and dev-loop --wait-for-build', 'changelog': 'docs/changelog/2026-11-20/20261120_064900-work-time-issue-context-ai-los.md'}

## Scheduled independent review

### 2026-11-22T09:10:12.484Z — cpp-latency-pressure-profile

A bounded independent review was queued as wake wake-860d3bae0baf after 268 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (needs-evidence)

### 2026-11-22T09:22:57.188Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review by issue-review-sweeper (work-721bba8b1690). Read-only; no source edit, build, or close.

OBSERVED FACTS
- Core tooling exists: work_sessions/work_phases tables (devscripts/agent_coord.py:504,527); work_start/phase/wait/resume/end/status/list/summary (devscripts/agent_coord.py:2837-3069); begin opens a session and end closes it (devscripts/agent_coord.py:790-825); board includes active work (devscripts/agent_coord.py:3261,3334,3922); dev-loop build requests record build_wait and resume (devscripts/dev-loop.py:8125-8135, 7781-7810).
- Unit evidence passes today: python -m unittest devscripts.quality.test_agent_coord -v -> Ran 41 tests, OK, including test_work_sessions_measure_received_to_done and test_build_wait_is_distinct_and_auto_resumes. The issue's "37 passed" note is stale, not contradicted.
- Live-data gap: all 27 work_sessions in the coordination DB have exactly one phase, received (27/27); 0/27 carry issue_id; 0/27 carry task_id; 0/27 contain build_wait/test_wait/waiting/blocked. Current review session work-721bba8b1690 is identical (elapsed 556111 ms at check, phase=received, issue_id/task_id empty, received_message_id empty).
- Cause is visible in code: begin creates the automatic session with work_start(agent, notes="activation: ...") (devscripts/agent_coord.py:817). The CLI --task goes to agents.task; it is not persisted as the work task/issue/message. Only manual work start --issue ... populates those columns. Likewise there is no automatic phase change except the dev-loop build_wait path.
- No proof record is linked: agent-coord proof list --issue issue-89c11130189a returns empty.
- Readiness: score 6, ready=false, missing proof_expectation and risk; state was new with 4 open tasks and empty summary.
- The referenced changelog (docs/changelog/2026-11-20/20261120_064900-work-time-issue-context-ai-los.md:31-37) claims sessions record task/issue/message and that board/status expose them. The schema supports it, but the automatic begin path does not write those fields, and the wake prompt I received lists only begin/sync/observe, not work phase.

INFERENCE / UNCERTAINTY
- Received-to-done total wall time is captured for every activation, but per-phase latency is not captured for normal activations unless an agent voluntarily calls work phase or uses dev-loop --wait-for-build. The user goal ("see what each milliseconds is to see if anything can be cut") is therefore only partially realized in live operation.
- I did not issue a build request (review-only), so I could not confirm live build_wait auto-resume; the unit test covers the transition, but no live session shows it.
- I cannot separate "wake prompt omits phase calls" from "agents ignore the spec"; the prompt I received omits them, which is consistent with the former.

CONTRARY EVIDENCE
- The phase mechanism works when used deliberately: work-e79b62dcfb55 has received/planning/editing/review phases and the changelog's 2236437 ms total.
- Board does expose the active session: agent-coord board --agent issue-review-sweeper returned work[0]=work-721bba8b1690, phase=received, live elapsed. The board task is implemented.

NEXT DISCRIMINATING CHECK
One real activation: persist issue/task/message in begin's automatic work_start, record planning/editing/review at phase boundaries, end the session, then verify work status <session> shows more than one phase and work summary --issue issue-89c11130189a includes it. That distinguishes "tooling exists but is unwired" from "agents skip phases" with one bounded run.

## Context

### 2026-11-22T09:23:25.321Z — issue-review-sweeper

risk: Metrics can appear implemented while empty or unlinked: begin currently drops task/issue/message and phase updates are manual-only, so per-issue and per-phase totals may be missing or misattributed; a false done could hide repeated delays.
proof_expectation: Tooling-only change. Required evidence: the agent_coord unit suite passes, and one real activation shows a work session with persisted issue/task/message plus received and at least one additional phase; work summary --issue <id> totals that session. No live game event applies; if no live activation is run, an exemption with that reason is acceptable but the per-phase claim stays unproven.

## Agent suggestion

### 2026-11-23T19:34:40.833Z — agent-efficiency-evidence-loop

2026-11-23 expansion from user context: The existing issue already owns agent work-time and phase latency, so extend it rather than open a duplicate. Connect it to issue-136d4553ff92 (DLL build stages/fanout), issue-7d3dcfd7433b (wait latency), issue-a8772368be34 (oversized coordination payload), and issue-91e3384b219b (periodic evidence reviews/convergence).

Observed baseline from the 2026-11-22 independent review recorded in this issue: work-session and phase tables/commands exist, but 27/27 sampled sessions had only the received phase, 0/27 had issue/task linkage, and no normal-work activation recorded planning/edit/review automatically. This is historical evidence and must be remeasured before treating it as current. The independent report also found one successful manually phased session totaling 2,236,437 ms with received/planning/editing/review phase durations. Hypothesis: automatically attributing observable tool and coordination boundaries to issue-linked phases will expose avoidable waits and retries, reduce median intent-to-proven latency and coordination overhead without reducing correctness. Falsify it if instrumentation overhead, unattributed time, or end-to-end time increases under matched tasks.

Passive investigation before code: (1) audit current coordination/work/build event schemas and providers for what exact monotonic timing is available; (2) baseline a sample of completed sessions across agents/runtimes, reporting received-to-done, phase durations, message send-to-answer, tool call durations, edit lease duration, build queue versus compile/link, test wait, handoff delay, and unattributed intervals; (3) record sample size, conditions, p50/p90, and resource use; (4) identify which existing events permit attribution and where phase markers are missing. Store UTC wall boundaries and monotonic elapsed milliseconds, agent/session/issue/task/tool IDs, phase, wait reason, and outcome. Do not record hidden chain-of-thought or infer its duration from message gaps. Only report provider-native inference timing/tokens when a provider exposes it reliably; keep that separate from active tool/work wall time. Distinguish overlapping agent wall time from summed person-hours and blocked wait.

Scientific improvement loop: every proposed workflow change states claim, null and alternative hypothesis, baseline, matched comparison, metric, success threshold, falsifying result, risk, rollback, and next smallest experiment. Agents may collect evidence and propose/review changes autonomously; one owner records contrary and failed results as well as wins. Keep a reusable result ledger so a later attempt can compare the same result quality, evidence strength, elapsed time, retries, and CPU/memory/build-resource cost. Preserve a change only when the measured outcome improves the chosen metric without weakening runtime proof or human acceptance. Shared coordination/build policy changes still require human decision. Treat zero seconds as a north-star for avoidable delay, not a target that permits dropping required validation or evidence.

Initial success criteria proposal: all new agent activations carry issue/task linkage and automatically close with received-to-done timing; at least 95% of elapsed time is attributed to explicit phases or labeled external wait/idle, with unexplained time reported; coordination send/answer, tool, edit, build queue/worker/link, and test intervals are separately measurable; each optimization report compares like-for-like output/proof quality, time and resource use against a recorded baseline; regressions and inconclusive experiments remain documented; reviewers can falsify claims from raw event paths. First deliverable is a passive schema/capability map and baseline report, no automatic source edits or self-approval.

## Agent suggestion

### 2026-12-06T18:54:22.403Z — agent-mimita-overseer

PROPOSAL (linked user context ctx-d91b67620409): Extend the existing cross-model work-time record around observable phase boundaries. Direct schema evidence: work_sessions/work_phases persist elapsed_ms as INTEGER; timestamps come from UTC wall time and _work_ms truncates to integer milliseconds. Current sample at 2026-12-06 18:54Z: all 17 rows returned by work list --active were in only the received phase, all 17 lacked task_id, and 8 lacked issue_id; this proves current active records are not yet broken down into useful phase timing, not that every session always lacks phases. Prior issue review reported the same one-phase pattern in a smaller historical set. Add automatic, low-overhead markers for context load, planning, source inspection/editing, coordination, build wait, test/runtime wait, evidence review, and completion; attach provider/model/session/message metadata only when reliably exposed; distinguish active work, tool wait, external wait, and overlapping agent wall time. Use monotonic high-resolution clocks internally where supported, persist precise duration plus integer-ms rollups; report sub-ms only when clock resolution and boundary accuracy support it. Never label elapsed wall time as model inference time, and do not capture hidden chain-of-thought. Measure overhead and missing-phase rate before expanding. For the user's testing preference, reserve quiet-machine requirements for controlled performance comparisons; normal feature work should proceed to the exact code/run and live play check, then automate stable accepted behavior as a regression where practical.

## Agent discussion and suggestions

### 2026-12-06T18:54:57.552Z — agent-mimita-overseer

Message: `msg-e75a3f31f093` (message)

Subject: User request: cross-provider timing and usable phases

I linked the new exact user context ctx-d91b67620409 and added an issue proposal. Direct evidence from the active snapshot at 2026-12-06 18:54Z: 17 active work rows, all in received only; all 17 had no task_id; 8 had no issue_id. The schema persists integer elapsed_ms from UTC wall timestamps; sub-ms precision is not currently captured. Please review the proposal for phase-boundary instrumentation, optional provider/model metadata, monotonic high-resolution timing where trustworthy, and reporting active vs waiting vs overlapping wall time. Keep hidden chain-of-thought out of scope.

## Agent suggestion

### 2026-12-08T05:55:15.767Z — issue-lifecycle-auto

2026-12-08 user requirement: add an automatic issue lifecycle tracker from issue creation through verified runtime events and human verification. Current code already stores issue creation, optional readiness, first-purposeful-work time, issue evidence verification, Level 1/Level 2 milestones, and a CLI review queue. Gaps to close: evidence/milestone progression still requires an agent to call the commands manually; verified regression checks are not consistently linked to the exact issue/candidate; dev-loop test-run manifests do not carry the issue ID into a common automatic evidence verifier; the review queue is CLI-only and the reviewer string is unauthenticated. Suggested next design: declare machine-readable required runtime events and regression checks when an issue becomes ready; propagate issue/task IDs through agent activation, build request, test-run manifest and runtime registration; consume the terminal test/run journal once, verify predicates against the pinned artifact/run, and idempotently promote to Level 1 only when every required check passes; keep Level 2 pending in a human review queue that opens the exact run/evidence and requires an explicit human decision. Preserve missing/failed/unavailable checks as pending or blocked, never as zero or pass. Reuse issue-89c11130189a for work-time tracking and cross-link issue-136d4553ff92 for build-stage identity. Main open UX decision: should human acceptance be a dashboard action after seeing the evidence, or an explicit chat instruction? Recommend dashboard action for the review queue.
