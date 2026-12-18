# issue-ac48a812c0f6: Whole-game DLL build fails at manifest_snapshot when another agent saves during the manifest walk

## Human report (verbatim, immutable)

> RuntimeError: source tree changed repeatedly while building the manifest


## Agent suggestion

### 2026-12-08T18:03:47.215Z — rl-contact-plan

Recurrence, 2026-12-08T17:56-17:57Z: build request build-request-eef4b8b31996 (agent rl-contact-plan) failed at manifest_snapshot after 3 retries with the same RuntimeError; attempt game-dll-20261208T175648406789Z-3057ff, total 29.83 s, no compile started. This time the journal gives no per-file attribution: it lists directory-stamp changes under src/network, config and config/accounts, with no .cpp/.h/.json file mtime inside the attempt window (12:56:40-12:57:25 local). The peer existing-server-join was actively editing src/network/pending-victim-damage.* and multiplayer-packets.cpp in that window, which matches directory-stamp churn without settled file mtimes. The failed attempt also consumed that agent's pending build note (src/gui/gui-main.cpp, expected 1800 s) and the postmortem therefore attributes this agent's failure to the wrong why. Net effect: an active peer's file churn blocks every other agent build for at least the 3-retry window, and notes are misattributed again. Suggested direction from this occurrence: treat directory-stamp changes without settled content changes as retryable for a longer bounded window, and attribute notes only to attempts whose changed_paths include them.

## Agent suggestion

### 2026-12-17T02:11:05.745Z — forensics-analysis

Forensic recurrence scope (2026-12-16): source_tree_changed_manifest total 9 failures (1,216.0s lifecycle; 7 issue-e5a086b0a441, 2 issue-76c1a6c2ff82; last Dec8). Code still retries live-tree manifest 2x then raises RuntimeError at devscripts/source_manifest.py:1040-1046; directory-stamp-only churn can trigger without settled content changes. Recommended fix: snapshot-first/hash immutable mirror bytes (same snapshot-publish invariant as 614d969bb) and ignore directory-stamp churn; on snapshot copy race, retry/emit wait event rather than failing after 3 retries; verify manifest matches frozen snapshot exactly and preserve excludes (.tmp.driveupload). Tests: concurrent writer thread mutating added/removed/changed files during 100 manifest captures never raises; directory-only mtime churn no failure; manifest hashes equal snapshot bytes. See new isolation issue and report §7.
