# Juggernaut Horde NPC movement agent prompt

- Timestamp: `2026-11-29T18:03:00Z`
- Agent: `horde-npc-movement-prompt`
- User context: `ctx-8e694ae5b2a0`
- Issue: `issue-73dd62d8fcae`
- Result: appended the user's no-idle requirement and an implementation/evidence prompt to the shared NPC investigation. No code, build, or runtime validation was performed.

The prompt requires tracing authoritative NPC movement through goal/target selection, navigation, fixed-tick movement, collision/recovery, replication and client rendering; preserving performance without freezing locomotion; and proving continuous progress for 100 NPCs plus human load in a pinned live Horde run. It requires valid target/cadence behavior for shots, bounded recovery when blocked, build approval gates, measured performance reporting, and runtime proof before closing the issue.
