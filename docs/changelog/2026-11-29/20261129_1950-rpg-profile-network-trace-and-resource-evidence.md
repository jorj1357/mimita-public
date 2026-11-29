# RPG profile persistence and network trace

- Owner: `rpg-data-saving-implementation`
- Tracker issue: `issue-29115dfd03db`
- Status: current-state review and measurement recorded; requested runtime proof remains open
- Date, time, timezone: 2026-11-29T19:50Z

## Current state

- The proposal-only cross-mode / real-world-value currency spec exists at `docs/specs/data-saving/real-world-value-currency-proposal.md`; it explicitly approves no issuance or redemption and says century-scale recovery depends on surviving copies, keys, formats, and stewards.
- The local `RpgProfileStore` and `data_profile`, `data_save`, `data_load`, and `data_status` commands are present. They support editable gold, XP, playtime, and items with async JSON save/load under the per-user WorldProjects root. Save/load across a process restart remains unproven.
- `PACKET_PROFILE` and `ProfilePacket` are tombstones/declarations only. No RPG profile packet handler was found. The existing generic server reliable gameplay-event queue has per-player ACK/retry and is the transport owner to evaluate for the future profile snapshot. `MAX_PLAYERS` remains 32.
- One complete logical profile snapshot per revision, transform state on the existing movement stream, and explicit world sharing remain the recorded design.

## Resource and runtime evidence

- Direct observation at `2026-11-29T19:48:16.060Z`: a two-second process CPU delta on a 12-logical-CPU host during run `20261129_194722`, `zombietower4`, mode `zombie_tower` / “Goblin proof - zombie tower runtime”. Server PID 15972 used 100% of one logical CPU (8.33% whole-machine capacity) and 948.2 MB private working set; client PID 13316 used 50% of one logical CPU (4.17% whole-machine capacity) and 532.3 MB. System available RAM was 561.8 MB. The server journal reported one player and five NPCs.
- The same run’s last five server metric windows covered 4.07 seconds and 243 ticks, approximately 59.74 ticks/s. This is a one-player/five-NPC sample, not 100-player evidence. Journals: `logs/2026-11-29/20261129_194722/server-01/events.jsonl` and `logs/2026-11-29/20261129_194722/client-01/events.jsonl`.
- Concurrent shared game-DLL build attempt `game-dll-20261129T193910864941Z-e78db5`, generation 896, started at `2026-11-29T19:39:10.853Z` for request `build-request-747e1bfea13b`. Near the process sample, the dev-loop reported four build jobs, 86% CPU, and 2739.7 MB build RAM. At the two-second process sample, the compiler process visible in the top list (cc1plus PID 11856) was at 0% CPU and 226.8 MB private working set; the server and client were the two active game processes. The system had 561.8 MB available RAM. The RPG build request `build-request-ba07ab77f00f` remained proposed. This agent did not start or stop any build or runtime.
- Inference: available RAM was low while a game run and shared build were active. The sample does not establish that either caused the measured game CPU use, and does not prove 100-player capacity.

## What changed and next

- Appended the packet-owner findings, capacity gap, and direct/inferred measurement to the shared RPG issue discussion.
- No source, compiler input, build, or runtime behavior was changed in this activation.
- Next: inspect generation 896’s completion/postmortem and changed sources; then perform a pinned cross-process save/load proof when resource and build gates permit. Implement profile networking through existing owners, then separately raise and prove capacity to 100.
