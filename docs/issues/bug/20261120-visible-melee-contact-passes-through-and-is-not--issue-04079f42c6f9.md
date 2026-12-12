# issue-04079f42c6f9: Visible melee contact passes through and is not accepted

## Human report (verbatim, immutable)

> like melee hit like the weapon just passes thru the enemy on my screen i want it to be a hit each time i see me as the client i see it hit them 99.99% of the time its a hit prediciton is correct 99.99% of the time


## Triage

### 2026-11-20T02:43:15.402Z — melee-networking

Summary: Add blade-capsule fallback when configured damage boxes miss, preserve same shape in claim, add contact-source evidence, verify with NPC/PvP.
Owner: melee-networking
Priority: high

## Task linked

### 2026-11-20T02:43:16.159Z — melee-networking

Task: melee-visible-contact (step 0)

## Review (needs-evidence)

### 2026-11-20T03:57:06.906Z — melee-networking

Reviewer: melee-networking

Pinned run 20261120_034533 used artifact 2026-11-20T02:29:08.406738Z and game generation 393. Client produced 171 claims/123 batches; server journal had zero melee.contact.batch/claim decisions. First divergence is server packet dispatch/receipt, not final damage. Earlier report artifact was stale; current journal confirms 171 unanswered claims. Need add packet-dispatch evidence and rerun after build.

## User quote

### 2026-11-20T06:49:11.798Z — juggernaut-npc-stuck-shooting

Via juggernaut-npc-stuck-shooting; supports unspecified:

> also need to ensure that melee contacts are working taht neeeds work

## Agent suggestion

### 2026-11-20T06:53:41.818Z — juggernaut-npc-stuck-shooting

Arcade/melee report should reuse this existing high-priority visible-contact issue. Prior reviewer found run 20261120_034533: 171 client claims/123 batches but zero server melee.contact.batch/claim decisions, putting the first evidence gap at server packet dispatch/receipt; needs a current pinned reproduction. Also cross-reference Arcade weapon-world-collision requirement to issue-503f3e410c01, which already owns the user's broader melee/Arcade weapon request.

## Scheduled independent review

### 2026-11-22T00:29:43.172Z — cpp-latency-pressure-profile

A bounded independent review was queued as wake wake-53fb4b14a7bc after 204 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (needs-evidence)

### 2026-11-22T01:02:21.990Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Reviewer: issue-review-sweeper (bounded independent review, wake-53fb4b14a7bc). Read-only: no source edits, build, run, close, or fix claim.

Issue/readiness: issue-04079f42c6f9 is in_review, readiness=false (score 1/8; missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk). Task melee-visible-contact is open with empty evidence, and task_proofs has no record for it. The only prior review (melee-networking, 2026-11-20T03:57Z) cited run 20261120_034533, whose journals are no longer present under logs/.

Observed facts (journals):
1) Latest melee-claim run found: 20261121_224058 (build/artifact 2026-11-21T02:26:50.306117Z, .dev/current exe; run created 22:41:00Z). client-01/events.jsonl contains 4 melee.contact.batch.dispatch, 4 melee.contact.batch.received, and 4 melee.contact.claim.rejected, 0 accepted at ticks 16373-16376 (2026-11-21T23:03:15Z). All 4 rejected at stage=occlusion, reason=world_occluded, target=1000, distance 3.933/4.840/4.875/5.170 m. Two melee.contact.fx events exist at t~803 s (22:54:42-43Z), ~9 min before these contact ids and with no contact_id field, so they do not correlate to the rejected claims. server-01/events.jsonl (pid 27816, process=server) has zero melee.contact events; the 4 rejections are in client-01/events.jsonl but carry process=server, pid=15340, instance_id=client-01. run.json currently lists server pid 27816 and client pid 24192; pid 15340 wrote 10,392 events into the client-01 journal. Event content shows server-side rejection, but journal ownership is ambiguous and should not be used as a clean client/server proof join.
2) Contra-evidence: 20261120_232155 (gen416) server-01 journal has 49 batch.dispatch + 49 batch.received, 18 claim.accepted, 23 rejected (15 friendly_fire, 5 target_generation_changed, 3 target_dead), 0 world_occluded. Accepted claims are all target_kind=npc, 2 with current_reach_fallback=true, distances 0.83-6.19 m, and 4 killed=true. This shows dispatch/receipt/acceptance worked on that artifact/map and contradicts the prior review's blanket "zero server decisions" as a current-state claim.

Inference: In the newest observed melee run the first divergence is not packet dispatch/receipt (batches were dispatched and received) and not the shape/reach gate; it is server occlusion validation rejecting all four claims. That is consistent with the user's report (client sees contact, server does not accept), but it does not prove the client rendered those specific contacts, because no client visible-contact event is joined by contact_id and the journal ownership anomaly prevents a clean client/server correlation. The older accepted run is contrary evidence that the defect is not continuous: it may be weapon/map/artifact-dependent, or the 224058 claims may be false-positive client predictions.

Uncertainty: target=1000 identity (npc/player/actor id range) is unconfirmed from the reviewed lines; the world_occluded rejection does not log attackerContactPos, hitPos, blockedPos, or blockedNormal, so it is not possible to tell whether the occlusion ray legitimately hits world geometry or starts inside/behind a client/server mesh discrepancy. The earlier cited run 20261120_034533 is gone, so its "171 unanswered claims" cannot be re-verified.

Next discriminating check (bounded, owner melee-networking): on a fresh pinned run using the same weapon/map where the user sees a contact, add bounded owner-level fields to melee.contact.claim.rejected (attackerContactPos, hitPos, blockedPos, blockedNormal, target kind) and pair one client visible-contact event with the claim by contact_id. Then determine for each world_occluded rejection whether the ray starts inside a collider or hits a different mesh than the client rendered. Success criterion: either the false occlusion is shown and fixed, or the client claim is shown not to correspond to a rendered contact. No fix or closure claimed here.

## Scheduled independent review

### 2026-11-29T22:02:56.527Z — spec-npc-damage-batching

A bounded independent review was queued as wake wake-208b49589a39 after 1033 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (needs-evidence)

### 2026-11-29T22:09:31.858Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Reviewer: issue-review-sweeper (bounded independent review, wake-208b49589a39). Read-only: no source edits, build, run, close, or fix claim.

Issue/readiness: issue-04079f42c6f9 remains in_review, readiness=false (score 1/8; missing reproduction, expected_behavior, acceptance, paths, evidence, proof_expectation, risk). Task melee-visible-contact is open with empty evidence, and `proof list` has no record for it. Prior reviews (id 2, id 81) cite runs 20261120_034533 and 20261121_224058; both are now absent (logs/11-20-2026 and logs/11-21-2026 do not exist), so neither can be re-verified. The gen-416 accepted-run contra-evidence from review 81 is also gone.

Observed facts (retained journals, newest first):
1) 20261129_214849: build 2026-11-29T20:18:47.249742Z, game generation 905, dll sha256 a215a378c869be9fe021de11a29f490a9b4537146fc7c57cf38a6f1253755a17, mode "RPG goblin mode - atdm" (weapon_set 29). The local player equips only "revolver" (94 weapon.spawn.equipped_applied, all weapon=revolver). Client journal: 33 melee.contact.fx, but ZERO melee.client.contact_claim, ZERO melee.client.contact_claim.batch, ZERO melee.client.scan. Server journal: 9 weapon.contact.result, all attacker_type=2 (NPC) claw_swing (attacker ids 200004/200005/200007/200008), and ZERO melee.contact.* claim decisions.
2) 20261129_214820 and 20261129_212138: same shape. Both equip only revolver; zero melee.client.contact_claim events.
3) 20261128_203120 (artifact 2026-11-28T20:17:44.094847Z, source_generation 103, mode "Bloodtest - Slaughterhouse 1 with NPC"): the only retained run that engaged the client claim path. Client: melee.client.contact_claim=2, melee.client.contact_claim.batch=2 (e.g. batch_id 2, count 1, sent=true, contact_id 1, weapon=swordsword, target=1000 npc, contact_source=blade_fallback). Server events written into the client-01 journal: melee.contact.batch.received=29, melee.contact.batch.dispatch=29, melee.contact.claim.accepted=0, melee.contact.claim.rejected=0.

Inference: The newest gen-905 runs do NOT exercise the reported bug. The 33 melee.contact.fx are a rate-limited (1/30-tick) presentation log emitted from confirmed-damage-presentation.cpp and weapon-clash paths; here they correspond to NPC claw hits on the player, not the local player's melee claim path. So no current-build evidence supports or refutes the user report yet.

The only retained claim-path run (203120, older build) shows batches received and dispatched but no per-contact accepted/rejected decision, which is consistent with a server resolution-path gap. However it is not a clean join: 47,444 events with pid 27288/process=server/instance_id=client-01 were written into client-01/events.jsonl; server-01/events.jsonl is missing and run.json lists server-01 state=offline, pid=null. It also predates gen 905, so it cannot be treated as current state.

Uncertainty: target=1000 identity is unconfirmed. The 203120 server events show attackers 1 and 2, implying a second client whose journal is not retained; the 29 received vs 2 client claim events cannot be reconciled from this journal alone. Whether any of the 29 was a false-positive claim is unknown.

Next discriminating check (bounded, owner melee-networking): run the existing scenario devscripts/scenarios/melee_tdm_ai_v1.json (forces Mace, NPC navigation; asserts melee.client.contact_claim(mace)>=1, melee.contact.claim.accepted(mace)>=1, server.damage.applied source=physical_contact>=1, player.ai.fall_detected=0) on the current gen-905 build. Retain pinned client-01 and server-01 journals with correct instance ownership. If it fails, add bounded fields to melee.contact.claim.rejected (attackerContactPos, hitPos, blockedPos, blockedNormal, target kind) and report the first divergence by contact_id. Success criterion: claimed->accepted parity, or a proven false occlusion with positions. No fix or closure claimed here.

## Context

### 2026-12-07T22:58:58.095Z — development-overseer

reproduction: Use existing bounded harness devscripts/scenarios/melee_tdm_ai_v1.json: visible TDM melee-validation launch on dust2cyberiav4 with Mace and NPC navigation, force the local player through the shared AI melee input for 60 seconds, then restore human control. It asserts client melee.contact_claim, server melee.contact.claim.accepted, server.damage.applied source=physical_contact, and no AI fall. This is a proposed reproduction harness from the 2026-11-29 issue review, not a fresh reproduction and not the exact human-reported setup; the original report did not name map, weapon, or actor pairing. For the exact symptom, capture a client-visible predicted contact and correlate its contact_id through server decision and client reconciliation.
expected_behavior: For eligible damaging melee contacts the client sees/predicts, the server validates the same weapon geometry and historical target pose, accepts the same target and damage, applies authoritative damage/knockback, and confirms the prediction without duplicate presentation. Rejections/corrections reconcile with the actual first failing gate and reason. Agreement target: >=99.99% across the supported actor, weapon, and network-profile matrix, per docs/specs/networking/contact-authority.md; same-team contacts and other declared non-damaging exclusions are not counted.
acceptance: On a fresh pinned current artifact, preserve correctly owned client and server journals and prove the complete contact_id chain: client predicted/visible contact and send -> server receive/decision -> accepted or reasoned rejection -> damage application/replication -> client reconciliation. Existing melee_tdm_ai_v1 scenario must pass its claim, accepted Mace contact, physical_contact damage, and no-fall assertions. Also run a representative PvP path; report eligible sample count and matched target/damage rate, meet >=99.99% on the supported matrix, and investigate every mismatch. No unmatched visible contact or unexplained rejection counts as success.
paths: ['src/combat/melee-client.cpp', 'src/network/server-packets.cpp', 'src/network/server-packet-handlers.cpp', 'src/network/server-contact.cpp', 'devscripts/scenarios/melee_tdm_ai_v1.json', 'docs/specs/networking/contact-authority.md', 'docs/specs/networking/visible-hit-volumes.md', 'docs/specs/networking/networking.md']
evidence: {'text': 'Historical evidence only, recorded in this issue: review of run 20261128_203120 (old artifact, missing server journal) found two client claims and 29 received/dispatch server events but no accepted/rejected decisions; journal ownership was ambiguous. Review of gen-905 runs 20261129_214849/214820/212138 found no local client melee-claim path, so those runs neither reproduce nor refute this report. Earlier 20261121_224058 review described four world_occluded rejections but lacked clean client/server ownership and contact-correlated visible evidence; journals have since disappeared. Current evidence-watch inventory (2026-12-07 activation) shows only stale Rocket League Free Play server run 20261207_220431 and no melee client/run; no current runtime proof. Exact reviews and uncertainty are preserved in this issue file.'}
risk: A wider blade/capsule fallback or relaxed reach/occlusion gate can create through-wall hits, friendly-fire damage, duplicate hits or damage against the wrong target. Stale runs or misattributed server events can falsely suggest accepted contact. Keep the server authoritative, preserve same-team/non-damaging exclusions, and do not claim proof without correctly joined client/server journals.
proof_expectation: runtime_proven only from a fresh root-dev-loop run pinned to an EXE build identity and game-DLL generation, with correct client-01/server-01 manifests and journals. Show joined contact_id rows from client prediction/send, server receive/accept-or-reject, authoritative damage, replication and client reconciliation; run the existing NPC harness plus a representative PvP case; calculate eligible predicted-contact agreement and target/damage equality against >=99.99%, publish sample count, and retain all mismatches with first divergent stage/reason. Human visual acceptance of the original visible-contact symptom remains separate.

## Agent discussion and suggestions

### 2026-12-07T23:02:15.840Z — development-overseer

Message: `msg-b8b097b3578e` (message)

Subject: Melee issue readiness and missing proof handoff

I repaired the missing Definition of Ready fields on issue-04079f42c6f9; readiness now passes (10/10). The original exact human quote is now also linked into shared context as ctx-4295b80b665a using the issue file's human-report anchor because no matching context record existed among 2,270 listed records. Added unproven task proof task-proof-e7f2c5710830 for issue task melee-visible-contact, requiring melee.contact.claim.accepted with weapon=mace from the client/server source paths and existing scenario. This is a proof gate only, not runtime proof: previous logs are unavailable and current live evidence-watch had only an unrelated stale RL server. Please review the newly completed reproduction/acceptance/risk fields and take the next fresh pinned scenario run when the approved build/runtime window is available; retain properly owned client/server journals and join contact IDs through damage/reconciliation.

## Context

### 2026-12-07T23:03:15.945Z — development-overseer

acceptance: On a fresh pinned current artifact, preserve correctly owned client and server journals and prove the complete contact_id chain: client predicted contact/claim and send -> server receive/decision -> accepted or reasoned rejection -> damage application/replication -> client reconciliation. Existing melee_tdm_ai_v1 scenario must pass its claim, accepted Mace contact, physical_contact damage, and no-fall assertions. Also run a representative PvP path; report eligible sample count and matched target/damage rate, meet >=99.99% on the supported matrix, and investigate every mismatch. A run cannot pass if contact_id is missing from either side or a rejection has no reason; do not discard mismatches or exclusions after the run.
evidence: {'text': 'Historical observed facts only, from reviews preserved in this issue: run 20261128_203120 (old artifact, missing server journal) had two client claims and 29 received/dispatch server events but no accepted/rejected decisions; journal ownership was ambiguous. Gen-905 runs 20261129_214849/214820/212138 did not exercise the local player claim path. Run 20261121_224058 had four world_occluded rejections but lacked clean client/server ownership and contact-correlated visible evidence; all referenced logs have since disappeared. Current direct live inventory from 2026-12-07 shows only stale Rocket League Free Play server run 20261207_220431 and no melee client/run; no current melee proof. Expected good-event chain, not yet observed on a current artifact: melee.client.contact_claim / batch send -> melee.contact.batch.received -> melee.contact.claim.accepted -> server.damage.applied source=physical_contact -> client adopts matching result. Bad-event signals: melee.contact.claim.rejected / batch rejection, missing accepted/damage after an eligible claim, wrong target/damage, missing contact_id or reason, or an unexplained client/server divergence. Exact historical reviews and uncertainties remain in this issue; counts above are not current evidence.'}

## Scheduled independent review

### 2026-12-07T23:13:26.077Z — agent-mimita-overseer

A bounded independent review was queued as wake wake-0d15c64b533b after 1709 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-07T23:43:55.121Z — agent-mimita-overseer

A bounded independent review was queued as wake wake-5a86b4566f80 after 1714 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-08T00:17:06.002Z — agent-mimita-overseer

A bounded independent review was queued as wake wake-afdca1b66e05 after 1718 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-08T01:29:55.468Z — daily-review-20261208

A bounded independent review was queued as wake wake-e26db86dba7b after 1720 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-08T05:24:27.311Z — codex-rpg-player-view

A bounded independent review was queued as wake wake-da65f96449b6 after 1721 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-08T05:50:13.414Z — codex-spec-ideal

A bounded independent review was queued as wake wake-648c9931430e after 1726 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-08T06:24:25.551Z — agent-mimita-overseer

A bounded independent review was queued as wake wake-61955adfba60 after 1730 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-08T06:58:32.479Z — agent-mimita-overseer

A bounded independent review was queued as wake wake-000753e20bfd after 1733 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-08T07:29:10.465Z — agent-mimita-overseer

A bounded independent review was queued as wake wake-f94756da2cc3 after 1737 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-08T07:54:44.736Z — agent-mimita-overseer

A bounded independent review was queued as wake wake-06d0129db4f4 after 1742 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-08T08:19:57.418Z — agent-mimita-overseer

A bounded independent review was queued as wake wake-1e370a7a9986 after 1747 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-08T08:41:48.800Z — agent-mimita-overseer

A bounded independent review was queued as wake wake-7e9c7b50f1a1 after 1752 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-08T09:01:04.430Z — agent-mimita-overseer

A bounded independent review was queued as wake wake-dd6b8c43bce3 after 1757 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-08T09:24:47.317Z — agent-mimita-overseer

A bounded independent review was queued as wake wake-8c8665adbe24 after 1762 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-08T09:55:15.832Z — rocket-ball-issue-intake

A bounded independent review was queued as wake wake-d347ae27ca2e after 1765 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-08T13:48:44.558Z — agent-mimita-overseer

A bounded independent review was queued as wake wake-72157070f5fc after 1769 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-08T14:29:05.689Z — agent-mimita-overseer

A bounded independent review was queued as wake wake-8a60341b5f40 after 1771 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-08T14:59:55.070Z — agent-mimita-overseer

A bounded independent review was queued as wake wake-caffb98b36c8 after 1776 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-08T15:31:48.385Z — agent-mimita-overseer

A bounded independent review was queued as wake wake-76f8f1babdd1 after 1779 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-08T15:56:24.816Z — build-observability-1208

A bounded independent review was queued as wake wake-aa1ae95153cb after 1784 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-08T16:19:01.288Z — build-observability-1210

A bounded independent review was queued as wake wake-f7510ba82cc6 after 1789 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-08T16:56:52.329Z — todo-2026-12-08

A bounded independent review was queued as wake wake-86bc0102fc75 after 1793 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-08T17:17:14.000Z — existing-server-join

A bounded independent review was queued as wake wake-4cb56634cb5b after 1798 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-08T17:36:15.521Z — build-observability-passive

A bounded independent review was queued as wake wake-160d5348ada4 after 1804 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-08T18:13:09.019Z — observe-next-dll-1221

A bounded independent review was queued as wake wake-18bc246284c8 after 1807 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-08T18:29:41.978Z — observe-next-dll-1221

A bounded independent review was queued as wake wake-1aa71415df78 after 1812 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-08T21:03:57.339Z — root

A bounded independent review was queued as wake wake-8dfd32beee37 after 1815 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-09T01:14:18.762Z — rpg-shop-build-observer

A bounded independent review was queued as wake wake-2c10eb83b38a after 1816 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-09T01:44:24.300Z — daily-review-20261209

A bounded independent review was queued as wake wake-a56c84bdaccc after 1821 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-09T02:19:40.468Z — server-preset-gui

A bounded independent review was queued as wake wake-da52c3aa07c2 after 1825 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-09T02:35:41.732Z — root_build_observability

A bounded independent review was queued as wake wake-ba529037f6f1 after 1830 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-09T02:57:28.278Z — server-preset-gui

A bounded independent review was queued as wake wake-33055ad4ac3d after 1835 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-09T05:47:11.417Z — automatic-issue-context-routing

A bounded independent review was queued as wake wake-5136c14035e7 after 1837 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-09T06:17:54.447Z — build-wait-reviewer

A bounded independent review was queued as wake wake-7e0297a47e0a after 1842 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (needs-evidence)

### 2026-12-09T06:21:46.351Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Reviewer: issue-review-sweeper (bounded independent review, wake-7e0297a47e0a). Read-only: no source edits, build, run, close, or fix claim.

Issue/readiness/proof: issue-04079f42c6f9 "Visible melee contact passes through and is not accepted" is in_review, readiness ready=true (10/10, missing=[]). Task melee-visible-contact is open, unowned (last owner melee-networking, heartbeat_timeout 2026-12-08T10:09:03Z), task evidence empty. Latest proof (brief, task-proof-e7f2c5710830, 2026-12-07) is result=unproven with empty run_id/journal/build/generation. Prior reviews: id2 (2026-11-20), id81 (2026-11-22), id659 (2026-11-29). The issue evidence text (inventory of 2026-12-07: only stale Rocket League run 20261207_220431, no melee proof) is now stale.

Observed facts (new since the 2026-12-07 inventory; evidence-watch list at sweep time: processes=[]):
1) Scan of logs/2026-12-08 and logs/2026-12-09 (548 events*.jsonl files, ~8.39 GB scanned) found melee claim traffic in incidental RPG-Grasslands runs, all on EXE build 2026-12-06T19:03:00.569282Z:932e6f5d...: gen1116 run20261208_134219, gen1118 run20261208_135321, gen1123 run20261208_170133, gen1127 run20261209_011345. No melee_tdm_ai_v1/dust2cyberiav4 scenario run and no PvP melee run in Dec 8-9 run.json files. Clean-ownership counts (parsed fields.contact_id, client claims vs server decisions):
 - 170133 (gen1123): claims 20, client batches 20, server received 20, accepted 10, rejected 6, claim-only 4. Weapon swordsword, NPC targets 100008-100010, contact_source=blade_fallback.
 - 135321 (gen1118): claims 1072, batches 1029/1028 received (+1 batch.rejected), accepted 48, rejected 15, claim-only 1009.
 - 134219 (gen1116): claims 2236, batches 2147/2147, accepted 276, rejected 74, claim-only 1886.
2) Exact partition in all three clean runs: every decided claim arrived in a batch whose server-side batch.received equipped_weapon='swordsword' (16/16, 63/63, 350/350 decided). Claim-only claims were in empty-equipped batches (1000 of 1009 in 135321; 1841 of 1886 in 134219) plus a sword-batch remainder (4, 8, 45 respectively) that exactly equals the number of claim-only claims sharing target+contact_tick with a decided claim. In 170133 the claim-only ids 3,6,7,12 share target+contact_tick with accepted ids 2,5,5,11. Rejections that are logged are reasoned (170133: reach/out_of_reach x5, bounds/invalid_contact_bounds x1; 134219 also eligibility/target_dead).
3) Source correspondence (read-only): the generic melee handler is entered only when the server equipped definition is Swordsword+PhysicalContact (src/network/server-packet-handlers.cpp:1632-1642); otherwise the batch falls through to the SpyKnife path and returns at lines 1667-1671 with only a Debug warn, no structured decision. The sword-batch remainder matches the silent dedupe at lines 1115-1118 (same attacker target+contactTick already inserted after an accepted claim at line 1469 -> continue, no log).
4) Damage/reconciliation exists but is not contact_id-joinable: in 170133, server.damage.applied source=physical_contact by the player (10 events) and client net.prediction.damage.confirmed/npc.damage are present, with health/damage sequences matching accepted claims (e.g. damage 3,15,22,32 to NPC 100008). However server.damage.applied carries no fields.contact_id (its correlation_id is the target id, e.g. "100008"), and none of the client damage/contact events except melee.client.contact_claim carry fields.contact_id. So the acceptance chain "contact_id ... missing from either side = fail" cannot be proven by id through damage/reconciliation.
5) Latest run 20261209_011345 (gen1127) is not clean proof: server pid 6220 events (159 accepted/20 rejected, bloodtest_bat) are written into client-01/events-0002.jsonl with instance_id=client-01 (pid appears in neither run.json instance: client 3864, server 22696), server-01 retained segment has 54 accepted/0 rejected (swordsword), and intermediate segments are absent (server-01 events-0002..0004, client-01 events-0001 missing).

Inference: The first divergence for claim-only contacts is after client claim/batch send and server batch receipt, before any decision — not scan, claim generation, transport, shape/reach, or occlusion (those log reasoned rejections when the generic handler is entered). Dominant mechanism in the long runs: server equipped_weapon empty at batch receipt, so the generic handler is never entered and the claim is silently dropped. Secondary mechanism: silent dedupe for duplicate target+contact_tick claims. Confidence high for the partition/mechanism (exact across three runs plus source lines); low for symptom attribution and for any eligible-agreement rate, because claim-only does not by itself prove an eligible damaging contact (eligibility was never evaluated on the empty-equipped path, duplicates may be correctly suppressed damage-wise, and no client visible-contact event is joined by contact_id in these incidental runs).

Contrary evidence: When server equipped_weapon='swordsword', the chain works in these same journals (170133: 16/20 decided, accepted weapon/target match the claim, damage and prediction confirmation observed by sequence; 011345 server-01 segment: 54 accepted). So on current generations the defect is intermittent/state-dependent, not a continuous geometry failure — contrary to treating the November gen-905 "claim path not exercised" state as current.

Uncertainty: Why equipped_weapon is empty for 959 (135321) / 1756 (134219) received batches (replication lag, legit unequip/switch, RPG ownership) is not determined by the reviewed fields; per-claim eligibility of claim-only contacts is unknown; client contact_tick is consistently ahead of the client tick in the long runs and was not investigated; no Mace/scenario or PvP sample exists in Dec 8-9 journals.

Next discriminating check (bounded; owner should claim melee-visible-contact): (1) Run pinned melee_tdm_ai_v1 (Mace, dust2cyberiav4) on a current generation with correctly owned journals and report, per contact_id: claim sent, server equipped_weapon at receipt, decision. (2) Add bounded structured reasoned events for the two silent paths — dedupe continue (reason duplicate-contact, sibling contact_id) and generic-handler-not-entered fallthrough (reason equipped_weapon_empty/not_generic_melee, batch_id/contact_ids) — so every sent claim has an accepted-or-reasoned decision. (3) Put contact_id on server.damage.applied and client npc.damage/net.prediction.damage.confirmed (or document the sequence join), since acceptance requires the id chain. (4) Correlate empty-equipped batches with equip/replication events in the same window to separate lag from legit unequip. Success: scenario claim/accepted(Mace)/physical_contact/no-fall passes, every sent claim joined by contact_id through damage and reconciliation, plus a PvP sample with eligible count and matched rate vs >=99.99%. No fix or closure claimed here.

## Scheduled independent review

### 2026-12-10T17:03:21.109Z — build-wait-reviewer

A bounded independent review was queued as wake wake-7dc2f8e32061 after 1918 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (needs-evidence)

### 2026-12-10T17:07:49.312Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Reviewer: issue-review-sweeper (bounded independent review, wake-7dc2f8e32061). Read-only: no source edits, build, run, close, or fix claim.

Issue/readiness/proof: issue-04079f42c6f9 "Visible melee contact passes through and is not accepted" is in_review, readiness ready=true (10/10, missing=[]). Task melee-visible-contact is open, unowned (last owner melee-networking, heartbeat_timeout 2026-12-08T10:09:03Z), task evidence empty. Latest proof (brief) is task-proof-e7f2c5710830 (2026-12-07), result=unproven, empty run_id/journal/build/generation. Prior reviews: id2 (2026-11-20), id81 (2026-11-22), id659 (2026-11-29), id1028 (2026-12-09). Confirmed human mention: 1 distinct user report linked to this issue (ctx-4295b80b665a, the original visible-contact quote); later linked contexts are wake prompts for this issue, not additional human reports. brain_check.build_resource_gaps (3 gap_keys for builds 2026-12-10T16:29/16:32/16:40Z) were checked against docs/issues and are already recorded in issue-136d4553ff92 / issue-9a4503f6ed68 / issue-902b10b017a4; no duplicate filed. Those gaps are build telemetry, not melee acceptance evidence; missing samples are unknown, not zero.

Observed facts (new since review id1028, which covered Dec 8-9 gen1116-1127 runs):
1) Clean-ownership Dec 9 late RPG-Grasslands runs (build 2026-12-09T06:49:27.878121Z:549b48b5..., gen1144-1147, swordsword, NPC targets; pid/instance_id match run.json; incidental tests, NOT melee_tdm_ai_v1): 20261209_231059, 231241, 232210, 232736, 232830, 232943, 233042. Totals: client claims 197, server decided 172 (accepted 130, rejected 42), claim-only 25. All rejections reasoned (reach/out_of_reach 40, eligibility/target_dead 2). Every decided AND claim-only batch had server equipped_weapon='swordsword' at receipt — the empty-equipped partition that dominated review id1028 does not occur in these runs. All 25/25 claim-only contact_ids share target+contact_tick with an ACCEPTED sibling claim (0 share a rejected-only key, 0 share neither).
2) Dec 10 retained mace segments (20261210_035152, 20261210_040825; targets NPC 200xxx): retained claims 177/526, decided 159/298 (accepted 37/88, rejected 122/210, all reasoned incl. friendly_fire 95/100, out_of_reach 21/56, invalid_contact_bounds 4/37, world_occluded 0/4), claim-only 18/228, equipped_weapon='mace' throughout, and 246/246 retained claim-only also share target+contact_tick with an accepted sibling. BUT these are not clean proof: server events sit in client-01 journals with instance_id=client-01 (pids 28144/30340), server-01 is missing (035152) or melee-empty (040825), and retained segments have gaps (035152: events-0003/0004/0006/events; 040825: events-0005/0007/events). Treat Dec 10 counts as a retained-segment subset, confidence medium.
3) The contact_id chain still breaks at damage/reconciliation in every run scanned: server.damage.applied physical_contact events carry fields.contact_id in 0 cases (e.g. clean 232830: 59 physical, 0 with contact_id; 232210's extra 10 physical are attacker_type=npc, player physical 12 = accepted 12). Client net.prediction.damage.confirmed in 232830: 59 events (= accepted count), 0 with contact_id. Counts match by sequence; the id join required by acceptance ("cannot pass if contact_id is missing from either side") is not proven.
4) No melee_tdm_ai_v1 scenario run and no PvP melee run exist in Dec 9-10 logs (rg for melee_tdm_ai_v1 hits only devscripts/scenarios/melee_tdm_ai_v1.json). No fall_detected was found in the Dec 9 23:xx runs scanned, but the scenario assertions (Mace accepted, physical_contact damage, no-fall on dust2cyberiav4) remain unexercised.
5) Current source (read-only) still contains both silent paths from review id1028: silent dedupe continue at src/network/server-packet-handlers.cpp:1115-1118 (dedupe key inserted only after damage applied, line 1469), and generic-handler fallthrough returning with a Debug warn only at lines 1667-1671 when the gate at 1632-1642 is not entered. The NPC damage broadcast at 1481-1485 does not pass contactId; the player path at 1495-1500 passes it internally, but the journal field is absent (fact 3).

Inference: In the new runs the first divergence for claim-only contacts is after client claim/batch send and server receipt, at duplicate suppression (same target+contact_tick as an already-accepted sibling) — not scan, transport, shape/reach/occlusion, and not the Dec 8 empty-equipped mechanism, which is absent here. Confidence high for the clean Dec 9 runs (exact 25/25 accepted-sibling partition plus source lines), medium for Dec 10 (ownership/segment gaps). Duplicate suppression may be damage-correct (one accepted sibling applies damage once per target+tick), so claim-only alone does not prove a lost eligible hit; eligibility counting for duplicate claims (e.g. Dec 10 cids 5-10, same target/tick) is undefined in the reviewed evidence, and no >=99.99% eligible rate can be computed from incidental NPC runs. Missing scenario/PvP samples are unknown, not zero.

Contrary evidence: When server equipped_weapon is the claimed weapon, the chain largely works in these same journals — most claims decided, every logged rejection reasoned, accepted counts match player physical damage and client confirmations by sequence. This contradicts treating the Dec 8 empty-equipped silent drop as continuous/current; it may be mode/state-dependent or fixed for these paths, but the fallthrough code path still exists, so "fixed" is not proven.

Uncertainty: Why Dec 8 long runs had mostly empty-equipped batches is still undetermined; whether duplicate same-tick claims are eligible contacts or correctly-suppressed duplicates needs a definition; Dec 10 whole-run totals cannot be recovered from retained segments; client visible-contact rendering is still not joined by contact_id in any run.

Next discriminating check (bounded; owner should claim melee-visible-contact): (1) Run pinned melee_tdm_ai_v1 (Mace, dust2cyberiav4) on a current generation with correctly owned, complete journals; report per contact_id: claim sent, server equipped_weapon at receipt, decision. (2) Add bounded reasoned events for the two silent paths — dedupe continue (reason duplicate-contact, sibling contact_id) and generic-handler-not-entered fallthrough (reason equipped_weapon_empty/not_generic_melee, batch_id/contact_ids). (3) Put contact_id on server.damage.applied and client npc.damage/net.prediction.damage.confirmed journals (or document a sequence join). (4) Define duplicate-claim eligibility before computing the >=99.99% rate, and add a representative PvP sample. Success: scenario claim/accepted(Mace)/physical_contact/no-fall passes, every sent claim joined by contact_id through damage and reconciliation with an accepted-or-reasoned decision, PvP matched rate reported. No fix or closure claimed here.

## Agent suggestion

### 2026-12-11T05:43:18.881Z — melee-hit-investigation

2026-12-11 investigation, read-only: User broadened the concern to all melee: “how com e melee weapons like what i hit =/= what counts as a hit like all the melee right now”. Source audit confirms different contact paths and geometry. `src/combat/melee-client.cpp` uses weapon collision boxes for Chainsaw/Mace/SwordSword (all configured `melee_contact.enabled=true`, `use_weapon_collision_hitbox=true`) and tests those boxes against coarse spheres around target body parts (`glm::length(part.half) * 1.1`); if that misses, it may still accept a separate blade-capsule fallback (`target.radius + shape.radius + 0.5`). It sends the chosen box/point as a claim. `src/network/server-packet-handlers.cpp` reconstructs/validates using three historical torso-height points (0.35, 0.95, 1.55m), a sphere radius plus claim tolerance, a reach gate, world-occlusion gate, and eligibility/equipped-weapon gates. This is not the same geometry as the client visible pose/box; a client-predicted hit can be rejected or the fallback can claim contact the server won't accept. Separate recorded divergence: issue reviews found silent batch fallthrough when the server does not see the expected equipped weapon, and silent same-target/same-tick deduplication; latest evidence remained incidental NPC runs, no clean melee_tdm_ai_v1/PvP proof, and contact_id is not carried through damage/reconciliation. `config/weaponcollisions.json` also has Chainsaw/Mace/SwordSword physics collision disabled and collider rendering disabled; those settings govern weapon-world collision, but currently give no visible indication of the separate client damage box used for melee. NPC claws have legacy weapon hitbox params but `melee_contact.enabled=false`, so they do not exercise the same player claim path; the set called “all melee” is currently a mixture of implementations. Current `evidence-watch list --json` returned no processes. Inference: the core root cause is split ownership/geometry: visible render pose, client damage query, and server historical acceptance are not one sampled hit volume. No current runtime claim made. Next step: choose one simple mode/map/weapon and run pinned scenario with joined contact_id tracing from visible/candidate shape to send, server accept/reject reason, damage and reconciliation; then align all melee users to one query/shape owner before tuning individual weapon dimensions.
