# issue-ac48a812c0f6: Whole-game DLL build fails at manifest_snapshot when another agent saves during the manifest walk

## Human report (verbatim, immutable)

> RuntimeError: source tree changed repeatedly while building the manifest


## Agent suggestion

### 2026-12-08T18:03:47.215Z — rl-contact-plan

Recurrence, 2026-12-08T17:56-17:57Z: build request build-request-eef4b8b31996 (agent rl-contact-plan) failed at manifest_snapshot after 3 retries with the same RuntimeError; attempt game-dll-20261208T175648406789Z-3057ff, total 29.83 s, no compile started. This time the journal gives no per-file attribution: it lists directory-stamp changes under src/network, config and config/accounts, with no .cpp/.h/.json file mtime inside the attempt window (12:56:40-12:57:25 local). The peer existing-server-join was actively editing src/network/pending-victim-damage.* and multiplayer-packets.cpp in that window, which matches directory-stamp churn without settled file mtimes. The failed attempt also consumed that agent's pending build note (src/gui/gui-main.cpp, expected 1800 s) and the postmortem therefore attributes this agent's failure to the wrong why. Net effect: an active peer's file churn blocks every other agent build for at least the 3-retry window, and notes are misattributed again. Suggested direction from this occurrence: treat directory-stamp changes without settled content changes as retryable for a longer bounded window, and attribute notes only to attempts whose changed_paths include them.
