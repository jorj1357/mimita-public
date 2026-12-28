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

## Luau updater UI integration and failure-retry iteration (later 2026-12-27)

- Added `src/luau/updater-ui-script.generated.h` (embedded from
  `scripts/apps/update-settings.luau`), a dedicated updater UI client runtime
  (`LuauScriptHost::updaterUiTick`), automatic open on prompt/settings request,
  and settings-menu Extra tab entry (`UpdateClient::openSettingsUi`).
- Luau `update.get_snapshot` now exposes `ui_open`/`luau_active`;
  `update.ui_report` reports bounded rendering phases and `distribution.ui.reported`;
  preference/action capabilities emit `distribution.ui.action`.
- Native prompt yields while the live Luau app reports the current state and
  resumes as fallback if the script does not report.
- Launcher failure retry: respond to short/truncated downloads by checking
  Content-Length, clean temporary archive/part files on size/hash failure, and
  clear the selected channel ETag cache after failed verification/staging so
  retries do not become permanent 304 responses.
- Added `devscripts/quality/prove_update_ui.py` and expanded
  `prove_update_experience.py` with corrupt-archive, interrupted-download,
  disk-full preflight and retry/recovery steps.
- Added `devscripts/quality/update_mutation_patches.py` with five isolated
  mutation patches (signature bypass, wrong channel, ignore auto-download,
  invalid rollback, unsafe restart).

Validation status: the shared game-DLL build for the Luau/UI changes was still
running in the root dev-loop when this session ended; launcher rebuild, Luau UI
runtime proof, failure proof and mutation executions were NOT completed. Do
not treat the Luau/failure/mutation areas as passed.

### Final status for this session

- PASS: Luau updater UI runtime proof on game generation 1661, run 20261227_183921, journal logs/2026-12-27/20261227_183921/client-01/events.jsonl, evidence docs/evidence/distribution/20261227-luau-update-ui-proof.json. Banner and settings opened phases reported; real mouse click on the Luau auto-download button submitted set_settings auto_download=false and emitted distribution.ui.action; restart remained deferred with zero requests.
- BLOCKED/UNPROVEN: launcher rebuild after truncated-download/cache-retry edits (shared dev-loop occupied by another long build); expanded corrupt/interrupted/disk-full failure proof not executed; all five mutation executions not run (patches prepared). Issue remains open.

### Final continuation 2026-12-27 (failure/combined/GUI)

- PASS failure/retry proof: `docs/evidence/distribution/20261227-update-ux-local-proof-final.json` with launcher 18-52 (sha256 a07da174...). Corrupt archive, interrupted download, disk-full preflight, retries, invalid signature, channel switch, rollback, offline, no-process all pass.
- PASS combined real launcher -> real game -> Luau proof: `docs/evidence/distribution/20261227-combined-launcher-game-luau-proof.json`; session session-103470078-17248-1, A unstable-111... -> B unstable-222..., game journal ui.reported banner_shown + restart_requested safe_menu_auto joined by launcher_session_id, B launched, rc 0.
- PASS Dev Loop Release Publishing GUI proof: `docs/evidence/distribution/20261227-release-publishing-gui-proof.json`; runs 20261227_194621_16664 passed, 20261227_194631_24296 failed upload_verify safely, 20261227_194638_29360 Retry passed; all 8 stages completed; scripts/apps/update-settings.luau and assets packaged; events `.dev/release-publishing/events.jsonl`.
- Added GUI panel files `devscripts/dev_loop/release_publishing.py`, `release_publishing_worker.py`, GUI RELEASE PUBLISHING section, and `devscripts/quality/prove_release_publishing_gui.py`; packaging fixes in `release_inventory.py`/`release_builder.py`; spec updates for panel and future push-notification milestone.
- Mutation proof still pending launcher artifact containing test-root-only `--mutant` hooks (build request a706fbd3fe9f and queued launcher-build). No shared source was mutated. Handoff: `docs/handoffs/2026-12-27-updater-proof-release-publishing-handoff.md`.

### Final verification complete 2026-12-27

- Failure/retry proof PASS: `docs/evidence/distribution/20261227-update-ux-local-proof-final.json` (launcher 18-52 sha256 a07da174..., journal `.dev/updater-ux-proof-final/install-root/logs/distribution-events.jsonl`).
- Mutation proof PASS all 5 detected without shared source mutation: `docs/evidence/distribution/20261227-update-mutations-proof.json` (launcher 20-14 sha256 22909f9a..., game generation 1664). Detected failures: signature fail-closed, wrong-channel startup check, auto-download off manual accept, rollback, and multiplayer/editor deferral.
- Combined real launcher -> real game -> Luau PASS: `docs/evidence/distribution/20261227-combined-launcher-game-luau-proof.json` (session session-103470078-17248-1, A unstable-111... -> B unstable-222...).
- Release Publishing GUI PASS: `docs/evidence/distribution/20261227-release-publishing-gui-proof.json` (runs 194621 passed, 194631 failed upload_verify safe error, 194638 Retry passed; 8 stages, assets + Luau script packaged; `.dev/release-publishing/events.jsonl`).
- Added test-root-only updater mutation hooks in `launcher/main.cpp`, `launcher/updater_stage1.h`, `src/engine/engine-tick.cpp`; isolated mutation runner `devscripts/quality/prove_update_mutations.py`; combined proof `prove_update_combined.py` + wrapper.
- Handoff updated; production signing/public rollout remains unverified and unperformed.
