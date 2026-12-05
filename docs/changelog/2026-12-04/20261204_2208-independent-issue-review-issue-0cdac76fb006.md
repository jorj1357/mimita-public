# Issue-0cdac76fb006 Independent Review (2026-12-04)

# Task

- Task ID: issue review sweep wake-1dc6f3e7c29a
- Session ID: work-db73f3383d05
- Owner: issue-review-sweeper
- Focus: bounded independent review of issue-0cdac76fb006 (improvement: make small desktop behavior fixes discoverable and proof-gated)
- Summary: Reviewed readiness, linked task/proof state, the exemplar dashboard monitor-retention proof, current gui.py region drift vs proven commit d3368058, the live/saved dashboard geometry, the dev-loop attach journal, the keepalive journal, and build/HEAD identity. Appended one evidence review (verdict `inconclusive`, review id 843). No source, build, run, close, or fix was performed; no new process proposal was appended because it would duplicate the existing issue-91e3384b219b thread.
- Status: REVIEW_RECORDED_OPEN
- Date, time, timezone: 2026-12-04T22:08Z

# Pre-existing changes

- The shared checkout contains extensive pre-existing modifications from other agents. This session edited no source and reverted nothing.
- Files created by this session: this changelog and temporary body files outside the repository. The append-only issue review was written through `agent-coord.py issue review`.

# Requested behavior

Complete one bounded independent review of issue-0cdac76fb006 without editing source, building, closing, or claiming a fix; record observed facts, inference/uncertainty, contrary evidence, and the next discriminating check, plus one measured process proposal only when supported.

# Findings

- Readiness changed but is still not ready: 3/10 (was 1/8), ready=false, still missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk. State=in_review; owner=dashboard-position-proof; the only linked task small-desktop-state-evidence-standard is still state=open. The two newly-counted fields are metadata, not the missing evidence fields.
- Deliverable still absent: no reusable persistent-desktop proof checklist in docs.
- task-proof-bac2b095c7af is still unproven with empty evidence; pinned doc hashes (9d2eaefb..., 56d48ea9...) still do not match current hashes. Re-pinning outstanding.
- task-proof-ed45c1b9e923 is still stale. Current gui.py sha256 7baf4abd... (12-03: c39e027f...); dashboard-keepalive.py still matches d3cc3e94.... AST method-body extraction vs proven d3368058: `_window_bounds` and `_tk_geometry` identical; `persist_window_geometry`, `queue_geometry_save`, and `close_view` differ and match the 12-03 bodies (native zoom/maximize gating; close_view still persists before destroy).
- Live dashboard: one process PID 8736 (started 2026-12-04 09:55:36 local / 14:55:36Z), one TkTopLevel window hwnd 5049588 at rect [163,40,1327,827] = 1164x787 at (163,40) on the PRIMARY; `.dev/dashboard-ui.json` (mtime 2026-12-04T21:52:22Z) matches exactly with geometry "1164x787+163+40".
- NEW: a real restart occurred since 12-03 (PID 16900 secondary -1601,96 -> PID 8736 primary 163,40) and the monitor sign changed across it, but no `dev-loop.dashboard.attach` file exists in logs/2026-12-04, so the transition is still unbracketed.
- Keepalive journal unchanged at 6,042 lines / 2,163,852 bytes, mtime 2026-11-26T22:44:09Z; zero samples 11-27..12-04; no keepalive process.
- Build identity: game generation 1041 status ok, changed src/mapeditor/map-editor-projects.cpp and src/worldproject/world-project-store.cpp only (not gui.py); HEAD baaca254.

# Specification alignment

- Followed the router's issue-intake, agent-proof-and-verification, dev-loop dashboard, and agent-coordination paths.
- Kept build, runtime, proof, and human acceptance as separate claims; no behavior fix was claimed.

# Exact implementation changes

- None to source. Append-only issue review only.

# Validation

- Build status: no build requested; no compiler, worker, or second dev-loop was invoked.
- Runtime evidence: read-only process query, class-filtered Win32 window enumeration, saved-geometry read, keepalive journal read, build/HEAD identity read.
- Review artifact: issue-0cdac76fb006 review id 843, verdict `inconclusive`.
- Process proposal: none appended; existing issue-91e3384b219b obligation thread already covers the repeated-missing-evidence mechanism and measurable target.

# Measured evidence

- Dashboard PID 8736 created 2026-12-04 09:55:36 local (14:55:36Z); TkTopLevel hwnd 5049588, visible, not minimized, rect [163,40,1327,827] = 1164x787 at (163,40); saved geometry "1164x787+163+40" (mtime 2026-12-04T21:52:22Z).
- Prior sweep saved state was secondary x=-1601 (12-03T20:59:43Z); current live/saved is primary x=163 after a PID change.
- Latest retained attach: dashboard_pid=16900 at 2026-12-03T20:22:28.947Z; current daemon PID 33076 started 2026-12-04 12:11:04 local (17:11:04Z).
- Keepalive last event 2026-11-26T22:44:09.589Z (dashboard.restored on ConsoleWindowClass); 0 samples after that.
- gui.py sha256 7baf4abd...; dashboard-keepalive.py sha256 d3cc3e94...; game generation 1041.

# Regression review

- Regression entry appended: no.
- Why: no snap was demonstrated. The monitor-sign change is a candidate datum that could be a deliberate move or a startup snap; it is not sufficient to claim a regression.

# Human acceptance

- Visual review: not performed (read-only API window probe only).
- Gameplay review: not applicable.
- Still unverified: three-cycle retention/recovery across a bracketed restart, and the reusable persistent-desktop proof standard itself.

# Agent handoff context

- Owner: dashboard-position-proof (unchanged).
- Next exact step: an owner-authorized agent (not the read-only sweeper) makes the sampler class-exact, runs `dashboard-keepalive.py --interval 5` plus close/reopen cycles under ctx-2d62389bbf7f, and records per-cycle TkTopLevel hwnd/rect, saved geometry before/after, one-PID check, and attach pid; expand to 3 cycles if one retains. Re-pin task-proof-bac2b095c7af to current doc hashes and re-verify task-proof-ed45c1b9e923 by the geometry+close_view region.
- Do not redo: this readiness/probe/journal review.

# How to reverse

- No source or build to reverse. Remove this changelog only through normal review if created in error; preserve the append-only issue records.
