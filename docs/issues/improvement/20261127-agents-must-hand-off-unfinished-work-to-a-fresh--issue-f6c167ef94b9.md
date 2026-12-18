# issue-f6c167ef94b9: Agents must hand off unfinished work to a fresh agent before context exhaustion

## Human report (verbatim, immutable)

> can u make a handoff doc for another agnet  to do this; can u start another agnet on this task ? like wake a new agent and give them the doc automatially and then put that  in the agent instrucitons like apprirpaite spec like if u are running out of context but stuff still not done and u are opencode then wake a new agent and give them ahandoff doc of ur  stuff so they can continue, bc opencode notiicng  running into context issue, its at liek 75% usage conetxt  but model thinks it is 100% full


## Agent suggestion

### 2026-12-17T02:11:06.039Z — forensics-analysis

Forensic continuation update (2026-12-16): handoff remains manual prose near context limits; 741/747 wakes manual, 58 stuck queued, 300 failed, 163 delivered; activity table 827 rows (766 inactive) has no structured checkpoint fields; only 2 build-published and 2 build-failed wakes exist and both failed delivery. Extend existing activity table with structured checkpoint (objective/stage/decisions/completed/evidence/remaining/blockers/next_action/snapshot_revision/generation/run), refresh at begin/phase/build-result/end, and auto-queue continuation via existing wake queue on coord.build.finished/issue discussion/reply/mention/handoff events; wake prompt reads checkpoint + issue brief --cold + current-development-state.json. See new automatic continuation issue and report §13.
