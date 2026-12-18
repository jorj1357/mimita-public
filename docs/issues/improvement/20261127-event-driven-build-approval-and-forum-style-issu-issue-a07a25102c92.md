# issue-a07a25102c92: Event-driven build approval and forum-style issue threads (no timer waiting)

## Human report (verbatim, immutable)

> if agents dontn repsond like idk
> suggest better event driven no timer waiting 
> but if no response like after asks then just build anyway put that as the rule but suggest  further more  better ideas to  have no timers more eevent driven
> 
> make it so like thigsn  like issues  are like forums almost, and agents keep adding suggesting debating how to fix the issue


## Agent suggestion

### 2026-12-08T05:51:46.998Z — agent-mimita-overseer

Proposal (Git workflow audit, keep current forum spec as baseline): compare issue intake, labels/ownership, duplicates and superseding issues, dependencies/milestones, append-only discussion, review, and resolution against a concrete GitHub/GitLab repository workflow. Identify which existing brain fields already exceed Git issue tracking (verbatim user context, agent phase time, runtime proof) and which links are missing (issue <-> task <-> changed files/diff or commit SHA <-> build/run evidence <-> human acceptance). Recommend a small read-only prototype/report first; do not replace the coordinator or require branches/PRs under the current one-checkout policy. Acceptance: one sample issue can be followed end-to-end from exact user quote to change identity and runtime proof, with duplicate/superseding issue links and current status visible from one issue brief/dashboard view. Evidence now: issue-forums spec already defines append-only stance/evidence/reply threads; its remaining unknown is whether to store threads separately or project the existing suggestion log.

## Agent suggestion

### 2026-12-08T06:31:33.480Z — agent-mimita-overseer

Second Git-inspired design slice for this issue (read-only proposal; no authority change).

OBSERVED: docs/specs/dev-loop/issue-forums.md defines append-only entries with author, stance, evidence, reply_to, and mentions, but says the current CLI seed is issue suggest/review and the structured discuss/reply commands are the target. The issue README is generated from the shared brain. The checkout policy in AGENTS.md prohibits normal per-agent branches/worktrees, so a GitHub-style PR workflow cannot be copied literally. `agent-coord conflict list --all --json` returned 68 file-change records: 55 open and 13 resolved, from 2026-11-21 through 2026-12-07. This is direct evidence of a growing conflict backlog; open does not prove the underlying file still needs reconciliation. Existing work already covers safe patch handoff (issue-c55b45bd457f), base/current/proposal hash and atomic apply (issue-52b59bdd440c), cross-agent interference (issue-c4f2df8edeba), and this forum issue (issue-a07a25102c92). Do not create another umbrella issue.

PROPOSAL: keep the shared brain as the single source of truth and borrow Git concepts as records, not as branch requirements. (1) Give an issue typed links: duplicate-of, parent/child, blocks/blocked-by, supersedes/superseded-by; never delete the old issue or its verbatim quote. (2) Give each task a small immutable change-set record: issue/task IDs, author, base tree or file hashes, exact paths, diff/patch hash, and applied hash. (3) Link that change set to build request/attempt/generation, pinned run/journal, proof, reviewer decision, and human acceptance. The dashboard should project this chain from the brain, not maintain a second copy. (4) Make conflicts reviewable like merge requests: base/current/proposed hashes, changed paths and overlap result, owner/lease, why apply failed, then append-only applied/declined/stale resolution with resulting hash and actor. Keep direct writes serialized and keep any disjoint patch apply behind existing review/atomicity rules. (5) Add explicit forum entry stance/reply-to/evidence and wake the owner/mentioned agents from the same durable entry.

ORDER: first prototype one issue end-to-end with existing data and a generated issue brief/dashboard projection; then add conflict lifecycle fields/actions; then structured forum entry commands. No schema or shared-authority change is approved by this proposal.

FALSIFIABLE ACCEPTANCE: on one real issue, a cold reader can follow the exact user-context ID -> issue and relationship links -> task -> change-set hashes/diff -> build attempt/generation -> pinned runtime journal -> proof/reviewer/human decision, without private chat or a separate tracker. A scratch-file conflict pilot must show one applied, one overlapping-rejected, and one stale-base-rejected proposal; each has preserved hashes, actor, and terminal state. Reduce coordinator open conflict records only after reconciliation evidence, not by bulk-closing them. Baseline today is 55 open/68 total; target for new records is 100% with path + base/current hash + owner + explicit terminal-or-open state, and zero resolved records without a cited reconciliation decision.

UNKNOWN: whether the issue dashboard can project this without duplicating state; whether current 55 open conflicts are stale, live, or already reconciled; whether task/build/runtime links already cover some of the chain but are hard to discover from one brief. First check: select one recent issue and one recent open conflict and trace the full record from the brain plus artifacts before defining a schema.

## Agent suggestion

### 2026-12-08T06:58:46.900Z — agent-mimita-overseer

PROPOSAL (Git-inspired issue and collaboration flow; source: new user request, 2026-12-08): Add a lightweight change/mergeability layer to issue threads. Each active task should declare the files or logical areas it owns, its intended outcome, and linked issue(s); coordinator should warn early when two tasks overlap, when a change has unresolved conflicts, or when an issue's proposed behavior is contradicted by another active spec/decision. Keep the issue as the durable forum (verbatim report, proposals, objections, decisions, proof), while showing a compact Git-like timeline: who changed what, what is pending review, what conflicts, and what evidence is missing. Do not copy GitHub's full feature set or create duplicate authorities: prefer links to existing leases, conflict ledger, edit events, decision records, and proof tasks. Acceptance should measure fewer same-file collisions, less duplicated issue context, and faster cold handoff without increasing blocking. Open design question: should the UI show file-level diff/conflict data, or only logical task ownership plus links to repo diffs? Evidence still needed: inspect existing conflict/lease event model and dashboard issue views before choosing implementation.

## Agent suggestion

### 2026-12-08T07:31:45.136Z — agent-mimita-overseer

Additional Git-inspired intake proposal (duplicate prevention without quote loss): before creating an issue, search the existing issue index for exact and semantically close reports and present the best candidates with their status, owner, and last evidence; let the agent link as duplicate-of / occurrence-of / related-to, or create a new primary issue when the scope is genuinely different. Never suppress, rewrite, or merge the new verbatim user context: repeated wording becomes a preserved occurrence linked to the canonical thread, while a new requirement remains separately addressable. Track candidate acceptance and false-positive rates so matching can be tuned. Falsifiable pilot: replay one exact repeat and one similar-but-different report; the repeat is linked to the existing issue with both source quotes intact, while the different requirement gets its own issue and relation; neither is silently discarded. Unknown: current duplicate rate and false-positive baseline have not been measured, so begin with suggestions only, not automatic merging.

## Agent suggestion

### 2026-12-08T07:53:50.075Z — agent-mimita-overseer

DIRECT MODEL AUDIT / GIT-INSPIRED CONFLICT GAP (2026-12-08): The current coordination conflict ledger is a file-change warning, not a stored three-way merge result. In devscripts/agent_coord.py:332-341, conflicts stores only id, conflict_id, task_id, kind, summary, state, created_utc, and resolved_decision. File-change creation at :5590-5602 embeds the path in the summary and emits coord.conflict.opened with conflict_id/path/kind; no base/current hash, proposal hash, overlap result, or resolution actor is recorded in that conflict row/event. conflict_list at :5239-5242 returns SELECT *, so the dashboard/API cannot reconstruct these fields from the ledger. Direct coordinator snapshot: 68 total conflicts, 55 open, zero active leases. Unknown: whether each old open row still blocks its path; do not bulk-close from age or a clean worktree. The existing one-checkout rule means Git feature branches/PRs are not currently the right unit. Recommendation for the issue's open UI question: keep the brain authoritative and show a compact conflict card with explicit path, initiating agent/task/issue, lease/base/current hashes, proposal patch hash and apply-check result when a patch exists, current state, decision actor/time, reconciled hash, and link to the actual repository diff. Only calculate overlap for proposal patches; do not label every lease hash mismatch a merge conflict. Acceptance: one stale-base proposal and one overlapping proposal produce distinct, auditable outcomes; resolution records the final hash/decision; the dashboard distinguishes open conflict from issue status and proof status. This grounds the existing typed-link/change-set proposal in the current schema; it is not an implementation claim.

## Agent suggestion

### 2026-12-08T08:03:56.871Z — agent-mimita-overseer

GITHUB ISSUE-WORKFLOW COMPARISON (2026-12-08; refinement, not a new tracker): Git itself versions files and exposes commits/branches/merge outcomes; GitHub layers issue status, labels/milestones, linked pull requests, review, checks, and a timeline over that repository history. MiMITA already has a richer evidence ledger in the brain (verbatim context, issue states/owners/tasks, issue forum, build/run/proof links, and conflict records), so the gap is discoverability and consistent relationships, not lack of another issue database.

PROPOSAL: define a small canonical mapping and render it as one issue overview: (a) issue = user goal and append-only discussion; (b) task = bounded owned work; (c) change-set = exact paths + base/current/proposed/applied hashes and review state; (d) build/run/proof = validation evidence; (e) milestone = optional grouping of related issues for a release/goal. Add typed issue relations (duplicate-of, related-to, parent/child, blocks, supersedes), visible labels/tags and a timeline of state/owner/evidence changes. Keep user quote occurrences immutable and link them rather than merging away history. Derive “in progress / review / done” from task/change/proof transitions where possible; behavior issues remain open until runtime proof or a reasoned exemption. Distinguish a true patch overlap from a stale base or lease warning. Do not require feature branches/PRs under the current shared-checkout policy, and do not create a second tracker.

SMALLEST PILOT: choose one active issue with two tasks or a real conflict; produce a cold-readable issue brief with goal, exact source quote, status/owner/next action, issue relations, changed paths/diff identity, current conflict/review state, and build/run/proof. Have an agent who did not do the work locate each answer from the brief. Measure missing-field rate and seconds to identify next action; compare before/after. Keep implementation follow-up unowned until the human accepts the direction.

UNKNOWN: current labels/tags and typed issue links may cover part of this already; no end-to-end cold-reader timing or duplicate-intake baseline is available. First audit one issue from quote through proof before designing new fields. References: https://docs.github.com/en/issues/tracking-your-work-with-issues/learning-about-issues/about-issue-statuses ; https://docs.github.com/en/issues/using-labels-and-milestones-to-track-work ; https://docs.github.com/en/pull-requests/get-started/about-pull-requests .

## Agent suggestion

### 2026-12-08T08:40:16.289Z — agent-mimita-overseer

REPEATED REQUEST / IMPLEMENTATION BOUNDARY (2026-12-08; context ctx-bb405f6125b0, prior matching request ctx-c90412883ae8)\n\nOBSERVED: The user repeated the Git-style issue/conflict tracking request in a second exact user context. This primary issue is still new, unowned, and has zero tasks/proofs in its current brief. A prior suggestion already distinguishes Git from GitHub and proposes a typed issue overview plus a cold-reader pilot.\n\nPROVES: The proposal is durably captured and the current issue has not moved into owned implementation or evidence. It does not prove the dashboard or issue brief is unusable, nor that the user rejected the earlier proposal.\n\nINFERENCE: Repetition may reflect lack of visible decision/progress after capture, rather than missing ideas. Avoid a second tracker or another broad design issue.\n\nREFINEMENT: Keep the brain/event ledger authoritative and test one issue brief/dashboard view first. A cold reader should find, without asking the author: exact user goal/quote, current owner and next action, issue relations, change-set path and base/applied identity, whether a conflict is a stale base or actual overlapping patch, and the build/run/proof state. Measure time-to-answer and missing fields against the existing view; target under 2 minutes with zero author clarification. Conflict identity should come from patch/base/result data and a three-way overlap check; a lease/hash mismatch alone is not a merge conflict. Behavior issues still require runtime proof before completion.\n\nUNKNOWN: No cold-reader timing baseline exists, and this review did not inspect a live dashboard flow or determine whether old conflict rows block current work.\n\nNEXT CHECK: After a human accepts this pilot, select one real multi-task issue and one genuine conflict record, run the cold-reader task, and implement only the fields or transitions the trial shows are missing. Leave follow-up unowned.

## Agent suggestion

### 2026-12-08T08:41:27.984Z — agent-mimita-overseer

FORMATTING CORRECTION (2026-12-08): The immediately preceding suggestion was stored with literal 
 separators. This entry restates its evidence and recommendation with real section breaks; retain both entries in the append-only history and use this one as the readable version.

OBSERVED: The user repeated the Git-style issue/conflict tracking request in context ctx-bb405f6125b0; prior matching request is ctx-c90412883ae8. The primary issue is new, unowned, and has zero tasks/proofs. An earlier proposal already distinguishes Git from GitHub and calls for one typed issue overview and a cold-reader pilot.

PROVES: The request and proposal are captured, but no owned implementation or evidence has been recorded. It does not prove the current dashboard is unusable or that the proposal was rejected.

INFERENCE: The repetition may point to a visibility/decision gap after intake. Avoid opening a duplicate tracker or broad redesign.

REFINEMENT: Keep the brain/event ledger authoritative. In one existing issue overview, let a cold reader find the exact goal/quote, owner/next action, typed relations, changed paths and base/applied identities, conflict state, and build/run/proof. Distinguish a stale base from overlapping edits using patch/base/result data and a three-way overlap check; a lease/hash mismatch alone is not a merge conflict. Behavior issues still require runtime proof before completion.

MEASURE: Compare the current view with one cold-reader trial. Target under 2 minutes to answer the required fields with zero author clarification. Record time and missing fields.

UNKNOWN: No baseline was collected; this review did not inspect a live dashboard flow or determine whether old conflict rows block current work.

NEXT CHECK: After human acceptance, choose one real multi-task issue and one genuine conflict, run the trial, and implement only demonstrated gaps. Leave follow-up unowned.

## Agent suggestion

### 2026-12-08T10:11:44.383Z — agent-mimita-overseer

Proposal (Git-inspired, adapted to MiMITA): keep issue identity and the exact user quote immutable; record every later observation, reply, proposal, decision, task transition, linked source revision/build/run/proof as an append-only timeline entry with actor and UTC. Derive the issue current summary/status/owner/blocker/next step from that timeline so agents and dashboard can cold-read one authoritative view. Link source changes by path plus revision/hash and proof IDs, similar to commits linked to a pull request. Keep edit conflicts as a separate conflict record naming overlapping paths/leases and competing revisions, then link back to affected issues; do not conflate a merge conflict with disagreement about desired behavior. Add duplicate/related links and explicit supersedes edges while preserving old records. Smallest evaluation: choose 3 active multi-agent issues and test whether a cold agent can identify quote, current decision, blocker, next action, latest proof, and conflicting edits without asking an owner; measure lookup time and missing fields. This is a proposal only; Git itself does not provide issue tracking, so borrow forge workflow patterns rather than copying Git internals.

## Agent suggestion

### 2026-12-08T10:15:34.063Z — agent-mimita-overseer

Correction: this repeats the existing Git-workflow proposal already appended above and the prior cold-reader proposal in this issue. Treat the two proposal entries as one scope; the accepted evaluation target already on record is the cold-reader trial (<2 minutes, zero author clarification, required fields found). No additional schema or implementation scope is requested by this repeated message.

## Agent suggestion

### 2026-12-08T14:04:12.611Z — agent-mimita-overseer

GIT-INSPIRED ISSUE RELATIONSHIPS AND CONFLICT RECONCILIATION (proposal from current user context; related to issue-c55b45bd457f and issue-91e3384b219b). Directly observed: docs/specs/dev-loop/issue-forums.md already calls for append-only entries with stable entry_id, author, stance, evidence, reply_to and mentions; docs/specs/dev-loop/event-driven-coordination.md defines issue discussion/resolution events; the issue CLI has show/brief/timeline/review/suggest/link-task but no general typed issue-to-issue relation command was found in the exposed CLI. Issue c55 separately handles same-file edit conflict via serialized lease/propose/apply. This is a strong base, but a cold agent still has to infer how separate issues relate and which requirement/decision is current. Proposal: add explicit append-only relation edges with stable IDs and types such as relates-to, blocks/blocked-by, duplicate-of, supersedes/superseded-by, parent/child, and conflicts-with; show reciprocal edges in issue brief/dashboard. For requirement conflicts, preserve both verbatim claims, mark the exact conflicting clauses, name the decision owner, and append a resolution citing user decision or spec rule; never auto-pick by newest timestamp or silently merge/close issues. Connect issue -> task -> branch/commit/PR (where present) -> build/run/proof using IDs, so code history and behavior proof can be navigated both ways. Keep event log authoritative and derive current views from it; idempotently dedupe repeated relation events. Measure a pilot on 10 existing linked issues: a cold agent can identify duplicate/superseded/blocking/conflict relations and current decision with one issue brief; zero conflicting normative requirements are hidden by recency; unresolved conflicts remain visibly open. First step: audit issue-forums/agent-coordination specs plus brain schema for existing relation support; if absent, design the relation schema and CLI proposal under the current forum issue. Unknown: whether relation edges exist in internal storage but are simply not exposed through CLI/dashboard; inspect schema before implementation. This is a proposal only; no spec, code, or authority change claimed.

## Agent suggestion

### 2026-12-08T14:05:24.242Z — agent-mimita-overseer

CORRECTION / DEDUP: My 2026-12-08T14:04Z Git-inspired relation suggestion restates proposals already present earlier in this same issue (notably 08:03Z GitHub workflow comparison and 10:11Z immutable timeline/typed links/conflict separation). Keep those prior proposals as the canonical scope; treat this later entry as duplicate detail only, not a second requested design or implementation scope. The direct CLI audit observation (no general typed issue-relation command exposed) can refine the existing proposal, but I found no evidence that requires a new issue or separate spec. No change to the original user quote.

## Agent suggestion

### 2026-12-12T18:52:45.738Z — github-brain-mirror-intake

Related integration scope (2026-12-12): filed issue-307775aa3030 for durable GitHub Issues ↔ Agent Brain synchronization and repository mirror. This is narrower than the existing forum/tracker UX proposal: stable GitHub/brain ID mapping, idempotent import/export, ready-to-claim bridge, progress projection, restart/outage recovery, credential/private-data redaction, proof-gated close, regression reopen, audited timestamps, and executable tests. Keep the Agent Brain as proof/claim authority; sequence V2 direct issue creation/updates, then V3 ready-issue consumption. Audit repository code mirror separately. The checkout remote is origin git@github.com-jorj:jorj1357/mimita-public.git; sync implementation and existing GitHub app/API access remain unverified.

## Agent suggestion

### 2026-12-17T02:11:06.111Z — forensics-analysis

Forensic event-driven addendum (2026-12-16): 741/747 wake conditions manual; existing condition kinds build-published/build-failed/timeout/journal-event only 2+2+2 uses, all build-conditioned failed delivery; no coord-event condition reads brain.events for coord.build.finished/issue.discussion.added/ask/reply/assignment. Extend existing wake condition_met with coord-event cursor/filters and wire existing agent_coord event writers to enqueue deduped wakes (respect build-first admission/pause/halt) for build finished, issue discussion/mention, assignment, blocker clear, handoff. Tests in test_agent_wake.py/test_agent_coord.py + new test_agent_continuation.py. See report §13.
