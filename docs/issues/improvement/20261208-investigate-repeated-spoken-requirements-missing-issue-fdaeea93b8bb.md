# issue-fdaeea93b8bb: Investigate repeated spoken requirements missing acceptance or implementation

## Human report (verbatim, immutable)

> I think a separate issue overall we need to review is like I'm saying things but then they don't get implemented or they don't get, I don't know what the problem is.


## Agent suggestion

### 2026-12-08T15:27:41.016Z — rocket-league-intake-20261208

Root-cause lead from the Rocket League F example: the latest source has separate prompt and manual-entry controls, but the visible prompt target is initialized enabled and xitPrompt=false does not disable it on target creation; active RL JSON also says manualSeatEnter=true while an adjacent code comment claims RL disables manual entry. This is a concrete spec/config/consumer mismatch to trace. The previous user acceptance was prompt hidden by default while F entry/exit remains available. Current live run had only off-screen/invisible prompt samples and no F key event, so runtime reproduction and the exact failed handoff remain open.

## Agent suggestion

### 2026-12-08T15:32:40.573Z — rocket-league-intake-20261208

Correction: the previous issue note has damaged inline-code tokens due to shell escape handling. Clean restatement: Vehicle interaction targets default to enabled. The mExitPrompt false case skips the later target update instead of disabling the target. The RL profile JSON files still set manualSeatEnter true despite a nearby comment saying RL disables manual entry. The prior accepted distinction is hide the prompt while preserving F entry and exit. The live run had no F key or seat policy event and no visible prompt sample, so the exact user symptom and failed request handoff remain to be reproduced.

## Agent suggestion

### 2026-12-08T15:52:20.815Z — rl-clarification-20261208

New clarification ctx-667268510dd9 narrows the F-prompt example: the user wants only the prompt hidden by default in Vehicle Arena Rocket League for readability; the F enter/exit control must remain available. The earlier implementation failure investigation should check whether the requirement was translated into prompt display policy and separately preserve F input behavior. This context is related evidence for the process issue; gameplay behavior remains owned by issue-76c1a6c2ff82.

## Agent suggestion

### 2026-12-08T16:51:21.954Z — rl-contact-plan

Second concrete instance for this issue (2026-12-08): the F-prompt clarification was captured in specs and chat, but the backlog task acceptance for rl-seat-input still says 'default it off' for F entry, which contradicts the clarified requirement that F stays available and only the prompt is hidden. The task record cannot be corrected with the current coordination tooling: task add upserts title/issue/priority only and no command updates tasks.acceptance, so the stale text would keep routing future agents the wrong way. Observed directly: agent_coord.py task add ON CONFLICT updates title/issue_id/priority/updated_utc only. Suggested smallest fix: add an agent-coord task acceptance/edit command (with an event and the editing agent recorded) and allow issue-context adjustments to correct an acceptance without recreating the task. Until then the correction is recorded in issue-76c1a6c2ff82. Related: rl-arena-visuals still records a 0.3-0.5 pad-opacity target while the latest user range is 0.2-0.3, and it is still ambiguous whether 'boosts' means the boost effect or the pads, so that acceptance also needs an explicit re-confirm rather than a silent edit.
