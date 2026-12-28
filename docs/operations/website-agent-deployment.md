# Website-only deployment for authenticated agents

This document records the standing authorization and current release workflow.

## How hosting works

The browser connects to nginx over HTTPS. nginx serves the built files in
`website/dist/` and forwards `/api` requests to the Node website process managed
by PM2. The API connects to PostgreSQL for accounts and other persistent data.
The game runs on players' machines. The VPS also runs separate room discovery
and relay services, which have their own deployment and operating procedures.

For a website release, build the frontend locally from the reviewed commit.
The website runtime needs the built frontend, API code, production Node
dependencies, and its existing environment and persistent content. It does not
need the game source, game assets, a Git checkout, or development tools.
Keep secrets, uploads, and admin-authored content on persistent paths outside
individual releases. PostgreSQL data stays with PostgreSQL.

The current live website still runs from the old monorepo directory. The
one-time separation described below remains to be implemented and verified.
The local packager already restricts source archives to website paths, but
its archive contains tracked website source and still needs a frontend build
and a validated activation procedure before it can serve as a runtime release.

## Decision log

- 2026-12-27, context `ctx-37df5ad48d95`, issue `issue-260667351e04`.
  Keep game code off future website releases and minimize the deployed runtime.
  The user requested a simpler hosting setup. Preserve the existing live
  checkout for rollback until an isolated website release has passed readiness
  checks. Package only the website runtime and keep persistent data separate.

The initial separation uses the pinned bootstrap procedure in
`docs/specs/website/website-runtime-separation.md`. The ordinary release
preflight continues to reject migrations and non-website changes.

**Audience:** authenticated AI agents and the website operator.

**Does not:** authorize database/schema/data changes, secret or permission
changes, deletion of production data/backups, DNS/billing changes, or changes to
services outside the website and its explicitly listed safeguards.

## Standing authority

On 2026-11-22 the user authorized AI agents with working GitHub and
`ssh mimita-vps` access to fix, validate, commit, push, and deploy routine
website work without asking for approval on each release. This permission is
recorded in `AGENTS.md` and issue `issue-260667351e04`. It applies to the
currently checked-out shared branch; agents must not make another branch or
checkout for the work.

The authorization covers the website UI/API and the following website-owned
availability safeguards:

- `website/` except local dependencies and runtime secrets;
- `content/articles/` when the commit intentionally changes tracked site
  content;
- `deploy/mimita-postgres-watchdog.sh` and its service/timer;
- `deploy/vps_storage_config.py` and `deploy/journald-mimita-storage.conf`;
- `deploy/nginx-mimita-site.conf` when its website root or website routes need
  an intentional change.

It does not cover game source/assets, the room coordinator, Coturn service
restarts, PostgreSQL schema or data, account permissions, database backup
retention, secrets, or unrelated services. A dependency-lock change requires
staged install and validation before activation. Stop and request a separate
human decision whenever the task crosses those boundaries, remote authentication
fails, production state is ambiguous, or the database/filesystem recovery floor
would be threatened.

## Release invariants

- Work from the active shared checkout and current branch. Do not use a
  floating branch name as release identity.
- Commit and push the reviewed website change first. Record the full commit SHA
  and confirm that the same SHA is available from the authoritative GitHub
  remote.
- **Never pull or check out the monorepo on the live website runtime.** The
  historical `/root/mimita-site` clone contains game source and is not a
  website release. Package only the allowlisted site files from the exact
  pushed commit; never send the rest of the repository to the VPS.
- Exclude `.env`, SSH keys, database URLs/passwords, `node_modules`, local
  backups, logs, and unrelated untracked files from every package. Use the
  VPS's existing environment and persistent user-data paths; never replace
  them with local copies.
- Verify the release manifest and archive entries against the allowlist before
  transfer. Preserve the previous working release and keep an immutable
  rollback copy of every file that activation may replace.
- Measure `/` before and after. PostgreSQL must retain at least the documented
  5 GiB free-space floor. If the release's staging/backup size could cross that
  floor, stop before transfer.
- Do not remove or overwrite untracked files, uploaded avatars, site-authored
  articles, `.env`, backups, database files, or snapshots. Resolve a collision
  by excluding/preserving the existing data or stop; never reset the VPS clone.
- Activate the new release atomically, restart only `mimita-api`, and reload
  nginx only if the frontend document root/config changed. On failed readiness,
  restore the prior release and verify recovery before ending the task.
- Record source tests, deployed commit, package manifest/hash, service action,
  post-deploy checks, rollback evidence, and any human account-flow review as
  separate claims in the issue and changelog.

## Local validation and release identity

For server/API changes, run the focused website tests from `website/`:

```powershell
npm test
```

For frontend changes, also run:

```powershell
npm run build
```

For website-storage helper changes, run:

```powershell
python -m unittest deploy.test_vps_storage_config
```

Inspect the final staged diff and ensure all changed production paths are in
the allowlist. Commit only those paths, push the active branch, and confirm
with `git ls-remote` that the pushed SHA matches. The release archive must be
generated from that exact SHA; frontend `dist/` must be built from the same
commit. Do not deploy files from an uncommitted working tree.

## Release packager

`deploy/website_release.py` performs the mechanical preflight without touching
production. From the repository root:

```powershell
python -m deploy.website_release validate --from <deployed-sha> --to <release-sha>
python -m deploy.website_release package --from <deployed-sha> --to <release-sha> --branch <active-branch>
python -m deploy.website_release verify --archive .dev/website-releases/website-<sha12>.tar.gz --manifest .dev/website-releases/website-<sha12>.manifest.json
```

`package` refuses any diff outside the website allowlist, refuses
`website/server/migrations/` because database changes require separate
approval, requires the release SHA to be reachable from the pushed branch,
runs `npm test` and `npm run build` unless `--skip-checks` is explicitly
recorded, and writes a content-addressed archive and manifest under
`.dev/website-releases/`. It does not connect to the VPS. A package is valid
only when the archive digest, commit SHA, and manifest entries all match the
pushed commit.

## One-time runtime separation

Build the initial package with
`python -m deploy.website_bootstrap --source <pushed-sha> --branch <branch>`.
The pinned live base and reviewed patch isolate the privacy changes from
unrelated features and migrations. Transfer the archive, manifest and exact
committed activation helper to a root-only staging directory. Run the helper's
`stage` action with the source and archive digest, then its `activate` action.
Activation checks the live revision, persistent paths, disk floor and PM2 state,
and restores the previous API and nginx configuration if readiness fails.
Record the manifest and readiness results. Never transfer credentials in the
archive. The crash webhook can be staged through the separate hidden prompt.

The initial live PM2 process ran from `/root/mimita-site/website`, with nginx
serving its built frontend. That monorepo contains tracked game sources and
untracked production content. Do not update it with `git pull` or clean it
as part of a routine website release.

The separated runtime lives under `/root/mimita-site-live`. Its environment
and article links still refer to the legacy checkout, and uploads retain
their existing path. Preserve the legacy checkout for rollback and these
dependencies until a separate migration is authorized and verified.

Use a stable `current` symlink for the active release. Configure nginx to serve
`/root/mimita-site-live/current/website/dist` and PM2 to start
`/root/mimita-site-live/current/website/server/server.js` with that website directory
as its working directory. Preserve the existing TLS, proxy routes, environment,
avatar data, article data, and PM2 startup behavior. Validate the new release
before switching `current`; save the prior symlink target and nginx/PM2 state
for rollback. This one-time switch is a website deployment covered by the
standing authorization, provided every persistent path is identified and the
rollback is executable.

Future releases go in a new SHA-named directory and replace only the `current`
symlink after validation. They never alter the old monorepo checkout or send
game source to the VPS.

## Initial separation result

The active release is `55d63f0618dff8d81013ca958ca2902824127958`, with archive
SHA-256 `3998b62b4f584b93127dfac0fcbcdd8851f5c9fc4e565bba8c8958ed851e961d`.
The activation helper at `113989c099de8caf49915c4dde7b3eb018ece2e4` waits for
nginx workers to serve the packaged index. The VPS reported the new PM2
working directory and nginx root, and the origin index matched the package.
The public homepage, JS, CSS and readiness endpoint returned HTTP 200.
A labeled crash test was accepted after Discord delivery; sampled paused
gameplay events were rejected. Earlier failed activations were rolled back.
No legacy checkout or historical analytics rows were deleted.

## Post-deploy proof

After activation verify all of the following from the public site and VPS:

- the deployed manifest and SHA match the pushed release;
- `mimita-api` is online and nginx is active;
- `/` returns HTTP 200;
- `/api/health/ready` returns HTTP 200 and PostgreSQL accepts queries;
- one invalid-credentials sign-in returns HTTP 401 (this creates one failed
  login/analytics event and proves route/database reachability; it does not
  prove a real account login);
- recent API/nginx logs show no startup or request errors;
- available disk remains above the PostgreSQL start floor.

For the database-outage report, install the tracked watchdog only after
verifying the exact service files and active timer. Apply the tracked journald
retention rule through its guarded helper. Coturn configuration may have its
verbose directive removed through the tracked helper, but do not restart Coturn
while relay use is present or unverified; that service is outside a normal
website deploy. Keep the exact database stop cause labeled unknown unless
PostgreSQL evidence establishes it.

## Email monitor access

Create the five HTTPS monitors and down/up emails in UptimeRobot as specified
in `docs/operations/website-operations.md`. Use the authenticated browser
session or an API credential from the operator's password manager; never ask
for or write credentials into chat, files, shell history, or logs. If the
account is not signed in, finish local/deployment work that does not require
UptimeRobot, then hand the browser to the user for sign-in. Do not claim alerts
are configured until a forced down check and recovery both generate the
expected emails.

## Portfolio frontend release

The portfolio release used `python -m deploy.website_frontend_release build
--source <pushed-sha> --branch <branch>`. Its pinned baseline preserves the
live API and reconstructs the bootstrap frontend with the portfolio files.
Transfer the verified archive, manifest and exact committed helper into a
root-only incoming directory. Run the helper's `stage` and `activate`
actions with the source SHA and the archive digest. Activation checks the
origin, public frontend and API readiness and restores the prior symlink on
failure. The prior release remains available for rollback.

Release `abcc5b3c8dc6b82f95dc0b7c3e7a538b564a5494` is active. The frontend
archive SHA-256 is
`7590a7b4b49a895d27ddc48a3c6ace72b5e5e24f3ccc75bba68c6d9958c4feee`.
The previous release was `55d63f0618dff8d81013ca958ca2902824127958`.
The public portfolio and readiness endpoint returned 200. Edge mobile
emulation at 390x844 and desktop at 1440x900 verified muted startup,
unmute/playback, exclusive audio and mute for all three audio-bearing clips.
Four clips still need original audio sources.
