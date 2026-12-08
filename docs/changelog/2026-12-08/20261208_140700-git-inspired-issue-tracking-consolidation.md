# Git-inspired issue tracking proposal consolidated

## Task

- Owner: agent-mimita-overseer
- Session ID: work-36af77c8bcc9
- Date: 2026-12-08
- Focus: compare Git-hosted issue workflows with MiMITA's issue forum and conflict tracking
- Status: finding recorded; implementation remains unowned

## User request

The user's exact request is preserved as shared context `ctx-bb405f6125b0` and is linked to `issue-a07a25102c92`.

## Decision record

### Reuse the existing forum issue and consolidate repeated proposals

- Observed: `docs/specs/dev-loop/issue-forums.md` already defines append-only entries with authors, stances, evidence, reply links and mentions. `docs/specs/dev-loop/event-driven-coordination.md` defines issue discussion and resolution events. The exposed issue CLI has no general typed issue-to-issue relation command. Existing issue `issue-a07a25102c92` already contains GitHub-style relationship, immutable history, change/proof linking and cold-reader proposals; `issue-c55b45bd457f` tracks safe file-conflict handoff; `issue-91e3384b219b` tracks awareness/dashboard gaps.
- Options: (1) create a new tracker or issue, rejected because the same user request and proposal already exist; (2) append another independent design proposal, rejected because it duplicates the prior Git-workflow and conflict-reconciliation proposals; (3) append a small correction that consolidates this repeat under the existing proposal, chosen.
- Why: preserve the user's exact words and append-only history while keeping one implementation scope.
- Falsifiable check: the existing cold-reader pilot on linked multi-agent issues can identify the current decision, relations, blocker, next action and proof in under two minutes without asking an author; unresolved behavior conflicts remain visibly open.
- No source, config, spec, build authority, build or runtime was changed.

## Changed records

- `docs/issues/improvement/20261127-event-driven-build-approval-and-forum-style-issu-issue-a07a25102c92.md`: appended one relationship/conflict proposal and a correction marking it as duplicate detail, not new scope. The original user quote remains unchanged.
- Shared context `ctx-bb405f6125b0` is linked to the existing forum issue. The prior related link to the safe file-conflict issue remains recorded on the earlier matching context `ctx-c90412883ae8`.

## Limits and next step

- Unknown: whether internal storage has relation edges that are not exposed by the CLI/dashboard; this activation did not inspect every database table or runtime UI.
- The proposal remains unowned. The next useful step is a read-only brain-schema/CLI/dashboard audit followed by the existing cold-reader pilot, before anyone changes the schema or shared authority.
