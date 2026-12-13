# MiMITA titlebar X close: continuation handoff

**Date:** 2026-12-13  
**Checkout:** `C:\mimita-v9` (shared checkout; preserve current branch and all other agents' changes)  
**Canonical issue:** `issue-c260b5d28396`  
**Rule:** `R-WINDOW-CLOSE-01`  
**Current owner:** continue from the shared issue and coordinator state; do not assume the previous assistant's lease or task ownership.

## Goal

Make pressing MiMITA's titlebar X close the visible client instead of leaving a visible Windows “Not Responding” window. Finish the already-started fix with a fresh executable and live proof. Do not claim it is fixed based on the source diff or a successful build alone.

The exact user report is preserved in [issue-c260b5d28396](../issues/bug/20261213-mimita-titlebar-x-leaves-the-client-unresponsive-issue-c260b5d28396.md). A duplicate issue, `issue-3032d4b8fd2b`, is deferred as a duplicate; keep all work on the canonical issue.

## Current state

- Source implementation exists in the shared tree, authored by the other issue owners:
  - `src/renderer/renderer.cpp`: installs `glfwSetWindowCloseCallback` and hides the window from the close callback.
  - `src/main.cpp`: emits `game.client.close-request` and arms a 5000 ms resident shutdown watchdog.
  - `src/host/host-runtime.cpp`: hides the window as a safety net and emits ordered `game.host.shutdown.stage`, `game.host.shutdown.completed`, and timeout events.
  - `docs/specs/input/host-window-capability.md`: adds rule `R-WINDOW-CLOSE-01` and its decision record.
- This handoff author did not change those source files. Preserve other agents' edits and coordinate before editing them.
- No fresh executable with these changes has been verified. No post-fix visible close trial has run. Issue completion and human acceptance are both pending.
- The last observed dev-loop state was `batch_build_queued`, while the shared game build was building revision `09ed8a6a195f`. The last observer update said attempt `game-dll-20261213T181532195498Z-ce3c05` had reached 10/105 RocketSim/Bullet units at 18:28:05Z. Refresh status before acting; this may now be terminal.
- Source generation was 89 when the cold+game batch was sealed. The published EXE is still the old artifact `2026-12-10T19:09:50.806543Z`, with `latest_source=20` and `stale=True`. Current published game generation was 1206 at last verification.
- An earlier attempt, `build-request-352766a7e3f7` / `game-dll-20261213T175030999030Z-13652b`, failed before compiling MiMITA sources. First error: `C:\mimita-reference\rocketsim\src\Math\Math.cpp:80:54: error: 'M_PI' was not declared in this scope`. Postmortem `.dev/build-timings/game-dll-20261213T175030999030Z-13652b.json` reports 1292.686 s and 0 compiled sources. This is recorded in the canonical issue and build-friction issue `issue-17965b2d87bb`.
- A later RocketSim dependency change to `-std=gnu++20` was made by its owner. The active attempt at handoff time is the first attempt to compile that dependency with those flags; do not revert or take ownership of the dependency fix.
- `build-request-be4de10a394a` is associated with the current active build and the source generation. Its author/owner is `rl-contact-plan`; `observe-17cb5f` reported a cold+game batch already sealed at generation 89 behind the dependency build. Confirm the queued batch ID and exact inputs from dev-loop records. Do not seal another build or start a competing build.

## Reproduction and proof already collected

Pre-fix evidence only:

- Visible CUA close on an older client left a DWM ghost titled `mimita.exe (Not Responding)`, but HWND-to-PID/run correlation was not established. Do not treat that as a pinned proof.
- Stronger pinned pre-fix observation: run `20261213_174838` on EXE `2026-12-10T19:09:50.806543Z`, game generation 1206. `WM_CLOSE` left the window visible; Windows reported `Responding=False` at 5019 ms; the process exited naturally at 5193 ms. This shows a visible unpumped window during cleanup. It also means a strict 5000 ms forced process-exit deadline may interrupt normal cleanup; assess this risk with the code owner before asserting that process exit itself must be under 5000 ms.
- Another pre-fix run `20261213_174159`, client PID 29656, observed the window unresponsive at 314 ms and the process exiting at 1584 ms. Its journal showed multiple worker-stop stages accumulating while the window was visible. Keep process identity and journal limitations in mind.
- Do not stop or adopt any pre-existing human/peer process. Do not reuse the old executable as post-fix proof.

## Next actions, in order

1. Run `python devscripts/agent-coord.py --agent <new-agent-name> sync` and inspect the coordinator board, issue discussion, current build queue, and any wake messages. Claim/continue `issue-c260b5d28396` only if unowned; coordinate with `observe-17cb5f`, `rl-contact-plan`, and `luau-editor-spec` because each has reported ownership of build/proof work.
2. Read `AGENTS.md`, `docs/ROUTER.md`, `docs/specs/dev-loop/agent-lanes-build-authority.md`, `docs/specs/dev-loop/change-to-evidence-latency.md`, `docs/specs/dev-loop/agent-coordination.md`, `docs/specs/dev-loop/agent-proof-and-verification.md`, `docs/specs/dev-loop/agent-build-queue.md`, `docs/workflows/runtime-scenario-validation.md`, and `docs/specs/input/host-window-capability.md` before further source/build actions.
3. **Do not wait in the main agent for the active build.** Use the existing read-only observer's terminal notification. If no observer remains, assign one a read-only watch of the specific current attempt. Continue independent review while it runs. At terminal state, read its `.dev/build-timings/<attempt>.json` postmortem and the exact `build/game/current.json` / EXE artifact manifest. Record the first error and measured causes in the issue.
4. If the queued cold+game batch runs, verify that its published artifact is an EXE newer than `2026-12-10T19:09:50.806543Z` and that the build manifest/changed-source data actually includes `src/main.cpp` and `src/renderer/renderer.cpp`. Verify `src/host/host-runtime.cpp` is included if shutdown-stage journal assertions are required. A game-DLL generation alone is not the needed close-fix artifact.
5. If no cold EXE is queued or published, coordinate the exact owner and use the single approved root dev-loop path. Follow the build approval protocol; do not invoke a compiler, `build.py`, a second dev-loop, or a duplicate build. Note the failed `M_PI` dependency build is a separate issue from the close behavior.
6. Only after the exact fresh EXE is available, start an isolated **visible** client through the root dev-loop, pin the EXE/build and game generation, and run three controlled `WM_CLOSE` trials against that owned client. Use the actual client HWND/PID/run identity. Do not use the desktop user's window or another agent's process.
7. For each trial, collect external window existence/responsiveness and process exit timing plus that exact run's `events.jsonl`. Required event chain: `game.client.close-request` → ordered `game.host.shutdown.stage` events → `game.host.shutdown.completed`; require no `game.host.shutdown.timeout` or `game.host.shutdown.watchdog-timeout`. Assert the visible window is removed promptly and the exact process exits. Report actual times, run IDs, EXE ID/SHA, game generation, and journal paths.
8. Assess the 5000 ms deadline against measured shutdown. The pre-fix process exited naturally at 5193 ms. Do not accept a watchdog that blocks on logger flush or silently truncates cleanup. If the measured UI-hide behavior is good but process-exit latency exceeds 5000 ms, separate those acceptance claims and update the spec through the owner discussion before changing behavior.
9. Exercise the existing close/cursor regressions and the issue's journal assertions. If using a checker, mutate it so missing close-request, reversed stage order, over-budget total, or a timeout event each fail. Real visible close trials remain primary evidence.
10. Record build proof separately from runtime proof and human acceptance. Only close the issue after verified `runtime_proven` proof; leave human acceptance pending for the user.

## Event-driven continuation (avoid build waiting)

- A read-only build observer already exists as `/root/window_close_build_observer`; the previous top-level agent has also registered durable wake requests for the current attempt. Check `python devscripts/agent-wake.py status` and `python devscripts/agent-wake.py list` before creating duplicates.
- Use `python devscripts/agent-wake.py add --agent <new-agent-name> --issue issue-c260b5d28396 --when build-published --adapter opencode --attempt-id <exact-attempt> --prompt "Read AGENTS.md and docs/handoffs/2026-12-13-mimita-titlebar-x-close-handoff.md; inspect the terminal build and continue the pinned runtime proof."` and a corresponding `--when build-failed` request if there is no existing wake for that attempt.
- Do not sleep/poll in the primary agent. An observer watches the exact attempt and the durable wake starts a new top-level OpenCode session on the terminal event. After a terminal dependency publish, the resumed agent should inspect whether the already-sealed cold+game batch has started; then register the next exact build event if needed.
- The user specifically requested that build completion wake the continuation agent. Preserve the wake ID, status, and resulting OpenCode session in the canonical issue.

## Coordination and ownership

- Canonical issue: `issue-c260b5d28396`.
- Deferred duplicate: `issue-3032d4b8fd2b`.
- Implementation owner reported: `observe-17cb5f`.
- Cold+game batch reported sealed by `observe-17cb5f` at source generation 89.
- Runtime proof owner offered: `luau-editor-spec`; `rl-contact-plan` also stated it could own visible proof. Confirm one proof owner and do not duplicate runs.
- Current EXE/build source tree is heavily shared and contains unrelated work. Do not revert or overwrite it.
- Check `python devscripts/agent-coord.py board` and `python devscripts/agent-coord.py --agent <name> inbox` for recent replies. A previously sent root question about ownership may still be unanswered.

## Not proven / must not claim

- The titlebar X fix has not passed a post-fix live run.
- The active dependency build is not itself the EXE proof.
- A successful build or a journal-only assertion does not prove the window disappeared or that Windows did not show “Not Responding.”
- No post-fix runtime proof or human acceptance exists at handoff time.
- The 5000 ms watchdog's end-to-end reliability is unresolved; logger flush may block, and a pre-fix natural exit took 5193 ms.

