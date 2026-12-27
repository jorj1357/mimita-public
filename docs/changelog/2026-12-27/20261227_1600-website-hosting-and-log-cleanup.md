# Website hosting and log cleanup

- Session ID: session-98beaf56209a
- Owner: codex-website-hosting
- Status: investigation and approved cleanup complete

# Findings

The live analytics table occupied 221192192 bytes including 56958976 bytes
of indexes. It contained 398122 `weapon_used` events. Account data and the
analytics table were preserved. The live website still uses the legacy
monorepo checkout. No website release was activated.

Archived journal vacuuming and verified compression of the rotated syslog
raised available root space from 2.8 GiB to 5.7 GiB. The compressed syslog is
at `/var/log/syslog-archive-20261227.gz`. Active logs and swap were preserved.
Turnserver dominated a 5 MiB sample of the active syslog, so growth remains
an operational risk.

# Decision record

- The user requested minimal website hosting and approved archived-log cleanup.
- Retaining all old journals was rejected because root free space was low.
- Deleting the legacy checkout was rejected because it remains the live rollback.
- The chosen approach preserves persistent data and documents isolated releases
  in [the deployment guide](../../operations/website-agent-deployment.md#decision-log).
- Why this option: it recovers space while retaining the database and rollback.
- Falsifiable check: verify root headroom, archive integrity, and the live
  service paths before any future isolated activation.

# Verification

Live SSH confirmed 5.7 GiB available, 136 MiB of journals, and nginx and
PostgreSQL active. Syslog compression was checked against the original SHA-256.
The website-only activation path remains unvalidated and the current source
range includes excluded SQL migrations. No database or service changes were made.
See `issue-260667351e04` for deployment evidence.
