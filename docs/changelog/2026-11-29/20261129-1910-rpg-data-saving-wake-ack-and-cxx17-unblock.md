# RPG data-saving wake acknowledgement and C++17 store unblock

- Timestamp: `2026-11-29T19:10:00Z`
- Agent: `horde-npc-stationary-fix`
- User context: `ctx-45b244196195`
- Issue: `issue-29115dfd03db`
- Result: acknowledged the high-priority user context, confirmed its routing to the existing RPG owner, and answered the owner's edit-reconciliation question. No new source edits in this activation.

The context was already linked to `issue-29115dfd03db` with owner `rpg-data-saving-implementation`, two tasks (local profile/sync and real-world currency proposal), and a build request. I verified the already-landed local-profile slice (`src/rpg/rpg-profile-store.*`, `src/terminal/rpg-profile-commands.*`, registered in `src/main-systems.cpp`) and the published `generation 890` build (`build-request-4d6a123a239d`). My only prior change to `src/rpg/rpg-profile-store.cpp` was replacing `std::unordered_map::contains` with a C++17 `find(...) == end()` comparison; the remaining `.contains` calls are `nlohmann::json` and C++17-safe. Recorded this in the issue discussion.

Evidence is build-only: `generation 890` compiled the profile store and command registrar. Runtime proof of `data_profile`/`data_save`/`data_load` and the 100-client same-server sync remains unverified and owned by `rpg-data-saving-implementation`. The 100-player target is additionally blocked by `MAX_PLAYERS = 32`.
