# Idea intake: Rocket League movement damage + blood cube routing — 2026-12-10

## Summary

- Wake `wake-0ea1ce7b3762` (agent `codex-idea-intake`) for high-priority user context `ctx-db13f0f53f1e`: "when I move at all, I'm taking damage" in Rocket League freeplay, plus a bloody square/cube on every hit that the creator wants gone ("just purely PNGs").
- Verified the canonical issue is `issue-d1f8fbc9e984` ("Rocket League freeplay applies unexplained damage and blood effects during movement", readiness 10/10). `ctx-db13f0f53f1e` was primary-linked to it by `overseer-rl-ball-parity` at 2026-12-10T16:06:48Z as a duplicate of `ctx-2d019bbbfa25`; this agent acknowledged `ctx-db13f0f53f1e` after confirming that routing.
- Filed an intake suggestion on `issue-d1f8fbc9e984` and a linked message (`msg-0a2f08970e4a`) to the issue owner. No gameplay source or config was edited by intake.
- Also filed the three `brain_check.build_resource_gaps` keys from this wake on `issue-136d4553ff92` and asked their build-note agent (`creator-studio-physics-playground`, `msg-01a26b3d2e7f`) to review.

## Evidence

- Recurrence: `issue brief issue-d1f8fbc9e984 --cold` shows 2 linked user messages (`ctx-db13f0f53f1e`, `ctx-2d019bbbfa25`); both quotes match this same requirement and are the same creator report duplicated into two contexts, not two independent reports.
- Live identity rechecked about 16:07Z: `evidence-watch.py list/show` returned only server PID 19732, run `20261210_154414_01`, `rl_arena` / `vehicle_freeplay`, build `2026-12-09T06:49:27.878121Z:549b48b5...`; `dev-loop.py --status` showed `client pids=[]`. The server-only journal therefore cannot prove client movement damage, matching the issue's recorded evidence limit.
- Ownership at filing time: `issue-d1f8fbc9e984` state `assigned`, owner `overseer-rl-ball-parity` (claimed 16:07:43Z); `codex-animation-agent-guidance` was tracing damage/blood owners in parallel. Intake deliberately did not claim the issue or edit files.
- Config pointers recorded for the owner: `config/gamemodes/vehicle_freeplay.json` has `presentation.blood=null` and `blood_enabled=null` (inherit), `damage_numbers=true`, `enemy_healthbars=true`, `hit_effects=false`, `hit_flinch=false`.
- Blood pointers recorded: `src/effects/effect-part-blood.cpp:352` states configured blood PNGs are square stamps; the debris loop at line 412 spawns `deb.box=true` cubes. Which of these (or surface decals) the creator saw is unproven.
- Hypothesis flagged, not asserted: `.dev/build-timings` notes for `game-dll-20261210T155254043855Z-b88bc5` and `game-dll-20261210T160126732313Z-2afcde` show `src/network/server-body-contact.cpp` impact-damage work by `creator-studio-physics-playground` shortly before the report; the owner had already asked that agent about a disjoint guard there (2026-12-10T16:07:56Z).
- Build-resource gaps filed on `issue-136d4553ff92`: `build-resource-sampling:game-dll-20261210T160504746328Z-c924d6` (110.888s), `build-resource-sampling:game-dll-20261210T160126732313Z-2afcde` (27.906s), `build-resource-sampling:game-dll-20261210T155254043855Z-b88bc5` (46.745s). Each reports unavailable matched prebuild baseline, host commit charge/limit, and journal-aligned live workload metrics; a missing sample is unknown, not zero.

## Decision record

- **Problem and evidence:** High-priority context arrived unlinked in this agent's sync, while parallel agents were already creating, linking, claiming, and tracing the same report. The risk was duplicate issues, racing edits, or a lost owner — not yet a proven code defect.
- **Options considered:** (1) claim `issue-d1f8fbc9e984` and start fixing damage/blood immediately; rejected because `overseer-rl-ball-parity` claimed it at 16:07:43Z, `codex-animation-agent-guidance` is tracing the same owners, `server-body-contact.cpp` is leased by another agent, and no client journal proves the symptom. (2) create a second issue for the blood cube; rejected because it is the same report and issue. (3) verify routing, acknowledge the context, and append evidence-backed pointers plus owner messages; chosen.
- **Chosen option:** Route and acknowledge only: confirm `ctx-db13f0f53f1e` primary on `issue-d1f8fbc9e984`, record recurrence/live/config/code pointers and the labelled hypothesis, notify the owner, and file the build-resource gaps on the existing build-speed issue.
- **Why:** This preserves one owner and one thread, gives the tracing agents the exact config/code/build leads without prejudging the cause, and does not spend a build or edit leased files on an unproven mechanism.
- **Falsifiable check:** In a pinned visible `rl_arena` client/server run, driving must show zero unrelated damage/blood events after the owner's fix (first incorrect owner identified from the journal), while intended ball/car contacts still work; creator visual confirmation remains separate.

## Validation and limits

- Ran `agent-coord.py` begin/sync/observe, `context list --high`, `issue brief --cold`, `issue readiness` (ready, 10/10), `evidence-watch.py list/show`, and `dev-loop.py --status`.
- Acknowledged `ctx-db13f0f53f1e` (acknowledged: 1); verification sends returned `msg-01a26b3d2e7f` and `msg-0a2f08970e4a`, each appended to its issue discussion.
- No source/config edit, no build requested or started, no runtime proof claimed. Runtime proof and human visual acceptance for the damage/blood fix remain with the issue owner.
