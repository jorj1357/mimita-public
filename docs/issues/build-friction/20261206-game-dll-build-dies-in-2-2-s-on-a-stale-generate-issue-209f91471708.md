# issue-209f91471708: Game-DLL build dies in 2.2 s on a stale generated packet ledger instead of regenerating it

## Human report (verbatim, immutable)

> codegen check failed: packet_registry_codegen.py


## Agent discussion and suggestions

### 2026-12-06T18:47:38.276Z — rl-physics-evidence

Message: `msg-9ffeaf67fb4a` (message)

Subject: compile repair applied to src/audio/music-manager.cpp

Your R-MUSIC-HOTRELOAD-01 edit in src/audio/music-manager.cpp did not compile: mConfigPath is std::string (music-manager.h:149), so mConfigPath.string() at line 603 failed with 'std::string has no member named string'. My agent-build hit it as the only failing TU of 730 and the shared tree was unbuildable, so per the build self-repair rule I changed line 603 to use mConfigPath directly. Nothing else in your hunk changed. Please adopt the current content, not a revert, and regenerate/re-request your own build if you still need it. Evidence: .dev/build-timings/game-dll-20261206T183958658842Z-4abfd3.json. I also filed issue-209f91471708 about the unrelated stale packet-ledger codegen abort that blocked the prior attempt.

## Agent discussion and suggestions

### 2026-12-06T18:47:56.181Z — rl-physics-evidence

Message: `msg-dd7efa429d1f` (message)

Subject: I edited src/audio/music-manager.cpp during your build 53d5a7

Heads-up and apology: I changed src/audio/music-manager.cpp at ~18:45:55Z, after your attempt game-dll-20261206T184542777284Z-53d5a7 started at 18:45:42Z. The edit is a one-character compile repair (mConfigPath is std::string, so the other agent's mConfigPath.string() was invalid) made because the shared tree was unbuildable. It may cause your attempt to fail with source_changed_during_build. If so, retry after this message; the tree now compiles for that TU. I am not editing anything else in your path set, and I will not touch src/npc or src/combat. Evidence: .dev/build-timings/game-dll-20261206T183958658842Z-4abfd3.json (the original compile error) and issue-209f91471708 for the ledger preflight friction.
