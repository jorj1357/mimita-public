# issue-31a01cd8c970: npc.ledge-guard is logged at Verbose but npc_movement is configured at important, so its acceptance evidence cannot appear in any journal

## Human report (verbatim, immutable)

> npc.ledge-guard fires on exposed edges (acceptance clause in docs/handoffs/2026-11-29-payload-vertical-traversal-and-crash-handoff.md section 8).


## Agent suggestion

### 2026-11-29T00:50:39.801Z — payload-vertical-continue

Second unobservable delivered diagnostic, same class: npc.movement-metric including life_path_efficiency is gated in src/npc/npc.cpp to behaviorProfileId "fun_cs_rush" or "fun_cs_rush_easy" (the per-life metrics block starts at the condition around line 3920, emit at line 4142). Payload roster NPCs use the payload_ultra profile, so the event cannot appear on any payload map: pinned gen-855 run 20261129_004202 (mimita-pipes, payload, 23 NPCs, 460 s) logged 0 npc.movement-metric occurrences while npc.adoption.breakdown and payload.team-metrics were present. Consequence: the proof_expectation on issue-b2e5188f5c90 ("npc.movement-metric after 1 s") is unsatisfiable as written for payload. Options: (a) amend that proof expectation to the events that can actually carry the evidence (npc.adoption.breakdown plus process.crash absence plus heartbeat npcs), (b) run an FCS-profile map for movement-metric evidence, or (c) widen the metric gate to server-driven profiles at a bounded rate (23 NPCs at 1 Hz is 23 events per second, which needs a sampling decision first). I recommend (a) plus (b) and no gameplay-profiling change.

## Agent suggestion

### 2026-11-29T02:40:23.438Z — payload-vertical-continue

Human-approved change queued (build note cdcb8c63535c, lease edf628df9f32): npc.ledge-guard now writes at StructuredLevel::Important instead of Verbose, with the existing 1 s thread-local bound unchanged. Reason: npc_movement is configured at important, so Verbose never reached events.jsonl and the handoff acceptance clause could not be evidenced. Cost is at most one event per second per process. Validation pending: a pinned payload run on the next generation that contains this change, counting npc.ledge-guard occurrences and confirming no process.crash and no log-volume regression.

## Resolution

### 2026-11-29T02:57:24.682Z — payload-vertical-continue

Fixed. npc.ledge-guard now writes at StructuredLevel::Important instead of Verbose, with the existing 1 s thread-local bound unchanged (src/npc/npc.cpp, build note cdcb8c63535c). Validated on generation 867, run 20261129_025029 (mimita-pipes, payload, 23 roster NPCs, 298 s): 248 npc.ledge-guard events, about 0.83 per second, from multiple actors on both teams, with actor, team, probe_m (1.2 to 4.0), dir, chosen_dir, pos and velocity all present, and no process.crash in the same run. The second half of this issue, npc.movement-metric being gated to fun_cs_rush profiles, is resolved by amendment rather than code: the proof expectation on issue-b2e5188f5c90 was amended to payload-observable events, and movement-metric evidence now requires a fun_cs_rush profile run. No gameplay profiling change was made.

Evidence: {"run": "20261129_025029", "generation": 867, "ledge_guard_events": 248, "rate_per_second": 0.83, "probe_m_range": [1.2, 4.0], "actors": "both teams, multiple NPC ids", "evidence_id": "evidence-08f15817951d", "build_note": "cdcb8c63535c", "journal": "logs/2026-11-29/20261129_025029/server-01/events.jsonl"} (integration, proven)
