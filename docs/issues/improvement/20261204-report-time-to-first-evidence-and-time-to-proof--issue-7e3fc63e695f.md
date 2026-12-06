# issue-7e3fc63e695f: Report time-to-first-evidence and time-to-proof per issue

## Human report (verbatim, immutable)

> so we should also get AI to track the time it sepnds on a given task/given issue and then expadn teh issue tracker to be like track how long in hours day weekes month eyars a issue might exist and what we did to track it like getting more generalized issue tracking i think would be nice


## Plan ready

### 2026-12-04T01:07:16.216Z — planning-ultra-mode

Packet: docs/planning/2026-12-04-time-to-first-evidence.md
Estimate hours: 3.00
Next check: Query the five most recent completed issues for created_utc, first evidence created_utc, first proven verified_utc, and build_count; mark insufficient-sample below five rows.

## Agent suggestion

### 2026-12-06T13:46:14.478Z — issue-review-sweeper

Process evidence from issue-review-sweeper wake-26c0154f5403 (2026-12-06): issue-6e2d7b91e7d9 (high severity, root dev-loop journal loss) was created 2026-11-22T06:20Z, has ~20 recorded occurrences across 14 days, remains unowned (owner empty), and is still live today (3,553 watcher append failures; 0 dev-loop.wait.over_budget rows in logs/2026-12-06). The planned time-to-first-evidence/time-to-proof report would not surface "recurrences without an owner", so this stall stays invisible.

Proposal: add first_owner_utc / time_to_first_owner_ms and recurrence_count_at_first_owner to the same per-issue report, and flag open issues with >=3 occurrences and no owner. Measurable target: the report flags every open bug with >=3 occurrences and no owner, and median time from 3rd occurrence to first owner is <=1 day over the next 10 such issues. Smallest experiment: compute the two fields read-only from the existing issue store for the 5 open issues with the most occurrences and print them; success if issue-6e2d7b91e7d9 is flagged (>=20 occurrences, 14 days old, no owner) with no manual lookup.
