# Agent context contract

## Purpose

Any idle agent must be able to pick up any unowned issue without relying on a
previous session's private context. The shared brain is the source of truth;
the issue document and journal are evidence, not a conversation transcript.

## Required issue context

`agent-coord.py issue brief <issue-id>` returns one bounded JSON document with:

- `issue`: title, verbatim user quote, summary, state, severity, priority, kind,
  source, reporter, via agent, owner, reviewers, reproduction, expected behavior,
  acceptance, clarification, defer reason, resolution, related build/run, paths.
- `issue` analysis: append-only observations and proposals with a claim status
  (observed, inferred, hypothesized, disproved, or unknown), evidence links,
  limitations, and the next useful check.
- `quotes`: all preserved user and reviewer quotes in append-only order.
- `occurrences`: every recurrence, with launch/build/run evidence and time.
- `tasks`: ordered steps, owner, dependencies, acceptance, proof status, and
  stale-proof reason.
- `decisions`: decisions that name this issue, with rationale and alternatives.
- `leases`: active edit leases for issue paths and conflicting owners.
- `builds`: linked build requests, status, generation, DLL path/hash, and cause.
- `runs`: linked runtimes, health, journal path, proven events, and failures.
- `regressions`: related confirmed regression records.
- `blockers`: only current hard blockers, each with an owner and a wait budget.
- `next`: the smallest legal next action, or `wait` with a reason.
- `causality`: the last relevant events ordered by global sequence, with explicit
  parent event IDs where available.
- `handoff`: current owner/activity, tested and untested methods, open
  hypotheses, known counterevidence, safe next steps, and any decision that
  requires the user.

## Cold-handoff minimum

An agent taking an issue without the original chat must be able to distinguish
what happened from what is only suspected and reproduce the next useful check.
The issue and linked artifacts should include:

- the exact user report or observation, current expected behavior, steps and
  launch/configuration needed to reproduce it;
- current owner, task dependencies, code owner/function/path, blockers, wait
  reason, and the smallest safe next action;
- append-only claims labeled observed, inferred, hypothesized, disproved, or
  unknown, with timestamp, confidence/limits, counterevidence, and the next
  test that could discriminate between explanations;
- exact build/EXE identity, source revision or hashes where relevant, game-DLL
  generation, mode/map/profile, run/instance/PIDs, and paths to the matching
  dev-loop, server, and client journals;
- exact journal event names/IDs, ticks/timestamps, measurement conditions, and
  relevant screenshot/video/audio sidecars with hashes when visual evidence is
  necessary. A screenshot alone is not runtime behavior proof;
- all attempted reproductions and their outcomes, including failed tools,
  failed builds, missing artifacts, and contrary results;
- measurable acceptance and proof expectations, correctness/privacy risks,
  rollback or recovery path, and decisions that still require the user.

If an artifact or identity is unavailable, say so explicitly and link the
attempt that failed. Never fill a gap from private memory or imply a run proves
a scenario it did not exercise. Do not copy secrets or unrelated private data
into an issue. A cold reviewer should be able to continue from this brief and
the linked evidence without reconstructing hidden conversation context.

## Contract rules

- The document is generated, bounded, and safe to read repeatedly; reading it
  does not mark messages or claims as consumed.
- It contains paths and identifiers, not full source files or chat logs.
- A stale task proof is shown as stale, never silently accepted.
- A closed issue still exposes its quote, resolution, proof, and regression
  links so later agents can audit it.
- A preview build or a synthetic unit proof cannot satisfy integration behavior;
  the document states the allowed proof level.
- If required context is missing, the command reports the missing fields and
  keeps the issue unowned rather than inventing history.
- The user's original words remain verbatim. An agent may add interpretation
  only in a separate summary or comment.
- The issue and linked artifacts must be sufficient for any qualified agent
  to continue without private chat history. Keep source quotes, claims,
  evidence, task outcomes, and unresolved questions distinct and append-only.
- Agents add new evidence and tests to the same issue over time, including
  failed attempts and counterexamples. A claimed improvement includes
  comparable measurements and the conditions needed to reproduce them.

## First use

Before claiming an issue, an agent runs:

```powershell
python devscripts/agent-coord.py --agent <name> issue brief <issue-id>
```

If the document is complete, the agent runs `next --claim`; if it is not, the
agent files the missing context as a blocker with evidence and stops.

## Acceptance

Focused tests prove deterministic ordering, bounded output, stale-proof
visibility, missing-field reporting, and that reading the context does not
mutate message or claim state.
## User-context bus

Every user utterance is one immutable `user_context` record. It stores the exact
quote, content hash, source agent/session, stable source reference, priority,
tags, creation time, one primary issue, and any related issue links. Quotes are
never rewritten or deleted.

The router:

- `agent-coord context add` records and broadcasts the exact quote.
- When `context add` receives a primary issue, or an unlinked user context is
  given a primary issue with `context link`/`context move`, append one
  idempotent `User context` entry to that issue's durable discussion. The
  entry includes the context ID and exact quote. Replaying the same stable
  `source_ref` returns the existing context and does not add a second link or
  discussion entry. A distinct user message is a distinct occurrence even if
  its text exactly matches an earlier message; content hashes are lookup
  metadata, not occurrence identity.
- Only an issue-linked context is automatically appended to a feature or bug
  issue. An unlinked context remains visible for routing review; intake must not
  guess among multiple candidate issues. If no issue matches an actionable
  report, strict issue intake creates one complete issue and links the context.
- The OpenCode `prompt` plugin records every user prompt automatically; other
  runtimes must call the same command at activation or through a relay.
- Intake adapters pass the host's stable message ID as `--source-ref` and a
  primary issue as `--issue` only when that issue came from explicit router
  metadata or an exact issue ID in the prompt. The prompt hook runs before
  semantic issue routing, so adapters must leave uncertain messages unlinked;
  after understanding the request, the agent/router links it with
  `context link` or `context move`.
- `sync` returns unread and latest user context; `brain_check` includes both.
- `issue brief` shows all linked user context and a `user_context_recurrence`
  summary: the total distinct user messages linked to the issue plus the last
  ten context IDs and quote excerpts. This is an issue-level count, not a
  semantic count for every requirement in a broad issue. The text prompt from
  `issue brief --prompt` includes the same bounded summary and the original
  linked reports verbatim.
- Every active linked context (`primary` or `related`) appears verbatim,
  including multiline text, in the issue's readable report section. The
  deterministic renderer `issue render <issue>` puts original reports first
  and agent interpretations/findings below; `issue render --publish` writes a
  derived view under `docs/issues/readable/` while the append-only detail log
  remains intact.
- Ambiguous recurrence matches (`review` status or `review_candidates`) are
  surfaced for review in `brain_check.ambiguous_user_context`, `context lint`,
  and issue briefs; they are never auto-linked or counted as confirmed matches.
- `context link`, `context add --issue`, and `context move` return the updated
  issue-level recurrence summary for the destination issue after linking the
  message.
- `sync`/`brain_check` returns recurrence summaries for issues referenced by
  recent linked user contexts, by the agent's unread contexts, and by the
  agent's current activity issue, alongside the current and unread user
  messages. The current-issue inclusion matters: an issue must not disappear
  from recurrence surfacing merely because more than five newer unrelated
  contexts arrived. Agents still inspect excerpts to count only messages about
  the same requirement before reporting a requirement-specific number.
- Every newly created `source=user` context MUST run the deterministic
  `agent-context-recurrence` lexical check inside the intake path before
  `context add` returns. This is a script-owned check, not an optional model
  judgment. It compares the new text with at most the 500 newest prior user
  contexts, ignoring the current context and repeated `source_ref` retries.
  Matching uses lowercase alphanumeric tokens, a fixed stop-word list,
  conservative plural normalization, and standard-library fuzzy token matching
  for likely typos. It checks both the whole quote and bounded sentence/clause
  segments so one repeated request can be found inside a long dictation.
- Match levels MUST be conservative and explicit: `match` requires the same
  normalized quote or at least three meaningful token matches with token F1
  >= 0.55; for short quotes (at most three meaningful tokens), at least two
  matches and F1 >= 0.67 are required. `review` means at least two matches and
  F1 >= 0.35 but below `match`. Otherwise the result is `none`. `review` is a
  candidate, not a confirmed mention and MUST NOT increase the reported count.
  A match count includes the current unique context plus distinct prior
  `match` contexts; it excludes retries with the same stable source reference.
- Each unique context check MUST emit `coord.user_context.recurrence_checked`
  through the shared coordination event writer to `.dev/agent-coord/events.jsonl`
  and the brain event table. The event includes context ID, quote hash,
  algorithm version, candidate count, match level, score, matched context IDs,
  linked issue IDs, and check status; it MUST NOT duplicate raw quote text.
  Coordination events remain separate from game-process journals.
- The check result MUST be returned by intake and surfaced in `sync`/`brain_check`
  so agents can acknowledge confirmed matches before asking the user to repeat
  a requirement. A classifier failure MUST preserve the original user context,
  emit a `failed` check result, and leave manual review as the next step.
- `python devscripts/agent-recurrence-check.py --context-id <id> --json` runs
  the same deterministic checker for inspection; it MUST NOT create a second
  user context or count a retry as a new mention.
- `context move` records a routing correction with from/to issues, agent, and
  reason. The old link is deactivated, not deleted.
- `context lint` reports unlinked context, multiple primary issues, and stale
  canonical links.
- Replaying the same source reference is idempotent across the context row and
  issue discussion. Reusing a source reference for different quote text fails
  loudly. Two different source references with the same quote create two
  context occurrences and two issue entries. Initial issue creation uses its
  immutable human-report field as the first occurrence and does not duplicate
  that quote as a second discussion entry.
- A disputed or ambiguous route creates a `context-routing` issue and notifies
  the affected owners.

Normal context is delivered at the next activation. High-priority context also
queues one wake request for one active agent. The user's exact words are the
durable source of truth; summaries and interpretations are separate fields.
One wake, not a fan-out: each extra wake is a full session competing with
builds for CPU and RAM, and the whole context is broadcast anyway.

Before acting on or replying to a requirement that may have been raised before,
an agent MUST inspect the linked user contexts for the best matching canonical
issue. It MUST count distinct context IDs that refer to that requirement,
excluding retries with the same stable source reference. Separate messages with
similar wording count as separate mentions only when their issue link and
requirement match; uncertain semantic matches MUST be labeled uncertain and
MUST NOT be reported as a confirmed count. The response MUST tell the user the
confirmed mention count, the issue/context evidence used, and the latest known
implementation/proof state. This acknowledgement does not replace appending the
new message to the issue discussion. If no reliable match exists, preserve the
message and state that recurrence is not yet established instead of asking the
user to repeat the requirement.

## Decision log

- 2026-12-09 — When an intake adapter links a user message to a primary issue,
  `context add`, `context link`, and `context move` append a durable issue-thread entry.
  Retries with the same stable source reference must not duplicate either the
  context or issue entry; separate messages with identical text remain distinct
  occurrences. Ambiguous/unlinked messages remain in routing review rather than
  being guessed onto an issue. Rationale: capturing and linking a message alone
  did not guarantee it appeared in the issue's chronological work history.
  Falsifiable check: replay one message twice with the same source reference
  and once with a different source reference; the issue has two entries and
  the context store has two unique messages. Context: `ctx-02fee99668e4`,
  issue `issue-91e3384b219b`.
- 2026-12-09 — The OpenCode intake adapter forwards a primary issue only from
  explicit event match metadata or a literal issue ID in the prompt. It does
  not guess a topic match before the agent has interpreted the request.
  Falsifiable check: a prompt with a valid explicit issue ID invokes
  `context add --issue <id>`; a prompt without one omits `--issue` and can be
  linked after routing. Context: issue `issue-91e3384b219b`.
- 2026-12-09 — Before replying to or acting on a potentially repeated
  requirement, the agent checks the matching issue's linked user-context IDs
  and reports the confirmed distinct mention count and current evidence state.
  Replaying one stable source reference counts once; separate matching messages
  count separately; uncertain semantic matches are not presented as confirmed.
  Rationale: immutable storage and issue linking preserve the request, but do
  not by themselves make an agent tell the user that it remembers prior
  mentions or whether implementation/proof ever happened. Falsifiable check:
  a cold agent given an issue with N linked matching context IDs reports N,
  cites the issue and latest proof state, and does not ask for the request again;
  re-ingesting one stable source reference does not change N. Context:
  `ctx-e6c57e5a9f2a`, issue `issue-fdaeea93b8bb`.
- 2026-12-09 — Every newly created user context is checked by a deterministic,
  conservative lexical matcher during intake, and its result is written to the
  shared coordination `events.jsonl` before the response stage. Exact/strong
  matches count; possible matches are surfaced for review without increasing
  the confirmed count. Rationale: a model reminder can be skipped, while a
  source-reference-keyed intake check and append-only event provide mechanical
  coverage and evidence. Falsifiable check: each unique user context produces
  exactly one recurrence-check event; same-source replay produces no new
  occurrence/event; fixtures with clear near-word matches are found while
  unrelated quotes remain `none`; classifier failure preserves the quote and
  is visible as `failed`. Context: `ctx-1337e6635c86`, issue
  `issue-fdaeea93b8bb`.
- 2026-12-21 — Linked `related` contexts, not only `primary` contexts, append a
  verbatim report entry to each linked issue, and `issue render` produces a
  report-first readable view from the brain while preserving append-only detail
  logs. Ambiguous recurrence candidates remain review-only and are surfaced in
  `brain_check`, `context lint`, and briefs. Rationale: a single user message
  can be relevant to several issues and must remain stored once without losing
  its verbatim text in any linked issue. Falsifiable check: one multiline
  context linked primary and related appears verbatim in both readable views
  once per context; replaying the same source reference adds no entry; moving
  the context records a correction and deactivates the old link. Context:
  handoff `docs/handoffs/2026-12-21-issue-workflow-handoff.md`.

