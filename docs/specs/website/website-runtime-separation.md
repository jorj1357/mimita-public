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
The package must contain the built index and assets. Verify the nginx worker can
read the index and compare the origin response with the packaged index before
accepting a public-edge response, which may be cached.

## Decision log

- 2026-12-27, context `ctx-533d01ca7fe8`, issue `issue-260667351e04`.
  The user asked to finish the pending privacy and hosting work. The live
  revision predates unrelated website features and schema changes. Use a
  narrowly reviewed bootstrap patch against the live revision to avoid
  activating those unrelated changes. Preserve the old checkout for rollback.
- 2026-12-27, issue `issue-260667351e04`. The initial package omitted the built
  frontend because the source-archive filter excluded `dist`. Restore the
  explicit runtime inclusion and verify nginx origin content before acceptance.

- 2026-12-27, issue `issue-260667351e04`. Release
  `55d63f0618dff8d81013ca958ca2902824127958` is active. The origin index
  matched the package, the public assets and readiness endpoint returned
  HTTP 200, and a labeled crash test was delivered. Preserve the legacy
  checkout while persistent links and rollback still depend on it.

## Routine frontend releases

A frontend-only release builds the frontend from an exact pushed commit.
The website diff from the active source may contain only frontend paths.
The live API, dependencies, environment and persistent links remain unchanged.
Prepare a SHA-named release by hard-linking the immutable active runtime
except its dist directory and manifest. Install the verified new dist in the
new release. Switch the current symlink atomically and verify origin index,
public assets and API readiness. Restore the previous symlink on failure.
Retain the previous release for rollback and enforce the 5 GiB disk floor.

### Decision log

- 2026-12-28, portfolio publication request. Add a guarded frontend-only
  release path that preserves the live API byte-for-byte. The bootstrap
  helper is pinned to initial separation and cannot activate a second release.
  Verify the frontend diff, archive hashes, origin and rollback behavior.

### 2026-12-28 verification

Portfolio release `abcc5b3c8dc6b82f95dc0b7c3e7a538b564a5494` activated
successfully from `55d63f0618dff8d81013ca958ca2902824127958`. The origin and
public index matched the packaged frontend, API readiness passed, and the
previous release remains intact. No API restart or database change occurred.


### 2026-12-28 site sound release decision

Preserve the currently active portfolio frontend and API while overlaying the
site sound owner and its audio consumers. Build from an exact pushed commit,
verify the new frontend and retain the previous release for rollback. This
avoids activating unrelated frontend or API changes in the shared checkout.


### 2026-12-28 portfolio clip release

Advance the guarded frontend release base to the active sound-control release.
Retain the API and previous release. Verify the three supplied clips in the
built frontend and on the live portfolio before accepting the release.

Stage checks the uncompressed archive size plus 16 MiB of working headroom
above the 5 GiB floor. The uploaded archive is already included in disk usage.


### 2026-12-28 portfolio framing release

Advance the frontend release base to the current portfolio clips release.
Keep the API and persistent paths unchanged. The sound switch belongs to the
portfolio header and other routes retain their native audio behavior.

When staging a frontend with identical files, verify the active manifest and
hard-link those files into the new release. Count only newly written bytes
against the disk floor and retain the previous release for rollback.

## Scoped backend releases

A backend-only release may replace the reviewed website API files in a new
release built from the active runtime. Verify the active manifest, the exact
pushed source, and the replacement file hashes. Hard-link unchanged immutable
files without modifying them. Preserve persistent links and the previous release.
Restart only mimita-api after switching the symlink. Verify API and public
readiness and restore the previous symlink and API on failure. Enforce the
5 GiB free-space floor throughout staging and activation.

- 2026-12-28, context ctx-1e3bc28f26fd, issue issue-99d779b91335.
  Deploy the crash-post disable without activating unrelated social or schema
  changes. The live runtime predates those changes and disk headroom is limited.
  Verify the replacement hash, API readiness and rollback target.

Generated article and news JSON in public and dist are writable at startup.
Detach those files from hard links before restarting the API. Verify immutable
entries by hash and retain the generated files as runtime data.

The crash-post disable activated as release 9a468def1f2fad3f3eb7df066b4c95812ebc0a04.
The first attempt rolled back after the public readiness probe received HTTP 403
from the Python HTTP client. Curl returned 200. A subsequent preflight detected
regenerated JSON and stopped before switching. The corrected activation passed
API and public readiness, with the previous release retained for rollback.
