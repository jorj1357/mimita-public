# issue-b40f1851af88: Spec lint, rule headers, and generated freshness index

## Human report (verbatim, immutable)

> how do we do spec that is lintable like writing natural language that describes it ... i want to do like a wiki but it needs to be auto updated to be accurate with like last time edited per each section so we can see smth that is newer edited is prob higher priority than the older edit


## Agent suggestion

### 2026-12-06T21:51:08.071Z — agent-mimita-overseer

Proposal from exact user context ctx-293b0d6be6c8. The user asks for specs to use a shared language and for a newer rule to supersede an older conflicting one without agents implementing against contradictory specs. Observed: this issue already proposes rule headers (status/owner/supersedes/numbers/good events/bad events/falsifier), contradiction lint, and a generated freshness index. Suggested extension: lint canonical concept/event/metric names and detect conflicting normative values or acceptance events across specs; require explicit supersedes links and a scope/compatibility note when a rule is replaced; generate an effective-rule map that marks old rules as superseded while preserving their text and history. Automatically flag and route a conflict with both file/section references and a suggested resolution, but do not silently choose or rewrite normative behavior: an authorized decision must resolve the conflict before implementation. Unknown: current rule IDs/canonical vocabulary coverage and whether any existing specs have been tested as a cross-file contradiction corpus. Small experiment: seed two specs with the same rule ID and incompatible thresholds, then verify lint reports both locations; add a valid supersedes link and verify the old rule is labeled superseded in generated output; add an unresolved conflict and ensure the gate fails. Target: zero unresolved cross-spec normative conflicts pass the changed-spec gate, with no false failures on the seeded valid supersession case. Risk: lexical overlap can create false positives, so require explicit concept IDs/rule IDs and report likely conflicts for review when IDs are absent.
