# Analytics and backup audit

- Session ID: session-4dce134f5fae
- Owner: codex-vps-audit
- Status: audit complete, local backup created

# Findings

Live analytics contained 398122 weapon events, approximately 95% of all
events. The user requested minimal collection and no weapon tracking. The
[privacy specification](../../specs/website/analytics-privacy.md) records the
decision. Code and existing records were unchanged.

The scheduled encrypted MiMITA backup service is absent. The existing root cron
uploads a schema-only PostgreSQL dump to a direct Google Drive remote. Its
latest SQL file contains no table rows. No encrypted Drive remote is configured.
The separate VPS snapshot directory contains small file ZIP archives.
Provider-level snapshots were not verified.

An existing helper created a fresh 8261934-byte local archive under
`/root/mimita-db-verified-backups`. Archive listing confirmed table data for
users, analytics and game stats. No restore rehearsal or Drive upload occurred.

# Decision record

- The user considers weapon tracking intrusive and wants minimal collection.
- Deleting historical data was rejected because retention and deletion scope
  have not been decided.
- Removing the legacy checkout was rejected because it serves the live site.
- The chosen approach records the privacy decision and preserves the live site.
- Why this option: it avoids losing account data while exposing the backup gap.
- Falsifiable check: verify the new archive lists account table data and reject
  new weapon events after a future reviewed implementation.

# Verification

Live SSH checked backup timers, cron indicators, Drive listings, archive
structure, service paths and aggregate event counts. Existing site and database
services were left running. The isolated website release and encrypted backup
schedule remain unconfigured. See issues `issue-6ed35f7f4d87` and
`issue-260667351e04` for follow-up evidence.
