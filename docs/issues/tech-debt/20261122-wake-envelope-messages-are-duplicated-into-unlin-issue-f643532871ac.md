# issue-f643532871ac: Wake envelope messages are duplicated into unlinked user context

## Human report (verbatim, immutable)

> agent cpp-latency-pressure-profile | context ctx-4f1aa0089f64 | task: New high-priority user context ctx-4f1aa0089f64. Also during active gameplay | full prompt follows


## Agent suggestion

### 2026-11-29T18:54:12.286Z — horde-npc-stationary-fix

Fresh over-capture measurement (read-only .dev/agent-coord/brain.db) by horde-npc-stationary-fix at 2026-11-29T18:52Z. 708 of 1309 user_context rows (54 percent) are wake-envelope echoes whose quote begins with doublequote MiMITA agent-wake ... full prompt follows; 707 remain status=new. 11 such rows were created since 2026-11-29T18:00Z, including this activation own envelope ctx-9f454c670fd0 (wake-5fe13d79610e, agent horde-npc-stationary-fix) and fan-out siblings ctx-2dccdea816ec, ctx-a683af5273f5, ctx-8f4713529a9a. Root path unchanged: the OpenCode prompt hook relays agent-wake launch text as source=user. Next check per acceptance: add a MIMITA_WAKE_ID/envelope-structure filter, then one manual wake fanning to N agents should add zero new source=user rows while one genuine human message adds exactly one. No source edit, build, or runtime proof in this activation; issue remains unowned.
