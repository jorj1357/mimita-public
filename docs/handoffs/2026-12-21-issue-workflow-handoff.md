# Implement the complete issue workflow

## Mission

Finish the shared MiMITA issue workflow so agents can capture every user message, investigate relevant code, maintain evidence and hand off work to a cold agent. Implement and verify the workflow end to end. The user wants one shared brain across agents, readable Markdown, and the full original transcript preserved over time.

## Start here

Read `AGENTS.md`, `docs/ROUTER.md`, `docs/specs/dev-loop/agent-issue-contract.md`, `docs/specs/dev-loop/agent-context-contract.md`, `docs/specs/dev-loop/agent-coordination.md`, `docs/workflows/issue-intake-and-triage.md`, and `docs/specs/dev-loop/issue-research-packets.md`. Follow routed instructions, coordinate edits and preserve other agents' changes. Inspect `devscripts/agent-issue.py`, `devscripts/agent-coord.py`, `devscripts/agent_coord.py`, existing context links, brief, readiness, rendering and attempt ledger before adding anything.

## Current state

`devscripts/issue-research.py` is a first local helper. It takes a quote file and search terms, collects ripgrep matches and Git identity, then creates a Markdown packet with pending sections. Manual checks passed for supplied text, missing matches and overwrite refusal. It does not investigate, update the brain, route messages, validate evidence freshness or enforce readiness. Existing coordination already owns issue state and context links. Extend those owners where appropriate. Check current checkout before assuming this state is unchanged.

## User requirements

Preserve each complete user message verbatim with stable source identity. Show original reports first in the readable issue, with linked relevant excerpts and agent interpretations below. Support multiple messages over time and multiple issues per message without duplication. When a networking agent hears a GUI report, link it to the appropriate existing issue or create an unowned intake issue and continue its current task. Surface ambiguous matches for review. Preserve corrections and history.

Provide structured questions and readable sections for title, parent/related issues, interpretation, user-visible outcome, reproduction, current code, missing capabilities, alternatives, events, implementation, tests, technical review and human review. Include a first-person walkthrough for the desired experience. Allow incomplete intake while investigation proceeds. A cold implementation claim should expose specific missing evidence.

Investigate existing owners before proposing new functions. Record path, line, function, purpose, call chain, commit, collection time and dirty-file status. Distinguish confirmed causes from hypotheses and include a discriminating check for each. Search related issues for reusable findings. For example, investigate whether editor ropes use the Godball physics owner and trace moving parts through authoring, physics, rendering, selection and persistence.

For useful external references record repository URL, pinned commit, file, lines, function, UTC access time, license and comparison. Research external sources where they can resolve uncertainty. Record why a reference is relevant or why none is needed. Never fabricate paths or line numbers.

Map requirements to existing structured events and logging sites, expected and unexpected values, run identity and debug logging controls. Reuse events where possible. Record missing observability explicitly. Map existing and new tests to exact paths and lines, expected outcomes and affected behavior. Include negative or mutation checks when useful to prove the test detects the failure. Distinguish headless evidence from visible behavior.

Record implementation alternatives, ownership, dependencies, risks, rollback, and progress across agents. Gate 1 reviews evidence, coverage, duplication, regressions and efficiency. Gate 2 records human review of the actual experience. Keep the summary readable for humans and details useful to agents. No automatic human approval.

## Implementation sequence

1. Audit existing storage and commands for context, issue links, readiness, rendering and evidence. Document reuse and gaps in the spec before changing shared contracts.
2. Extend intake and issue rendering to preserve complete original messages, link them to multiple issues, deduplicate retries and append later reports. Use existing context storage and migrations if needed.
3. Extend research collection and structured findings with verified source locations, related issue references, event and test mapping, and optional pinned external references. Separate collection from agent conclusions. Track stale evidence when files change.
4. Make the cold brief and readiness checks reflect the same structured fields. Support intake, research, implementation, Gate 1 and Gate 2 states without claiming uninvestigated issues are ready. Integrate the existing commands rather than requiring parallel issue databases.
5. Document commands and examples. Exercise the real coordinator against a temporary isolated data root. Verify original multiline text, repeated delivery, multiple links, later corrections, stale references, incomplete research, and complete cold brief. Check generated Markdown and compatibility with existing issues.
6. Demonstrate the workflow with a representative editor issue and a networking issue. Record exact commands and results, remaining limitations, and whether any human review remains pending. Run the required repository validation and changelog checks.

## Acceptance

- A message is stored once and appears verbatim in each linked issue's readable report section, including multiline text.
- An agent can append relevant findings and link unrelated reports without taking ownership of unrelated work.
- Source references and test/event evidence can be checked against the recorded revision and current checkout. Missing or stale evidence is visible.
- A cold agent can read one brief to understand the goal, relevant code, hypotheses, proof plan and next action.
- Gate 1 requires the appropriate evidence. Gate 2 remains a separately recorded human decision.
- Existing issue commands and historical records remain usable.

## Boundaries

The script cannot establish causality or conduct external research by itself. Agents must inspect sources and record reasoning. Avoid forcing exhaustive research for trivial issues. Do not claim a cold agent can finish every task without clarification. Record unresolved decisions honestly. The user has requested a handoff for this work; this document does not claim implementation is complete.
