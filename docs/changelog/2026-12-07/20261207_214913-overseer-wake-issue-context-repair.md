# Overseer wake issue context repair

## Task

- Task ID: session-67428d6324c3
- Session ID: session-67428d6324c3
- Owner: agent-mimita-overseer
- Focus: issue-6907072bb155
- Status: partial
- Date: 2026-12-07
- Branch: codex/creative-studio
- Base commit: 85edd64bb811f53c4cd04ce12a2ecf770c0998be

## Work performed

Updated the durable issue context using the existing review and proof contract. The issue's verbatim human-report section was blank, and a search of shared user contexts found no original user message linked to this issue. Preserved that unknown rather than inventing a quotation.

## Exact change

File: [docs/issues/improvement/20261120-agent-wake-next-work-and-observe-context-bundle-issue-6907072bb155.md](/C:/mimita-v9/docs/issues/improvement/20261120-agent-wake-next-work-and-observe-context-bundle-issue-6907072bb155.md:165)

Before: the last line was the cross-links paragraph; no `## Context` section followed it.

After: added `## Context` with the existing recorded agent-wake contract:

> expected_behavior: The selected adapter receives the complete bounded wake prompt in its first user message, including the full Requested work section. The runner records the adapter child exit code and terminal result: exit 0 is completed, nonzero is failed, and a successful exit is not retried or sent to fallback.
>
> acceptance: A deterministic generic adapter command exiting 0 produces a terminal completed request with exit_code=0, a wake.completed event, and no wake.failed or wake.retry. Then exercise opencode, codex, and generic adapters with fallback configured: each first user message matches the corresponding full prompt file through Requested work after trailing-whitespace normalization; terminal request/event data contains the child exit code and correct completed/failed classification; exit 0 never triggers fallback. Keep separate evidence for each adapter.

## Evidence and validation

- `issue readiness issue-6907072bb155`: score improved from 7/10 to 9/10; only `human_quote` remains missing.
- `context list --limit 5000`, filtered to user contexts linked to this issue: no matching context.
- No source/config was changed; no build or runtime proof was claimed. The issue remains open for the existing adapter behavior proof.
- Unrelated dirty and untracked shared-checkout paths were left untouched.
