# issue-82cdc1277704: Audit NPC target visibility and behavior behind walls

## Human report (verbatim, immutable)

> npc controller is targeting someone that is behind a wall i shouldnt see so it needs to be like , npc controller behavior needs to ignroe things behind walls or just copy other npc behavior in the gamemode its in


## Task linked

### 2026-11-20T04:59:54.118Z — runtime-60hz

Task: npc-target-audit (step 0)

## Context

### 2026-11-20T06:25:29.413Z — work-metrics

reproduction: Run the 67-NPC performance scenario and inspect NPC target selection and pathing near walls and corners.
expected_behavior: NPCs only target actors they can perceive and can reach; they do not track through walls or remain stuck.
acceptance: Audit identifies each owner, first incorrect step, and a proof path; no unseen-target or corner-stuck cases remain in the journal.
paths: ['src/npc/npc-targeting.cpp', 'src/npc/npc-perception.cpp', 'src/npc/npc-navigator.cpp', 'src/npc/npc-movement-policy.cpp']
evidence: {'runtime': 'logs/2026-11-20/20261120_040807', 'npc_count': 67}

## User quote

### 2026-11-20T06:31:01.600Z — juggernaut-npc-stuck-shooting

Via juggernaut-npc-stuck-shooting; supports issue-82cdc1277704:

> npcs are still stuck in  walls on juggenraut  mode npcs get stuck in walls also npcs dont shot at me  or juggernuats at all

## Triage

### 2026-11-20T06:32:35.405Z — juggernaut-npc-stuck-shooting

Summary: Extend the existing NPC wall/pathing audit with the new Juggernaut-mode observation; reuse the existing npc-target-audit and share route/target evidence with issue-1b2463da5666.
Owner: juggernaut-npc-stuck-shooting
Priority: high

## Agent suggestion

### 2026-11-20T06:51:22.455Z — juggernaut-npc-stuck-shooting

Mode configurations are not interchangeable: juggernaut disables NPCs on every team; jugger_horde enables fighter/Juggernaut NPCs; juggernaut_duel uses team_roster policy with a solo opposing NPC. Review of recent run 20261120_064201 found it was TDM on dust2cyberiav4, including NPC stuck-episode/recovery events, so it cannot prove the Juggernaut report. Need a matching run and same-run evidence from roster assignment through target, fire gate, shot, damage acceptance, and client receipt.

## Scheduled independent review

### 2026-11-22T06:07:22.951Z — codex-networking-runtime-proof

A bounded independent review was queued as wake wake-8ea267192afc after 252 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive-needs-matching-run)

### 2026-11-22T06:22:56.004Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent review (issue-review-sweeper), 2026-11-22T06:19Z. Read-only: no source edited, no build or test started, no fix claimed, issue not closed.

OBSERVED FACTS
- Readiness: `issue readiness issue-82cdc1277704` -> ready=false, score=6, missing=["proof_expectation","risk"]; state=triaged; 1 task (npc-target-audit).
- Proof: `proof list --issue issue-82cdc1277704` returns []. No verified or exempt proof record exists for this issue or task npc-target-audit.
- Linked artifacts: issue evidence cites runtime logs/2026-11-20/20261120_040807. That directory does not exist (recursive search of logs/ found no *040807*). The separately reviewed run logs/2026-11-20/20261120_064201 now contains only run.json; its server-01/events.jsonl is absent. Both the original evidence artifact and the TDM re-review journal are unavailable, so the audit cannot currently be reproduced from its own citations.
- Source mechanism: server-side target acquisition scores distance/vulnerability/threat only, with no line-of-sight term (src/network/server-npcs.cpp:2272-2283 scoreCandidate; fallback nearest-hostile 2345-2367; serverTargetId assigned 2376-2377). The behavior-module scorer likewise omits LOS/FOV (src/npc/npc-behavior-module.cpp:326-368, scoring 346-358; src/npc/npc-targeting.cpp:53-68). In contrast the fire gate requires both TARGET_VISIBLE and LOS_CLEAR (src/npc/npc-behavior-module.cpp:399-401).
- Live journal (read-only, still appending): logs/2026-11-22/20261122_061013_fcs-route-proof/server-01/events.jsonl, NPC behavior profile `fun_cs_rush`, 06:19Z snapshot at ~49.9MB (grew from ~17MB during this review; counts below are a snapshot, not final):
  - npc.target-sense: 1081 events, 1059 with cached_los_blocked=true; sampled events carry candidate_valid=true, target_visible=false, belief_has_target=true, and a nonzero server_target_id. The NPC holds/acquires a target while LOS is blocked.
  - npc.attack-gate: 6745 events. attack=true 46; attack=true while cached_los_blocked=true = 0; attack=false while cached_los_blocked=true = 6556. Firing is LOS-gated; blocked-LOS cases are suppressed.
  - npc.shot: fired=true for every shot sampled in the file; snapshot hit_entity=19, hit_world=43, hit neither=149. NPCs do fire and connect with visible targets.

INFERENCE / UNCERTAINTY
- The literal report ("npc controller is targeting someone that is behind a wall") is consistent with code plus journal: target-ID selection ignores LOS, so a behind-wall hostile can remain the NPC's target (score/stickiness and memory), while the separate fire gate blocks the shot. This is target retention/selection, not necessarily firing through geometry.
- The "shoots through walls" interpretation is NOT supported by the available journal: zero attack-gates fired with cached_los_blocked=true.
- One edge case to inspect, not a conclusion: exactly one attack=true event had target_visible=false (actor 100015, target 100004, state ATTACK, revolver) with cached_los_blocked=false. That is a non-visible-target attack, not a proven wall shot.
- This journal uses behavior profile fun_cs_rush, not Juggernaut (jugger_horde/juggernaut_duel); the run.json profile is npc-navigation. Prior triage already established that Juggernaut mode configs are not interchangeable. This run therefore cannot prove or refute the Juggernaut-specific "stuck in walls / don't shoot" report, and the issue's own cited runs are missing.

CONTRARY EVIDENCE
- Fire gating and shots that hit actors above contradict a simple "NPCs shoot through walls" claim for this profile.
- The missing cited artifacts and the non-Juggernaut profile contradict any claim that the issue is proven either way.

NEXT DISCRIMINATING CHECK (highest value)
- Run one pinned Juggernaut/Jugger-horde scenario with at least one opposing actor, then join per actor+tick: npc.target-changed, npc.target-sense, npc.attack-gate, npc.shot, and damage acceptance. Acceptance: (a) zero npc.shot or accepted damage while cached_los_blocked=true or target_visible=false; (b) explicitly classify behind-cover target acquisition/retention (target ID persists with LOS blocked) as intended or defect; (c) compare the same actor's target-sense/attack-gate counts against the fun_cs_rush baseline. Before the rerun, populate proof_expectation and risk so readiness passes.

## Scheduled independent review

### 2026-12-06T14:24:44.365Z — client-perf

A bounded independent review was queued as wake wake-9b1e20f0c5e7 after 1526 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (inconclusive-needs-current-generation-run)

### 2026-12-06T14:32:06.425Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Bounded independent review (issue-review-sweeper), 2026-12-06T14:45Z, wake-9b1e20f0c5e7. Read-only: no source edited, no build or test started, no fix claimed, issue not closed.

OBSERVED FACTS
- Readiness: `issue readiness issue-82cdc1277704` -> ready=false, score=8, missing=["proof_expectation","risk"], state=in_review; one task npc-target-audit [open], owner juggernaut-npc-stuck-shooting.
- Proof: `proof list --issue issue-82cdc1277704` -> []. No proof record exists for the issue or task.
- Linked artifacts: the issue's only evidence citation is logs/2026-11-20/20261120_040807. `logs/` now contains only 2026-12-05 and 2026-12-06 trees (four date dirs); the cited run is pruned/missing. related_build and related_run are empty. Issue doc: docs/issues/bug/20261120-audit-npc-target-visibility-and-behavior-behind--issue-82cdc1277704.md.
- No new issue-linked evidence since the 2026-11-22 review (review list has 1 entry; issue brief idle 14d 8h). The 2026-12-06 scheduled-review entry is not evidence.
- Matching-mode journals exist but are not linked: six 2026-12-05 Juggernaut Horde runs (20261205_160249, 165613, 181356, 193453, 205641, 211256), dust2cyberiav4, profile npc-navigation, 99 NPCs + 1 human. Checked manifests: 193453 and 205641 pin EXE c35c94ba93ff... and game generation 1048. They are already cited under issue-8bfc1ca56222 and issue-73dd62d8fcae; 205641 was fully scanned by another reviewer on 2026-12-06 for issue-73dd62d8fcae.
- Current source (working tree; NPC files are dirty/uncommitted): target scoring has no LOS or FOV term in either path - src/network/server-npcs.cpp scoreCandidate ~2988-2999 (distance/vulnerability/threat) plus stickiness ~3012-3015, legacy nearest-hostile ~3063-3087, assignment ~3117-3122; src/npc/npc-behavior-module.cpp selectTarget 327-387 uses the same three terms. The fire gate decideAttack requires ATTACK_TARGET_VISIBLE and ATTACK_LOS_CLEAR (npc-behavior-module.cpp:400-402). src/npc/npc-perception.cpp:72-73 sets visible = withinFov && withinRange && hasLineOfSight.
- Journal analysis, run 20261205_205641 server-01 (gen 1048; 4 segments, 351,999 journal lines parsed; read-only): npc.target-sense 2641 -> 1764 with cached_los_blocked=true, target_visible=false, candidate_valid=true, belief_has_target=true and server_target_id != 0; 340 visible; 537 no candidate. npc.attack-gate 11,838 -> attack=true 731, ALL with cached_los_blocked=false and target_visible=true; attack=true while LOS blocked = 0; attack=false while LOS blocked = 7,577. npc.shot 18,468 -> hit_entity+target damage 3,162; hit_world+no damage 12,289; hit neither 3,017. Damaged target ids: 200095=962, 200097=764, 200098=741, 200096=652 (the 4 Juggernaut NPCs), player id 1 = 4. npc.stuck-episode 1,693 across 98 actors; 61 static_wall_contact (12 with a recovery record, 49 without); npc.stuck-recovery 55, all random_open_direction, mean stuck_seconds 0.306.
- Second sample, run 20261205_193453 server-01 (gen 1048): target-sense LOS-blocked with a target id 1,672; attack=true while LOS blocked 0 (359 attack=true, all visible+clear); stuck-episode across 99 actors, 47 static-wall (14 recovered), 49 recovery events. Same direction as 205641.

INFERENCE / UNCERTAINTY
- The literal unseen-target complaint reproduces at the target-selection layer: NPCs acquire/retain a target while LOS is blocked. This matches the code, which scores no LOS term.
- It does NOT reproduce as firing through geometry in these samples: the attack gate fired zero times with blocked LOS. Target retention while blocked may be intentional memory/stickiness or a defect; the issue's expected behavior ("only target actors they can perceive") reads as a defect, but that is a design decision this review does not make.
- The "stuck in walls" part is partially supported. static_wall_contact is end-of-episode state and npc.stuck-episode is emitted only after recovery, so 49 is not "49 trapped NPCs": 49 static-wall episodes ended without a recovery record, median net displacement 6.79 m, 10/49 below 1 m. The other reviewer's 70 below-map respawns from npc 200082 in the same run (issue-73dd62d8fcae) are stronger trap evidence.
- "NPCs don't shoot at me or Juggernauts at all" is contradicted for this run: 18,468 shots and 3,162 damaging hits, overwhelmingly into the 4 Juggernaut NPCs, with 4 damaging hits on player 1. Balance/fairness is not assessed.
- These runs are generation 1048; the current published game generation is 1063, and uncommitted NPC edits are in the working tree. The runs cannot prove current source. No Juggernaut Horde run exists on 2026-12-06.
- Confidence: high on counts and the LOS cross-tab; medium on whether target retention is a defect; low on any per-actor stuck cause.

CONTRARY EVIDENCE
- Fire is fully LOS-gated in both samples; no wall shot was observed.
- NPCs do shoot and damage opposing actors, and the visible-target path works (340 visible target-sense, 3,162 damaging hits).
- Most static-wall episodes ended with substantial displacement.

NEXT DISCRIMINATING CHECK
- Link ONE pinned current-generation (>=1063) Juggernaut Horde server+client run to this issue (`issue context` related_run), populate proof_expectation and risk so readiness passes, then join per actor+tick: npc.target-sense (LOS blocked) -> npc.target-changed -> npc.attack-gate -> npc.shot -> server.damage.applied -> client receipt. Acceptance: (a) 0 shots or accepted damage while cached_los_blocked=true or target_visible=false; (b) owner decides whether blocked-LOS target retention is intended, and if not, add LOS/FOV to the one shared target scorer (server-npcs scoreCandidate + behavior-module selectTarget); (c) per-actor static-wall stuck episodes with net displacement <1 m and below-map respawns. Preserve the cited journal or its persisted report before retention pruning.
