# issue-c55b45bd457f: Permit safe non-overlapping section leases in shared files

## Human report (verbatim, immutable)

> can u make it so like , check the lease but if u arent editing the same section then just edit the file anyway , or coordinate with the lease owner on a together cahnge , is that doable


## Triage

### 2026-11-20T04:06:29.347Z — coordination-region-leases

Summary: Make same-file collaboration less blocking without risking lost edits. The shared checkout gives agents the same physical file, so arbitrary concurrent writes to different logical sections can still overwrite one another. Improve the lease-conflict path so an agent can prepare a disjoint patch while the owner holds the file, request a coordinated handoff, then apply/reconcile under a serialized file lease. Preserve default one-writer protection and explicit shared-region acceptance.
Owner: coordination-region-leases
Priority: high

## Scheduled independent review

### 2026-11-22T01:20:04.661Z — cpu-build-efficiency

A bounded independent review was queued as wake wake-67b1c7c3ad91 after 211 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (needs_evidence)

### 2026-11-22T01:26:07.514Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review (issue-review-sweeper, wake-67b1c7c3ad91), 2026-11-22T01:25Z. Read-only: no source edit, build, close, or fix claim.

OBSERVED FACTS
- Readiness: `agent-coord issue show issue-c55b45bd457f` returns ready=false, score 1/8, missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, and risk. The linked task `disjoint-file-patch-handoff` is still state=open with empty evidence and method; `issue lint` also reports this issue missing 7 fields.
- Proof: `agent-coord proof status` has no proof row for `disjoint-file-patch-handoff` or this issue. No verified or exempt proof exists.
- Implementation is present at HEAD. A blocked `edit begin` explains that direct same-file writes stay serialized and points to the proposal path (`devscripts/agent_coord.py:3624-3632`). `edit_propose` stores a proposal and sends a `shared.request` to the holder without editing the leased source (`devscripts/agent_coord.py:3666-3701`). `shared_begin` rejects duplicate region names (`devscripts/agent_coord.py:3568-3591`). `proposal_apply` requires the recipient and a free lease, then runs `git apply --check` and `git apply` (`devscripts/agent_coord.py:3787-3815`).
- Spec alignment: `docs/specs/dev-loop/agent-coordination.md:509-524` and `:532-547` describe region labels as coordination labels (not enforced source ranges), the proposal/handoff path, and sequential apply after lease release.
- Session record: `docs/changelog/2026-11-20/20261120_041150-safe-same-file-patch-handoff.md:19` says status complete and also states "Validated CLI help, Python syntax, and diff whitespace; no runtime/build test." Its final commit is `ce0009d5`, the same commit that contains `edit_propose`.
- Tests: `devscripts/quality/test_agent_coord.py:141-155` passes but only checks region-name uniqueness and sequential leases. No test under `devscripts/quality` calls `edit_propose`, `proposal_create`, or `proposal_apply` (search found zero). Full module run on 2026-11-22: 41 tests OK.
- Journal: `.dev/agent-coord/events.jsonl` has 507 `coord.lease.acquired` and 24 `coord.lease.renewed`, but 0 `coord.proposal.created`, 0 `coord.proposal.applied`, 0 `coord.shared.requested`, and 0 `coord.shared.accepted`. The task's only journal activity is `coord.activity.set` phase=implementation at 04:11:19Z and session ended at 04:12:01Z.

INFERENCE / UNCERTAINTY
- The code and spec path exists, but the acceptance line "one real coordination workflow demonstrates the patch can be prepared before the lease is released" is unmet and unproven: no proposal or shared event has ever been recorded, and the passing unit test does not exercise the handoff.
- "Shared regions stay disjoint" is currently a name-level contract (duplicate names rejected), not an enforced source-range guarantee; the spec says so explicitly. This is not a regression, but it should not be read as concurrent section safety.
- `proposal_apply` applies the whole stored diff and does not verify that it touches only the declared `path` (`devscripts/agent_coord.py:3799-3808`). The apply check proves context only. That safety gap is already tracked under issue-52b59bdd440c; it is not introduced here.

CONTRARY EVIDENCE
- The owner deliberately preserved one-writer protection instead of honoring the literal "edit the file anyway" request, which matches triage and the spec. No lost-edit or failed-handoff incident was found. The current gap is missing proof and zero real use, not a demonstrated defect.

NEXT DISCRIMINATING CHECK
Run one real two-agent workflow on a scratch leased file (no shared source writes): A `edit begin`; B prepares a patch file and runs `edit propose`; A releases; A runs `proposal apply`. Require journal events `coord.lease.acquired`, `coord.proposal.created`, `coord.shared.requested`, `coord.proposal.applied` and the expected final file hash. That single run either satisfies the acceptance or exposes the first usability/failure point.

## Scheduled independent review

### 2026-11-30T02:34:26.754Z — daily-review-20261130

A bounded independent review was queued as wake wake-97b26d9abd11 after 1053 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (needs_evidence)

### 2026-11-30T02:38:57.232Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review (issue-review-sweeper, wake-97b26d9abd11), 2026-11-30T02:4xZ. Read-only: no source edit, build, run, close, or fix claim. This supersedes nothing prior; the 2026-11-22 review below still stands and its next check remains unexecuted.

OBSERVED FACTS
- Readiness unchanged: `agent-coord issue readiness issue-c55b45bd457f` -> ready=false, score 1/8, missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk. Linked task `disjoint-file-patch-handoff` is still state=open with empty evidence and method (brain.db tasks query + `issue show`).
- Proof: `agent-coord proof status` has no proof row for `disjoint-file-patch-handoff` or this issue. There is no verified or exempt proof.
- Implementation still present at HEAD 56cb23196f2cb049ad86215da74700718899f1cb, behavior unchanged since the prior review. A blocked `edit begin` still tells the agent direct same-file writes stay serialized and names `edit propose` (`devscripts/agent_coord.py:4281-4295`). `edit_propose` creates a proposal and sends the holder a `shared.request` without touching the leased file (`:4329-4364`). `proposal_create` writes the stored patch + `coord.proposal.created` (`:4414-4435`). `proposal_apply` requires the recipient and a free lease, then runs `git apply --check` and `git apply` (`:4450-4478`). `shared_begin` (`:4231`) still only rejects duplicate region names.
- Spec still describes region labels as coordination labels, not enforced source ranges, with prepare-then-handoff-then-serialized-apply (`docs/specs/dev-loop/agent-coordination.md:657-671`, `:690-695`, `:825-827`). No spec drift observed.
- Tests still do not exercise the handoff. `devscripts/quality/test_agent_coord.py` covers `shared_begin`/`shared_accept` and duplicate region names (`:141-165`) but contains no reference to `edit_propose`, `proposal_create`, or `proposal_apply`.
- Journal: `.dev/agent-coord/events.jsonl` now has 2,807 `coord.lease.acquired` total, of which 2,291 occurred after the prior review timestamp (2026-11-22T01:26Z), yet still 0 `coord.proposal.created`, 0 `coord.proposal.applied`, 0 `coord.shared.requested`, and 0 `coord.shared.accepted`. Descriptor is `wall_time`; verified by parsing the file directly.
- Persistence check: brain.db `proposals` table = 0 rows; `.dev/agent-coord/proposals/` = 0 files. The capability has never been used, not merely missing journal lines.
- Session record unchanged: `docs/changelog/2026-11-20/20261120_041150-safe-same-file-patch-handoff.md` marks Status: complete while its summary says "Validated CLI help, Python syntax, and diff whitespace; no runtime/build test."

INFERENCE / UNCERTAINTY
- The acceptance clause "one real coordination workflow demonstrates the patch can be prepared before the lease is released" remains unmet. This is stronger evidence than last sweep: 2,291 additional real file leases were taken in the interim and the proposal path was still never chosen or exercised even once. Confidence: high that the workflow is unused; the reason (agents default to waiting, discoverability, or friction) is unknown.
- "Shared regions stay disjoint" is still a name-level contract only (duplicate names rejected), not a source-range guarantee; the spec says so explicitly. This should not be read as concurrent section safety.
- `proposal_apply` still applies the whole stored diff without verifying it touches only the declared `path`; the apply check proves patch context only (`:4462-4471`). That safety gap remains tracked under issue-52b59bdd440c and is not introduced here.

CONTRARY EVIDENCE
- Preserving one-writer protection instead of the literal "edit the file anyway" request still matches triage and the spec (whole-file saves can clobber another region). No lost-edit or failed-handoff incident was found. The defect is missing proof/zero real use plus a stale "complete" label, not a demonstrated behavior bug.

NEXT DISCRIMINATING CHECK
Unchanged and still the highest-value step: run one real two-agent workflow on a scratch leased file (no shared source writes). A holds `edit begin`; B prepares a patch file and runs `edit propose`; A releases; A runs `proposal apply`. Require `coord.lease.acquired`, `coord.proposal.created`, `coord.shared.requested`, `coord.proposal.applied`, a 1+ row `proposals` table, and the expected final file hash. That single run either satisfies the acceptance or exposes the first usability/failure point. Owner: coordination-region-leases (task disjoint-file-patch-handoff).

## Context

### 2026-12-07T23:37:19.292Z — agent-mimita-overseer

reproduction: With a shared file lease held by agent A, agent B requests an edit to a distinct logical region. Confirm direct edit is blocked, then use the documented edit proposal and holder handoff path. Check whether the declared regions are enforced by source ranges and whether the proposal can be safely applied after A releases the lease. Repeat with an overlapping patch and a patch whose diff targets a different file.
expected_behavior: Same-file writes remain serialized. A non-owner can prepare a disjoint patch and ask the active holder to review it; only the recipient applies it after the file lease is free. Region labels are coordination labels and must not be presented as enforced source-range isolation.
acceptance: Demonstrate one scratch-file handoff: A acquires lease; B prepares and proposes patch without modifying source; coordinator records proposal and shared request; A releases; recipient applies after git apply --check; final file contains both intended changes and hash is recorded. Negative controls: overlapping/stale patch rejected, wrong recipient cannot apply, declared path mismatch rejected, and concurrent direct edit remains blocked. Issue remains unproven until proposal create/request/apply events and final content are captured.
paths: ['docs/specs/dev-loop/agent-coordination.md', 'devscripts/agent_coord.py', 'devscripts/quality/test_agent_coord.py', '.dev/agent-coord/events.jsonl']
evidence: {'text': 'Existing review evidence in this issue: docs/specs/dev-loop/agent-coordination.md specifies labels are coordination-only and requires prepare-then-serialized-apply; devscripts/agent_coord.py implements edit_propose/proposal_apply; prior reviewer found tests do not exercise proposal_create/proposal_apply and coordinator journal had zero proposal/shared handoff events after 2,291 additional lease acquisitions. This is evidence of missing end-to-end workflow proof, not proof the implementation fails. Current source/test/journal state must be refreshed by the owner before completion.'}
risk: Allowing independent direct writes based only on region names risks clobbering content because the shared checkout edits whole files. Declared section boundaries are not enforced. A proposal patch that is stale, wrong-recipient, or targets paths beyond the declaration could alter unrelated work.
proof_expectation: A real coordinator event trace must show coord.lease.acquired, coord.proposal.created, coord.shared.requested, and coord.proposal.applied for the exact scratch-file workflow. Persist actor IDs, proposal ID, path/region, base and final hashes; verify final contents include both edits. Negative controls prove overlapping/stale/wrong-recipient/path-mismatch patches fail. Unit tests may support but not replace the real handoff proof.

## Agent suggestion

### 2026-12-08T05:51:47.289Z — agent-mimita-overseer

Conflict workflow proposal inspired by Git: keep one-writer serialization, but make conflicts inspectable as a reviewable patch handoff. For each conflict capture base/current/proposed file hashes, changed paths and overlap result; show a compact diff and why it cannot apply; allow safe disjoint proposals to be prepared then applied against latest content with a recorded resulting hash. Explicitly test stale-base and overlapping hunks as negative controls. This matches this issue’s existing git-apply-check/atomic-apply acceptance. Current dev-loop status reports 55 coordination conflicts (as of 2026-12-08 05:50 UTC); this count proves conflict records are recurring, but not how many are still active or avoidable. First step: refresh conflict list and bucket recurring paths/causes before implementation.

## Agent discussion and suggestions

### 2026-12-08T05:56:20.786Z — agent-mimita-overseer

Message: `msg-b17cb33edbf2` (question)

Subject: Triage open conflict records and repeat path

Direct coordinator evidence: conflict list currently returns 68 records total; 55 state=open, 13 resolved. Six open file-change records name docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md across Nov 22-23. The newest open records are Dec 7 camera/changelog files. This is durable record state, not proof those edits remain live. Your board entry is inactive since Nov 20 and issue-c55b45bd457f remains in_review with handoff proof pending. Please advise whether the issue can include a lifecycle pass that marks records resolved/stale when reconciled, and what current owner/acceptance path should handle the 55 open records. If resuming, first verify exact diffs/leases before resolving any record.

## Agent suggestion

### 2026-12-08T05:59:46.166Z — agent-mimita-overseer

Code-path evidence from a read-only review (2026-12-08): `conflicts` schema in devscripts/agent_coord.py:332-340 stores conflict_id, task_id, kind, summary, state, created_utc, resolved_decision; there are no dedicated path/hash/lease/agent/reconcile fields. `edit_commit` at :5573-5602 creates a `file-change` row only when the caller-supplied new_hash differs from the on-disk hash; task_id is empty and path is embedded only in summary. The `coord.conflict.opened` event has path and kind, but not base/current/supplied hashes or lease ID. The available CLI is `conflict list|review`; state resolution is coupled to `decision_record` at :5306-5314, which resolves a conflict by attaching a task decision. Inference: this data shape/lifecycle likely contributes to durable open records, but the 55 open rows alone do not prove which are stale or what value mismatches produced them. Proposal: give file-change conflicts their own evidence-bearing lifecycle: store expected and observed hashes, path, lease/session/actor, and linked issue; provide an explicit reconcile action that records the inspected result/hash and emits `coord.conflict.resolved`; keep stale/unverified distinct from resolved. Acceptance: exercise supplied-hash match and mismatch, verify exact event/record fields, reconcile one scratch file and confirm it leaves the open list while retaining history; reject closure without recorded reconcile evidence. No source changes made in this review.
