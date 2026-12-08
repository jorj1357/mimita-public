# Overseer: issue buckets and occurrence tracking

## Task

- Owner: agent-mimita-overseer
- Session ID: work-668501a076b6
- Date: 2026-12-08
- Focus: Quantify issue and conflict tracking gaps for the Git-inspired issue board proposal
- Status: findings recorded; implementation follow-up unowned

## Evidence and review

- Start-of-activation checks: coordinator sync succeeded; direct board read returned `database is locked`; dev-loop status and evidence-watch succeeded. Dev-loop included an embedded board snapshot. No build or process control was performed.
- Shared state: current issue `issue-91e3384b219b`; user Git-tracking context `ctx-522107882d79` remains linked there. The previous Git-inspired proposal is in the issue discussion.
- Conflict sample: `conflict list --json` returned 55 records, all `state=open`; all 55 had empty `task_id` and `resolved_decision`. The rows contain only `conflict_id`, `task_id`, `kind`, `summary`, `state`, `created_utc`, and `resolved_decision`. Seven paths repeated, including `docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md` six times and `docs/specs/data-saving/rpg-world-profile-sync.md` three times. These are unclosed ledger records; they do not prove current live file conflicts.
- Issue state sample: unfiltered issue list returned 842 records: `in_review=531`, `new=210`, `assigned=43`, `triaged=10`, `done=30`, `deferred=10`, `needs_clarification=6`, `plan_ready=2`. Dev-loop reports `open_issues=812`, matching 842 minus the 30 `done` items. `issue list --state open` returned an empty list because `open` is not a canonical state. Source queries in `devscripts/agent_coord.py` at lines 5448-5450 and 5527-5529 select all states except `done` and `cancelled` for the board/dashboard aggregate.
- Occurrence identity: the three same-titled `game_build` wait issues in the recent issue sample have distinct `wait_id`, request ID, build generation, and timestamp values. They are three event occurrences, not evidence of duplicate intake. Title-only deduplication could suppress valid events; group related occurrences by pattern while retaining one record per unique wait ID.
- Readiness audit: among the first 30 issues ordered by current update, eight had at least one blank intake field. This sample mixes new automated issues and older records; blank `human_quote` may have a separate verbatim context link, so the count is a screening signal, not proof that the original request was lost. Do not backfill or rewrite quotes from inference.

## Decision and recommendation

- Observed: issue lists expose granular lifecycle states while the dashboard surfaces an aggregate `open_issues` count; the literal state filter has no `open` result. Conflict rows also lack enough version/resolution provenance to show whether a prior same-file change was reconciled.
- Options: (1) merge similar issue titles or collapse repeated waits, rejected because distinct wait IDs are separate occurrences and each occurrence needs durable evidence; (2) add a second tracker or Git branches, rejected because the coordinator is already the authority and the repository requires one shared checkout; (3) keep canonical states and add clearly defined derived buckets and grouped occurrence views, chosen as a proposal for review.
- Why: derived buckets can make work stages legible without erasing issue history, event identity, or proof requirements.
- Falsifiable pilot: from a pinned 842-issue snapshot, board/CLI/dashboard bucket totals must reconcile to canonical-state totals; `open` must be a documented grouping or return valid choices instead of a silent empty list; every item shown In progress must have a current owner/task claim; three distinct wait IDs must remain three records under one recurring-pattern group. Measure find-next-claimable time and false-open/false-active counts.
- No source, config, spec, build-authority, build, runtime behavior, or UI change was made. The proposal does not settle bucket definitions or authorize policy changes.

## Changed records

- Appended the measured issue-state and conflict sample proposal to `issue-91e3384b219b`. The exact user request remains preserved in shared context `ctx-522107882d79`.
- Direct board read failed once with `database is locked`; owner/duration are unknown. The dev-loop status still returned an embedded board summary. No process liveness was inferred from this database error.

## Limits and next step

- Follow-up remains unowned: review the proposed derived buckets and run the read-only snapshot pilot before changing CLI, dashboard, or state semantics.
- Unknown: whether any of the 55 open conflict rows corresponds to a currently unreconciled file; exact reason for the empty `open` filter from the user's perspective; and whether richer conflict metadata would reduce resolution time or add overhead.
