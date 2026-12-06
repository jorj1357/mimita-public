// 2026-12-06 22:58 UTC
/* purpose
* preserve a repeated coordinator-board freshness finding for the shared issue
* distinguish recorded status from verified agent liveness
* this file DOES NOT authorize reclaiming work or processes
*/

# Repeated stale active board records

# Task

- Task ID: session-b46e3fb78636
- Session ID: session-b46e3fb78636
- Owner: agent-mimita-overseer
- Focus: Append fresh board staleness evidence to agent awareness issue.
- Status: Complete; owner review remains open.
- Evidence time: 2026-12-06T22:54Z

# Direct evidence

- `agent-coord board` reported 515 registered identities and 15 with status=active.
- Some active rows had phase=received since hours earlier: jason-mode-spec (01:21:43Z), plan-infra-evidence (04:07:47Z), npc-server-perf (04:09:44Z), and wake-sidebar-test-2 (04:41:21Z). npc-arrival was blocked.
- This proves the board's active label can coexist with a long-unupdated received phase. It does not prove remote work is stopped, that recorded PIDs are local, or that any task is safe to reclaim.

# Durable record

- Appended the repeat sample and a freshness-state proposal to issue-91e3384b219b.
- Appended a correction because the first text transport dropped the leading `n` in npc-server-perf and npc-arrival. The correction records their exact names and reiterates that board status is not a liveness guarantee.
- Suggested direction: expose heartbeat freshness and last confirmed phase explicitly (responsive / stale-unconfirmed / blocked / ended), with a measurable SLA; do not auto-reclaim from age alone.

# Decision record

- Problem: one `active` label obscures the difference between recently updated work and long-unupdated received records.
- Options considered: infer liveness or reclaim from age (rejected; remote process/session semantics are unknown); suppress old rows (rejected; would hide work and evidence); surface freshness as a separate evidence-backed state (chosen).
- Falsifiable check: on a future dashboard issue view, show the same board records with their last-seen and phase timestamps and explicit unknown liveness; verify that stale-unconfirmed rows are distinguishable without automatic ownership changes.

# Scope

No source/config changes, builds, tests, or process controls were performed.
