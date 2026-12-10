// 2026-12-09 16:30 EST
/* purpose
* record deterministic repeat-request intake and journal evidence
* distinguish the coordination event journal from gameplay events.jsonl
* make matcher limits and validation reproducible
*/

# Deterministic intake recurrence check

# Task

- Task ID: issue-fdaeea93b8bb
- Session ID: session-17305984860d
- Owner: codex-recurrence-check-script-20261209
- Focus: ctx-1337e6635c86; issue-fdaeea93b8bb; deterministic lexical recurrence
- Summary: Added a stdlib lexical matcher, mandatory context-intake event, awaited OpenCode relay, read-only inspection CLI, and focused regression tests.
- Status: complete; runtime game/human acceptance not applicable
- Date, time, timezone: 2026-12-09T21:30:00Z
- Branch: codex/creative-studio
- Base commit: working tree at session start; shared checkout had pre-existing concurrent changes
- Final commit: not committed

# Pre-existing changes

- Preserved all concurrent checkout changes; edited only the listed owned paths.

# Requested behavior

The user asked that a deterministic script check whether a user requirement was already mentioned, with near-word matching, and asked how to get `events.jsonl` evidence.

# Decision record (required for every source or config change)

## Change: deterministic user-context recurrence check runs during intake and emits an event

- Problem and observed evidence: model-only reminders can be skipped. The OpenCode plugin spawned context intake detached and returned before the check could be guaranteed complete. Context: `ctx-1337e6635c86`; issue `issue-fdaeea93b8bb`.
- Options considered:
  1. Keep recurrence as an agent prompt instruction only — rejected because no script can guarantee the check ran.
  2. Scan user messages asynchronously after intake — rejected because it cannot guarantee an event is written before prompt handling continues.
  3. Run a bounded, deterministic lexical matcher inside `user_context_add`, append the result through the coordination event writer, and await that intake call in OpenCode — chosen.
- Why this option: it has no model dependency, deduplicates retries by stable source reference, preserves the quote even if matching fails, and writes auditable event evidence.
- Falsifiable check: nine focused tests pass; the intake integration test proves one `coord.user_context.recurrence_checked` row and JSONL record per unique message, with no second event on retry. `py_compile` passes for the Python entry points; `node --check .opencode/plugins/mimita-user-context.ts` passes.

# Implementation

- `devscripts/agent_context_recurrence.py`: lowercases and tokenizes, removes fixed stop words, applies bounded stemming and fuzzy token matching, scores whole messages and sentence segments, and classifies strong matches versus review candidates. Only strong matches increase the confirmed count.
- `devscripts/agent_coord.py`: every new user context checks at most 500 previous contexts before returning. Appends event name `coord.user_context.recurrence_checked` to the brain event table and `.dev/agent-coord/events.jsonl`; output includes context IDs, quote hash, algorithm version, status/counts, issues, and review candidates, not the raw quote. Same-source retries return `replay` and do not append another check.
- `.opencode/plugins/mimita-user-context.ts`: waits for the context intake subprocess in both prompt and server-message hooks.
- `devscripts/agent-recurrence-check.py`: read-only inspection command: `python devscripts/agent-recurrence-check.py --context-id <id> --json`.
- Specs/event vocabulary updated in `docs/specs/dev-loop/agent-context-contract.md`, `docs/specs/dev-loop/agent-coordination.md`, and `docs/architecture/naming/canonical-names.md`.

# Evidence

- Focused tests: `python -m unittest devscripts.quality.test_agent_context_recurrence -v` — 9 passed.
- Syntax: `python -m py_compile devscripts/agent_coord.py devscripts/agent_context_recurrence.py devscripts/agent-recurrence-check.py` — passed.
- Adapter syntax: `node --check .opencode/plugins/mimita-user-context.ts` — passed.
- The integration test used a temporary isolated coordination store and verified both SQLite and its `events.jsonl`; it did not add synthetic user messages to the shared event journal.
- Runtime/build/human acceptance: not claimed. This is a Python/TypeScript intake workflow; no game build or game-run evidence is needed for the matcher itself.
- Journal location for live context intake: `.dev/agent-coord/events.jsonl`. This is the coordination journal; gameplay run journals remain separate under their run artifacts.

# Limitations

- Lexical matching cannot reliably identify paraphrases that share few words; those still require issue routing/review. `review` candidates are not counted as confirmed repeats.
- The matcher scans at most 500 prior user contexts and returns a bounded candidate list.
- Failed matching emits status `failed`; the original context remains stored.
