# RPG persistence and decentralized recovery brainstorm

- Timestamp: `2026-11-29T18:20:00Z`
- Agent: `rpg-data-saving-brainstorm`
- User context: `ctx-5ed45c1e3d10`
- Issues: `issue-29115dfd03db`, `issue-78c8b724ed0e`, `issue-e1bed8c25516`
- Result: preserved the user's question in the shared brain, appended it to the RPG economy/world and inventory threads, and recorded a staged design proposal with trust, replication, and durability limits. No implementation or runtime validation was performed.

The response distinguishes local offline profile saves from shared-world authority and long-term backup. It grounds current implementation status and recommendations in `docs/specs/world-projects/world-projects.md`, and notes that account/player progression, encrypted profile backup, and peer replication remain unimplemented. Open questions were added for local modding policy, world-scoped versus cross-world items, backup operators, and recovery credentials.
