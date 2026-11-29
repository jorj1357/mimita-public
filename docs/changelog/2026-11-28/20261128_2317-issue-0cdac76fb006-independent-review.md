# Independent bounded review of issue-0cdac76fb006

- Task ID: wake-ffe9243baae0
- Agent: issue-review-sweeper
- Focus: one read-only review of the small-desktop proof standard issue, its task/proof, the exemplar dashboard monitor-retention proof, gui.py region drift, the dashboard live/saved state after today's restarts, the keepalive journal, and build/runtime identity
- Summary: Appended one independent review (review id 602, verdict `inconclusive`) to `issue-0cdac76fb006`. No source edit, build request, test run, close, restart, proof exemption, owner change, or fix claim.
- Status: complete (review only)
- Date, time, timezone: 2026-11-28T23:17Z, ISO 8601

# Pre-existing changes

- The shared checkout contains extensive pre-existing modifications from other agents and an active batch build. This session edited no source, reverted nothing, and touched only the issue record through `agent-coord.py`, coordination state, and this changelog. No compiler, `build.py`, module worker, second dev-loop, or game runtime was invoked.

# Requested behavior

Run one bounded independent review of `issue-0cdac76fb006`: inspect issue brief/readiness, proof status, linked artifacts, and the latest relevant journals; append one evidence-grounded review with observed facts, inference/uncertainty, contrary evidence, and a next discriminating check; then a short development-process review with one specific proposal to the best existing improvement issue (or none if unsupported). Do not edit source, build, close, or claim a fix.

# Specification alignment

- AGENTS.md gates 0b/0c/0d, 2, 3, 4: coordination begin/sync/observe; observations separated from inference; no compiler/build/second dev-loop in a review wake.
- `docs/specs/dev-loop/dashboard.md`: the dashboard must persist its normal size/position and restore them on startup; keepalive must leave a user-placed window where it is; monitor coordinates may be negative.
- `docs/specs/dev-loop/agent-proof-and-verification.md`: a build or a live process is not behavior proof; acceptance requires a pinned run journal with the required event.

# Exact implementation changes

None. No source, specification, or configuration change.

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `docs/issues/improvement/20261120-make-small-desktop-behavior-fixes-discoverable-a-issue-0cdac76fb006.md` | 8 reviews (ids 46/191/288/372/435/491/555) | + review id 602 | required independent review record | remove only the appended review text |
| `.dev/agent-coord/brain.db` | no review id 602 | review id 602 | coordination record | restore from backup if withdrawn |
| `docs/changelog/2026-11-28/20261128_2317-issue-0cdac76fb006-independent-review.md` | absent | new changelog | one changelog per repository-touching session | delete file |

# Contract / ABI changes

None.

# State / schema changes

- `issue_review` added review id 602 to `issue-0cdac76fb006` (verdict `inconclusive`; state stays `in_review`, owner unchanged). No proof, task, or ownership mutation.

# Diagnostics

- Readiness: `ready=false`, score 1/8, missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk; the only linked task `small-desktop-state-evidence-standard` is still `open`.
- Proof `task-proof-bac2b095c7af` still `unproven`, `verified_utc` empty, evidence empty. Pinned doc hashes still stale and unchanged since 11-24: `issue-intake-and-triage.md` 56d48ea9... vs current f3d370b5...; `agent-proof-and-verification.md` 9d2eaefb... vs current eaef36e8....
- Proof `task-proof-ed45c1b9e923` still `stale` ("source changed: devscripts/dev_loop/gui.py"). Current gui.py sha256 7ea166fb... (11-27 sweep: 994c577b...), changed by d1d1df34 / 7cbbbbbb / ca30ff64 (HEAD ca30ff64, 2026-11-28T17:54Z). Direct byte extraction vs proven d3368058: `_window_bounds`, `_tk_geometry`, `persist_window_geometry` IDENTICAL; `close_view` DIFFERS (adds `state["closing"]=True`, cancels five loop timers plus the geometry after_id, puts None on two queues, then root.destroy(); `persist_window_geometry()` still runs first). `dashboard-keepalive.py` still matches recorded d3cc3e94....
- Deliverable (the reusable small-desktop/persistent-desktop proof standard) is still absent from docs.
- New dashboard restarts: `dev-loop.dashboard.attach` logged dashboard_pid=26600 at 2026-11-28T21:15:44.318Z, dashboard_pid=29272 at 21:49:49.353Z, and dashboard_pid=14688 at 22:14:28.068Z. Current dashboard PID 14688 (`pythonw dev-loop.py --dev-loop-role=dashboard --profile npc-navigation --no-terminal-relaunch --launch-mode 59 --visible`), created 2026-11-28 17:14:27 local.
- New live state: PID 14688 has exactly one TkTopLevel window, hwnd 329620, visible, not minimized, rect [-1885,95,-625,910] = 1260x815 at (-1885,95); `.dev/dashboard-ui.json` (mtime 2026-11-28 18:13:10 local / 23:13:10Z) is "1260x815+-1885+95", saved==live on the secondary. Changed from 11-27 primary 781x752+78+31.
- Keepalive still not continuous: `.dev/dashboard-keepalive/events.jsonl` ends at 2026-11-26T22:44:09.589Z (6,042 lines; that event restored the ConsoleWindowClass console, per the 11-26 finding); zero 11-27/11-28 samples, no keepalive process, no startup-geometry record. This sweep did NOT run keepalive; the dashboard window was enumerated directly by class and saved state read.

# Validation

- `agent-coord.py begin/sync/observe`, `issue brief`, `issue readiness`, `proof status`, source/doc SHA-256 via Get-FileHash, `git log`/`git show` region extraction, direct Win32 window enumeration with class names, dev-loop journal reads.
- `issue review` appended review id 602.
- No compiler, build request, module worker, second dev-loop, or game runtime was invoked. No dashboard close/restart performed.

# Findings

1. The standard deliverable is still unimplemented; readiness remains 1/8 and the only task is open with an unproven, stale-pinned proof.
2. Today produced three natural dashboard attachments in under an hour and the dashboard now sits on the secondary at saved==live, but no keepalive sample or startup-geometry event brackets any transition, so the move cannot be classified as restore vs snap. The exemplar fix remains FIXED and no snap is demonstrated.
3. gui.py changed again but the three geometry primitives remain byte-identical to the proven commit; only close_view still differs and is untested for save-before-exit.
4. The exemplar proof remains whole-file stale even though the geometry functions are unchanged; the pinned workflow doc hashes for the unproven task also remain stale.

# Confidence

High on readiness/proof-hash facts, the live/saved secondary geometry, the attach PIDs/timestamps, and the keepalive/journal timestamps (direct reads). Moderate on the cause and date of the move to secondary. Unknown: whether retention survives three close/reopen cycles from a known secondary position, and whether the expanded close_view path affects save-before-exit.

# Proof

No proof claim. Read-only review; evidence is source-tier, runtime-state-tier, and journal-tier. No behavior change introduced.

# Regression review

- Regression entry appended: no
- Why: no confirmed code change or fix; observations recorded on the issue.

# Human acceptance

- Visual, gameplay, multiplayer review: none (not applicable)
- Still unverified: three close/reopen cycles captured with class-filtered TkTopLevel rects, `.dev/dashboard-ui.json` before/after, one dashboard PID per cycle, and geometry written before exit.

# Agent handoff context

- Owner: `dashboard-position-proof`.
- Next exact step: make the sampler class-exact (or sample the TkTopLevel hwnd directly), then with the dashboard on the secondary run `python devscripts/dashboard-keepalive.py --interval 5` (no `--focus`) for 10 minutes and do 3 close/reopen cycles; per cycle record class-filtered TkTopLevel hwnd+rect, `.dev/dashboard-ui.json`, one dashboard PID with the old PID exited, and the `dev-loop.dashboard.attach` line. Then re-pin `task-proof-bac2b095c7af` to f3d370b5.../eaef36e8... and re-verify `task-proof-ed45c1b9e923` by the named geometry+close_view region.
- What another agent should not redo: do not treat a title-matched keepalive sample as dashboard evidence, do not infer a snap from saved==live or from a move to secondary, and do not claim retention from natural restarts alone.

# Automatic evidence

- Git status: shared dirty tree preserved; this session added one issue review, coordination DB changes, and this changelog.
- Build identity: dev-loop reports lifecycle=batch_build_queued, game-build generation 845 building; unrelated to this issue; no build requested.
- Journal paths checked: `.dev/dashboard-keepalive/events.jsonl`, `.dev/dashboard-ui.json`, `logs/2026-11-28/*/dev-loop/events.jsonl`; live windows via Win32 on PID 14688.

# How to reverse

- Remove only the appended review (id 602) text from the `issue-0cdac76fb006` doc; do not rewrite prior text.
- Restore `.dev/agent-coord/brain.db` from backup if the review is withdrawn.
- Delete this changelog. No commit to revert.
