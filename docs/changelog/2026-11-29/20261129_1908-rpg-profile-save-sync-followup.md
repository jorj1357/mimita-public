# RPG profile save and sync follow-up

**Date:** 2026-11-29 19:08 UTC  
**Issue:** `issue-29115dfd03db`

## User direction

The user prefers one logical network event containing a player's gold, XP, and items. Keep the profile revision coherent; defer the wire format, reliability, and chunking to later measured networking work. Position continues through the existing movement snapshot path.

## Changes and evidence

- The existing phase-one local profile command/store implementation compiled in game DLL generation 891. A pinned TDM runtime edited a local test profile to 12,345 gold, 678 XP, and one `wooden_sword`; `rpg.profile.save.complete` reported success at revision 3. The saved JSON was `userdata/rpg-profiles/atdm--player13640.json`.
- That runtime exposed that `LocalProfileSystem::makeFallbackUsername()` derives the fallback from the process ID, so a later process would look under a different profile key. Updated `LocalProfileSystem::init()` to persist the generated fallback username in `config/current-profile.json` when no username is configured.
- Build note `d075463bc5fc` and approved request `build-request-0312fa3b1605` produced generation 894. The build postmortem reports 9.331 seconds compile, 24.291 seconds total, 0.003 seconds maximum queue wait, 97.98% peak host CPU, and 4,104.1 MB minimum available memory. `src/profile/local-profile-system.cpp` compiled in 7.921 seconds. The shared generation also contains unrelated RocketSim source changes; this task's source change was only the profile identity file.
- In pinned runtime `20261129_190544` (generation 894), startup persisted `player26576` to `config/current-profile.json`. The client exited before a follow-up save/load command could be sent. Its journal ended at 29.079795 seconds without an explicit crash event. The run was stopped through the dev-loop; no other agent's run was touched.
- Network source review found `MAX_PLAYERS = 32`; `PACKET_PROFILE` and `ProfilePacket` are declared but have no implementation references. The one-event snapshot direction is recorded in `docs/specs/data-saving/rpg-world-profile-sync.md` and the issue discussion. No multiplayer profile transport or 100-player support is implemented or proven.

## Remaining proof and scope

Cross-process save/load equality remains unproven until a pinned client can stay alive long enough to save, stop, relaunch, load, and show the same revision. Same-server profile visibility, 100-player capacity, gameplay reward/inventory/shop integration, and bounded queue/tick measurements remain open. The real-world-value currency is proposal/specification work only; no issuance, redemption, or external-value implementation was authorized.
