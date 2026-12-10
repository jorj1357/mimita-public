# Auto-Updater and Live-Editing Evidence (ctx-8392e6fb73cf)

# Task

- Task ID: wake-ed82aba07ec1, user context ctx-8392e6fb73cf
- Owner: runtime-verification-goal
- Focus: "how do we get auto updater so ppl can have the mimita.exe downloaded and i edit something ... like live c++ update like replace the exe itself live so u can do c++ or lua or whatever ... bc lua seems much simpler so makes me think ok make games totally in lua so u can edit it live anyone can do it live or do c++ live which would be even cooler and more powerful"
- Summary: Routed ctx-8392e6fb73cf to canonical planning issue-693dc91ad59b (duplicate issue-414b88065a16 noted there), acknowledged the context, and appended one evidence suggestion proving the player updater client already exists in launcher/main.cpp while the publisher side drifted out of contract. No source, build, runtime, or release change was performed; the signing/publishing decision remains with the user/issue owner.
- Status: EVIDENCE_RECORDED_OPEN
- Date, time, timezone: 2026-12-10T04:25:00Z

# Pre-existing changes

- The shared checkout already contained other agents' uncommitted work. This session edited no source or config and reverted nothing.
- Files created by this session: this changelog. Coordination writes went append-only through `agent-coord.py` (context link id 953, two issue suggestions, context ack).

# Requested behavior

Answer, with repository evidence: (1) how players who downloaded mimita.exe get every edit automatically; (2) whether that is a Lua thing; (3) whether C++ can update live by replacing the exe itself in the running game, or whether games should be totally in Lua for live editing.

# Findings

- Prior mentions (confirmed): this exact detailed request is 1 distinct user message (ctx-8392e6fb73cf, now the sole linked context on issue-693dc91ad59b). Two earlier related roadmap mentions exist: ctx-d32696adc2e7 (2026-12-09, "an auto-updater" plus "fast live iteration loop where C++ exposes strong capabilities to editable Lua/JSON", issue-bf0c615a0c1c) and ctx-8de3d0e94255 (2026-12-08 todo listing "updates", same roadmap issue). Count for the detailed requirement: 1 confirmed; related auto-updater mentions: 2 earlier.
- Duplicate intake: updater-architecture created issue-693dc91ad59b at 2026-12-10T04:03:55Z and issue-414b88065a16 at 04:04:40Z with identical text and quote hash 1d89ed4ecbe9... The first is canonical; the duplicate was pointed at it.
- Player auto-update client already exists: `launcher/main.cpp:19` polls GitHub `jorj1357/mimita-public` `releases/latest`. `fetchReleaseInfo` (ll. 996-1048) prefers a `launcher_info.json` release asset with fields parsed at ll. 981-991 (`launcher_version`, `game_version`, `game_zip_url`, `game_zip_sha256`, `launcher_url`, `launcher_sha256`, `changelog`); fallback is the release tag plus an asset literally named `mimita-game.zip` plus `SHA-256:` in the release body.
- Update behaviour: `instantPlay` starts the game with no network block, then background-checks (ll. 2134-2165); after the game closes, `ensureLatest` silently applies the update (ll. 2169-2183, 2021+); tray boot does a silent update (ll. 3352-3358); manual "Check for updates" refuses while the game is running (ll. 1842-1850). `applyGameUpdate` (ll. 1930-1997) stages into `versions/staging-<tag>`, sweeps stale staging folders, verifies the ZIP SHA-256 and that `mimita.exe` is a valid PE, copies user data forward, atomically moves the folder into place, keeps a rollback copy, and cleans old versions. The launcher self-updates by swapping `MimitaLauncher.new.exe`/`.old.exe` at startup (ll. 2268-2301).
- Breakage is publisher-side protocol drift, verified live with `gh`: v2.0.1 shipped exactly `launcher_info.json` + `mimita-game.zip` (the contract above). `devscripts/package-release.py:92` now emits only `mimita-game-v<version>.zip` and no `launcher_info.json` or `MimitaLauncher.exe` asset. The v2.0.5 release body says ZIP-only, no installer/launcher until signed. Latest is v2.0.6 (2026-08-26) with assets `mimita-game-v2.0.6.zip` + readme only; v2.0.7 is a Pre-release (invisible to `releases/latest`) with `mimita-game-v2.0.7.zip` only, while `website/src/lib/downloadUrls.js:12` and `website/server/server.js:1522` hardcode v2.0.7. Result: current installs cannot auto-update (fallback asset-name mismatch, no launcher_info.json).
- Lua live path exists in code: `src/luau/luau-script-host.cpp` implements bounded live reload emitting `luau.script.reloaded`, `code_editor.live_reload.applied|rejected`, and `reload_latency_ms` (ll. 1310-1500). The behaviour contract `docs/specs/mods/luau-scripting.md` is still DRAFT, so "games totally in Lua" is a direction, not a finished replacement for C++ systems.
- Live C++ is not exe self-replacement: Cutover-1 is one replaceable game DLL activated in the same PID (`docs/specs/hotreload/hotness-matrix.md`: game = live, resident/bootstrap = cold EXE + restart). Sub-second arbitrary C++ editing is a deferred target (issue-fda56f1c0561, `docs/specs/hotreload/hot-layer-latency-and-language.md`); blink/cr are pinned in `external/` but not in the active build, and blink needs MSVC PDB data versus the current MinGW build (`docs/specs/hotreload/live-cpp-dependencies.md`).
- Missing proof: no end-to-end proof exists of an old released install updating to a new release under the current publisher shape; a build is not behaviour proof and none is claimed here.

# Specification alignment

- Followed AGENTS.md gates 0, 0b, 0c, 0e, 0f, 1, 2: root dev-loop only (no compiler/build/second loop invoked), existing canonical issue reused instead of a third duplicate, spec-first owners read before any code conclusion (`docs/ROUTER.md` routes for hot reload, Luau, distribution), repo-wide search over `launcher/`, `devscripts/`, `website/`, `manifests/` (the planning issue's docs-only search is what missed the existing updater), build evidence kept separate from runtime proof.

# Exact implementation changes

- None in source or config. One context link (ctx-8392e6fb73cf -> issue-693dc91ad59b), one evidence suggestion on issue-693dc91ad59b, one duplicate-pointer suggestion on issue-414b88065a16, one context acknowledgement, and this changelog.

# Decision record

- Problem and observed evidence: the user asks how downloaded games receive every edit, and whether live Lua or live C++ exe replacement is the mechanism. Observation: the receiving client (launcher) already implements staged, SHA-verified, rollback-keeping updates and launcher self-update, but the publishing side (`package-release.py`, release assets, Latest vs Pre-release flag, website hardcodes) no longer emits the contract the client reads.
- Options considered:
  1. Build a new updater from scratch - rejected: `launcher/main.cpp` already implements discovery, verification, staging, atomic swap, rollback copy, user-data carry-forward, and silent post-exit application; a second updater would be a duplicate owner.
  2. Claim the running Windows exe can overwrite itself live (for "live C++") - rejected: a running image cannot be replaced in place; the architecture already separates same-PID game-DLL activation from cold resident EXE changes, and arbitrary sub-second C++ is an explicitly deferred, unproven target.
  3. Make all games totally Lua instead of C++ - rejected as a premise: Luau live reload exists in code but its spec is DRAFT and engine systems (physics, rendering, networking) remain C++ owners; the recorded direction is C++17 exposing capabilities to editable Lua/JSON (ctx-d32696adc2e7), not Lua replacing the engine.
  4. Record the drift evidence on the canonical planning issue, restore the v2.0.1-shaped release contract (or teach the fallback the versioned zip name) as the smallest publisher fix, and leave the signing decision to the user/owner - chosen.
- Why this option: it is the smallest change that makes "edit something, all games update" true again, reuses the one existing updater owner, and keeps the release-critical signing choice explicit instead of silently shipping unsigned self-updating binaries.
- Falsifiable check: publish one release whose assets match the launcher contract (`launcher_info.json` + `mimita-game.zip` + `MimitaLauncher.exe` with matching SHA-256 values, marked Latest), then launch an older installed client, close the game, and relaunch: the staged folder for the new version must become active with user data intact, and a deliberately corrupted ZIP must be rejected leaving the old version active. If either fails, the fix did not work.
- Rollback: no source changed; coordination entries are append-only records. Removing this changelog file restores the tree to its prior state.

# Validation

- Commands: `agent-coord.py begin/sync`, `context list --high`, `issue brief --cold` on issue-693dc91ad59b, issue-414b88065a16, issue-fda56f1c0561, issue-5534074d9309; full reads of `launcher/main.cpp` updater sections, `devscripts/package-release.py`, `manifests/1.0.0.json` header, `docs/ROUTER.md`; `gh release list/view/download` against `jorj1357/mimita-public` (v2.0.1 launcher_info.json content read); `src/luau` reload grep; `build/hot-reload/status.json` and `build/game/current.json` identity read.
- Build status: no build requested or started by this session.
- Runtime evidence: none claimed; no game run was launched. GitHub release state was observed live, which is publisher evidence, not client runtime proof.

# Measured evidence

- GitHub `releases/latest` at check time: v2.0.6, assets `mimita-game-v2.0.6.zip` (75,711,232 bytes, 381 downloads) and `readme-v2.0.6.txt`; no `launcher_info.json`, no `MimitaLauncher.exe`, zip name does not match the client's `mimita-game.zip` fallback.
- v2.0.1 (last conforming release): `launcher_info.json` fields `game_version 2.0.1`, `launcher_version 1.0.1`, with `game_zip_url`, `game_zip_sha256`, `launcher_url`, `launcher_sha256` all pointing at `mimita-game.zip` / `MimitaLauncher.exe` assets.

# Regression review

- Regression entry appended: no.
- Why: no confirmed behavioural regression was introduced by this session; the publisher/client contract drift is pre-existing history recorded on issue-693dc91ad59b for the owner to fix.

# Human acceptance

- Visual/gameplay/multiplayer review: not applicable and not claimed.
- Still unverified: end-to-end installed-client update and rollback under a conforming release; the code-signing decision (v2.0.5 release body deferred the launcher "until we get signed"); whether the next release should be Latest or the launcher should learn a prerelease channel.

# Handoff

- Owner next step: claim issue-693dc91ad59b (or its publisher-fix slice) and either restore the v2.0.1-shaped assets in `devscripts/package-release.py` output plus release procedure, or update the launcher fallback to accept `mimita-game-v<version>.zip`; then run the falsifiable check above through the root dev-loop.
- Files to check: `launcher/main.cpp` ll. 981-1048, 1930-1997, 2134-2183, 2268-2301; `devscripts/package-release.py:92`; `website/src/lib/downloadUrls.js:12`.
- What not to redo: do not create a third updater issue for ctx-8392e6fb73cf; do not search only docs to judge updater existence (search `launcher/`); do not claim exe self-replacement or sub-second arbitrary C++ as available.
