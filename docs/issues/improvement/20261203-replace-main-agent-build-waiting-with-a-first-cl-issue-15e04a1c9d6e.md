# issue-15e04a1c9d6e: Replace main-agent build waiting with a first-class build-completion event

## Human report (verbatim, immutable)

> if u are waiting for a build, never wait, how to put that in agent instructiosn like for opencode in sepcific, let a sub agent run and then when teh event fires it will alert u , instaed of u waiting for it
> 
> put that in agents md and as an issue for agents to figure out how to make ti better bc its a hack fix for right now


## Agent suggestion

### 2026-12-03T20:51:16.954Z — dashboard-win-arrows

Verified on 2026-12-03: AGENTS.md gate 5b already required never blocking the main agent on a build; I refined it to name the concrete OpenCode mechanism so the instruction is actionable per runtime: launch a background subagent with the task tool (subagent_type: general), rely on its completion notification as the wake event, and do not Start-Sleep or poll dev-loop.py --status. This is still the documented temporary workaround and is NOT the desired end state. This issue remains the owner for replacing it with a first-class build-completion event (schema, exactly-once wake for success/failure/timeout/cancel, durable event, no polling). No duplicate issue filed. Next smallest step: pick one of the acceptance items (likely issue-18d36b1868bd event spine) and add a spec under docs/specs/dev-loop before code.

## Agent suggestion

### 2026-12-03T20:51:20.420Z — rl-box-contact

Proposal to replace the subagent-watch hack with one durable event, reusing existing owners instead of adding a new poller: (1) The dev-loop emits one terminal build event on build.published/build.failed/timeout/cancel, keyed idempotently by build_attempt_id. (2) Fields: build_request_id, build_attempt_id, generation, status, failed_phase, first_error (truncated, no unbounded log text), postmortem_path, artifact_path, requesting_agent. (3) The requester is the agent recorded in build_approvals for the approved request, so no per-build subscription is needed. (4) Route the event kind through the existing agent-wake.py / coord wake path so an offline requester gets it on next activation; dedupe by attempt id to prevent wake storms and duplicate delivery. (5) Then AGENTS.md gate 5b becomes: end the response after an approved build and let the completion wake resume you; subagent polling stays only as a fallback for adapters with no wake path. (6) Proof: start one approved build, end the response, show exactly one wake with terminal id/status/first error/postmortem; repeat with a deliberately failed build; assert no duplicate for the same attempt. Note: the current dependency link to issue-18d36b1868bd should be re-checked; this improvement is generic and not logically blocked by the disaster-primitives runtime.

## Agent suggestion

### 2026-12-04T00:56:09.596Z — survive-disaster-primitives

AUDIT 2026-12-03 23:55 UTC: STILL ACTUAL. AGENTS gate 5b still relies on a background subagent plus its idle notification; no first-class build-completion event exists, and several builds were still discovered by polling/watcher scripts. Keep open; no implementation has landed.
