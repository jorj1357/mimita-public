# Release webhook and Discord transport

## Task

- Session: `updater-stage1-impl`
- Issue: `issue-0bff776475f1`

## Changes

- Added `devscripts/release_webhook.py`:
  - GitHub `X-Hub-Signature-256` HMAC verification
  - push-event branch/repository/actor validation
  - durable deduplicated pending-job queue for the unstable push path
  - minimal HTTP listener with secret loaded from environment only
- Added `DiscordWebhookSender` in `devscripts/release_publish.py`:
  - HTTPS-only production webhook POST (loopback HTTP permitted for tests)
  - returns Discord message ID, raises on HTTP/network failure for outbox retry
  - uses only payload content; no credentials logged or persisted
- Added `docs/operations/distribution/release-publishing.md` with exact
  production authorization, secret names, trust-key embedding, relay/builder
  setup, and final production proof requirements.
- Extended webhook/transport tests in
  `devscripts/quality/test_unstable_publish_local.py`.

## Decision record

- Problem: local release sequencing and Discord dedup existed, but no
  HMAC-verified ingress from GitHub push events or production webhook transport
  was implemented.
- Alternatives rejected:
  1. Put webhook/Discord secrets in repository config. Rejected: exposes
     credentials and violates the trust model.
  2. Let clients or the launcher call Discord directly. Rejected: credentials
     must never reach players and publication must be server-side.
  3. Use a GitHub-hosted compile workflow as the builder. Rejected: bypasses
     the root dev-loop build authority.
- Chosen: secret-free repo code with environment-injected relay/builder
  secrets, durable deduplicated push jobs, and outbox-based Discord delivery.
- Falsifiable check: invalid signature returns 401, unauthorized actor 403,
  duplicate delivery stores one job, and a webhook POST sends exactly one
  message.

## Verification

- `python -m unittest devscripts.quality.test_unstable_publish_local -v`:
  5 tests passed.
- Real installed Windows A → B, failed C → rollback B, offline B, J/K,
  direct-launch handoff, audio load, and texture screenshot proof remain in
  `docs/evidence/distribution/20261221-real-installed-proof.json` and companion
  evidence files.

## Remaining production blockers

- Production GitHub Releases API publisher and relay deployment.
- Automatic exact-commit release build action in the root dev-loop.
- Embedding production trusted key / resolving production GitHub feed in the
  normal player launcher.
- Production webhook/signing/Discord secrets and explicit public rollout
  authorization.
- Live multiplayer-session and unsaved-editor restart deferral proof.
