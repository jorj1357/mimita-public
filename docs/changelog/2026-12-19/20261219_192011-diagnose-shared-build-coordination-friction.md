# Diagnose shared build coordination friction

Session work-72657decca5e, 2026-12-19.

## Findings

The supplied duplicate request returned an existing proposed request without
running auto-approval. The requester-only approval check prevents the second
agent from auto-approving it. The existing request lists only the first agent's
paths. A shared fingerprint alone does not record both participants.

The train CLI exists in devscripts/agent-train.py. Its JSON read-modify-replace
operations lack an interprocess lock. The dev-loop train queue checks listed
live hashes before queuing; this does not establish immutable build inputs.

## Decision

Recommend extending the existing train and dev-loop owners with an automatic
dispatcher. Keep existing build authority and resource admission. A separate
per-agent builder was rejected because it duplicates work and conflicts with
the shared checkout policy. Manual coordination was rejected because the
reported output demonstrates an unhandled proposed-request handoff.

## Verification

Two concurrent participants must receive one build identity covering both
sets of paths. Verify edits during a build enter the next train, a failed
build notifies both participants, and restart recovery preserves queued work.

## Scope and evidence

Source inspection and user-provided output only. Recommendation recorded in
issue-141261659b8e. No source or configuration changes, build or runtime proof.
Only this session's generated changelog was replaced to remove unrelated
pre-existing shared-tree changes from its generated contents.
