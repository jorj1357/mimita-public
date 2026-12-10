# OpenCode context issue routing

## Task

- Issue: `issue-91e3384b219b`
- Summary: Updated the OpenCode user-context adapter to forward an issue ID only when supplied through explicit event metadata or an exact issue ID in the prompt. The adapter already supplies `sessionID:messageID` as its stable source reference. Updated the contract to specify safe post-intake linking for uncertain matches.
- Date: 2026-12-09
- Status: Implemented; runtime plugin invocation has not been observed in this session.

## Decision record

- Problem and observed evidence: `.opencode/plugins/mimita-user-context.ts` already passed `sessionID:messageID` to `context add`, but did not pass `--issue`. The hook runs at prompt intake, before semantic routing.
- Options considered:
  1. Guess an issue from message text similarity. Rejected because false matches silently corrupt issue history.
  2. Forward only explicit match metadata, with exact issue IDs as a fallback; leave uncertain contexts unlinked for post-understanding routing. Chosen because it preserves the exact message without guessing.
- Falsifiable check: With explicit event metadata or a literal issue ID, the spawned command includes `--issue <id>`. With no explicit match, it omits `--issue`.
- Rollback: Revert the plugin and specification additions in this changelog.

## Validation

- Reviewed adapter source and context contract.
- Runtime invocation test: not run.
- Build: not applicable.
- Human acceptance: pending.
