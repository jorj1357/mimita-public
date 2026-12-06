# MiMITA events.jsonl size review

## Task

- Task ID: work-2ae07d7468d7
- Session ID: session-993c8c72a394
- Owner: development-overseer
- Focus: issue-879697346dab
- Summary: Measured a live journal, routed the exact user request to the existing event-size issue, and appended a ranked reduction proposal with a reviewer question.
- Status: complete
- Date, time, timezone: 2026-12-06T17:40:00+00:00
- Branch: codex/creative-studio
- Base commit: 3f73dd6f2cd66568c8627c0e46a86a2fe88794b1
- Final commit: 3f73dd6f2cd66568c8627c0e46a86a2fe88794b1

## User direction and durable record

- Preserved the exact request in shared context ctx-2eb768d73d27 and linked it to issue-879697346dab.
- The existing high-priority issue already covers compact NPC telemetry, an event-size budget, events-query statistics, and a compact observer bundle. No duplicate issue was created.
- Appended the live size breakdown, reduction proposal, limits, and a correction for terminal quoting artifacts to the issue thread. The issue was already indexed; the current README diff includes concurrent issue additions by other agents, which are preserved and not attributed to this review.
- Asked reviewer infra-evidence whether per-event bytes/min and a matched compact-bundle proof criterion should be added before defaults change. Message msg-b556c3061d8c; response is not yet known.

## Runtime and journal evidence

- Direct evidence: run 20261206_170635 was live. The server manifest identifies Payload on mimita-pipes with 24 actors (1 client and 23 NPCs); server PID 24780 and client PID 29064.
- Both processes used C:\mimita-v9\.dev\current\mimita.exe with EXE build identity 2026-12-06T14:16:35.666221Z:904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4.
- journal-status.py --run 20261206_170635 --top 12 measured 1001.8 MB total: client 258.7 MB over 3 segments; server 742.9 MB over 8 segments. At the roughly 29-minute process age, that is about 34.5 MB/min overall; the interval is approximate, not a controlled rate.
- Largest event families by bytes: npc.technique 136.6 MB / 183,380 rows; anim.state.changed 79.8 MB / 89,776; npc.movement-metric 77.7 MB / 25,721; server.projectile.tick-cost 71.9 MB / 65,034; collision.capsule-world.solve 41.0 MB / 31,522; npc.nav.result 37.8 MB / 30,288; npc.collision.fall-sample 36.5 MB / 28,536; server.damage.policy_check 36.0 MB / 54,079; performance.frame-slice 30.2 MB / 8,428; npc.attack-gate 25.7 MB / 24,653; payload.cart-trace 25.3 MB / 1,672; payload.npc-home 21.0 MB / 25,133.
- Logs root was 11.40 GB, or 162.9% of the 7.0 GB configured cap; free disk was 26.47 GB. This proves journal retention-cap pressure, not physical disk exhaustion.
- Journal paths are logs/2026-12-06/20261206_170635/client-01/events.jsonl and logs/2026-12-06/20261206_170635/server-01/events.jsonl, with the listed rotated segments.

## Unknowns and limits

- The byte ranking does not establish which records are redundant or safe to remove. Event usefulness must be tested against the issue acceptance questions.
- No per-event bytes/min profile was captured in this sample; family totals are across the selected run.
- Client mode/map fields were blank in its manifest; the server manifest supplies the run mode and map above.
- No code, config, spec, build, or test was changed or run. No behavior-fix or human-acceptance claim is made.

## Decision record

- Problem/evidence: this live 24-actor run wrote about 1.0 GB in roughly 29 minutes, led by frequent NPC technique, animation state, movement, and projectile-cost records. The log tree exceeded its configured cap while physical free space remained.
- Options considered: create a new issue (rejected because issue-879697346dab already owns this scope); immediately lower or suppress event output (rejected because usefulness and failure-diagnosis coverage are not yet measured); append the fresh evidence and propose a bounded, proof-preserving reduction in the existing issue (chosen because it preserves the original request and gives the next owner measurable evidence without changing runtime behavior).
- Falsifiable check: on a matched five-minute 24-NPC visible Payload run, report bytes/min by event family, stay within the configured journal budget, and use the compact observer bundle to identify a deliberately selected stuck actor with route/cart distance, level delta, reversal count, and blocker while preserving required transition/failure evidence. Compare against a raw opt-in slice before changing defaults.

## Validation and limits

- No source or config change, build, or test was performed.
- Changelog validation is recorded after running python devscripts/changelog.py --validate on this file.

## Follow-up live size sample

- At 2026-12-06T17:41:05Z, evidence-watch.py still found run 20261206_170635 active. Client PID 29064 had 304,156,662 journal bytes and server PID 24780 had 872,953,134 bytes, combined 1,177,109,796 bytes (about 1.18 GB decimal) over 3 client and 8 server segments.
- EXE identity remained 2026-12-06T14:16:35.666221Z:904e74fb391e11b342242e6b6c1e4ab201a005945b599ca9eb2e2359b31ce6b4. Server run manifest remained Payload on mimita-pipes with 24 actors.
- This updates total volume only. The per-event family ranking above is still from the earlier journal-status sample and was not refreshed here. No process control was attempted.

