# Stage 1 updater release pipeline and local mock publication

## Task

- Session: updater-stage1
- Issue: `issue-0bff776475f1`
- Context: `issue-109f3f65aecd` main-menu status request; approved Stage 1 plan.

## Changes

- Extended `devscripts/package-release.py` for Stable and Unstable releases,
  signed release manifests, explicit runtime allowlists, package-local game DLL
  manifest, and archive/file SHA-256 inventories.
- Added `devscripts/release_manifest.py` with the canonical signed-byte
  contract (only `signing.signature` excluded), ECDSA P-256/SHA-256 signing and
  verification, manifest hashing, and shape validation.
- Added `devscripts/release_inventory.py` for runtime-file collection, excluded
  user/credential/development data, LFS-pointer rejection, unsafe-path
  rejection, required-file checks, and referenced-asset checks.
- Added `devscripts/release_publish.py` local publication mock with SQLite
  transactional channel-sequence leases, draft/published visibility, recovery
  of interrupted publications, durable Discord outbox with retry/dedup, and
  developer failure evidence recording.
- Added `devscripts/quality/test_release_pipeline.py` with 22 local tests.
- Updated `docs/specs/distribution/distribution.md` with the Stage 1 contract:
  canonical signed bytes, transactional sequence/recovery, startup handshake
  and bounded rollback, Discord retry/dedup, launcher handoff restriction,
  main-menu status/animation contract, Stage 2 differential-download
  readiness, and proof events.
- Added `docs/operations/distribution/windows-code-signing.md` separating
  Authenticode options from manifest signing; Azure is not required.
- Recorded local mock evidence in
  `docs/evidence/distribution/20261220-stage1-local-mock.json`.

## Decision record

- Problem: the existing packager and launcher release path cannot identify
  immutable unstable builds, authenticate manifests, order publications, or
  recover interrupted publication without exposing unverified builds.
- Options considered:
  1. Use GitHub's `latest` release and a ZIP hash from the same release JSON.
     Rejected: no publisher authentication, no channel separation, and an
     unverified upload could become visible.
  2. Mutate a branch pointer before uploading assets. Rejected: players could
     resolve an incomplete or failed build.
  3. Reserve a per-channel sequence under a durable lease, sign the manifest
     with that sequence, publish only a verified draft, and finalize the
     sequence plus Discord outbox transactionally. Chosen: failed or
     interrupted work never advances the visible channel, and retries remain
     idempotent.
- Falsifiable check: `python -m unittest devscripts.quality.test_release_pipeline -v`
  must pass, including tamper/wrong-signer rejection, draft invisibility,
  upload failure preserving the previous release, recovery finalizing once,
  and duplicate Discord delivery sending once.

## Verification

- `python -m unittest devscripts.quality.test_release_pipeline -v`:
  22 tests passed.
- Local mock A/B run produced two sequenced releases with changed MP3, added
  texture, and removed unused asset; evidence hashes are recorded in
  `docs/evidence/distribution/20261220-stage1-local-mock.json`.
- This is local mock evidence only. No real Windows dev-loop build, compiled
  launcher/game change, installed runtime proof, or production publication was
  run.

## Remaining

- Extend the root dev-loop with approved exact-commit release builds and a
  launcher build target.
- Implement and compile launcher channel resolution, signed verification,
  staging, startup handshake/rollback, direct-launch handoff, and J/K IPC.
- Implement game main-menu status, client-tick outline helper, safe-restart
  gate, shared user data, and runtime asset-load diagnostics.
- Wire the production webhook relay, signing key, GitHub release publication,
  and Discord notification only after authorization.
