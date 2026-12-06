# Overseer: shared context, repeat friction, and event volume

## Task

- Task ID: work-962a767d5c39
- Session ID: session-9a0584476702
- Owner: agent-mimita-overseer
- Focus: issue-91e3384b219b, issue-879697346dab
- Summary: Measured current journal volume, confirmed the shared user-context record, and added proposals for scoped agent context, source-side telemetry budgets, and recurring-friction grouping.
- Status: complete
- Date, time, timezone: 2026-12-06T18:28:07+00:00
- Branch: codex/creative-studio
- Base commit: 3f73dd6f2cd66568c8627c0e46a86a2fe88794b1
- Final commit: 3f73dd6f2cd66568c8627c0e46a86a2fe88794b1

## Pre-existing shared changes

The checkout contained concurrent source, config, spec, handoff, and issue changes. This activation did not edit source or config and did not claim those changes.

## User direction and durable routing

- The exact user message is preserved as shared context `ctx-d93dbfa79c84`, primary-linked to `issue-91e3384b219b`, and related-linked to `issue-879697346dab`.
- Added proposals to the existing issues. No new issue was created because both concerns already have active issue threads.
- Sent the awareness issue owner an issue-linked review request covering frontend capture, separating human prompts from agent delegations, scoped brief injection, and duplicate friction intake.

## Evidence

- Filesystem snapshot: 119 files matching `logs/2026-12-06/**/events*.jsonl` totaled 5,771,651,940 bytes (5.375 GiB). The largest file was 121,145,870 bytes (115.53 MiB); many rotated segments were approximately 100,000,000 bytes (95.37 MiB). This is a mixed-run daily aggregate, not a single run or event-family attribution.
- Live run `20261206_182126`: map `mimita-pipes`, mode label `Payload - mimita-pipes 24 actors (1 client + 23 NPCs) server perf`, server PID 20652, client PID 24272, executable build identity `2026-12-06T14:16:35.666221Z:904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4`. Around 18:24 UTC, separate `events-query.py --stats --json` snapshots measured server 61,508 events / 57,756,044 bytes over 150.86 seconds (407.7/s) and client 28,213 / 25,439,495 bytes over 147.45 seconds (191.3/s); both reported zero bad lines. These sequential snapshots are not one synchronized total.
- Largest server families in that sample included `npc.technique` (14,143; 10,481,503 bytes), `npc.movement-metric` (1,896; 5,717,706), `server.projectile.tick-cost` (4,702; 5,170,007), `anim.state.changed` (3,945; 3,502,422), and `server.damage.policy_check` (4,844; 3,207,595). Largest client families included `performance.frame-slice` (624; 2,229,110), `player_visuals.outline_pose` (2,161; 2,023,137), `actor.replica.trace` (2,167; 1,792,696), and `actor.pose.interpolation` (2,139; 1,689,299). These are candidates to inspect, not events proven safe to remove.
- The mode label said 24 actors, but the observed server command line included `--npcs 5`; actual roster was not verified. This run is not accepted as the issue's 24-NPC proof.
- Coordinator data showed six separate open `in_review` issues with the identical `Wait over budget: game-dll-build at game_build` title and identical wait-budget summary. This establishes duplicate-shaped records, but not that all six share the same underlying cause.
- The shared context list also contains long read-only watcher instructions labeled `source=user`; this supports a role-attribution concern in the context stream, not a claim that every frontend behaves this way.

## Decision record

- Problem and observed evidence: The user wants less repeated context and smaller, more useful `events.jsonl`. The exact message is in the brain, but shared context capture is frontend-dependent and does not by itself ensure every agent loads the relevant decision. Today's mixed journal tree was 5.375 GiB, and a live sample showed high-volume event families; the matching run's actual NPC count is uncertain.
- Options considered: Delete or rewrite old journal records (rejected because it would destroy append-only evidence); silence high-volume events immediately (rejected because their diagnostic and proof value has not been checked); keep all raw detail in the default stream (rejected as it does not address the measured volume); append evidence and propose source-side budgets, anomaly ring-buffer detail, scoped issue briefs, and occurrence grouping (chosen).
- Why this option: It preserves evidence and exact human wording while giving issue owners measurable next checks; it does not guess which event types are dispensable or conflate all agent prompts with human intent.
- Falsifiable check: On a confirmed, pinned five-minute 24-NPC run, `events-query.py --stats` reports per-family counts/bytes, total bytes/min meets a numeric budget, and the compact observer bundle still answers the stuck-actor questions. In an adapter matrix, a unique user phrase is stored exactly once with its author role and stable source reference, linked to the right issue, acknowledged at capture, and visible in the next relevant agent brief without being restated. Repeated identical friction fingerprints append separate occurrence evidence to one canonical issue while distinct causes remain separate.
- Rollback: No code, config, specification, journal, or issue history was deleted or rewritten. Proposals can be revised in the issue discussion; prior evidence remains append-only.

## Changed records

- `docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md`: appended the capture-role/scoped-awareness proposal and evidence of six duplicate-shaped build wait issues.
- `docs/issues/improvement/20261206-compact-npc-observation-telemetry-event-size-bud-issue-879697346dab.md`: appended the 5.375 GiB daily aggregate, a live run event-family snapshot, and a source-side budget proposal.
- `docs/issues/README.md`: refreshed by the coordination tool after issue/context linking.
- `docs/changelog/2026-12-06/20261206_1828-overseer-context-and-event-volume.md`: added this session record.

## Validation and limits

- `python devscripts/agent-coord.py sync`, `board`, and `python devscripts/dev-loop.py --status` were checked. At the last status observation the shared dev-loop still reported a game DLL build in progress (two jobs, CPU 100%, about 2152 MB); this activation did not request, approve, or start a build.
- `python devscripts/evidence-watch.py list --json` and `python devscripts/events-query.py` were used read-only. No process was controlled.
- No code tests, build, or runtime behavior change was attempted. The telemetry proposal remains unimplemented; the actual NPC roster and the safety of reducing each high-volume event remain unknown.

## Late-arriving user context routed during review

- A new OpenCode prompt appeared in the subsequent coordinator sync as `ctx-c81a7bac3774`; it was captured verbatim but had no issue link. I linked it primarily to the existing client AI controller issue `issue-f8873319f12b` and related to client/server performance issue `issue-8bfc1ca56222`.
- The request adds acceptance detail for objective/enemy selection, teammate spacing, human-like aim, air-strafe/rocket-jump and wall-jump recovery, and visible tests using the controller. I appended those criteria to the existing issue discussion and notified its owner `arcade-collision-elite-proof`; no new issue or run was started.
- This is direct evidence that the prompt capture path worked and that issue routing still needs an agent step. It does not prove all frontends or recipients receive the prompt automatically.
