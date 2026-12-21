# Stage 1 updater implementation and real installed Windows proof

## Task

- Session: `updater-stage1-impl`
- Issue: `issue-0bff776475f1`
- Supporting issues: `issue-109f3f65aecd`, `issue-141261659b8e`

## Changes

- Added `launcher/updater_stage1.h` and extended `launcher/main.cpp`:
  - local feed resolution for Stable/Unstable with ECDSA P-256 manifest verification
  - archive/file SHA-256 staging, safe-path/inventory checks, atomic activation
  - previous-build rollback, startup handshake and bounded automatic rollback/quarantine
  - file IPC for J/K, offline launch, channel toggle, `--test-root/--release-feed/--trusted-key/--channel/--play/--rollback`
  - config-preserving user-data merge so updated shipped config is not overwritten
- Added game-side updater hooks:
  - `src/update/update-client.cpp/.h`: state polling, command writes, startup-ready handshake, J/K handling, safe main-menu restart gating
  - `src/gui/ui-animation.cpp/.h`: 59-tick white-to-black outline pulse
  - main-menu build/channel/notes/status panel and 1000+ pulsing outline
  - turquoise update prompt in gameplay/menus, input priority only while active
  - installed-player direct-launch handoff in `src/main.cpp`
- Added exact-commit local publication flow and tests:
  - `devscripts/unstable_publish_local.py`
  - `devscripts/quality/test_unstable_publish_local.py`
- Added local runtime proof scripts/evidence:
  - `devscripts/quality/updater_mock_game.py`
  - `devscripts/quality/prove_launcher_local.py`
  - `devscripts/quality/prove_launcher_real.py`
  - `docs/evidence/distribution/20261221-launcher-local-mock-proof.json`
  - `docs/evidence/distribution/20261221-real-installed-proof.json`
  - `docs/evidence/distribution/20261221-real-installed-main-menu-B.png`
  - `docs/evidence/distribution/20261221-real-installed-events.jsonl`
  - `docs/evidence/distribution/20261221-real-direct-launch-proof.json`
  - `docs/evidence/distribution/20261221-real-k-dismiss-proof.json`

## Decision record

- Problem: the existing launcher had version folders and SHA checks but no
  channel-aware signed resolution, running-game prompt/safe restart, startup
  rollback, or shared-config preservation; game UI did not display or act on
  updater state.
- Options considered:
  1. Add a separate updater executable. Rejected: duplicates launcher ownership
     and lifecycle.
  2. Keep full config overwrite on update. Rejected: real proof showed it
     overwrote the newer B `config/gui/main-menu.json` with A's config, hiding
     the updated texture. Preserve only user-owned config files instead.
  3. Use file-based IPC between existing launcher and game. Chosen: reliable
     across restarts, testable, no new network trust root; launcher remains
     verification/staging owner and game owns prompt/safe-restart UI.
- Falsifiable checks: real installed A → B through J must activate B, load the
  changed MP3 and newly referenced texture, preserve user data; failed C must
  auto-rollback to B; K must suppress the offered build; direct `mimita.exe`
  must hand off once to launcher and exit without a loop.

## Verification

- `python -m unittest devscripts.quality.test_release_pipeline devscripts.quality.test_unstable_publish_local`:
  25 tests passed.
- Real game build gen `1437` game DLL SHA-256
  `fb851d8b0222742d64a5be83b18390581d9fedfb878451347e7260fb2f3ebab7`.
- Resident EXE artifact `2026-12-20T23:22:33.198663Z` SHA-256
  `375cfa21e5e65165ef5958f99b274793cde7c6de99260b74a886335cfb644802`.
- Launcher artifact `2026-12-20T23-16-24.871Z` SHA-256
  `d02ec197abdabc8ca4c1d75139bcc29d849373d3c7ee678ea9ea9460af60dc15`.
- Real installed proof passed:
  - install A real game + handshake
  - J update A → B, staged, safe exit/restart, active B
  - changed main-menu MP3 loaded (`music.track.started`)
  - added magenta/cyan texture drawn in main-menu screenshot
  - user config/save preserved
  - failed C (invalid game DLL) → automatic rollback B + C quarantine
  - offline startup B
  - direct installed `mimita.exe` handoff → launcher --play → B ready; direct
    process returned 0; no loop
  - real game K dismiss of offered build, dismissed file written, launcher rc 0
- Evidence is local feed/test signing keys unless explicitly production. Actual
  GitHub push/branch publication and production credentials remain unverified.

## Remaining

- Production GitHub webhook/relay deployment, production signing key, Discord
  webhook/role, and public release publication require authorization.
- Exact-commit release-build dev-loop control action is not yet wired to the
  production webhook/relay; local exact-commit publication tests pass.
- Multiplayer-session and unsaved-editor restart deferral were exercised by
  code paths/mock state but not proven with a live multiplayer/editor session.
- Launcher/game issue tasks remain open until production publication is
  authorized and any remaining real-session proof is recorded.
