# Independent bounded review of issue-0cdac76fb006

- Task ID: wake-f495b8791b6c
- Agent: issue-review-sweeper
- Focus: one read-only review of the small-desktop proof standard issue, its task/proof, the exemplar dashboard monitor-retention proof, gui.py region drift, the dashboard live/saved state after today's restart, the keepalive journal, and build/HEAD identity
- Summary: Appended one independent review (review id 666, verdict `inconclusive`) to `issue-0cdac76fb006`, and one reinforcing process-evidence entry to `issue-91e3384b219b`. No source edit, build request, test run, close, restart, proof exemption, owner change, or fix claim.
- Status: complete (review only)
- Date, time, timezone: 2026-11-29T23:27Z, ISO 8601

# Pre-existing changes

- The shared checkout contains extensive pre-existing modifications from other agents. This session edited no source, reverted nothing, and touched only issue records through `agent-coord.py`, coordination state, and this changelog. No compiler, `build.py`, module worker, second dev-loop, or game runtime was invoked.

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
| `docs/issues/improvement/20261120-make-small-desktop-behavior-fixes-discoverable-a-issue-0cdac76fb006.md` | 8 reviews (ids 46/191/288/372/435/491/555/602) | + review id 666 | required independent review record | remove only the appended review text |
| `docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md` | prior process proposals | + one reinforcing process-evidence entry | process review for repeated unexecuted next check | remove only the appended entry |
| `.dev/agent-coord/brain.db` | no review id 666 | review id 666 | coordination record | restore from backup if withdrawn |
| `docs/changelog/2026-11-29/20261129_1830-issue-0cdac76fb006-independent-review.md` | absent | new changelog | one changelog per repository-touching session | delete file |

# Contract / ABI changes

None.

# State / schema changes

- `issue_review` added review id 666 to `issue-0cdac76fb006` (verdict `inconclusive`; state stays `in_review`, owner unchanged). No proof, task, or ownership mutation.
- `issue suggest` added one advisory process entry to `issue-91e3384b219b`; no mechanism or authority change.

# Diagnostics

- Readiness: `ready=false`, score 1/8, missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk; the only linked task `small-desktop-state-evidence-standard` is still `open`.
- Proof `task-proof-bac2b095c7af` still `unproven`, `verified_utc` empty, evidence empty. Pinned doc hashes still stale and unchanged since 11-24: `issue-intake-and-triage.md` 56d48ea9... vs current f3d370b5...; `agent-proof-and-verification.md` 9d2eaefb... vs current eaef36e8....
- Proof `task-proof-ed45c1b9e923` still `stale` ("source changed: devscripts/dev_loop/gui.py"). Recorded gui.py sha256 20fac330... vs current 56978450... (HEAD 56cb2319, 2026-11-29T16:26:43-05:00). Direct byte extraction vs proven d3368058: `_window_bounds`, `_tk_geometry`, `persist_window_geometry`, and `queue_geometry_save` IDENTICAL; `close_view` DIFFERS (same 24-line body as 11-28). `dashboard-keepalive.py` still matches recorded d3cc3e94....
- Deliverable (the reusable small-desktop/persistent-desktop proof standard) is still absent from docs.
- New process/placement: dashboard PID 20968 (`python.exe dev-loop.py --dev-loop-role=dashboard --profile npc-navigation --no-terminal-relaunch --visible`), created 2026-11-29 15:18:36 local (20:18:36Z), replacing 11-28's PID 14688. Exactly one TkTopLevel window hwnd=12915132, visible, not minimized, rect [-1654,78,-394,858] = 1260x780 at (-1654,78); `.dev/dashboard-ui.json` (mtime 2026-11-29 18:13:40 local / 23:13:40Z) is "1260x780+-1654+78", saved==live on the secondary.
- Restart transition still unobserved: retained 11-29 journal (run 20261129_170954_01) logs `dev-loop.dashboard.attach` for dashboard_pid=8356 at 2026-11-29T17:12:02.963Z, not for PID 20968; no attach line for 20968 found in retained 11-29 run journals. Saved-file mtime is ~3 h after startup, so it is a later <Configure> save.
- Keepalive still not continuous: `.dev/dashboard-keepalive/events.jsonl` ends at 2026-11-26T22:44:09.589Z (6,042 lines; that event restored the ConsoleWindowClass console, per the 11-26 finding); zero 11-27/11-28/11-29 samples, no keepalive process (0 matching). This sweep did NOT run keepalive; the dashboard window was enumerated read-only by class.
- Build identity: game generation 912, status ok (game-DLL change, not gui.py).

# Validation

- `agent-coord.py begin/sync/observe`, `issue brief`, `issue readiness`, `proof status`, source/doc SHA-256 via Get-FileHash, `git log`/`git show` region extraction, direct Win32 window enumeration by class (read-only), dev-loop journal reads.
- `issue review` appended review id 666; `issue suggest` appended the process entry to issue-91e3384b219b.
- No compiler, build request, module worker, second dev-loop, or game runtime was invoked. No dashboard close/restart performed.

# Findings

1. The standard deliverable is still unimplemented; readiness remains 1/8 and the only task is open with an unproven, stale-pinned proof.
2. A real dashboard restart occurred today (14688 -> 20968) and the dashboard again sits on the secondary at saved==live (-1654), but no keepalive sample or startup-geometry event brackets the transition, so restore vs snap remains unclassified. The exemplar fix remains FIXED and no snap is demonstrated.
3. gui.py changed again (two commits today) but the geometry measurement/save primitives remain byte-identical to the proven commit; only close_view still differs, and its save-before-exit behavior is untested.
4. The exemplar proof remains whole-file stale even though the owning geometry functions are unchanged; the pinned workflow doc hashes for the unproven task also remain stale.
5. Nine consecutive sweeps have carried the same unexecuted next check while natural restarts keep occurring; the existing issue-91e3384b219b obligation proposal is reinforced with this datum and a concrete measurable target.

# Confidence

High on readiness/proof-hash facts, the live/saved secondary geometry, the restart PID change, and the keepalive/journal timestamps (direct reads). Moderate on the cause of the move and the exact reason for the restart. Unknown: whether retention survives three close/reopen cycles from a known secondary position, and whether the expanded close_view path affects save-before-exit.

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
- Next exact step: make the sampler class-exact (select TkTopLevel, or address the TkTopLevel hwnd directly), then with the dashboard on the secondary run `python devscripts/dashboard-keepalive.py --interval 5` (no `--focus`) for 10 minutes and do 3 close/reopen cycles; per cycle record class-filtered TkTopLevel hwnd+rect, `.dev/dashboard-ui.json`, one dashboard PID with the old PID exited, and the `dev-loop.dashboard.attach` line. Then re-pin `task-proof-bac2b095c7af` to eaef36e8.../f3d370b5... and re-verify `task-proof-ed45c1b9e923` by the named geometry+close_view region.
- What another agent should not redo: do not treat a title-matched keepalive sample as dashboard evidence, do not infer a snap from saved==live or from a move to secondary, and do not claim retention from natural restarts alone.

# Automatic evidence

- Git status: shared dirty tree preserved; this session added one issue review, one process suggestion, coordination DB changes, and this changelog.
- Build identity: game generation 912 status ok; unrelated to gui.py; no build requested.
- Journal paths checked: `.dev/dashboard-keepalive/events.jsonl`, `.dev/dashboard-ui.json`, `logs/2026-11-29/*/dev-loop/events.jsonl`; live windows via Win32 on PID 20968.

# How to reverse

- Remove only the appended review (id 666) text from the `issue-0cdac76fb006` doc; do not rewrite prior text.
- Remove only the appended process entry from the `issue-91e3384b219b` doc.
- Restore `.dev/agent-coord/brain.db` from backup if the review is withdrawn.
- Delete this changelog. No commit to revert.
