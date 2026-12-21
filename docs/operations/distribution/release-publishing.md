# Unstable release publishing — production setup and authorization

This document is the setup guide and exact authorization boundary for the
MiMITA Stable/Unstable launcher updater. Nothing here authorizes public
publication, credential creation, or repository configuration changes by itself.

## Implemented locally (no production authorization required)

- `devscripts/package-release.py`: signed, inventoried Stable/Unstable archive.
- `devscripts/release_manifest.py`: canonical ECDSA P-256 manifest signing and
  verification; only `signing.signature` is excluded from signed bytes.
- `devscripts/release_publish.py`: transactional channel sequence lease,
  draft/publish visibility, recovery, durable Discord outbox, Discord HTTP
  transport.
- `devscripts/unstable_publish_local.py`: local exact-commit `git archive`
  extraction, authorized push validation, pinned build-identity verification,
  package/sign/publish, status evidence.
- `devscripts/release_webhook.py`: HMAC-verified GitHub push webhook receiver
  with body-size limit, allowlisted actor/branch/repository checks, and a
  durable deduplicated job queue.
- `devscripts/github_release_client.py`: GitHub Releases REST client for draft
  creation, archive/manifest upload, size/SHA-256 verification, prerelease
  publication, asset download, and draft cleanup on failure.
- `devscripts/release_builder.py`: package/sign/publish from a clean exact-commit
  tree, verify uploaded assets, publish the `unstable-<full-sha>` prerelease,
  enqueue/deliver one Discord announcement, delete drafts and record failure
  evidence without advancing the channel sequence.
- `devscripts/dev_loop/release_build.py` + root dev-loop `release-build` action:
  validates an approved coordination build request, clean exact-commit checkout,
  webhook event signature/actor/repository, and production env; queues the game
  build in the root dev-loop; after game DLL success builds the launcher through
  the root dev-loop, packages/signs/uploads/verifies/publishes, delivers the
  Discord outbox, and updates coordination/evidence. Failed builds never advance
  the channel or notify Discord.
- `devscripts/release_service.py`: builder worker that claims one verified
  webhook job at a time, optionally fast-forwards a clean builder checkout to
  the exact pushed commit (`--sync-checkout`), files an auto-approved build
  request, and submits the root dev-loop `release-build` request.
- `launcher/updater_stage1.h` + `launcher/main.cpp`: production GitHub Releases
  feed resolver for Stable/Unstable with signed-manifest verification, archive
  size/hash verification, staging, rollback, offline startup, and embedded
  trusted-key selection by `signing.key_id`.
- `devscripts/embed-trusted-key.py`: emits `launcher/trusted_keys.generated.h`
  from reviewed public keys only (placeholder currently empty).
- `devscripts/provision-release-key.py`: generates P-256 keypairs outside the
  repository, records reviewed public keys in
  `config/distribution/trusted-keys.json`, and validates trust configs.
- Local exact-commit publisher tests plus GitHub HTTP mock, webhook→builder,
  duplicate delivery, draft cleanup, interruption recovery, role-ping Discord
  delivery, and failure-isolation tests in
  `devscripts/quality/test_release_production_integration.py`.
- `devscripts/quality/prove_launcher_github_feed.py`: real installed launcher +
  game proof of the production GitHub Releases resolver path against a local
  mock GitHub API and test signing key; evidence
  `docs/evidence/distribution/20261221-production-feed-resolver-proof.json`.
- `devscripts/quality/prove_restart_deferral.py`: real isolated game proof of
  restart deferral in a live multiplayer session and an unsaved map editor
  session, plus restart request after returning to main menu from multiplayer;
  evidence `docs/evidence/distribution/20261221-restart-deferral-proof.json`.
- Root dev-loop exact-commit `release-build` action loaded in the restarted
  daemon (script hash `a86408899037f834a608bb9a0d325148412050193ba2ea35a189677e769698c8`);
  live daemon rejects unknown/unapproved requests before any build starts.

## Not authorized / blocked on production rollout

- Generating and storing the production release signing key on the build host.
- Adding the production public key to `config/distribution/trusted-keys.json`,
  regenerating `launcher/trusted_keys.generated.h`, and deploying the new
  launcher build.
- GitHub branch protection, webhook configuration, and release token creation.
- Deploying the HTTPS webhook relay, queue directory, and builder worker.
- Configuring production Discord webhook URL and role ID.
- Pushing the shared checkout to `origin unstable` or publishing any public
  `unstable-<full-sha>` prerelease.

## Deployment architecture (short setup guide)

```text
git push origin unstable
        │
        ▼  HTTPS POST (push event, HMAC)
release_webhook.py  ──►  queue/pending/*.json
                              │
                              ▼
                       release_service.py --sync-checkout
                              │  validates clean exact commit + actor allowlist
                              │  files auto-approved build request
                              ▼
                 root dev-loop `release-build` action
                   ├─ game DLL exact-commit build (root build authority)
                   ├─ launcher build (root build authority)
                   ├─ package + sign + GitHub draft upload/verify
                   ├─ publish prerelease unstable-<full-sha>
                   └─ durable Discord outbox → one role-ping message
```

### 1. Release signing trust

```powershell
# On the build host, outside the repository. Never commit/print the private key.
python devscripts/provision-release-key.py generate `
  --key-id prod-2026-12 `
  --private-key C:\ProgramData\MiMITA-Secrets\release-signing-key.pem `
  --public-key  C:\ProgramData\MiMITA-Secrets\release-signing-key.pub.pem

# Review and commit only the public key map.
python devscripts/provision-release-key.py trust `
  --key-id prod-2026-12 `
  --public-key C:\ProgramData\MiMITA-Secrets\release-signing-key.pub.pem
python devscripts/provision-release-key.py check

# Regenerate the embedded public-key header and build/deploy the launcher
# through the root dev-loop launcher-build action.
python devscripts/embed-trusted-key.py --output launcher/trusted_keys.generated.h
```

Store the private key in the approved Windows secret store/HSM location; the
builder reads its path from `MIMITA_RELEASE_SIGNING_KEY_FILE`. The path must be
outside the repository. The launcher selects the embedded public key by
`manifest.signing.key_id`; an unknown key id is rejected.

### 2. Environment configuration

All secrets are environment variables on the server/build host only. Do not
commit values or log them. Example names only:
`docs/operations/distribution/release-deployment.env.example`.

Required on the builder / root dev-loop host:

| Variable | Meaning |
| --- | --- |
| `MIMITA_RELEASE_REPOSITORY` | `jorj1357/mimita-public` |
| `MIMITA_RELEASE_ALLOWED_ACTORS` | comma-separated GitHub login allowlist |
| `MIMITA_RELEASE_GITHUB_TOKEN` | fine-grained token: contents/releases write on the repo |
| `MIMITA_RELEASE_KEY_ID` | key id matching the reviewed public key |
| `MIMITA_RELEASE_SIGNING_KEY_FILE` | path to P-256 private PEM outside the repo |
| `MIMITA_RELEASE_DISCORD_WEBHOOK_URL` | release-channel webhook URL |
| `MIMITA_RELEASE_DISCORD_ROLE_ID` | role ID pinged in the announcement |
| `MIMITA_RELEASE_WEBHOOK_SECRET` | random HMAC secret shared with GitHub webhook |
| `MIMITA_RELEASE_STATE_DB` | optional SQLite path (default `.dev/release-state/release-state.sqlite`) |

### 3. Webhook receiver (behind HTTPS termination)

Configure the GitHub repository webhook for push events to the relay host only;
the reverse proxy should terminate HTTPS, enforce request-size limits, and not
log headers/bodies (signatures/body are sensitive). Run:

```powershell
$env:MIMITA_RELEASE_WEBHOOK_SECRET = '<from secret store>'
python devscripts/release_webhook.py `
  --host 127.0.0.1 --port 8787 `
  --queue C:\MiMITA-Relay\queue `
  --repository jorj1357/mimita-public `
  --allowed-actor <authorized-login>
```

The receiver verifies `X-Hub-Signature-256`, rejects invalid signatures (401),
unauthorized actors/refs/repo (403), and non-push events (202 ignored), and
deduplicates `(delivery_id, commit)` queue entries.

### 4. Builder worker (claims verified jobs)

Run on the clean builder checkout checked out at the pushed commit (or pass
`--sync-checkout` to fast-forward only when the tree is clean):

```powershell
python devscripts/release_service.py `
  --queue C:\MiMITA-Relay\queue `
  --repo C:\mimita-builder `
  --state-root C:\MiMITA-Relay\state `
  --sync-checkout --poll-seconds 5
```

`--once` is available for one-shot testing. The worker refuses dirty or wrong
checkouts, creates an auto-approved coordination build request, and asks the
root dev-loop for `--request release-build`. The root dev-loop `release-build`
action must be reachable in the builder checkout (restart the root dev-loop
after deploying the new `devscripts/dev-loop.py`).

### 5. Failure, recovery, and duplicate guarantees

- A failed game build, launcher build, packaging, upload, verification, or
  publish deletes the GitHub draft, aborts the pending lease without advancing
  `channel_sequence`, records job failure evidence, and sends no Discord
  message. The previous published release stays available.
- `recover_github_publications` (called by the root `release-build` action
  before new work) inspects expired leases: missing/draft releases are removed
  or aborted; already-published verified releases matching the pending sequence
  are finalized once; mismatches/missing manifest/archive verification fail
  closed.
- Duplicate webhook deliveries are not re-queued; duplicate publication returns
  already-published without a second Discord outbox row/message. Discord send
  failures leave the outbox row pending with bounded retries.
- The launcher rejects drafts/wrong channels/unsigned manifests/untrusted
  `key_id`/wrong archive size or hash and keeps the last verified build
  launchable offline.

### 6. Credentials/permissions request (exact minimum)

Before any public publication, obtain explicit authorization and:
1. a production ECDSA P-256 keypair created on the build host/HSM (public key
   committed for review; private key referenced only by secret-store path);
2. a fine-grained GitHub token scoped to `jorj1357/mimita-public` with
   Contents: Read/Write and Releases: Read/Write only;
3. a random GitHub webhook secret and repository webhook pointing at the
   approved relay host, push events only, with a protected `unstable` branch and
   the authorized actor login allowlist;
4. the Discord release-channel webhook URL and role ID;
5. the approved Windows relay/builder host and service account;
6. approval for the first public push to `unstable` and `unstable-<sha>`
   prerelease publication.

## Final production proof required after authorization

One actual push to `origin unstable` must produce and be recorded with run IDs,
generation/build attempt ID, commit SHA, archive/manifest SHA-256, release URL,
and Discord message ID:

- webhook delivery ID, HMAC accepted, and authorized commit SHA;
- root dev-loop exact-commit build attempt + published game generation and
  launcher artifact;
- signed manifest/archive uploaded, verified, and published as GitHub
  prerelease `unstable-<full-sha>`;
- exactly one Discord role-ping announcement (retry-safe, no draft/failure
  message);
- a separate installed previous-build Windows client using the production
  launcher/feed discovering the release, prompting J/K, updating to the new
  commit/assets, preserving user data, and confirming rollback/failure isolation.
