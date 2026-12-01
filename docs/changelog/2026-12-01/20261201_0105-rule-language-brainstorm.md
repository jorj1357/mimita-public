# Local graph rule language brainstorm

- Recorded: 2026-12-01T01:05:00Z
- Status: Non-normative rule menu and authoring proposals added to the draft research spec. No new runner behavior was implemented.
- Request: “can we make it so thre is ez methods to cahnge the rules ... lets extend all thees fields ... diffrent minimal rules we can combine ... canu brainstorm with me abt this”
- Issue: `issue-175bbdf65d06`; linked context: `ctx-9fd676087aea`.

## Changed files

- `docs/specs/simulation/relational-universe-emergence.md` (modified, rule brainstorm begins at line 243; open decisions at 844; decision log at 916): added copyable rule JSON accepted by the current runner, candidate single-rule cards, bootstrap/target/randomness/event-order assumptions, a future JSONC schema example, and a proposed experiment history/comparison method. Added six open decisions for genesis, target scope, scheduler, JSONC/history, and stability measures; prior open questions were renumbered. Before the addition, the spec had one `A—B—C` local rewrite example and only a general note that the rewrite language was unsettled. After: it separates currently supported fields from proposals and explicitly labels future fields as unimplemented. Example before: “The current toy already has small trial rules: close an open path, extend one end of an edge, or remove an edge.” Example after: “The GUI accepts a plain JSON list. Each item has only `id`, `pattern`, and `action`.” and “The current parser does **not** accept comments, conditions, target selectors, weights, or genesis rules.” The new decision entry says the schema is not authorized and detailed choices remain open.
- `docs/changelog/2026-12-01/20261201_0105-rule-language-brainstorm.md` (new): this record. No prior file existed.

## Review and findings

- Read the routed spec, architecture contract, spec standard/workflow, behavior review skill, documentation checker, and required coordination/build-authority documents.
- Source review confirmed current supported rule input is a JSON list with `id`, `pattern`, `action`; patterns are `edge` and `open_path`; actions include `extend_second`, `remove_edge`, and `connect_ends`. Current parser rejects an empty graph. The current runner selects the first rule with a match, so list order can starve later rules. These are implementation facts, not desired universal laws.
- The proposed JSONC syntax, predicates, selectors, genesis rule, scheduler choices, immutable history, and AI rule generation are not implemented. This spec text is for discussion only; current experiment authorization remains unchanged.
- Review finding: a rule that adds an edge between existing nodes needs an explicit eligible-target set and selector. “Any node anywhere” is a global choice, not a strictly local action. “Oldest”/“newest” needs an ordering convention for causally unrelated edge-creation events; runner event order would be bookkeeping order only.
- Review finding: an empty graph cannot match an ordinary local pattern. Either one node is an initial axiom, or an explicit empty-state genesis event is added; each is a different assumption.
- `git diff --check` reports trailing whitespace in the user-pasted historical notes at lines 1-174 of the spec, already present before this session's edit. Those notes were preserved. No tests, builds, or experiments were run in this documentation-only session.
- The next user decisions are whether to start from one isolated node or empty-plus-genesis, and whether v1 target selection must stay inside a bounded hop radius.
