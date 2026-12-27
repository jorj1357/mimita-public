# Website runtime separation

## Intent and owners

The first isolated website release preserves the live website's behavior and
persistent data while applying the approved analytics privacy change.
`deploy/website_bootstrap.py` builds the release from the exact live Git
revision and a reviewed, website-only patch. The existing release preflight
continues to govern ordinary releases. No game files or migrations are deployed.

## Release contract

The base must match the live checkout's clean tracked state. The patch may
change only its explicit allowlist. Build the frontend from those exact inputs.
Package the API, built frontend, package lock and manifest. Install production
dependencies on Linux. Link the existing environment, avatars and article
directory. Keep the legacy checkout intact for rollback.

Disable automatic migrations in the bootstrap API. Verify database readiness
with a read-only query. Activate the release through a stable symlink, restart
only the website API, and reload nginx after validating its configuration.
Restore the previous PM2 and nginx configuration on failed readiness.

The optional crash credential is read from the root-only staged file. It never
enters the archive or manifest. Without it, crash delivery remains disabled
and reports an unavailable status.

## Evidence

Require a matching manifest, no paths outside the website runtime, a clean
frontend build, API and nginx health, an invalid-login 401, unchanged persistent
paths, and sufficient disk headroom. Crash delivery needs a separate confirmed
Discord post. Failed activation must restore the prior service and nginx root.

## Decision log

- 2026-12-27, context `ctx-533d01ca7fe8`, issue `issue-260667351e04`.
  The user asked to finish the pending privacy and hosting work. The live
  revision predates unrelated website features and schema changes. Use a
  narrowly reviewed bootstrap patch against the live revision to avoid
  activating those unrelated changes. Preserve the old checkout for rollback.
