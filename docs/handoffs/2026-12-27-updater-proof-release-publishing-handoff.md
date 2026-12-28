# 2026-12-27 — Updater verification and Release Publishing GUI (completed local proof)

All local verification requested is complete. Production signing/public rollout
is intentionally NOT done.

## Evidence

- Failure/retry proof: `docs/evidence/distribution/20261227-update-ux-local-proof-final.json`
  - Launcher `.dev/launcher-builds/2026-12-27T18-52-50.211Z/MimitaLauncher.exe`
    sha256 `a07da17433349bcb4585d869c8720f096915db46d7885d11428a078632ebacaa`
  - Covers corrupt archive, interrupted download, disk-full preflight, retries,
    invalid signature, auto on/off, wrong-channel decoy, channel switch,
    rollback, offline, no-process.
- Mutation proof: `docs/evidence/distribution/20261227-update-mutations-proof.json`
  - Launcher `.dev/launcher-builds/2026-12-27T20-14-12.924Z/MimitaLauncher.exe`
    sha256 `22909f9afde853782371b50817539c0aec0d8de68f363f0344df1d18e4d66a50`
  - Game generation 1664. All five mutants detected without shared source edits.
- Combined proof: `docs/evidence/distribution/20261227-combined-launcher-game-luau-proof.json`
  - Launcher session `session-103470078-17248-1`, A `unstable-111...` -> B
    `unstable-222...`, game Luau `banner_shown` + `restart_requested
    safe_menu_auto`, launcher activated/launched B.
- Luau UI proof: `docs/evidence/distribution/20261227-luau-update-ui-proof.json`
  - Generation 1661, run 20261227_183921.
- Release Publishing GUI proof: `docs/evidence/distribution/20261227-release-publishing-gui-proof.json`
  - Runs 20261227_194621_16664 passed, 20261227_194631_24296 failed injected
    upload_verify with bounded redacted error, 20261227_194638_29360 Retry
    passed; all 8 stages completed; assets and `scripts/apps/update-settings.luau`
    packaged. Events `.dev/release-publishing/events.jsonl`.

## Files

`devscripts/dev_loop/{gui.py,release_publishing.py,release_publishing_worker.py}`,
`devscripts/{release_inventory.py,release_builder.py}`,
`devscripts/quality/{prove_update_experience.py,prove_update_ui.py,prove_update_combined.py,prove_update_mutations.py,prove_release_publishing_gui.py,update_combined_game_wrapper.py,update_mutation_patches.py}`,
`launcher/{main.cpp,updater_stage1.h}`, `src/engine/engine-tick.cpp`,
`src/luau/*updater*`, docs/specs, evidence, changelog.

## Remaining (human production setup only)

1. Generate production ECDSA P-256 keypair outside repo/HSM; never GitHub.
2. Commit reviewed public key, regenerate embedded trust, build/bootstrap
   launcher, authorize first unstable/stable release.
3. Configure builder env (GitHub token, webhook relay, Discord, state DB).
4. Future release-ready push notification milestone remains spec-only; periodic
   conditional checks are the fallback.
