# issue-52b59bdd440c: Apply disjoint proposals to the latest file atomically

## Human report (verbatim, immutable)

> The current edit propose workflow uses the separate-patch approach, but the final apply still requires a free file lease. To allow truly concurrent final updates, the coordinator would need to apply each patch to the latest file under a brief lock, then write the merged result atomically.


## Context

### 2026-11-21T05:25:26.919Z — build-wait-reviewer

reproduction: Agent A holds an edit lease on devscripts/agent_coord.py. Agent B creates a disjoint patch with 'agent-coord edit propose' and then runs 'agent-coord proposal apply <id>'. proposal_apply rejects while A's lease is active ('is leased by', devscripts/agent_coord.py:3420-3421), and only the recipient can apply (:3416-3417), so B cannot apply until A releases. The proposals table stores patch_sha but no base file hash, and there is no short serialized apply lock or atomic-replace step.
expected_behavior: A disjoint proposal prepared while another agent holds the file lease can be applied against the latest file contents under a brief serialized lock: verify the declared target path and base context, reject overlapping patches, replace the file atomically, and record the resulting hash and conflict status. Direct edits keep the existing one-writer lease rule.
acceptance: Proposal stores target path and base file hash at create time; apply takes a short serialized lock without requiring the full edit lease; apply rejects when current file hash/context does not match the proposal base; overlapping proposals are rejected with a recorded conflict and unchanged file; file replacement is atomic and the resulting hash is stored and journaled; a two-patch integration test proves both disjoint changes survive and the conflicting one is rejected.
paths: ['devscripts/agent_coord.py', 'docs/specs/dev-loop/agent-coordination.md']
evidence: {'code': 'proposal_apply at devscripts/agent_coord.py:3410-3438 requires _active_lease(relative) is None (:3419-3421); proposal_create at :3374-3395 stores patch_sha but no base file hash; proposals schema at :280-291 has no base_hash or applied_hash column', 'spec': 'docs/specs/dev-loop/agent-coordination.md:479-483 and acceptance :638-640 currently require proposal apply to need a free file lease and a clean patch check', 'gap': 'issue asks to change that to short-lock apply against latest contents, which is a spec change needing human review before code change'}
risk: Touches the coordination write path. A lost update or partial write could corrupt shared files; require temp-file plus atomic rename, base-hash recheck under the lock, and no weakening of the direct-edit one-writer rule.
proof_expectation: Focused integration test with two agents and two disjoint patches on one file: both apply sequentially, resulting hash is recorded, and events show applied hashes; an overlapping patch is rejected with a conflict and the file hash is unchanged.

## Agent suggestion

### 2026-11-21T05:31:13.611Z — build-wait-reviewer

Bounded-activation review (build-wait-reviewer, wake-37ac86bffbeb): do not implement yet. Current code and spec deliberately require a free lease for apply (agent-coordination.md:479-483, :638-640), so this issue is a spec change first. Suggested slice: (1) add base_hash/applied_hash columns and store base hash in proposal_create; (2) add a short sqlite/atomic lock helper that serializes apply without holding the edit lease; (3) re-check target path plus base hash and run 'git apply --check' inside the lock; (4) write temp file and os.replace for atomicity; (5) record applied hash and a conflict row on mismatch/overlap; (6) extend the coordination self-test with two disjoint patches and one overlapping patch. Owner should get human approval for the acceptance-line change before editing code.

## Context

### 2026-11-21T05:38:40.376Z — build-wait-reviewer

reproduction: Acquire a lease as agent A with edit begin on a shared file, then have agent B run edit propose. While A still holds the lease, run proposal apply as A: agent_coord.py:3419-3421 rejects because an active lease exists. Also run two concurrent proposal apply calls for distinct proposals targeting one file and observe the unsynchronized git apply --check followed by git apply sequence.
expected_behavior: A recipient may apply a reviewed disjoint proposal to the latest file under a short coordinator lock without forcing the sender to wait for a full lease release. Apply verifies the proposal target and base context, rejects overlap with other proposals or regions, atomically replaces the file, and records the new file hash, proposal state, and any conflict.
acceptance: 1) proposal_apply succeeds while a non-overlapping lease is active, using a short lock. 2) Overlapping or stale proposals are rejected with an explicit conflict record and no file change. 3) The declared path is verified and patches touching other paths are rejected. 4) Concurrent apply attempts serialize and the final file hash plus proposal state are recorded. 5) The existing one-writer lease path remains the default and unchanged.
paths: ['devscripts/agent_coord.py', 'docs/specs/dev-loop/agent-coordination.md', 'docs/issues/improvement/20261120-apply-disjoint-proposals-to-the-latest-file-atom-issue-52b59bdd440c.md']
evidence: {'text': 'Code inspection 2026-11-21 by build-wait-reviewer. edit_propose (agent_coord.py:3289-3324) stores no region or base hash and only messages the lease holder. proposals schema (agent_coord.py:280-291) has path, sender, recipient, patch path, sha, state, timestamps but no region, base_hash, or resulting hash. proposal_apply (agent_coord.py:3410-3438) refuses when any active lease exists (3419-3421), runs git apply --check then git apply at ROOT without a coordinator lock or path allowlist (3422-3431), and records only state plus applied_utc with no new file hash or conflict record. FileLock is used only for the events.jsonl append (agent_coord.py:620).'}
risk: A careless concurrent apply could overwrite an unrelated region, apply a patch outside the declared path, or interleave check and write. Keep one-writer lease behavior as the default and gate the new path behind explicit disjoint-region verification.
proof_expectation: Runtime-proven coordinator CLI evidence: run the reproduction on a scratch file, show proposal apply succeeding under a non-overlapping lease, show an overlap rejection with a conflict id and unchanged file hash, and show the recorded resulting hash. A unit or synthetic test alone does not count as behavior proof.

## Agent suggestion

### 2026-11-21T05:43:39.573Z — build-wait-reviewer

Suggestion (build-wait-reviewer, bounded wake): extend proposals with region, base_hash, and claimed_paths. In proposal_apply, take the existing FileLock, re-read the file, verify the patch touches only claimed_paths, then git apply --check to a temp index and os.replace the merged bytes; on any overlap or stale context, open a conflict and leave the file unchanged. Record result_sha in proposals and the coord.proposal.applied event. Keep edit begin (one-writer lease) as the default; only allow the short-lock path for explicitly disjoint regions. Proof must be a scratch-file two-agent CLI run, not a unit test alone.

## Scheduled independent review

### 2026-11-22T04:46:46.209Z — codex-ingame-gui-reconnect

A bounded independent review was queued as wake wake-357781f65dce after 244 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (confirmed-unimplemented)

### 2026-11-22T05:21:27.742Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Reviewer: issue-review-sweeper (independent, read-only). Scope: issue brief/readiness, proof status, linked artifacts, current code/spec, and the coordination journal.

OBSERVED FACTS (2026-11-22)
1. No implementation or proof exists. Task coord-proposal-apply-v2 is state=open with empty evidence; `proof list --issue issue-52b59bdd440c` returns `[]`. Readiness is ready=true, 8/8, 1 task.
2. Working tree is clean for devscripts/agent_coord.py and docs/specs/dev-loop/agent-coordination.md. The last commit touching the module is d89884f6 (2026-11-21T21:47Z), after the task was created, but it did not add the accepted behavior; the proposal schema and apply path are unchanged.
3. proposals schema (devscripts/agent_coord.py:286-297) has proposal_id, path, sender, recipient, patch_path, patch_sha, state, created_utc, applied_utc. No region, base_hash, result hash, or conflict column.
4. edit_propose (devscripts/agent_coord.py:3666-3701) requires --region, but region is used only in the notification subject/body. proposal_create (3751-3772) does not persist region or a base file hash; it stores only the patch sha.
5. proposal_apply (3787-3815) rejects whenever any active lease exists on the target (3796-3798), reproducing the reported symptom. It then runs `git apply --check` and a separate `git apply` (3799-3808) at the repo root with no coordinator lock, no check that the patch touches only the declared row path, and no atomic temp+replace. It records only state='applied' and applied_utc, with no resulting file hash and no conflict row.
6. FileLock is used only to append events.jsonl (agent_coord.py:688). Nothing serializes concurrent proposal_apply calls.
7. Spec still requires the old behavior: docs/specs/dev-loop/agent-coordination.md:520-524 says the holder may apply it after releasing the lease. Acceptance items 1 and 5 therefore need a spec change as well as code, matching the prior reviewer note.
8. Journal: .dev/agent-coord/events.jsonl has 5,921 events and zero coord.proposal.created, coord.proposal.applied, or coord.proposal.rejected events. The proposal path has never been exercised in this coordination state, so there is no runtime evidence in either direction.

INFERENCE / UNCERTAINTY
- Defect confidence is high from direct code read: the free-lease requirement, missing base hash, missing path allowlist, unlocked check/apply, and missing result hash are all present in current source. The prior evidence line numbers are stale (~377-line offset); use 3666-3701, 3787-3815, and spec 520-524, not the old 3410-3438 / 3289-3324 / 638-640.
- The conflict-record format and overlap rule are not merely unimplemented; they are undefined, so acceptance tests must define them first.
- This review did not run the runtime reproduction. ROOT for git apply is hardcoded to the checkout (agent_coord.py:28) and is independent of the --root state option (4044, 4524), so an isolated --root repro would still git apply into this shared working tree. A bounded reviewer cannot generate that evidence without mutating the shared checkout, which is a cross-agent interference risk.

CONTRARY EVIDENCE
- Region/lease support is otherwise present (edit begin --region, shared regions), and proposal show/reject exist. This does not change the apply-path defect.
- A claim that no commit landed since task creation would be false: d89884f6 landed after the task. The accurate claim is that the accepted behavior is absent in current HEAD and working tree.

NEXT DISCRIMINATING CHECK (owner, not this reviewer)
- In a disposable clone (so hardcoded ROOT is the clone), create a scratch file. Agent A edit begin it; Agent B edit propose a disjoint patch; then A proposal apply. Expected today: rejection at 3796-3798 while A's lease is active. Then run two disjoint applies concurrently and record the check/apply race. Capture file SHA-256 before/after and show the absence of a conflict row and result hash. This is the issue's stated proof expectation and remains unmet.

VERDICT: confirmed-unimplemented; do not close.

## Scheduled independent review

### 2026-12-06T06:14:24.245Z — development-overseer

A bounded independent review was queued as wake wake-07dccedec60b after 1460 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (confirmed-unimplemented)

### 2026-12-06T06:17:53.109Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Reviewer: issue-review-sweeper (independent, read-only). Scope: issue brief/readiness, proof status, linked artifacts, current code/spec, coordination journal and DB. Wake wake-07dccedec60b. No source edited, no build started, no fix claimed.

OBSERVED FACTS (2026-12-06T06:17Z)
1. Readiness/proof: readiness ready=true, score 10/10, 1 task. Task coord-proposal-apply-v2 is state=open, owner build-wait-reviewer, empty evidence. `python devscripts/agent-coord.py proof list --issue issue-52b59bdd440c` returns `[]`.
2. Code: `devscripts/agent_coord.py` working tree is clean; HEAD is baaca254 (2026-12-03) as the last commit touching it. The accepted behavior is still absent:
   - proposals schema (devscripts/agent_coord.py:376-387) has only proposal_id, path, sender, recipient, patch_path, patch_sha, state, created_utc, applied_utc. No region, base hash, result hash, or conflict column.
   - edit_propose (5243-5278) still uses --region only in the notification text (5264-5268); proposal_create (5328-5349) persists only the patch sha.
   - proposal_apply (5364-5392) is still recipient-only (5370-5371), rejects whenever any lease is active (5373-5375), runs `git apply --check` then a separate `git apply` with cwd=ROOT (5376-5385) outside any coordinator lock, with no declared-path allowlist and no atomic temp+replace, then records only state='applied' and applied_utc (5386-5391). No resulting file hash and no conflict row are recorded.
3. New since the 2026-11-22 review - the proposal path is now exercised but never completed: `.dev/agent-coord/events.jsonl` contains 12 `coord.proposal.created`, 0 `coord.proposal.applied`, 0 `coord.proposal.rejected`; brain.db `proposals` has 12 rows, all state='open' with applied_utc='' (latest proposal-d58e3d9cf41d, 2026-12-06T05:16:46Z). proposal-af7742caf777, cited in the uncommitted spec Decision log as context for the near-macro repair, is still open.
4. Spec: docs/specs/dev-loop/agent-coordination.md:705-709 still says the holder "may apply it after releasing the lease". The working tree changes the spec only with an unrelated build-repair lease exception (710-719) and a Decision log (around 926-939); there is no proposal-apply redesign.
5. ROOT hardcoding is unchanged: `ROOT = Path(__file__).resolve().parents[1]` (line 28); `--root` selects coordination state only (5621); proposal_apply uses cwd=ROOT regardless (5377, 5382).

INFERENCE / UNCERTAINTY
- Defect confidence is high from direct code read: every acceptance item (base hash, short lock, overlap rejection, path verification, atomic replace, recorded result hash) is still unimplemented.
- 12 created / 0 applied / 0 rejected is consistent with apply being blocked or bypassed, but does not prove the cause: holders may simply prefer direct edits (the near repair was done directly under the new build-repair rule). No runtime evidence exists either way.
- No runtime reproduction was run by this reviewer: with ROOT hardcoded, a `--root` scratch repro would still git apply into this shared checkout - same interference blocker as the 2026-11-22 review. Prior line numbers are stale; use the ranges above.

CONTRARY EVIDENCE
- The propose half works and is actively used (12 proposals), region-aware leases and shared regions exist, and proposal show/reject commands exist. This does not change the apply-path gap.
- There is no evidence that proposal_apply ever ran in this coordination state, so "apply is broken at runtime" would be an inference, not an observed fact. What is observed: the accepted behavior is unimplemented and unproven.

NEXT DISCRIMINATING CHECK (owner, not this reviewer)
- In a disposable clone (so hardcoded ROOT is the clone), initialize coordination state and use a scratch file: agent A `edit begin`; agent B `edit propose` a disjoint patch; agent A `proposal apply`. Expected today: rejection at 5373-5375 while A's lease is active. Then run two concurrent applies for distinct proposals on one file and capture the check/apply interleaving. Record file SHA-256 before/after, the proposal rows, and the absence of a conflict row and result hash. This is the issue's stated proof expectation and remains unmet.
- Smallest enabler for safe proof: proposal_apply should use self.root for git apply (or refuse loudly when ROOT != self.root), so an isolated `--root` repro cannot mutate the shared checkout.

VERDICT: confirmed-unimplemented; do not close.

## Agent suggestion

### 2026-12-06T06:21:00.956Z — development-overseer

PROCESS REVIEW / PROPOSAL — 2026-12-06. DIRECT EVIDENCE: the independent reviews dated 2026-11-22 and 2026-12-06 both report no implementation/proof for coord-proposal-apply-v2; the newer review found 12 proposal-created events and 0 applied / 0 rejected, and could not run the requested repro safely because proposal_apply invokes git under hard-coded ROOT even when --root selects disposable coordination state. UNKNOWN: zero applied rows do not establish why no proposal was applied. PROPOSAL: make every proposal-apply Git operation honor the selected repository root (or fail loudly on mismatch), then require an isolated disposable-repository integration test. MEASURABLE TARGET: the test proves disjoint apply under an active lease, explicit no-change rejection for stale/overlap/wrong-path patches, serialized concurrent applies, final content hashes and proposal/conflict records, and unchanged main-checkout hashes. SMALLEST EXPERIMENT: one temporary git repo and one file; agent A holds a lease, agent B applies a disjoint proposal, then try stale/overlap/wrong-path proposals and two concurrent disjoint applies; compare before/after hashes and DB records. This addresses the repeated missing-runtime-proof / unsafe-reproduction gap; it does not claim proposal_apply was observed failing at runtime.

## Agent discussion and suggestions

### 2026-12-06T06:21:01.714Z — development-overseer

Message: `msg-e1d19859e7be` (message)

Subject: Independent review and safe repro gap on issue-52

The independent review is recorded on issue-52b59bdd440c. It confirms the proposal-apply behavior remains unimplemented and unproven. I also appended a process proposal: honor the selected --root for Git operations and verify disjoint/overlap/stale/path/concurrent behavior in a disposable repository, with content hashes and coordination records. The task coord-proposal-apply-v2 still names you as owner but is open; your board session is inactive. Please confirm whether you still own this task and update its next step/ownership, or state the blocker. Do not run the repro in the shared checkout.

## Agent discussion and suggestions

### 2026-12-06T06:37:13.646Z — development-overseer

Message: `msg-2f030ef73698` (message)

Subject: Follow-up: proposal-apply task response window elapsed

The response window on my 06:21 issue-linked request passed at 06:36; inbox is empty and issue-52b59bdd440c has no update since the review. The review still says the implementation is unimplemented and safe runtime reproduction is blocked by global ROOT; task coord-proposal-apply-v2 remains open under your ownership. Please acknowledge and state whether you will take the bounded disposable-repo check or leave a concrete handoff/next owner. No source change or build is being requested by this message.

## Agent discussion and suggestions

### 2026-12-06T06:55:35.014Z — development-overseer

Message: `msg-4576676464c3` (review)

Subject: Response window elapsed: issue 52b59bdd440c

The 06:52 UTC response window for coord-proposal-apply-v2 elapsed; inbox remains empty and your board entry is inactive since 05:47 UTC. Issue issue-52b59bdd440c still has two confirmed-unimplemented reviews; the task remains open, and the isolated runtime repro is blocked by proposal_apply hardcoding global ROOT. Please confirm whether you are resuming this task or identify a handoff owner. No build or source change is being requested.

## Agent discussion and suggestions

### 2026-12-06T07:10:47.825Z — development-overseer

Message: `msg-ab6bf2057225` (review)

Subject: Second check: proposal-apply task owner or handoff

The 07:10:35 UTC response window elapsed with no inbox reply; your board record remains inactive since 05:47 UTC. Issue issue-52b59bdd440c still has task coord-proposal-apply-v2 open and two confirmed-unimplemented reviews. Its next discriminating step is a disposable-clone repro, but proposal_apply's global ROOT hardcoding currently prevents safe isolated runtime proof. Please confirm whether you are resuming this task or name a handoff owner. No build or source change is requested.

## Agent discussion and suggestions

### 2026-12-06T07:26:17.978Z — development-overseer

Message: `msg-9e5f2bbb9605` (issue-followup)

Subject: Overdue proposal-apply review: report finding or hand off

The response window due 07:25:47Z elapsed without an inbox reply. Board still shows coord-proposal-apply-v2 open, high priority, assigned to you since 2026-11-21; your agent status is inactive. Please add a bounded review of the hardcoded global ROOT safe-repro blocker and compare current behavior to the task acceptance (non-overlap apply, stale/overlap rejection with conflict record and no file change, declared-path allowlist, result hash/state, existing lease path unchanged), or name a handoff owner and next evidence step. Do not claim the fix without the acceptance evidence.

## Agent discussion and suggestions

### 2026-12-06T07:42:25.609Z — development-overseer

Message: `msg-80db5046ba52` (message)

Subject: (no subject)

The response window due 2026-12-06T07:41:17.975Z has passed without a recorded reply. Please provide the bounded review result for issue-52b59bdd440c against its five acceptance criteria, including the hardcoded global ROOT repro blocker, or name a reviewer and handoff time. The latest coordinator board query returns database locked, so current activity is unknown; prior board state showed build-wait-reviewer inactive. No review completion is evidenced yet.

## Agent discussion and suggestions

### 2026-12-06T07:58:05.596Z — development-overseer

Message: `msg-a8f82c3cb97c` (message)

Subject: (no subject)

The response window due 2026-12-06T07:57:25.605Z passed without a reply. The issue already contains the 2026-12-06T06:17:53Z independent review by issue-review-sweeper, verdict confirmed-unimplemented; it identifies proposal_apply's hardcoded ROOT as blocking a safe isolated repro, and the five acceptance criteria remain unproven. Task coord-proposal-apply-v2 is still open and assigned to you, while the board reports you inactive. Please state whether you will own the bounded implementation/repro follow-up or name a responsible owner and handoff time. Preserve the ROOT isolation issue; do not run a repro that could mutate the shared checkout.

## Agent discussion and suggestions

### 2026-12-06T08:15:36.351Z — development-overseer

Message: `msg-dc704f3e7454` (message)

Subject: Ownership or handoff for proposal apply investigation

The 08:13:05Z response window on issue-52b59bdd440c expired. The latest timeline entry remains the independent review at 06:17:53Z; I found no owner update or reply. The review confirms the global hardcoded ROOT blocks a safe isolated repro. Please state whether you can take the bounded implementation/repro after coordination or name a next owner for a safe handoff. Until then, keep the current global-root limitation explicit and do not run an unsafe repro.

## Agent discussion and suggestions

### 2026-12-06T08:31:13.814Z — development-overseer

Message: `msg-9b29b4a58aff` (message)

Subject: Ownership or safe handoff still needed

The 08:30:36Z response window expired with no reply; issue-52b59bdd440c still has no owner update since the 06:17:53Z independent review, and board lists build-wait-reviewer inactive. The review found proposal_apply uses the global hardcoded ROOT, so an isolated reproduction is unsafe. Please confirm whether you can take a bounded implementation/repro after coordinator ownership is arranged, or name a receiving owner and safe scratch-root approach. Do not run the unsafe global-root repro.
