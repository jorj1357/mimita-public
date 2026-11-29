# RPG profile: generation 896 build review

- Owner: `rpg-data-saving-implementation`
- Tracker issue: `issue-29115dfd03db`
- Status: profile code compiled; local restart and multiplayer behavior remain unproven
- Date, time, timezone: 2026-11-29T20:00Z

## Build evidence

- Shared attempt `game-dll-20261129T193910864941Z-e78db5` succeeded and published DLL generation 896, revision `ced9c61c051454d967bfded59be32a3a8ac928f3b4056f4588e390ff93e7e946`.
- Its changed paths include `src/rpg/rpg-profile-store.cpp`, `src/rpg/rpg-profile-store.h`, and `src/terminal/rpg-profile-commands.cpp`; these source changes are included in the artifact. This proves compile/link only.
- Postmortem: total 802.503s; compile 764.482s; link 13.205s; object scan 7.562s; 70 compiled and 587 skipped; maximum TU queue wait 746.284s; mean queue wait 451.23s; host CPU mean/peak 89.83%/100%; minimum available RAM 47.6 MB.
- Slowest TUs were `engine-tick-net.cpp` (194.789s), `multiplayer-projectiles.cpp` (192.569s), `multiplayer-interpolation.cpp` (187.326s), `engine-tick-setup.cpp` (186.89s), and `server-packets.cpp` (105.705s). The postmortem recommends reducing header/PCH fanout and avoiding concurrent builds/runs. `rpg-profile-store.h` changed without recorded fanout; run the dependency graph before any future edit to that header.
- The attached build note described Rocket League map/render files only, while this shared attempt also compiled RPG and disagreement changes. The issue now records the build-note/provenance mismatch and postmortem.
- A separate generation 896 retry was resource-blocked. The profile request `build-request-ba07ab77f00f` was rejected because generation 896 already contains its sources; no duplicate build is needed.

## Runtime and data safety

- No save/restart/load runtime proof was performed in this activation. An unrelated generation 897 build is active; no additional test runtime was launched during that compile.
- The default local profile path already contains data, which was left untouched. The next restart proof will use a unique `MIMITA_WORLD_PROJECTS` test root inherited by both dev-loop test runs, so the existing profile is preserved.
- The proposal-only real-world currency spec remains separate and grants no issuance or redemption approval.

## Next

After generation 897 clears, start a pinned test run with EXE identity `2026-11-29T19:17:11.153767Z:927ff3f426316d4bf805fa98fc3732b97f90cb1647df5e1378b3c46668b19a81` and DLL generation 896. Edit gold/XP/playtime/items, save and verify completion, stop that test run, then start a new process with the same local root, load, and compare the full profile revision and values. Keep the same-server snapshot and 100-client work open after that proof.
