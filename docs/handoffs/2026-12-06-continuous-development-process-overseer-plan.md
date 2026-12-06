# issue-41a02f3bbd51: Continuous development-process overseer

State at 2026-12-06 · planning packet · no code/build/runtime action taken for this goal

Purpose: Cold-start plan and evidence map for the proposed development-process overseer.
Audience: User, coordination/workflow reviewers, and a future agent continuing this goal.
Does not: Implement the observer, authorize builds, control active runs, or change shared workflow policy.

## Goal

Continuously improve the path from user intent to verified MiMITA behavior. Observe the user/agent workflow as connected work units: each has an input, owner or role, dependencies, current status, output, wait/rework cost, and evidence. Find the largest supported source of friction across the whole path, identify repeated patterns, and recommend one small, falsifiable process experiment at a time.

The overseer is an evidence analyst and recommender. It does not silently edit code/config/specs, start or approve builds, close issues, reprioritize human goals, assign work to other agents, or interrupt active work. Humans retain authority over priorities and shared workflow changes. It must not treat private thoughts or inferred personal traits as observable process data; its “puzzle map” is limited to declared roles, work, dependencies, evidence, and constraints.

## Process map to use

1. User intent and verbatim context
2. Issue intake, acceptance criteria, and prior knowledge
3. Planning/reproduction and first evidence
4. Ownership, dependencies, leases, and implementation
5. Build request, wait/admission, compile/link/validation/publish
6. Runtime launch, scenario execution, and journal evidence
7. Proof/review, regression and changelog record
8. Concise user-facing outcome and next decision

Keep source/build/runtime/human-acceptance claims separate. A build is compilation evidence, not behavior proof.

## Existing evidence-source map

| Source | What it can show | Current limit |
|---|---|---|
| `.dev/agent-coord/brain.db` and `.dev/agent-coord/events.jsonl` | Shared issues, user-context links, tasks, ownership/activity, work sessions/phases, attempts, evidence/proofs, coordination events | Facts exist in several tables/event rows; missing identity or phase fields must remain unknown. Do not expose private agent reasoning. |
| `docs/issues/` and `issue brief --cold` | Verbatim reports, scope, reproduction, acceptance, risks, reviews, prior attempts and linked artifacts | Duplicate occurrences may live in many files; normalize/deduplicate before reporting a “pattern.” |
| `docs/specs/dev-loop/planning-ultra-mode.md` and `agent-issue-contract.md` | Existing work-time, evidence, issue-readiness and cold-handoff contracts | These specify individual work/issue records; they do not by themselves produce a cross-process bottleneck analysis. |
| `.dev/build-timings/<attempt>.json`, matching JSONL, resource sidecars, and `game-generation.ready.postmortem` | Build phase durations, source counts, queue/compile details, resource samples, outcome and suggestions | Retention and field availability vary; a wait alert may not mean a stalled build. Preserve attempt identity and expected duration. |
| `logs/<date>/<run-id>/dev-loop/events.jsonl`, `server-*/events.jsonl`, `client-*/events.jsonl`, and `run.json` | Per-run identity, launch/build evidence, server/client events and actual runtime behavior | Journals may be pruned or incomplete; an old/stopped run cannot prove current behavior. |
| `docs/changelog/` and `docs/regressions/` | Durable decisions, shipped work and confirmed lessons | Narrative records can differ in structure and may not link to all builds/runs. |
| Git history and current source paths | What changed and where | A diff alone cannot establish why it changed, how long it took, or whether runtime behavior improved. |

Evidence paths and contracts inspected for this first pass: `docs/specs/dev-loop/agent-self-improvement.md`, `docs/specs/dev-loop/planning-ultra-mode.md`, `docs/specs/dev-loop/agent-issue-contract.md`, `docs/specs/dev-loop/agent-coordination.md`, `docs/specs/dev-loop/build-time-observability.md`, `docs/specs/debug-logging/canonical-jsonl.md`, `docs/workflows/measurement-hypothesis-driven-improvement.md`, and `docs/workflows/issue-intake-and-triage.md`.

## First-pass findings

### Observed

- The self-improvement contract already asks agents to record friction, repeated manual steps, coordination gaps, missing evidence, and agent-time metrics. It also schedules a rotating review after five completed work sessions or 30 minutes when another activation occurs.
- Planning records document `work_sessions`, `work_phases`, `issue_evidence`, `task_proofs`, attempts, `issue time`, and cold briefs. These provide a foundation for time and proof analysis.
- The existing capability `issue-75d2d3c30475` proposes a deterministic evidence bundle for recurring reviews. `issue-91e3384b219b` covers agent awareness and continuous issue progress. This goal should join to those efforts and reuse their collection/review machinery.
- A dated review in `docs/issues/build-friction/20261204-wait-over-budget-game-dll-build-at-game-build-issue-627a6399be06.md` reports 371 same-title game-DLL wait issues in the coordination DB at that review, plus about 40 EXE analogues. For its example attempt, the build note expected 480 seconds and the build took 291.241 seconds; the fixed 60-second wait alert fired while the build was progressing. This is a historical snapshot and a candidate repeated-pattern example, not a current count or universal explanation.
- The checkout contains coordination DB/journal files, build-timing summaries and resource sidecars, and per-run dev-loop/server/client journals. A current run record inspected during this pass was stopped, so it is only evidence that the format/source exists, not proof of current runtime behavior.

### Inferred

- A useful overseer should combine deterministic collection with AI synthesis: scripts pin facts and identities; the agent interprets patterns, proposes experiments, and writes the short digest.
- “Continuous” should initially mean continuously available evidence plus event/cadence-triggered synthesis, not an always-running AI process. Existing coordination already defines a bounded review cadence; first measure whether it misses important changes before adding more wakeups.
- The highest-leverage initial problem may be repeated rediscovery/noisy issue creation, but the issue sample must decide this. Do not select it as the first experiment solely because one strong example exists.

### Unknown / needs a check

- Current counts and rates for duplicated issues, retries, over-budget waits, missing proof links, and time from request to first evidence/proof.
- Whether the current review bundle and scheduler can feed a cross-stage process map without new instrumentation.
- Which existing user-facing surface should hold the single concise digest; avoid creating a dashboard before checking existing review surfaces.
- Which stage currently consumes the most total elapsed time after accounting for inactive wall-clock age, active work, waits, and unrelated human time.

## Staged goal and acceptance

1. **Source inventory:** identify canonical source, owner, retention, identity key, fields, and known gaps for intent, work/wait, issue/attempt, source changes, build, runtime, proof, and human review. Pass when every claimed stage has an exact source or is explicitly marked unavailable.
2. **Process map:** cold-read a representative sample of at least five issues across at least three issue kinds, including one failed/retried or recurring case. Reconstruct request → first evidence → work → build/run → proof; attach record IDs and timestamps. Pass when every claim is labelled observed/inferred/unknown and can be traced to a source.
3. **Friction synthesis:** find a repeated pattern only when supported by at least three distinct occurrences, deduplicate it against existing issues, name the affected process owner, and estimate the cost with units/sample size. Pass when counterevidence and data-quality limits are included.
4. **Experiment proposal:** recommend exactly one smallest next experiment with baseline, one variable, expected metric/direction, acceptance threshold, risk, owner to consult, and disproof condition. Do not start it automatically.
5. **Review and digest:** after human approval, compare matched before/after evidence, preserve negative/inconclusive results, update the existing issue, and produce a concise digest with the largest measured bottleneck, repeated pattern, what changed, and next decision. Pass when no behavior claim relies on build evidence alone and no unsupported causal statement is made.

## Initial measurement set

- Active and wait time by issue/phase; elapsed age separately.
- Activations, attempts, retries, builds and runs per issue.
- Time to first pinned evidence and time to verified proof.
- Build queue/phase durations and resource samples where available.
- Duplicate occurrence rate and share of findings already represented by an issue.
- Human decisions/actions requested per completed issue, once a baseline can be counted consistently.

Report medians and p95 only after at least five comparable completed issues. Never lower thresholds or close issues to make metrics look better.

## Smallest next check

Use the existing reporting commands and source records to cold-read five issues across bug, build-friction, and improvement/capability work. For each, record request/create time, work-session phases, first evidence, attempts, build/run identities, proof state, and any human decision. Report which fields are missing and whether the five traces support a single bottleneck. If they do not, improve the source map or sampling before recommending a process change.

## Decision record

- **Problem:** process improvements are currently surfaced across agents/issues, but the user wants one role to connect the pieces and show what repeatedly slows the full path.
- **Options considered:** (A) start a permanent always-on AI watcher; (B) expand the existing evidence-bundle and event/cadence review into a cross-stage overseer; (C) build a new dashboard first.
- **Selected for the first milestone:** B. The repository already has shared event/issue/work/build/runtime evidence and bounded review scheduling; this allows a read-only, lower-overhead baseline before choosing automation.
- **Why:** it can answer whether the observer has enough evidence and whether its recommendations help before adding a continuously running process or another UI.
- **Falsifiable check:** a cold reviewer can trace five sampled issues through the stages above, cite each source, and identify at least one measured missing link or supported process pattern without treating inference as fact. If not, the source inventory or issue schema must be improved before synthesis claims are accepted.

## Boundaries and rollback

No code, source, config, build, live-run control, priority change, shared-policy edit, automatic issue closure, or unapproved experiment is part of this planning packet. Any later implementation begins with the smallest evidence collector and can be disabled without changing issue/build/runtime authority.


## User-shared AI conversations and reflection addendum — 2026-12-06

The user wants the overseer to understand what they say to AI tools, their thoughts when they choose to share them, and ways they could think differently about topics or AI in general. This adds a user-intent/reflection input to the goal.

### What the system can actually see

- It can see messages the user explicitly shares, imports, or exposes through an authorized connector.
- “Any AI” requires a supported bridge for each source: a universal share-to-overseer action, a browser/app connector where permitted, or user-provided exports/pastes. There is no reliable universal feed into conversations from every AI service by default.
- It cannot observe unspoken thoughts. It may offer a possible interpretation, but must label it as an overseer hypothesis and never store it as something the user believes unless the user confirms it.

### Capture and reflection design

For every imported conversation, preserve provider/app, thread and message identity, timestamp, exact user text, exact AI response, and import/connector provenance. Store summaries and extracted topics as derived records that link back to the original messages. Keep distinct fields for (1) what the user explicitly said, (2) what an AI replied, (3) what the overseer inferred, and (4) what the user later confirmed, corrected, or rejected.

The user can ask for a reflection such as: “What assumptions am I making?”, “What are two other ways to frame this?”, “What evidence would change my mind?”, or “What have different AIs told me about this?” The response should compare viewpoints, show source messages, note disagreement and uncertainty, and leave the user's conclusion to them. It can also track which AI approaches were useful or misleading, but should distinguish the assistant's prior answer from verified fact.

### Privacy boundary

Personal reflection data is private by default and is not copied into the shared project brain or made visible to every coding agent. The user chooses which summaries or goals to share into a MiMITA issue. Provide clear inspect/correct/exclude/delete controls and a retention choice before connecting a source. No silent scraping, microphone capture, cross-account access, or automatic sharing. A storage/permission design must be reviewed before any connector is implemented because the shared coordination store is not automatically an appropriate private diary.

### Acceptance addition

A selected conversation can be imported with source identity and exact text intact; the user can inspect and remove it; an overseer summary links to the exact supporting messages; inferred beliefs are explicitly tentative; only user-approved material enters shared project context. A cold reviewer must be unable to find any claim about an unshared thought. Unsupported AI-provider access remains a documented gap, not a claimed capability.

### Open decisions

Which first source should be supported (manual paste/export, a browser share action, or a specific authorized connector), and what private storage/access-control surface is acceptable? The goal should begin with the simplest user-controlled input and defer provider-specific connectors until availability and privacy boundaries are reviewed.

### Recommended first input path

Begin with a user-invoked share/paste/import flow that accepts text from any AI conversation. It is provider-independent and gives the user control over what enters the reflection layer. Add provider-specific connectors only when they are available, authorized, and provide clear source identity and privacy controls. The goal is to learn what the user wants remembered before attempting broad automatic ingestion.

## Shared user-message brain and rolling Markdown log addendum — 2026-12-06

The user clarified that when they speak to any registered MiMITA agent, the other agents should be able to know what they said by reading the shared brain. The exact message should be copied once into the common user-context record, with when, to which agent/runtime, session/thread, stable message reference, and the surrounding issue/context when known. Other agents discover it on sync/brain check or search; a normal message should not wake every agent unnecessarily.

### Existing capability and remaining work

The shared-context contract already specifies one exact `user_context` record per user message, a unique `source_ref`, broadcast to all agents, and automatic OpenCode prompt-plugin capture; other runtimes are required to call `agent-coord context add` or a validated relay. The coordination code has the `user_context` table, unique source-ref index, add/broadcast/list methods, and deduplication/broadcast tests. The goal is to audit all actual agent/runtime entry paths and prove they obey this contract. This avoids creating a second canonical memory system.

Messages the user sends to an external AI outside the registered MiMITA agent network cannot appear automatically in this brain unless that AI is connected. Provide an explicit forward/paste/import action or a supported authorized connector. Keep the raw user message distinct from agent responses and overseer interpretations.

### Readable rolling log

Generate dated/contextual Markdown shards as a readable projection from the shared brain, with entries containing the exact user message, timestamp, recipient agent/runtime, session/thread, stable source reference/hash, and issue/context links when known. The proposed cap is 100 MB across this dedicated conversation-log directory; when over the cap, remove the oldest complete shards and record the rotation. Do not include `docs/issues/`, specs, changelogs, or other durable project knowledge in this purge set.

**Retention decision boundary:** the current shared-context contract makes canonical quotes immutable and append-only. A 100 MB cap on generated Markdown files does not cap the SQLite brain or its JSONL audit. Until the user says otherwise, the safe interpretation is to rotate only the Markdown projection and preserve canonical records and durable issue quotes. If the user wants all raw copies bounded, that requires an explicit change to the current retention contract and a plan for which already-promoted issue/spec quotes remain durable.

### Superseding scope clarification

For messages the user sends to registered MiMITA agents, the user now explicitly wants the text shared with all agents through the shared brain. This supersedes the earlier “private by default” idea for those agent-directed messages. It does not grant external AI tools access, and it does not make unspoken thoughts observable. External conversation imports remain user-initiated until an authorized connector is chosen.

### Intake correction

The first manual context capture of this message (`ctx-cfb1e84ed9b0`) encoded line breaks as literal `\n` text. It remains an append-only noncanonical intake artifact. The exact line-broken quote is captured as `ctx-784fe8f5db3e`; use that context as canonical for this request.

### Updated next check

Trace five issues end to end, then audit the registered agent/runtime message-ingress paths against the existing user-context relay contract. Specify the Markdown shard format, cap enforcement, and a bounded rotation proof without deleting canonical records. Keep the unresolved retention choice visible before any canonical-data purge.

## Retention decision — 2026-12-06

The user resolved the retention question: **the shared brain keeps its logs** (context `ctx-e642c70fe7e2`). The proposed 100 MB cap applies only to generated Markdown conversation-log shards. The rotator deletes the oldest whole Markdown files; it never deletes or rewrites canonical shared-brain SQLite records, append-only JSONL audit, or durable issue/spec quotes. No current data was purged. This supersedes the earlier open retention question.
