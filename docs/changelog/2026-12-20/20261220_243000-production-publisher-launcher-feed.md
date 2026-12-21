# Production publisher and launcher feed wiring

## Task

- Session: `updater-prod`
- Issue: `issue-0bff776475f1`

## Changes

- Added `devscripts/github_release_client.py` (GitHub draft/upload/verify/publish/delete).
- Added `devscripts/release_builder.py` connecting webhook jobs to exact-commit
  tree extraction, packaging/signing, GitHub publication, failure cleanup, and
  Discord outbox delivery.
- Added GitHub Releases feed resolution to `launcher/updater_stage1.h` for
  Stable/Unstable with signed manifest filtering and archive URL resolution.
- Added production launcher path wiring: when a trusted public key is embedded
  or present at `launcher/trusted-key.pem`, normal non-tray launch uses the
  managed updater with `jorj1357/mimita-public`.
- Added `devscripts/embed-trusted-key.py` and placeholder
  `launcher/trusted_keys.generated.h` for public-key embedding (no production
  key committed).
- Extended tests for webhook HMAC/dedup, Discord transport, GitHub draft
  publish, upload failure cleanup, and duplicate delivery.
- Updated `docs/operations/distribution/release-publishing.md`.

## Decision record

- Problem: local updater proof passed, but production feed resolution, GitHub
  publication client, and push→builder→publish wiring were absent.
- Alternatives rejected:
  1. Build in GitHub-hosted CI. Rejected: bypasses root dev-loop authority.
  2. Read production public keys from a mutable file fetched at runtime.
     Rejected: trust anchor must be embedded in the launcher build.
  3. Publish release before all assets verified. Rejected: failed uploads must
     never replace the last working release; builder uses drafts and deletes
     them on failure.
- Chosen: clean-checkout exact-commit build adapter, draft GitHub release with
  verified assets, signed manifest with transaction sequence, and server-side
  Discord outbox.
- Falsifiable check: upload failure leaves no published release, sequence 0,
  no Discord call; valid job publishes one prerelease and one Discord message;
  duplicate webhook stores one job; local launcher mock proof still passes.

## Verification

- `python -m unittest devscripts.quality.test_unstable_publish_local -v`:
  7 tests passed (webhook HMAC/dedup, Discord transport, GitHub publish/failure).
- Launcher build via root dev-loop request `build-request-e612538a474c`:
  `.dev/launcher-builds/2026-12-21T04-38-26.072Z/MimitaLauncher.exe`
  SHA-256 `891901ba57e13a0795ff2f7d9030c2f8e9e572d95aec3e27bd5df3a16351ed64`.
- Local launcher mock proof re-passed all 8 steps with the new launcher.
- Real installed proof evidence remains under
  `docs/evidence/distribution/20261221-real-*`.

## Remaining

- Exact-commit release build control action in root dev-loop was completed in
  the concurrent production integration pass documented in
  `docs/changelog/2026-12-21/20261221_051500-production-updater-local-proofs.md`;
  `devscripts/dev_loop/release_build.py` was restored to the full compatible API
  and all 41 release/production/provisioning tests pass.
- Webhook relay/builder deployment, production signing key/public key embedding,
  GitHub/Discord secrets, and public unstable release authorization remain
  blocked on production credentials.
- Live multiplayer/unsaved-editor restart deferral was proven in
  `docs/evidence/distribution/20261221-restart-deferral-proof.json`.
- Actual production push → publish → separate client proof remains blocked on
  authorization.
