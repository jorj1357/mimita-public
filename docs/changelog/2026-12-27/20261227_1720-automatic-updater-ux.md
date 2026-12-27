# Automatic updater trust, settings, checks, safe restart and events

- Session ID: work-3e5aa1a82373
- Owner: updater-impl
- Issue: issue-0bff776475f1
- Status: implemented, local proof in progress

## Requested behavior

Implement the automatic update experience: no process means no checks, startup
checks the selected Stable/Unstable channel, launches the last working build
without waiting for the network, auto-downloads according to persisted settings,
shows bounded progress, respects default ASK restart behavior and safe menus,
and keeps signing/verification/staging/activation under the trusted launcher.

## Changes

- `launcher/main.cpp`: added bounded-timeout detailed HTTP GET with ETag and
  Retry-After headers; restricted verification/trust/feed/test flags to
  `--test-root`; removed writable `trusted-key.pem` trust override; production
  trust now comes only from embedded reviewed keys.
- `launcher/updater_stage1.h`: launcher-owned `updater-settings.json`
  (channel, auto-download default on, restart behavior default ask); startup
  asynchronous check and 30-minute jittered/backoff conditional checks with
  ETag/304; fail-closed newest release verification; auto/manual download
  decisions; disk preflight and bounded progress; persisted verified staging
  for next-launch activation; last-good rollback; UTC correlated events and
  bounded reason codes; settings commands from the game.
- `src/update/update-client.{h,cpp}`: parses the new launcher snapshot; default
  ASK offers a safe restart and never closes the game automatically; opt-in
  auto_safe_menu and next_launch behavior; bounded unsafe reason reporting;
  new restart-offered and settings-request command support; improved native
  fallback prompt.
- `src/engine/engine-tick.cpp`: reports exact unsafe reasons (playing,
  multiplayer, map/GUI/Luau unsaved work) with the safety decision.
- `src/luau/luau-script-host.cpp`, `config/luau/capabilities.json`,
  generated Luau API docs/stub, `scripts/apps/update-settings.luau`: narrow
  `update.get_snapshot`, `update.set_preferences`, `update.request`
  capabilities and Luau status/settings presentation; no filesystem/network/
  trust authority.
- `docs/specs/distribution/distribution.md` and
  `docs/operations/distribution/release-publishing.md`: implementation
  contract, event/reason vocabulary, bootstrap, rotation, recovery and
  production key custody guidance.
- `devscripts/quality/prove_update_experience.py`: real-launcher local proof
  with mock GitHub feed, test key, minimal signed archives and mock game.

## Decision record

- Problem and evidence: issue research found zero production trust, local
  trust-file override, unrestricted `--no-verify`, no startup check, no
  auto-download/restart settings, cross-channel sequence comparison, expensive
  non-conditional feed checks, no persisted staging, and missing correlated
  evidence.
- Alternatives considered and rejected: SSE push relay (requires always-on
  service, still needs startup/offline HTTP); live code replacement (Windows
  locks executables/DLLs and multiplayer content must match); Luau inside the
  launcher (duplicates a runtime before installation); signing in GitHub
  (private key must not be in GitHub); default auto-off (breaks seamless
  existing R-UPDATE-AUTO-01 default).
- Chosen option: launcher-owned conditional HTTP checks and installation,
  launcher-owned settings, restart-only release activation, default ASK with
  explicit opt-in auto_safe_menu, and request-only Luau presentation.
- Why: smallest reliable design with no background process and no duplication
  of trust or installation authority.
- Falsifiable check: local proof must show no archive request with auto off,
  auto activation with auto on, stable switch despite lower stable sequence,
  invalid signature fail-closed, rate-limit Retry-After, last-good rollback,
  offline launch and no check events while closed. Mutation checks must cause
  the matching proof failure.
- Rollback: revert these files; existing signed release pipeline and schema are
  unchanged. Settings fall back field-by-field to safe defaults.

## Validation

See evidence file
`docs/evidence/distribution/20261227-update-ux-local-proof.json` and game
deferral evidence; production signing remains unauthorized and unproven.
