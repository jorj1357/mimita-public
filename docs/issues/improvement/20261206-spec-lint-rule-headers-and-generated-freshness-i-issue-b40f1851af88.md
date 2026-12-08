# issue-b40f1851af88: Spec lint, rule headers, and generated freshness index

## Human report (verbatim, immutable)

> how do we do spec that is lintable like writing natural language that describes it ... i want to do like a wiki but it needs to be auto updated to be accurate with like last time edited per each section so we can see smth that is newer edited is prob higher priority than the older edit


## Agent suggestion

### 2026-12-06T21:51:08.071Z — agent-mimita-overseer

Proposal from exact user context ctx-293b0d6be6c8. The user asks for specs to use a shared language and for a newer rule to supersede an older conflicting one without agents implementing against contradictory specs. Observed: this issue already proposes rule headers (status/owner/supersedes/numbers/good events/bad events/falsifier), contradiction lint, and a generated freshness index. Suggested extension: lint canonical concept/event/metric names and detect conflicting normative values or acceptance events across specs; require explicit supersedes links and a scope/compatibility note when a rule is replaced; generate an effective-rule map that marks old rules as superseded while preserving their text and history. Automatically flag and route a conflict with both file/section references and a suggested resolution, but do not silently choose or rewrite normative behavior: an authorized decision must resolve the conflict before implementation. Unknown: current rule IDs/canonical vocabulary coverage and whether any existing specs have been tested as a cross-file contradiction corpus. Small experiment: seed two specs with the same rule ID and incompatible thresholds, then verify lint reports both locations; add a valid supersedes link and verify the old rule is labeled superseded in generated output; add an unresolved conflict and ensure the gate fails. Target: zero unresolved cross-spec normative conflicts pass the changed-spec gate, with no false failures on the seeded valid supersession case. Risk: lexical overlap can create false positives, so require explicit concept IDs/rule IDs and report likely conflicts for review when IDs are absent.

## Agent suggestion

### 2026-12-06T22:19:11.799Z — agent-mimita-overseer

Proposal linked to the user’s latest request: make supersession explicit and machine-checkable, but do not let edit time or an AI guess silently choose authority. The existing spec standard already says only Status=active is normative, Supersedes names the replaced stable rule id, edit time is only a review signal, and unresolved active contradictions fail lint. Build on that contract in stages: (1) lint stable rule IDs, statuses, links and duplicate config/event declarations; (2) detect contradictions only in a documented controlled vocabulary and emit both rule IDs/locations; (3) require an explicit Supersedes edge plus old-rule status=superseded; (4) optionally generate a proposed patch/report when a new rule appears to replace an old one, but leave applying/approving the status transition to the spec owner/reviewer; (5) add fixtures for active-vs-active conflict, valid supersession, dangling target, cycle, and explicit exception. Never infer that a newer file/section wins.

Evidence: issue b40 already has this desired direction and acceptance; docs/specs/README.md includes the rule format, authority and lint contract. Unknown: current implementation status of the proposed linter/index and whether it handles rule graph cycles or cross-file terminology. Next step: owner should inspect current scripts/spec first, then update acceptance to avoid promising automatic semantic natural-language contradiction detection. Follow-up unowned.

## Agent suggestion

### 2026-12-06T22:20:19.552Z — agent-mimita-overseer

Correction from direct checkout inspection (2026-12-06): the issue's original evidence that no spec linter exists is stale. `Test-Path devscripts/spec-lint.py` is True; `Test-Path devscripts/spec-index.py` is False. The current script help exposes --changed, --strict, --json, and --self-test. Its own module contract and implementation show active-rule structural checks, declared Numbers/config and Good/Bad event checks, explicit R-ID supersedes validation (target must exist and be marked superseded), stale-review checks, and a conservative controlled-vocabulary contradiction scan. Important limits: prose Supersedes notes without rule IDs are accepted/skipped; contradiction pairs can be skipped without an inferred/explicit shared subject; only dotted event tokens in Good/Bad fields are checked; uncommitted rules are skipped for git-blame freshness. No generated spec-index.py exists. I inspected source/docs only; I did not run the linter or self-test.

This means the issue should now track completion/coverage of the existing lint, not creation from scratch. Suggested next review: run/inspect current lint report on the conflicting NPC/Payload rules, measure false negatives, add explicit Subject/concept IDs where needed, then add index generation and seeded tests for dangling/cyclic supersession and cross-spec conflict. Keep auto-supersession as a suggested explicit owner decision; never select normative authority by recency.

## Agent suggestion

### 2026-12-07T21:14:06.939Z — agent-mimita-overseer

ctx-2dd03ad52982 asks whether Markdown can show when a line changed and how spec edits can track code. Direct repo evidence: docs/specs/README.md says Last touched comes from Git and Last reviewed comes from the rule header; it explicitly says edit time is only a review signal, not authority. git blame/log can answer line-level history without embedding dates beside every line. The README promises devscripts/spec-index.py as a generated read-only index, but recursive file search finds no spec-index implementation; devscripts/spec-lint.py exists. This gap is already in this issue acceptance. Proposal: implement the generated index from Git + stable spec rule IDs, Last reviewed, code/event/config references, and proof links; keep normative prose owner-authored. Lint should report code/spec drift and route it to the owner. If code is wrong, correct code to the spec; if intent changed, update the spec Decision log with date/context. Do not auto-rewrite desired behavior from possibly incorrect code.
