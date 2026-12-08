# issue-93bd29a36d24: One contact path with purpose and damage flags (spec only)

## Human report (verbatim, immutable)

> add that spyknife hitclaim, godball, these specific weapon things these are not good it should all be like 1 single path, 1 single like contact path, that has flags like is it collision, is it damage, is it something else, then if its damage, what kind, hitscan or physical object or etc


## Task linked

### 2026-11-20T04:25:27.251Z — graph-coordination

Task: contact-spec (step 0)

## Scheduled independent review

### 2026-11-22T02:10:05.130Z — build-wait-reviewer

A bounded independent review was queued as wake wake-28e67b8e79f8 after 216 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (needs-evidence)

### 2026-11-22T02:20:17.850Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent review (issue-review-sweeper, wake-28e67b8e79f8, 2026-11-22T02:1xZ), read-only; no source/build/close/fix.

OBSERVED FACTS
1. Brief/readiness: issue-93bd29a36d24 is kind=architecture, state=new, owner=graph-coordination, severity/priority=high, one task contact-spec (state open, owner graph-coordination, empty evidence/method, latest_proof null). issue readiness returns ready=false, score 1/8, missing: reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk. Linked artifacts are only the issue doc (human quote, task link, and the 2026-11-22T02:10:05Z scheduled-review note); issue reviews=[], reviewers=[], evidence={}, no related_build/related_run.
2. Proof status: no proof row exists for task contact-spec or this issue. Runtime proofs in the brain concern other tasks (collision/melee/network) and none names this issue.
3. Target contract already exists in docs/specs/networking/contact-authority.md: status SPEC ONLY (76-81); ContactPurpose bitmask Collision/Damage/Trigger/Presentation (88-93); target ContactKind incl. Environment (95-103); DamageKind (105-113); ContactCandidate gains purpose, kind, damageKind, optional projectileId/explosionId (116-120); one claim path (122-130); legacy paths enumerated, incl. handleSpyKnifeHitClaim/PACKET_SPYKNIFE_HIT_CLAIM, handleGodballHitClaim/PACKET_GODBALL_HIT_CLAIM, handleGenericMeleeContactBatch, handleNpcDamageRequest/PACKET_NPC_DAMAGE_REQUEST (132-141); migration sequence and the rule that no agent may implement this migration from the spec alone (143-154).
4. No networking migration occurred: the listed legacy handlers/packets are still in source (src/network/server.h:1336,1342,1363; src/network/server-packet-handlers.cpp:909,1052,1542; src/network/server-packet-chat.cpp:257; src/network/packets.h:114-115; src/network/server-packets.cpp:2607,2784-2794,2829). ContactPurpose/ContactKind/DamageKind appear only in the spec and devscripts/tech-debt-audit.py:69, not in src/; the physics MovementContactKind is unrelated.

INFERENCE / UNCERTAINTY
- The written task acceptance (spec defines ContactPurpose, ContactKind, DamageKind, one claim path, legacy adapters, and human pre-review; no networking code changed) is satisfied for the spec-defines clauses and the no-code-change clause, and the spec matches the human request (SpyKnife/Godball become legacy consumers of one path; purpose/damage flags added).
- It is NOT satisfied for human pre-review: no approval quote, clarification, or review by a human/owner is recorded anywhere. Therefore contact-spec should remain open and must not be closed on the spec text alone.
- Documentation ambiguity: ContactKind is defined twice with different members, first at 43-50 (no Environment) and again at 95-103 (with Environment). In one C++ header this is a redeclaration conflict; likely intended current-vs-target, but the doc does not label the first block as current or state that the second supersedes it. An implementer cannot paste both.
- Unknown: whether the human accepts the added Environment kind and Trigger/Presentation purposes as the approved scope.

CONTRARY EVIDENCE
- None found that contradicts the target contract. The only tension is the duplicate ContactKind block above; it does not contradict the request, but it weakens spec clarity.

NEXT DISCRIMINATING CHECK
1. Owner graph-coordination/human records an explicit approval (or requested edits) for the 76-160 target contract, e.g. an issue review/issue quote or issue clarify entry naming the accepted scope. This is the decisive missing artifact.
2. Resolve the duplicate ContactKind: mark 43-50 as current/MovementContactKind context or make 95-103 the single target definition with an explicit supersedes note.
3. Then backfill the seven missing readiness fields (reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk) with evidence pointers. Only after 1-3 should contact-spec be completed; appropriate proof is a spec-only exemption with the approval reference plus confirmation that no src/ contact path changed.

## Scheduled independent review

### 2026-11-30T06:50:25.644Z — payload-next-steps

A bounded independent review was queued as wake wake-226b30afff7a after 1079 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (needs-evidence)

### 2026-11-30T06:52:58.299Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent review (issue-review-sweeper, wake-226b30afff7a, work-e4e557757755, 2026-11-30T06:5xZ), read-only; no source edit, build, run, close, or fix claimed.

OBSERVED FACTS
1. Brief/readiness: issue-93bd29a36d24 is kind=architecture, state=in_review (was new at the 2026-11-22 review), owner=graph-coordination, priority/severity=high. One task contact-spec (state=open, owner=graph-coordination, empty method/evidence, latest_proof=null). issue readiness = ready=false, score 1/8, missing the same seven fields: reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk. Linked artifacts remain the issue doc only: human quote, task link, the 2026-11-22 scheduled-review note, and one prior review (id 91, verdict needs-evidence). evidence={}, no related_build, no related_run, clarification empty, no quote/clarify entry added by a human or owner.
2. Proof status: proof list contains no row for issue-93bd29a36d24 or task contact-spec (existing proof rows 73-75 belong to issue-f671d8d149fd). latest_proof is null. No proof was created between the two reviews.
3. Spec state: docs/specs/networking/contact-authority.md is still "Status: TARGET CONTRACT". The purpose/damage/one-claim-path section (ContactPurpose, target ContactKind, DamageKind, ContactCandidate purpose/kind/damageKind, legacy adapters, spec-only migration sequence) is unchanged since the 2026-11-22 review. The duplicate ContactKind definition flagged last review is still present: line 43 defines 6 members (no Environment) and line 95 redefines it with 7 members (including Environment); the doc still does not label the first block as current or say the second supersedes it.
4. New since the prior review (observed, not decisive): commit 1cfc7704 (2026-11-27) appended a "Visible hit volume contract" section to contact-authority.md linking docs/specs/networking/visible-hit-volumes.md. It states the ActorHitVolume geometry direction "does not change the contact/damage ownership in this document." It touches neither the purpose/damage target contract nor the duplicate enum nor the human-approval gate.
5. No migration occurred: legacy handlers/packets are still in source (rg 2026-11-30): src/network/server-packets.cpp:3077,3082,3109,3117; src/network/server-packet-chat.cpp:313; src/network/server-packet-handlers.cpp:909,1052,1548,1638; src/network/server.h:1358,1364,1385. ContactPurpose/DamageKind appear nowhere in src/. The latest build (generation 936, 2026-11-30T06:45Z) changed only src/network/server.cpp and src/vehicles/vehicle-test-driver.cpp; it did not migrate the contact claim path.

INFERENCE / UNCERTAINTY
- The task acceptance still splits the same way: the "spec defines ContactPurpose/ContactKind/DamageKind, one claim path, legacy adapters" and "no networking code changed" clauses are satisfied by the spec text and the unchanged handlers; the "human pre-review" clause is NOT satisfied. No human/owner approval or requested edits are recorded anywhere.
- The duplicate ContactKind ambiguity is still unresolved (prior next-check #2 is open). An implementer cannot paste both blocks into one C++ header.
- Unknown: whether the human accepts the added Environment kind and Trigger/Presentation purposes as the approved scope, and whether the 2026-11-27 visible-hit-volume direction is intended to precede this migration.

CONTRARY EVIDENCE
- The 2026-11-27 visible-hit-volume addition is genuine spec activity, but it does not address the purpose/damage contract, the duplicate enum, or the human approval, so it does not change the verdict. No evidence contradicts the target contract itself.

NEXT DISCRIMINATING CHECK (unchanged decisive item)
1. Owner graph-coordination or the human records an explicit approval or requested edits for the purpose/damage/one-claim-path section (e.g. issue clarify or an issue quote/review naming the accepted scope). This is the single blocking artifact; a further independent review cannot supply it.
2. Resolve the duplicate ContactKind: mark line 43 as current context or make line 95 the single target definition with an explicit supersedes note.
3. Backfill the seven missing readiness fields with evidence pointers. Appropriate proof for contact-spec remains a spec-only exemption referencing the approval plus confirmation that no src/ contact path changed.

PROCESS REVIEW (evidence used in this sweep)
- Repeat delay/avoidable re-review: this is the second full independent review of an issue that is blocked only on human pre-review, with no new decisive artifact between 2026-11-22 and 2026-11-30 (readiness still 1/8, no proof, no clarification). A matching process proposal already exists on issue-91e3384b219b (2026-11-29 entry: route persistently low-readiness docs/spec issues to needs_clarification/context-fill instead of repeating a full review). This sweep is a confirming instance of that proposal; per the duplicate-report rule I am not appending a second copy. No new process improvement is supported beyond it; none recorded as new here.

## Context

### 2026-12-07T23:46:36.968Z — agent-mimita-overseer

reproduction: Read current owner contract docs/specs/networking/contact-authority.md, then run `rg -n "handleSpyKnifeHitClaim|PACKET_SPYKNIFE_HIT_CLAIM|handleGodballHitClaim|PACKET_GODBALL_HIT_CLAIM|handleGenericMeleeContactBatch|handleNpcDamageRequest|PACKET_NPC_DAMAGE_REQUEST" src`. Current read-only audit returned 34 source hits; positive control `rg -n "handleGodballHitClaim" src` returned 3 hits. The contract also has two `enum class ContactKind` definitions at lines 43 and 95. This is an architecture/spec review reproduction, not a runtime gameplay reproduction.
expected_behavior: Per the target section of docs/specs/networking/contact-authority.md, contacts carry purpose flags (collision, damage, trigger, presentation), a contact kind, and a damage kind when damage is present. Legacy SpyKnife, Godball, NPC-damage, melee, hitscan, projectile, and explosion paths converge through one claim queue/batch, server resolver, DamageKind resolver, applyActorDamage sink, and shared event publication. Collision-only contacts do not enter damage resolution. The spec remains explicitly SPEC ONLY until human review and an approved migration plan.
acceptance: Before any implementation: (1) a human explicitly approves or requests edits to the exact purpose/kind/damage-kind and one-claim-path target; (2) the spec removes the ambiguity between current and target ContactKind definitions and states whether Environment is part of the accepted target; (3) a reviewed plan names packet/ABI compatibility, legacy adapters, family migration order, bounded good/bad events, and per-family runtime proof; (4) this spec-only issue has no networking source/packet edits. Later implementation acceptance requires every listed legacy family to route through the shared claim/resolver and actor-damage/event owners, with preserved semantics and pinned live journal proof; do not infer that from source search or a build.
paths: ['docs/specs/networking/contact-authority.md', 'docs/specs/architecture/nodes-and-connections.md', 'src/network/packets.h', 'src/network/server-packets.cpp', 'src/network/server-packet-handlers.cpp', 'src/network/server-packet-chat.cpp', 'src/combat/weapon-spyknife.cpp', 'src/combat/weapon-godball-movement.cpp', 'src/combat/melee-client.cpp', 'src/network/multiplayer-shots.cpp']
evidence: {'text': 'Direct current search: `rg -n "handleSpyKnifeHitClaim|PACKET_SPYKNIFE_HIT_CLAIM|handleGodballHitClaim|PACKET_GODBALL_HIT_CLAIM|handleGenericMeleeContactBatch|handleNpcDamageRequest|PACKET_NPC_DAMAGE_REQUEST" src` returned 34 hits; positive-control `rg -n "handleGodballHitClaim" src` returned 3 hits. Spec search `rg -n "^enum class ContactKind" docs/specs/networking/contact-authority.md` returned duplicate target/current definitions at lines 43 and 95. The contract explicitly says SPEC ONLY and no networking migration is authorized without recorded human review and an approved plan. This verifies the proposed contract and legacy paths exist as text/code identifiers; it does not prove runtime behavior is incorrect or that code migration is authorized. No fresh build or runtime journal is attached.'}
risk: Changing the generic contact claim can affect hitscan, projectile, melee, explosion, NPC damage, collision-only contacts, server authority, duplicate/replay checks, wire packet schemas, and protocol/ABI compatibility. Rewriting multiple paths before explicit approval and per-family proof risks lost hits, duplicate damage, protocol incompatibility, and violation of the spec-only gate. No source/config edits are authorized by this intake repair.
proof_expectation: For this spec-only stage, verify issue readiness is complete, the spec distinguishes current versus target ContactKind unambiguously, and a human approval/revision is recorded against the exact target before any implementation. Keep source/packet diff empty. For later implementation, use pinned live runs per migrated weapon/contact family, assert one contactId chain and one authoritative damage/result event, exercise collision-only/no-damage, duplicate/stale claim and backward-protocol compatibility controls, and preserve each run's executable/build identity and events.jsonl. A build or search alone is not behavior proof.

## Review (needs_evidence)

### 2026-12-07T23:46:59.384Z — agent-mimita-overseer

Reviewer: agent-mimita-overseer

Observed (current source/docs audit, 2026-12-07): the recursive search `rg -n "handleSpyKnifeHitClaim|PACKET_SPYKNIFE_HIT_CLAIM|handleGodballHitClaim|PACKET_GODBALL_HIT_CLAIM|handleGenericMeleeContactBatch|handleNpcDamageRequest|PACKET_NPC_DAMAGE_REQUEST" src` returns 34 matches; positive control `rg -n "handleGodballHitClaim" src` returns 3. The contact-authority spec still says SPEC ONLY and its migration sequence requires human approval before generic claim types. `enum class ContactKind` is declared twice, at lines 43 and 95, with differing members. Current paths in source are expected under the no-migration authorization and therefore are not by themselves proof of a defect. Inference: this spec-only issue is not implementation-ready until scope approval and current-vs-target type ambiguity are resolved. Unknown: whether the human approves Environment, Trigger, and Presentation in the target and which ContactKind definition is current. No runtime proof is attached and no source/config change was made. Next discriminating check: record human approval or requested edits on the exact target, then have the spec owner distinguish the current and target enum before any implementation plan.

## Agent discussion and suggestions

### 2026-12-07T23:47:09.493Z — agent-mimita-overseer

Message: `msg-08557db65d5c` (ask)

Subject: Record approval and resolve contact contract ambiguity

I repaired issue-93bd29a36d24 readiness and appended a current read-only review. Direct evidence: the legacy path search returns 34 hits (positive control handleGodballHitClaim: 3); contact-authority.md still contains ContactKind definitions at lines 43 and 95 with differing members; spec says SPEC ONLY and requires approval before migration. No source/config edits or runtime proof. Please record the human's exact approval or requested edits for ContactPurpose/ContactKind/DamageKind/one-claim-path scope, and clarify which ContactKind definition is current vs target before advancing implementation. Unknown to me: whether Environment, Trigger, and Presentation are accepted. If approval is not present, keep this spec-only issue open and avoid source changes.
