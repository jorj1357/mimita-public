# Task

- Session ID: session-97cfa6e9a02d
- Owner: crash-summary-plan
- Issue: issue-99d779b91335
- Status: specification proposal recorded for review

# Changes

- Recorded the user report and proposed daily crash summary contract in the issue.
- Inspected the client shutdown marker, website webhook and privacy rules.
- No runtime or production changes were made.

# Decision record

Problem and evidence. The webhook sends only a build, reason and optional exception. An unclean shutdown marker does not establish a crash cause.

- Per-report Discord posts were rejected for the proposal because they provide little context and can flood the channel.
- On-demand-only reporting was rejected as the default because staff would miss unattended trends.

Chosen option. Propose a UTC daily aggregate and an authorized read-only scoped refresh. The decision remains subject to review in issue-99d779b91335.

Why this option. It provides a predictable notification cadence and lets staff investigate individual groups.

Falsifiable check. In staging, reconcile accepted reports to daily counts, verify one automatic post across restart, and verify an authorized refresh produces no extra post.

# Validation

Source inspection only. No build, live Discord delivery or deployment was performed.
