# Auto-updater question: evidence answer (ctx-8392e6fb73cf)

- Time (UTC): 2026-12-10T04:23:31Z
- Agent: console-all-windows (wake wake-630c4e387c9d)
- Issue: issue-693dc91ad59b (canonical); issue-414b88065a16 noted as duplicate
- Context: ctx-8392e6fb73cf

## Task

Answer the user's question "how do we get auto updater so ppl can have the
mimita.exe downloaded and i edit something ... and then all games get updated",
including whether it means Lua live editing or replacing the running exe with
live C++.

## Findings (source evidence, no build/runtime claim)

- An updater client already exists: `launcher/main.cpp` (header ll. 2-10,
  `LAUNCHER_VERSION "1.0.5"` l. 17, GitHub repo l. 18) fetches
  `releases/latest` + `launcher_info.json` (ll. 981-1048), verifies SHA-256
  (ll. 1882-1885), stages into `versions/v<tag>/` with PE validation, carries
  user dirs forward, flips `active-version.txt`, keeps the previous version
  (ll. 1930-1997, 444-471), and self-updates via `.new`/`.old` swap
  (ll. 2270-2301). Updates apply at launch or after the game closes, never
  while playing (ll. 1844-1850, 2173-2180).
- Publisher drift (corroborated by runtime-verification-goal's live `gh`
  check recorded in `20261210_0425-auto-updater-live-editing-evidence.md`):
  `devscripts/package-release.py:92` emits `mimita-game-v<version>.zip`, but
  the launcher fallback looks for an asset literally named `mimita-game.zip`
  (`launcher/main.cpp:1023`); latest releases ship no `launcher_info.json`.
  So "edit -> all games update" currently fails at the publish step.
- Packaging gap for the current architecture: `package-release.py:53-68`
  includes only `mimita.exe` + assets/config, but the current build is a
  resident exe (0 game sources in exe per
  `build/hot-reload/build-target-gate.json`) plus `game-g1169.dll`, loaded via
  `MIMITA_GAME_DLL` or cwd `build/game/current.json`
  (`src/host/host-runtime.cpp:1929-1949`). A shipped DLL resolution path is
  not yet proven for players.
- Trust gap: the SHA-256 comes from the same GitHub release JSON as the zip
  (corruption check, not authenticity); no signature verification in launcher.
- Luau live editing is a separate layer: valid save activates at the next tick
  boundary without a C++ compile (`docs/specs/mods/luau-scripting.md`
  ll. 118-123, 366-381); code exists under `src/luau/` and
  `config/luau/capabilities.json` (owner issue-5534074d9309, in_review).
  Presence is not player runtime proof.
- Live C++ in-process is the dev-loop game.dll generation swap
  (`docs/specs/hotreload/hotreload.md` ll. 43-50, 462-473). A running Windows
  exe image cannot overwrite itself; sidestaged version folders activated on
  next launch are the player mechanism. Sub-second arbitrary C++ remains the
  deferred target in `hot-layer-latency-and-language.md`.

## Decision record

- Problem: user asks how downloaded installs receive every edit, and whether
  Lua-live or exe-replacement-live is the mechanism.
- Options considered:
  1. Build a new updater — rejected: `launcher/main.cpp` already implements
     discovery, verification, staging, atomic activation, rollback copy, and
     self-update; a second updater would duplicate the owner.
  2. Replace the running exe live — rejected: Windows locks a running image;
     the architecture separates same-PID game.dll activation (dev) from
     sidestaged next-launch activation (players).
  3. Make all games totally Lua — rejected as stated: Luau composes reviewed
     C++ capabilities; the engine owners stay C++
     (`docs/specs/mods/luau-scripting.md` ll. 60-66, 304-313).
  4. Record evidence on canonical issue-693dc91ad59b and leave the
     publisher/spec implementation to a claimer — chosen.
- Why chosen: smallest correct action for a question-shaped wake; the
  planning issue already exists with acceptance criteria, and implementation
  needs a reviewed spec (gate 0e) plus release-owner decisions (signing).
- Falsifiable check: publish a release matching the launcher contract
  (`launcher_info.json` + `mimita-game.zip` + `MimitaLauncher.exe`, Latest),
  launch an older install, close the game, relaunch — the new version folder
  must activate with user data intact; a corrupted zip must be rejected with
  the old version still active.
- Rollback: no source/config changed; coordination records are append-only.

## Validation

- `agent-coord.py begin/sync`, `context list --high` (prior-mention count:
  1 detailed request ctx-8392e6fb73cf; 2 earlier roadmap mentions
  ctx-d32696adc2e7, ctx-8de3d0e94255), `issue brief --cold` x3,
  `context link` + `context ack ctx-8392e6fb73cf`, `issue suggest` on
  issue-693dc91ad59b and duplicate note on issue-414b88065a16.
- No build requested, no runtime launched, no proof claimed. Human/release
  decisions still needed: restore the publisher asset contract or teach the
  launcher the versioned zip name; sign releases; ship a proven game.dll
  boot path in the zip.

## Human acceptance

- Not applicable; no visual/multiplayer claim. Next step is for a claimer of
  issue-693dc91ad59b to write the update spec and run the falsifiable check.
