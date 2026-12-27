# Analytics privacy

## Intent

Collect as little player information as possible. Keep account creation and
page visit counts. Send opted-in crash diagnostics to the MiMITA Discord crash
channel. Pause gameplay and interface activity tracking.

## Existing owners

- `src/analytics/` creates and uploads game events.
- `website/server/gameAnalytics.js` validates incoming game event names.
- `website/server/analytics.js` stores events and calculates dashboard metrics.
- PostgreSQL owns stored events and account records.

## Required behavior

The game does not enqueue or transmit weapon use, map loads, session starts,
session ends or duration, outfit editor opens, settings opens, or other gameplay
activity analytics. The website rejects these events from older clients without
storing them. Account creation and page visits retain only fields needed for
counts. Account operations and gameplay remain functional.

When a player has explicitly enabled crash reporting, the game may send a
bounded crash summary through the website to the configured Discord webhook.
Existing analytics consent does not authorize Discord delivery. Ask again with
the destination disclosed before enabling it.
The summary contains the build version and a coarse reason or exception code
when known. It excludes usernames, account and session IDs, IP addresses,
paths, memory dumps, and free-form logs. An unclean shutdown is labeled as such.
The website does not insert crash summaries into analytics tables. Delivery
failures are reported by category without logging the payload or webhook URL.
The analytics endpoint may rate-limit requests in memory. Its rate limiter must
not persist IP addresses or request counts to the database.

Run `python deploy/configure-crash-webhook.py` in a local interactive terminal
and paste the Discord webhook URL at the hidden prompt. The helper stages a
root-only file on the VPS. The reviewed website activation must explicitly load
that file into the API process environment and verify delivery. Never include it
in the release archive or print its contents.

Optional analytics must have a specific purpose, collect the minimum fields
needed for that purpose, and respect the player's consent. Changes to the set
of collected events and their retention require a recorded decision. Existing
records are preserved until a separate data-retention decision authorizes a
deletion or aggregation operation.

## Evidence

### R-ANALYTICS-PRIVACY-01

Verify that paused actions produce zero queued or stored events, including from
older clients. Account creation and page visits still increment their counts.
An opted-in crash summary produces one confirmed Discord delivery and zero
analytics rows. A disabled report produces no delivery. Failed delivery emits
a sanitized failure category. Any paused event, personal field, or stored
crash summary fails the check.

## Decision log

- 2026-12-27, context `ctx-b3917c7b30a1`, issue `issue-6ed35f7f4d87`.
  Stop weapon usage analytics. The user considers it unnecessary and intrusive.
  The live database contained 398122 weapon events. The broader list of
  permitted metrics and historical retention period remain open decisions.
- 2026-12-27, issue `issue-6ed35f7f4d87`, context recorded by
  `codex-desktop:privacy-ops-20261227-1615`. Pause gameplay and interface events,
  retain account creation and page visits, and route opted-in crash summaries
  to Discord. Historical retention remains a separate decision.
- 2026-12-27, issue `issue-6ed35f7f4d87`. The user approved a private staff
  crash channel and webhook. Restrict access to moderators and administrators.
  Stage the webhook through a hidden terminal prompt and SSH stdin, keeping the
  credential outside the release archive. Activation requires the website release.
