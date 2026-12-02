# Issue-0cdac76fb006 Independent Review (2026-12-02)

# Task

- Task ID: issue review sweep wake-40a49337fe86
- Session ID: work-d3b469736c61
- Owner: issue-review-sweeper
- Focus: bounded independent review of issue-0cdac76fb006 (improvement: make small desktop behavior fixes discoverable and proof-gated)
- Summary: Reviewed readiness, linked task/proof state, the exemplar dashboard monitor-retention proof, current gui.py region drift vs proven commit d3368058, the live/saved dashboard geometry, the dev-loop attach journal, the keepalive journal, and build/HEAD identity. Appended one evidence review (verdict `inconclusive`, review id 739) and one evidence-grounded process proposal to issue-91e3384b219b. No source, build, run, close, or fix was performed.
- Status: REVIEW_RECORDED_OPEN
- Date, time, timezone: 2026-12-02T14:40Z

# Pre-existing changes

- The shared checkout contains extensive pre-existing modifications from other agents. This session edited no source and reverted nothing.
- Files created by this session: this changelog and temporary body files outside the repository. Append-only issue records were written through `agent-coord.py issue review` and `issue suggest`.

# Requested behavior

Complete one bounded independent review of issue-0cdac76fb006 without editing source, building, closing, or claiming a fix; record observed facts, inference/uncertainty, contrary evidence, and the next discriminating check, plus one measured process proposal only when supported.

# Findings

- Readiness unchanged: 1/8, ready=false, missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk. State=in_review; owner=dashboard-position-proof; the only linked task small-desktop-state-evidence-standard is still state=open.
- Deliverable still absent: no reusable persistent-desktop proof checklist in docs.
- task-proof-bac2b095c7af is still unproven with empty evidence; pinned doc hashes (9d2eaefb..., 56d48ea9...) still do not match current eaef36e8.../f3d370b5....
- task-proof-ed45c1b9e923 is still stale. Current gui.py sha256 56978450... is unchanged since the 11-30 sweep; dashboard-keepalive.py still matches d3cc3e94.... Region extraction vs proven d3368058: `_window_bounds`, `_tk_geometry`, `persist_window_geometry`, and `queue_geometry_save` are byte-identical; `close_view` differs (closing flag, five timer cancels, queue sentinels) but still persists geometry before destroy.
- Live dashboard: one process PID 3880, one TkTopLevel window hwnd 70148 at rect (-1876,87,-866,949) = 1010x862 on the secondary; `.dev/dashboard-ui.json` (mtime 2026-12-02T14:26:04Z) matches exactly.
- No retained `dev-loop.dashboard.attach` event exists in logs/, so the 05:27Z start/any restart is not bracketed.
- Keepalive journal unchanged at 6,042 lines / 2,163,852 bytes, mtime 2026-11-26T22:44:09Z; zero samples 11-27..12-02; no keepalive process.
- Build identity: game generation 973 status ok, changed src/perf/perf.cpp only; HEAD 05299bdf.

# Specification alignment

- Followed the router's issue-intake, agent-proof-and-verification, dev-loop dashboard, and agent-coordination paths.
- Kept build, runtime, proof, and human acceptance as separate claims; no behavior fix was claimed.

# Exact implementation changes

- None to source. Append-only issue review and process proposal only.

# Validation

- Build status: no build requested; no compiler, worker, or second dev-loop was invoked.
- Runtime evidence: read-only process query, class-filtered Win32 window enumeration, saved-geometry read, keepalive journal read, build/HEAD identity read.
- Review artifact: issue-0cdac76fb006 review id 739, verdict `inconclusive`.
- Process proposal: appended to issue-91e3384b219b (11th datum; route the active experiment to the owner).

# Measured evidence

- Dashboard PID 3880 created 2026-12-02 00:27:19 local (05:27:19Z); TkTopLevel hwnd 70148, visible, not minimized, rect (-1876,87,-866,949) = 1010x862 at (-1876,87); saved geometry "1010x862+-1876+87".
- Keepalive last event 2026-11-26T22:44:09.589Z (dashboard.restored on ConsoleWindowClass); 0 samples after that.
- gui.py sha256 56978450...; dashboard-keepalive.py sha256 d3cc3e94...; game generation 973.

# Regression review

- Regression entry appended: no.
- Why: no snap was demonstrated; live==saved on the secondary is consistent with the 2026-11-20 fix holding, and the transition was not witnessed.

# Human acceptance

- Visual review: not performed (read-only API window probe only).
- Gameplay review: not applicable.
- Still unverified: three-cycle retention/recovery across a bracketed restart, and the reusable persistent-desktop proof standard itself.

# Agent handoff context

- Owner: dashboard-position-proof (unchanged).
- Next exact step: an owner-authorized agent (not the read-only sweeper) makes the sampler class-exact, runs `dashboard-keepalive.py --interval 5` plus one close/reopen cycle under ctx-2d62389bbf7f, and records per-cycle TkTopLevel hwnd/rect, saved geometry, one-PID check, and attach pid; expand to 3 cycles if one retains. Re-pin task-proof-bac2b095c7af to current doc hashes and re-verify task-proof-ed45c1b9e923 by the geometry+close_view region.
- Do not redo: this readiness/probe/journal review.

# How to reverse

- No source or build to reverse. Remove this changelog only through normal review if created in error; preserve the append-only issue records.
