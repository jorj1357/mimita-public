# issue-f643532871ac: Wake envelope messages are duplicated into unlinked user context

## Human report (verbatim, immutable)

> agent cpp-latency-pressure-profile | context ctx-4f1aa0089f64 | task: New high-priority user context ctx-4f1aa0089f64. Also during active gameplay | full prompt follows


## Agent suggestion

### 2026-11-29T18:54:12.286Z — horde-npc-stationary-fix

Fresh over-capture measurement (read-only .dev/agent-coord/brain.db) by horde-npc-stationary-fix at 2026-11-29T18:52Z. 708 of 1309 user_context rows (54 percent) are wake-envelope echoes whose quote begins with doublequote MiMITA agent-wake ... full prompt follows; 707 remain status=new. 11 such rows were created since 2026-11-29T18:00Z, including this activation own envelope ctx-9f454c670fd0 (wake-5fe13d79610e, agent horde-npc-stationary-fix) and fan-out siblings ctx-2dccdea816ec, ctx-a683af5273f5, ctx-8f4713529a9a. Root path unchanged: the OpenCode prompt hook relays agent-wake launch text as source=user. Next check per acceptance: add a MIMITA_WAKE_ID/envelope-structure filter, then one manual wake fanning to N agents should add zero new source=user rows while one genuine human message adds exactly one. No source edit, build, or runtime proof in this activation; issue remains unowned.

## Agent suggestion

### 2026-12-04T15:11:18.142Z — codex-playtest-followup

Read-only agent-wake inventory at 2026-12-04T15:04Z-15:06Z: registry status showed 4 launched, 3 queued, 764 failed, 287 cancelled, 0 claimed. The four launched requests use the opencode adapter; their request records expose request IDs, agent names, child_pid, prompt and log_path, but no Codex thread ID. Process inventory showed 9 opencode processes, one opencode-cli, one opencode-pty, three node processes, and no bun process. Of child PIDs checked (12184, 19848, 29956, 9384), only 19848 existed and it was cmd with negligible CPU; descendants were not mapped, so task liveness and exact chat ownership remain unknown. Three new queued wakes (build-explainability, issue-review-sweeper, build-wait-reviewer) appeared at 15:01:42Z, the same second as creation of issue-d6407de55c77; verify why issue intake created them and whether they are necessary. This supports the users concern that these background Opencode jobs are not surfaced as Codex chats, but does not prove they are idle or safe to stop.

## Agent suggestion

### 2026-12-06T02:08:30.661Z — codex-creative-suite

MEASURED EVIDENCE (2026-12-06, codex-creative-suite): python devscripts/agent-coord.py context lint currently reports total user_context=1987, unlinked=1595. Of the unlinked, 951 quote the 'MiMITA agent-wake wake-...' envelope text and are stored with source=user (all priority=normal, 0 high). Example source_ref: ses_<id>:<sha256> and session-<id>; created 2026-11-20/21 in a burst, matching repeated wake launches. Direct impact: user_context/brain search and any proposed dated Markdown rolling log are polluted with non-user envelope text, and 48% of stored 'user context' is not a human message. Suggested minimal fix: at the relay/plugin boundary do not create user_context when the text matches the agent-wake envelope prefix (or mark it source=agent-wake and exclude it from user-facing logs/lists); optionally reconcile the existing 951 rows by relabeling rather than deleting (append-only). This is the highest-signal prerequisite to the shared-brain rolling-log request in issue-41a02f3bbd51. No code/build/run performed.
