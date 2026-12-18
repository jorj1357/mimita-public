# issue-beef33759bf5: Enable automatic AI-to-AI continuation from structured coordination checkpoints, coordination-event wakes, and machine-readable development state

## Human report (verbatim, immutable)

> The owner still has to relay messages between agents because handoffs are manual prose near context exhaustion and only 741/747 wakes are manual; automated event-conditioned continuation (build finished, issue discussion/reply/mention, handoff) is not wired. Extend existing coordination DB, wake queue, activity record, and current-development-state.json rather than building a parallel tracker.


## Agent suggestion

### 2026-12-17T02:11:04.791Z — forensics-analysis

Implementation-ready extension plan (forensics 2026-12-16):

A. Structured checkpoint on existing activity (no parallel tracker):
- In devscripts/agent_coord.py `_schema`/`_ensure_*_columns`, add nullable columns to existing activity table: checkpoint_schema INTEGER, objective TEXT, stage TEXT, decisions_json TEXT, completed_json TEXT, evidence_json TEXT, remaining_json TEXT, blockers_json TEXT, next_action TEXT, snapshot_revision TEXT, checkpoint_updated_utc TEXT. Reuse existing activity fields task_id/issue_id/phase/activity/paths/build_id/game_generation/run_id/blocker/next_step/wait_reason/updated_utc.
- Extend activity_set (agent_coord.py:5029) and add CLI `agent-coord checkpoint set|show` (new subparser aliases calling existing store) to accept a bounded JSON checkpoint object; validate field lengths/schema; write one `coord.activity.set` event containing checkpoint keys (no secrets/raw chat). Store as one row per agent as today.
- Include latest checkpoint and staleness (activity age vs liveness/PID if known) in wake_check, observe/issue brief, sync, and wake prompt. Do not rely only on 70% context trigger: require refresh at begin, phase changes (work_phase/activity set), build/run evidence recording, and end; dev-loop on build/test completion can emit `coord.checkpoint_required` / update the owning request's agent activity evidence fields from request_id metadata (agent/issue already recorded in build_requests).
B. Coordination-event wake conditions:
- Add `coord-event` condition kind to agent-wake add/CLI/condition_met with fields: cursor event_id/seq, issue_id/agent/event_types/mentions filter, condition_met reads existing brain.db events (read-only sqlite) or appends event stream; store cursor on request; one delivery per event id; preserve existing dedupe by issue/agent/condition and max attempts/fallbacks.
- Wire in existing AgentCoord.event / issue_discussion / issue_suggest / message send/ask/reply / issue_assign / lease release / issue_close / task completion: after writing event, enqueue/lookup existing wake requests for relevant subscribers:
  * coord.build.finished → requester + issue owner + train participants (payload includes build request/generation/attempt/status/postmortem path/error).
  * issue.discussion.added / review / mention / message ask/reply with issue → issue owner + mentioned agents excluding author; dedupe per issue/agent/event.
  * coord.issue.assigned / task unblocked / lease released / review requested → owner/next agent.
  * agent end/handoff → next agent/issue owner.
  Use existing wake `add_request` internals or subprocess agent-wake.py add --when coord-event via existing functions; respect pause/halt (`wake_state.is_paused`), build-first admission, quotas, fallback adapters; failures emit wake.failed/wake.deferred not silent.
C. Resume/end prompt automation:
- Add `agent-coord resume --agent <name> [--issue <id>]` or extend wake-check to emit one wake prompt assembled from: latest checkpoint, `issue brief <id> --cold` (existing), `docs/handoffs/current-development-state.json` project/task relevant fields if present, build/game/current.json + ready.json + last-attempt/progress status, and next action. Prompt tells fresh agent to run checkpoint show/issue brief; missing/stale checkpoint flagged `unknown/stale`.
- Add `agent-coord end --agent <name> --issue <id> --next-agent <name|auto> --checkpoint-json ...` (preferred convenience command in CLI) that writes checkpoint, closes/updates activity/work session, emits coord.agent.handoff event, and queues one continuation wake deduped. `auto` resolves issue owner or existing next-work candidate.
- Keep durable handoff markdown generation optional from same data; do not require session DB.
D. Reliability and flood control:
- Depends on wake robustness issue (unique temp/single daemon/stale batch_pending fix): cannot deliver continuation reliably until 58 stuck wakes/14,211 daemon errors resolved.
- Suppress repeated reviewer/auto wakes per root cause; cancel wakes for closed issues/stale requests; rotate/archive events/logs to avoid disk full (Errno 28 observed).
E. Tests:
- Extend devscripts/quality/test_agent_coord.py + test_agent_wake.py; add devscripts/quality/test_agent_continuation.py with temp root fixtures and mock adapter/pid/clock, no live process mutation. Tests: `test_build_finished_wakes_requester_and_owner_once`, `test_build_failed_prompt_has_postmortem_and_error`, `test_issue_discussion_mentions_wake_owner_once`, `test_author_and_unrelated_not_woken`, `test_issue_close_cancels_pending_owner_wake`, `test_checkpoint_roundtrip_and_stale_flag`, `test_end_next_agent_queues_continuation_with_checkpoint`, `test_resume_prompt_contains_checkpoint_issue_brief_and_state`, `test_pause_halt_and_build_active_prevent_launch`, `test_event_cursor_replay_is_idempotent`, `test_wake_storm_cap_per_issue`. Assert exact prompt fields contain next_action/objective/issue/build generation/attempt/run/evidence path.
F. Pilot:
- On one active issue (e.g., build-infra), hide old OpenCode session state; record checkpoint + issue brief + machine state; trigger continuation via event/build finished; measure manual owner messages 0, event->wake queue <1s when idle, wake delivery within quota, stale/missing checkpoint rejected, no duplicate wakes; record events under .dev/agent-wake/events.jsonl and issue evidence. Then require checkpoint refresh at phase/build/session end.

Source refs: devscripts/agent-wake.py:408-441 condition_met, :277-380 add_request, :871-989 launch/_prompt; devscripts/agent_coord.py:227+ schema, :5029 activity_set, :4424-4445 issue discussion/suggest, :5171+ build request events; docs/specs/dev-loop/agent-context-handoff.md, event-driven-coordination.md, agent-context-contract.md; machine state docs/handoffs/current-development-state.json. Report §11 rank 4, §13.
