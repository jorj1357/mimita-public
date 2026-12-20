# issue-2f5cf2405969: Wait over budget: game-dll-build at game_build

## Human report (verbatim, immutable)

> game-dll-build wait at game_build exceeded the wait budget


## Agent suggestion

### 2026-12-16T01:13:38.606Z — opencode-creative-platform-agent1

Build postmortem recorded (AGENTS gate 6) for `game-dll-20261216T004823316459Z-b08bd7` / build-request-d4421570c000:
- Outcome: SUCCESS/published generation 1304, revision 9dc1804f95b3d96001b50fa6bd92842b3e1d9b70395f218f055ab4b98a8d2fc5, status ok, 761 sources, 110 compiled, 652 skipped, DLL build/game/generation-1304/game-g1304.dll. Notes: defb8eb487c6 (C01), 9abe8b7b6188 + 9e44bb998e36 (C02), 388bda450ca9 (C05).
- Measured time: total 1373.0s (compile 1324.9s, link 4.0s, object_scan 10.9s, publish 0.7s, validation 0.6s); queue_wait max 1309.0s, mean 117.6s; budget 180s -> over 7.6x.
- Largest measured cause: 110-TU recompile/queue contention, driven by changed header fanout (`src/vehicles/vehicle-system.h` 25 dependents; vehicle-control-arbiter.h; vehicle AI integration was in the same shared snapshot) plus host resource pressure (peak CPU 100%, min free RAM 534 MB; worker capacity oscillated 1<->2 via host_saturated_aggressive_jobs/memory_aware_jobs). Slowest TUs: map-editor.cpp 97.2s (queue 218s), main-systems.cpp 86.5s (queue 132s), server-policy-module.cpp 52.6s, vehicle-system.cpp 44.4s (queue 512s), server-gamemode.cpp 43.8s (queue 686s). 32 object-cache invalidations (terminal.h dependents).
- Postmortem suggestions: reduce include/PCH fanout/split map-editor/main-systems; move concurrent builds/tests off critical path; worker pool starved/contended.
- Actions before next build request: (1) runtime-verify C01/C02/C05 on generation 1304 first (no rebuild yet); (2) queue/batch C03+C04+C10 source edits with build notes and check `dependency_graph.py --affected` for any header change (avoid broad headers terminal.h/vehicle-system.h/main-systems); (3) set realistic expected seconds / schedule when host contention lower; (4) record any avoidable failure (71ee4d 638s C02 `return luaL_error` compile error; 45cfceca1360 snapshot race from Agent1 WIP C10 file removal) as build-friction with evidence.
- Also recorded earlier: build-request-45cfceca1360 failed in ~13s because Agent1 created/removed a C10 WIP file in the shared tree while 45cf snapshot was in progress (FileNotFoundError src/terminal/creative-asset-commands.cpp); WIP files now staged outside repo; fresh clean notes/request d442 succeeded. Lesson: do not add/remove compiler-input files during snapshot/build; stage WIP outside repo until build completes.

## User context

### 2026-12-19T01:51:29.829Z — opencode

<!-- user-context:ctx-60df6cf625d2 -->
Context: `ctx-60df6cf625d2`
Source reference: `ses_d7400c57fffezr0Vy1j8rqWxIx:msg_28bff3ac6001x62dwRF27iwAs0`

> MiMITA agent-wake wake-4e433b71ba18 | agent build-wait-reviewer | issue issue-2f5cf2405969 | task: Review build/test wait issue issue-2f5cf2405969. The wait is game-dll-build at stage game_build, elapsed 61.161s, wait_id game-dll-build:2026-12-16T00:09:07.... | full prompt follows; if missing read C:\mimita-v9\.dev\agent-wake\logs\2026-12-16T00-10-10.013Z-build-wait-reviewer.prompt.txt
> 
> Wake request: wake-4e433b71ba18
> Coordination agent: build-wait-reviewer
> Issue: issue-2f5cf2405969
> 
> First run:
>   python devscripts/agent-coord.py begin --agent build-wait-reviewer --task "wake test"
>   python devscripts/agent-coord.py sync --agent build-wait-reviewer
>   python devscripts/agent-coord.py observe issue-2f5cf2405969 --agent build-wait-reviewer
> 
> The sync result includes a brain_check with your current issue and claimable work. Review it before acting. When you send, ask, or reply, review the returned brain_check; if the message discusses an issue, pass --issue <id> so the discussion is appended to that issue. Use `python devscripts/agent-coord.py issue suggest <id> "<suggestion>" --agent build-wait-reviewer` to append a standalone idea. Avoid duplicate issues and unrelated status notes. Claim work only when you choose to own it, using `python devscripts/agent-coord.py next --claim --agent build-wait-reviewer`.
> 
> Prior-mention recognition (required before asking the user to repeat a requirement):
>   - Use the latest user context in sync/brain_check to identify the request. Find the canonical issue by explicit ID or careful issue search, then read `issue brief <id> --cold`.
>   - The brief's user_context_recurrence gives the total distinct user messages linked to that issue and recent quote excerpts. This total is issue-wide; count only excerpts that refer to the same requirement.
>   - Same stable source_ref retries count once. Separate user messages count separately. Do not claim semantic matches when uncertain.
>   - Before replying, tell the user the confirmed number of matching mentions, cite the issue/context IDs, and state what is implemented and what proof is still missing. If the match is uncertain, say what you found and label the count uncertain instead of asking the user to repeat the request.
> 
> Evidence-gap review and collaboration:
>   - Review `brain_check.build_resource_gaps` and compare the issue's acceptance criteria with the evidence actually available. A missing sample is unknown, never zero.
>   - For each new gap_key, append one evidence-backed suggestion to the best existing issue (create a complete issue only if none fits), then use an issue-linked coordination message to ask the relevant agent to review the evidence and agree on the smallest useful next check. Check the issue for that gap_key first to prevent duplicate reports.
>   - If the gap blocks your current goal and a safe in-scope fix is clear, claim and implement it under normal ownership/build rules. Otherwise leave an explicit owner, next step, and unknowns; do not infer causes, auto-close issues, or self-approve runtime proof.
> 
> Do not invoke a compiler, build.py, a module worker, or a second dev-loop. The root dev-loop is the only builder. Use isolated test runs and the normal game commands. Inspect the exact run's events.jsonl for required and forbidden events. Report the first divergence, evidence, and confidence back to the issue. Follow AGENTS.md; edit code under normal ownership and build-approval rules. Commit only when the task or user asks.
> 
> Proof-first completion:
>   - Review `proof status` and your task's proof record before claiming completion.
>   - A build is not behavior proof. Use the exact pinned run journal and required events.
>   - If issue context is missing, run `issue readiness` and add the missing reproduction, expected behavior, acceptance, paths, or proof expectation with `issue context`.
>   - If you are waiting for a build/test, use `next --mode waiting` to take a missing-field, missing-evidence, stale-proof, or review-only task. Never edit a file leased by another agent.
>   - Do not close a behavior issue without proven integration/unit evidence or a reasoned exemption.
> 
> Requested work:
> Review build/test wait issue issue-2f5cf2405969. The wait is game-dll-build at stage game_build, elapsed 61.161s, wait_id game-dll-build:2026-12-16T00:09:07.798Z.
> 
> Do not edit source or claim files owned by another agent. Inspect the issue and dev-loop journal, complete any missing reproduction, expected behavior, acceptance, paths, or proof expectation, and append the review and evidence to the issue. If the wait recurs, add the occurrence instead of creating a duplicate issue. If a code fix is needed, report it with evidence and claim it separately.
