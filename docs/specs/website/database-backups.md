# MiMITA database backups

## Purpose and owners

The VPS makes a full PostgreSQL archive of the website database each day.
`website/server/backup-database.mjs` creates and checks the archive.
`deploy/mimita-database-backup.sh` schedules the upload through systemd and
verifies the encrypted copy. PostgreSQL remains the live data owner.
`deploy/configure-mimita-backup.py` provisions the encrypted remote from keys
supplied through standard input.

## Required behavior

Verify the Google Drive account is `contact@ravgrowth.com` using the Drive
account endpoint before uploading. Require the root-owned encrypted rclone
remote backed by that Drive account. Keep the encryption recovery key in a
separate credential store accessible to the operator. Never print credentials.

Create a full archive including table data in the private local backup directory.
Check its format and required table data. Upload through the encrypted remote,
then compare the downloaded copy with the local archive. Mark success only after
verification. Preserve existing backups on any failure and on success. Retention
deletion requires a separate decision. A restore rehearsal uses an isolated
database and is recorded separately from archive verification.

## Evidence

`R-MIMITA-DB-BACKUP-01` requires a recent success marker, a readable archive
with account table data, and a matching decrypted remote copy. Wrong account,
missing key, insufficient disk, invalid archive, or upload mismatch must fail
without deleting backups. Never log credentials or account rows.

## Decision log

- 2026-12-27, context `ctx-10a9cc7a3edd`. The user requested automatic database
  uploads to the specified Drive account. Use encrypted copies and retain
  existing backups until a retention policy is explicitly approved.
