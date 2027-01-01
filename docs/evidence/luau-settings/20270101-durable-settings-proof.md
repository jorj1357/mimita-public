# Durable Luau Settings customization across relaunch — 2027-01-01

Issue `issue-abf78ac324d9`, rule `R-GUI-LUAU-SETTINGS-01`. Generation **1789**
(`build/game/generation-1789/game-g1789.dll`, package rebuilt with
`settingsUiTick` preserving the working script). Source/evidence:
`docs/evidence/luau-settings/20270101-durable-settings-proof.json`,
`20270101-040128-durable-reopen-operator.json`, screenshot
`20270101-040128-durable-settings.png`.

## Change

`settingsUiTick` now reads `settings-ui-runtime` working scripts at process
start. A non-empty `scripts/settings.luau` with a valid header is preserved
(`settings.ui.working_script preserved=true`) instead of being overwritten by
the embedded default; the embedded default is seeded only when missing or
invalid (`preserved=false`, `settings.ui.default_seed_failed` on write
failure). Spec decision log added under `R-GUI-LUAU-SETTINGS-01` in
`docs/specs/gui/guiv2.md`.

## Runtime proof (run `20270101_035745`, generation 1789)

- Live `worldproject script-save settings-ui-runtime settings
  scripts/settings.luau ...` replaced the working Settings app with a minimal
  durable proof UI (`SETTINGS - LUAU DURABLE PROOF 20270101`).
  `luau.script.reloaded` from hash `46cd4399...` to source hash
  `db51a36b34efe41f57dee32ec5f48092365cb83e4e6d100cd64500dae6d41b21`
  at `04:00:38.121Z`; `luau.script.event settings.live_edit.marker
  {source=durable_proof_20270101}` fired at `04:00:38.122Z`.
- Real pause-menu pointer: Escape, click pause SETTINGS button, screenshot
  `logs/2027-01-01/20270101_035745/client-01/screenshots/
  click_pause_settings_v3-pause_settings_v3.png` showed the edited Luau UI
  title `SETTINGS - LUAU DURABLE PROOF 20270101` (closing the pause-menu
  pointer gap from the earlier Settings proof).

## Fresh-process persistence proof (run `20270101_040128`, generation 1789)

- A new isolated process loaded the saved working script:
  `settings.ui.working_script preserved=true` at `04:01:37.261Z` and
  `luau.script.loaded settings source_hash=db51a36b...` at
  `04:01:37.264Z` (same edited hash, not the embedded default hash `64f34b...`).
- Real Escape → pause menu → real pointer click at `(512,285)` opened the
  persisted Luau Settings UI; screenshot
  `docs/evidence/luau-settings/20270101-040128-durable-settings.png` shows
  `Durable Settings` / `SETTINGS - LUAU DURABLE PROOF 20270101`. The edited
  script's `settings.live_edit.marker` fired at `04:02:26.224Z` in the new
  process.
- The working project was restored to the shipped default after the proof so
  no test customization remains in the user profile.

## Limits

- A syntactically invalid persisted body with a valid header may still fail to
  compile on next start; the header check only replaces invalid headers. Live
  edit rejection still retains the last valid VM within a session.
- Main-menu Settings entry was proven earlier (gen 1784); this run proves the
  pause-menu pointer entry and durable restart.
