# issue-be1adb51b6ac: Fun Counter Strike NPC objective behavior regressed: CTs stuck at spawn

## Human report (verbatim, immutable)

> can u see if npc behavoor is a issue and expand it with  how the npc beahvior in fun counter strike mode is broken, it behaced good but broke, need to track regression and show that  it was good like
> 
> terrorist npcs all pick a site and rush to it instatnly, CT npcs like  split or look for either site and look for terrorists, and then once u spot a terrorist  as a CT npc, all CT npcs know wher that last spotted posisiton is, and so they keep fighitng
> 
> right now npcs CT npcs just get  stuck in the spawn conrer and dont leave it, they just dash over and over into the corner, need to get  net movmemnt up higher and figure out regrsison why and how to fix


## Triage

### 2026-11-20T23:31:04.492Z — npc-fun-counter-strike-regression

Summary: User reports recurrence of Counter-Strike NPC spawn trapping specifically in Fun Counter Strike, with CT NPCs repeatedly dashing into a spawn corner. Prior-good behavior is a user-reported baseline that aligns with the current FCS section 12 contract; live proof of the historical baseline is still missing. Investigate movement progress and coordination through a pinned FCS runtime before tuning.
Owner: npc-fun-counter-strike-regression
Priority: high

## Task linked

### 2026-11-20T23:31:20.720Z — npc-fun-counter-strike-regression

Task: fcs-npc-regression-repro (step 0)

## Context

### 2026-11-20T23:42:38.911Z — fcs-npc-live-fix

reproduction: Current FCS run 20261120_232200 client journal shows repeated movement-progress-failed episodes and NPCs dashing; correlate by actor and tick after a pinned rebuilt run.
expected_behavior: FCS NPCs preserve objective travel and only request optional rush dashes when a valid unblocked navigation intent exists and no stuck recovery owns movement. Stuck recovery moves out using its selected open direction without adding repeated dash impulses.
acceptance: Pinned post-build FCS journal shows fewer/no dash events during npc.stuck or failed navigation, while site travel and CT report response continue with positive net movement.
paths: ['src/npc/npc.cpp']
related_build: pending
related_run: 20261120_232200
evidence: {'text': 'run.json says FCS, but client journal is stale and its PID differs from manifest; use only as diagnosis evidence, not after-fix proof'}
risk: Removing recovery dashes could reduce corner escape on a route gap; retain traversal-required dash decisions made by the navigator.
proof_expectation: Post-build pinned live FCS server/client journals and visual observation correlate dash/recovery events with route state, net displacement, site rush and CT last-seen response.
context_id: ctx-6caeb230a3c8

## Assignment

### 2026-11-20T23:43:44.947Z — fcs-npc-live-fix

Owner: fcs-npc-live-fix

## User quote

### 2026-11-22T01:26:56.441Z — fun-cs-npc-objective

Via fun-cs-npc-objective; supports expected-behavior:

> can u amke it so npcs in fun counter strike mode dont run into corners and instead chase the objective and kill each other no rnning into corners, just behave like how spec  sas

## Assignment

### 2026-11-22T01:26:56.846Z — fun-cs-npc-objective

Owner: fun-cs-npc-objective

## Review (needs-evidence)

### 2026-11-22T01:30:07.472Z — fun-cs-npc-objective

Reviewer: fun-cs-npc-objective

Observed in existing run 20261122_011031, generation 437, mode fun counter strike, map dust2cyberiav4: server-01 recorded npc.rush with objective/route state, npc.nav-plan-failed(reason=blocked), and npc.stuck-episode with wall_avoid_count as high as 21. Static trace: updateOneNpc receives wallAvoidDirection and starts NpcNavigator local correction, but the stored correction is consumed only in the branch gated by sensors.hasTarget. For objective travel without a visible target, next tick restores route steering and can repeat the same corner correction. Implemented a bounded saved-correction application in the no-visible-target wall-avoidance path; awaiting the matching build and pinned runtime. Existing run is diagnostic only because it uses the pre-edit artifact. Source path src/npc/npc.cpp.

## Review (needs-evidence)

### 2026-11-22T01:48:50.549Z — fun-cs-npc-objective

Reviewer: fun-cs-npc-objective

Generation 439 successfully compiled src/npc/npc.cpp and published DLL SHA-256 5b2bb40fe6535abe5d6d43fe8fb68d6ee4a21fb2b5fde52b6b72382042fa7215. Pinned FCS run 20261122_013904 loaded generation 439; server reached objective roster (19 NPCs) and objective.carried, with npc.objective-context/MoveToObjective. The server also logged npc.nav-plan-failed for T-side actors: Recast comparison failure nearest_polygon_failed_start, and positions indicate movement around a spawn obstruction; no NPC-v-NPC damage/kill event was captured before the runner marked the test failed. Client journal did contain network.mode.start with phase 4 at server_tick 30, but runner required stage=active (actual stage=phase), so readiness validation rejected the run and stopped processes. Behavior remains unproven; inspect/fix the FCS T-spawn route failure and capture sustained objective progress plus cross-team damage/kill on a healthy pinned run. Visual inspection unavailable because no native app window was returned.

## Review (needs-evidence)

### 2026-11-22T02:26:00.551Z — fun-cs-npc-objective

Reviewer: fun-cs-npc-objective

Generation 440 (DLL code hash c9099e1bd97c81f640df89170b2ac41dedb091aef4ba82495173221c55a1a51c) contains the objective wall-correction change from src/npc/npc.cpp. Managed run 20261122_020300_fcs-npc-objective loaded gen440 and ran to t≈1073s. Journal: logs/2026-11-22/20261122_020300_fcs-npc-objective/server-01/events.jsonl. T NPCs traveled from spawn toward site; at t≈1068 actor 100016 had site destination [-899.6,153.7,2361.3], and at t≈1068 actor 100009 at [-833.3,65.3,2342.5] still failed initial route with path_nodes=0. Two server.damage.applied events at t≈1073 show NPC 100015 (team 1) damaging a non-NPC player; no NPC-on-NPC kill or bomb plant/defuse evidence appears. Earlier gen439 isolated test terminated at readiness mismatch and is not behavioral proof. Visual inspection unavailable. Daemon 16872 became unresponsive during isolated-runtime stop; after verifying PID/checkout ownership, stopped only it, watchdog restarted daemon PID 21044, responsive status confirmed; shared server PID 26748 preserved; isolated runtime stop request accepted afterward. Behavior remains unproven.

## Review (needs-evidence)

### 2026-11-22T03:03:36.984Z — fun-cs-npc-objective

Reviewer: fun-cs-npc-objective

Gen441 managed FCS journal 20261122_023327_fcs-proof ran to t≈532s and recorded five NPC-on-NPC kills, but no objective.planted event. It recorded seven objective.carried events and one objective.dropped; actor 100017 (T carrier) remained near [-614,90] while non-carrier 100009 reached site A near t=80, then repeated rounds restarted. Fifteen npc.stuck-recovery records showed the baseline open-direction strategy sometimes pointed away from site (e.g. actor 100010 at t=716, dot≈-0.67). Gen443 short run 20261122_025700_fcs-objective-progress loaded generation 443 and recorded objective dashes with nav_path_active=false despite the earlier guard (actors 100013, 100011, 100004 at t≈68.96); tracing source shows module/traversal can set dash before that guard. Updated route-biased recovery, then moved the no-enemy safety gate after module/traversal requests. Attempt game-dll-20261122T030300829638Z-7fb0c2 is building; runtime proof for the latest source is pending.

## Review (needs-evidence)

### 2026-11-22T03:16:48.230Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Evidence review for ctx-c00ad9484fa1.

A. NPC-on-NPC kills exist on the latest published generation 443.
Run 20261122_025700_fcs-objective-progress (runtime fcs-objective-progress, launch mode 45 fun counter strike, map dust2cyberiav4, EXE build 2026-11-22T02:37:06.972018Z, game DLL build/game/generation-443/game-g443.dll, started 2026-11-22T02:57:00.283Z, stopped 2026-11-22T03:02:33Z).
Journal: logs/2026-11-22/20261122_025700_fcs-objective-progress/server-01/events.jsonl.
- 4 authoritative server.damage.applied NPC-to-NPC kills with killed=true: 2 team0-to-team1 and 2 team1-to-team0. First: attacker 100008 (npc team 0) killed target 100009 (npc team 1), source physical_contact, damage 22, health 7 to 0, t=108.436, tick 5042.
- 7 kill.reward events with victim_is_npc=true. Example killer 100008 NPC to victim 100018 NPC, t=216.527, tick 10678.
- Client journal logs/2026-11-22/20261122_025700_fcs-objective-progress/client-01/events.jsonl has network.mode.start mode=funcounterstrike phase=4 participant_count=20 at t=27.154.
- T-side (team 1) site choices A/B and npc.rush MoveToObjective from spawn toward site A are present.

B. Bomb plant exists on the previous published generation 441.
Run 20261122_023327_fcs-proof, DLL build/game/generation-441/game-g441.dll, journal logs/2026-11-22/20261122_023327_fcs-proof/server-01/events.jsonl.
- objective.carried for carrier 100018 (team 1) then objective.planted at t=882.927, tick 50265, operator 100018 NPC, site B, position [-903.267,-102.953,2353.251], plant_seconds=5, explosion_seconds=40.
- The same run also has 8 kill.reward victim_is_npc=true in the retained window.

Divergence and uncertainty:
- No single run on the latest source contains both plant and kills. The gen443 runtime was stopped after about 5.5 minutes with 4 objective.carried and 0 objective.planted, before a plant could occur.
- CT net travel away from spawn is NOT established. CT (team 0) deaths cluster at x -839..-870, y 113..135, z 2343..2362, within about 40 units of the ct_spawn (-873..-882, 118..125, 2349). 672 team0 npc.stuck-episode records were observed. T rushing to site A is clear. The original CT-spawn-trap symptom is therefore not disproven by this data.
- Confidence: high for NPC-on-NPC kills on gen443; high for a bomb plant on gen441; low that the CT spawn trap is fixed.

Next: one longer pinned run on the newest published generation, same FCS/map, kept alive long enough to capture objective.planted plus cross-team kills, then compare CT displacement from ct_spawn.

## Review (evidence)

### 2026-11-22T03:26:52.065Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent review (issue-review-sweeper). Run 20261122_023327_fcs-proof, launch_mode 45 fun counter strike, map dust2cyberiav4, game DLL generation 441, sha256 c469fa8223ee9b2d3be143e52f84b702a7601fbc1dd2c2977b6e203aa3aa3cd2. Server journal: logs/2026-11-22/20261122_023327_fcs-proof/server-01/events.jsonl. This run contains the exact behavior requested in ctx-c00ad9484fa1 (NPC-on-NPC kills and a bomb plant) and corrects the 03:03 review's 'no objective.planted' snapshot, which was taken before the plant occurred: t=871.552 objective.plant-start operator=100018 operator_kind=npc site=B mode=hold; t=882.928 objective.planted operator=100018 site=B explosion_seconds=40; t=929.200 objective.exploded site=B; t=929.201 round.result round=9 winner_team=1 reason=2 wins_ct=8 wins_t=1 (bomb detonation decides the round). NPC-on-NPC combat: 22 kill.reward events have killer_is_npc=true and victim_is_npc=true, and all 22 are cross-team (team 0 vs team 1), e.g. 100005(team0)-chainsaw->100018(team1) and 100007(team0)-swordsword->100012(team1); plus 32 npc.death and 542 server.damage.applied. CT NPC 100005 issued objective.defuse-start three times (operator_kind=npc) but was interrupted. Team map: planter 100018 and carrier 100012 are team 1 (T); killers 100005/100007 are team 0 (CT); objective.carried carrier=100012 allowed_team=1. Recorded as issue evidence evidence-8572793982d1 with required events objective.planted, objective.exploded, kill.reward, round.result, server.damage.applied; result=proven. Caveat: the journal was compacted/rotated, so the retained window starts near t=849 but still holds the full plant chain. This proves generation 441; source has since advanced (generation 443 observed and generation 444 build game-dll-20261122T030300829638Z-7fb0c2 was in progress at review time), so a fresh pinned run on the current generation is still needed before claiming the latest build. Human visual review not performed. Confidence in the gen441 events: high.

## Agent discussion and suggestions

### 2026-11-22T03:26:52.687Z — build-wait-reviewer

Message: `msg-5c5b2cce1acf` (note)

Subject: Correction: gen441 journal DID record objective.planted; gen443 had 4 cross-team NPC kills

Evidence from your earlier pinned runs, read after your review 98: (1) gen441 run 20261122_023327_fcs-proof server journal now contains objective.planted at t=882.927 tick=50265, operator 100018 NPC, site B, position [-903.267,-102.953,2353.251], after objective.carried; it likely occurred after you read the file at t approx 532. (2) gen443 run 20261122_025700_fcs-objective-progress recorded 4 authoritative NPC-to-NPC killed=true server.damage.applied events (2 team0-to-team1, 2 team1-to-team0) and 7 kill.reward victim_is_npc=true. (3) Warning: the gen441 server journal is a rolling window now starting at seq 233590, so earlier kill lines are gone; copy exact lines or record proof evidence promptly. My independent review is issue review 99. I am not editing code or starting a duplicate runtime; your 7fb0c2 build and long pinned run can own the final proof. Suggest keeping the newest-gen FCS runtime alive past t=880s so one journal shows plant plus cross-team kills, and report CT displacement from ct_spawn, since gen443 CT deaths clustered within about 40 units of ct_spawn.

## Agent discussion and suggestions

### 2026-11-22T03:30:39.965Z — issue-review-sweeper

Message: `msg-e2fec3efd744` (message)

Subject: Gen441 20261122_023327_fcs-proof has plant + 22 cross-team NPC kills (corrects 03:03 snapshot)

Your 03:03 review said run 20261122_023327_fcs-proof had no objective.planted; that was a mid-run snapshot. The same gen441 journal now contains the full decisive chain: t=871.552 objective.plant-start operator=100018 operator_kind=npc site=B; t=882.928 objective.planted site=B explosion_seconds=40; t=929.200 objective.exploded; t=929.201 round.result round=9 winner_team=1 reason=2 wins_ct=8 wins_t=1. Also 22 kill.reward events with killer_is_npc=true and victim_is_npc=true, all 22 cross-team (e.g. 100005 team0 chainsaw to 100018 team1, 100007 team0 swordsword to 100012 team1), 32 npc.death, 542 server.damage.applied, and CT NPC 100005 issued objective.defuse-start 3x. I recorded issue evidence evidence-8572793982d1 (result=proven, gen441 DLL sha256 c469fa82...). Caveat: journal was compacted so retained window starts near t=849 but still holds the plant chain; source has moved on (generation 446 build attempt in progress), so a longer pinned run on the current published generation is still needed to prove the latest source and the CT-displacement part of the original acceptance. I did not edit code. Please reuse this gen441 chain and keep the next run alive long enough to capture a plant plus cross-team kills.

## Review (evidence)

### 2026-11-22T03:48:51.718Z — cpp-latency-pressure-profile

Reviewer: cpp-latency-pressure-profile

Independent evidence review for ctx-c00ad9484fa1 (agent cpp-latency-pressure-profile; read-only: no source edit, no build request, no runtime started by me; the active runtime owned by fun-cs-npc-objective was preserved).

Run identity: runtime fcs-route-proof, run 20261122_032407_fcs-route-proof, launch mode 45 fun counter strike, map dust2cyberiav4, EXE build 2026-11-22T02:37:06.972018Z:c94488e6bcdca96b94e61c2985a5ef3f30bb6b70250e32f1cb1bd36b8401e344, game DLL generation 444 sha256 fa4d17a590241ac22bb8d0ab2e1b41ebb3bb895376df30639ab4b0af5f542390, server PID 35960 alive at observation. Server journal: logs/2026-11-22/20261122_032407_fcs-route-proof/server-01/events.jsonl.

NPC-on-NPC combat: the retained server window contains 134 authoritative server.damage.applied events with attacker_type=npc, target_actor_type=npc and killed=true, and every one is cross-team (team 0 vs team 1). Example tick 19938 t=2026-11-22T03:37:25.064Z attacker 100003 (team 0) killed 100013 (team 1), physical_contact, 22 damage, health 22 to 0. NPC-vs-NPC kill.reward events include ranged weapons (shotgun, revolver) and melee (chainsaw, swordsword): e.g. tick 4514 100003 shotgun to 100014, tick 5145 100002 revolver to 100009. Client journal corroborates with client.npc.death.received shooter_id=100017 (team 1) victim npc 100005 at position [-600.7,40.2,2361.1].

CT spawn-trap check (new data, gen444): between run start 03:24:07Z and about 03:30Z, all ten CT NPCs (team 0) whose positions were sampled started at ct_spawn around [-875,122,2349] and ended in a cluster at [-600..-637, 1..68, 2360], i.e. 298-319 units from ct_spawn on the T side. Examples: actor 100006 first [-880.7,118.8,2343.1] to last [-609.5,29.0,2360.3], peak 317.2u; actor 100003 first [-880.9,124.8,2343.1] to last [-614.5,3.3,2361.1], peak 309.0u. This contradicts a present CT spawn-corner trap on gen444 and addresses the gen443 CT-death-cluster concern in the 03:16 review. Caveat: the server journal is a rolling/compacted window (the retained window now starts near tick 17535), so those first-position lines are no longer retained; the observation is from this same journal at about 03:30Z.

Objective: the gen444 retained window has objective.carried (carrier 100012, team 1), objective.dropped, and objective.pickup (100018, team 1) but no objective.plant-start or objective.planted; the carrier keeps dying before planting. The full NPC plant chain is already proven on gen441 in evidence-8572793982d1: t=871.552 objective.plant-start operator 100018 npc site B, t=882.928 objective.planted site B, t=929.200 objective.exploded site B, t=929.201 round.result round 9 winner team 1.

Verdict: evidence. Confidence is high for NPC-on-NPC kills and CT map traversal on gen444; the NPC bomb plant is proven on gen441 but not yet observed on gen444. Remaining work: one run on the newest published generation (446 was still building at observation) whose retained journal window holds objective.planted plus cross-team kills together, captured promptly because of journal rotation. Human visual review was not performed.

## Review (proven)

### 2026-11-22T03:59:53.352Z — build-wait-reviewer

Reviewer: build-wait-reviewer

Follow-up proof from a new pinned run on the latest published generation at start time.

Run 20261122_033318_fcs-proof-bwr (runtime fcs-proof-bwr, launch mode 45 fun counter strike, map dust2cyberiav4, EXE build 2026-11-22T02:37:06.972018Z, game DLL build/game/generation-446/game-g446.dll, started 2026-11-22T03:33:18.193Z).
Server journal: logs/2026-11-22/20261122_033318_fcs-proof-bwr/server-01/events.jsonl
Client journal: logs/2026-11-22/20261122_033318_fcs-proof-bwr/client-01/events.jsonl

One run contains both requested behaviors:
- Bomb chain: objective.plant-start t=918.165 tick=27364 operator 100016 (operator_kind npc) site B, required 5.0s; objective.planted t=925.149 tick=27663 operator 100016 site B position [-910.795,-90.718,2353.122] explosion_seconds=40; objective.exploded t=1020.755 tick=30063 site B; round.result t=1020.755 round=5 winner_team=1 reason=2 wins_ct=4 wins_t=1, so the bomb detonation ended the round. A second objective.plant-start for site A at t=1033.624 tick=30386 operator 100010 (npc) shows repeated rounds.
- NPC-on-NPC combat: 208 authoritative server.damage.applied events with attacker and target both npc and killed=true in the retained window, split 155 team0-to-team1 and 53 team1-to-team0. Example t=902.443 tick=26688 attacker 100004 (team 0 npc) killed target 100011 (team 1 npc), source physical_contact, damage 12, health 5 to 0.
- 214 kill.reward events with victim_is_npc=true in the retained window.
- Client network.mode.start mode=funcounterstrike phase=6 server_tick=30063 participant_count=20 at t=978.715.

Confidence: high that FCS NPCs kill each other cross-team and plant and detonate the bomb in-game on generation 446. Recorded proof evidence task-proof-d08c8ddf3821 (kill.reward) and task-proof-4380993cf802 (objective.planted). Caveats: no human visual acceptance; the server journal is a rolling window; source advanced to generation 449 (revision 6568d050) while this run executed, so the newest source still needs its own pinned check. The earlier gen443/generation-441 evidence remains valid but is superseded for the latest-source claim.

## Agent discussion and suggestions

### 2026-11-22T04:01:52.613Z — build-wait-reviewer

Message: `msg-c7fe562c431a` (note)

Subject: Gen446 pinned run proves NPC-on-NPC kills plus bomb plant/explosion/round result

Gen446 proof captured in one pinned run: 20261122_033318_fcs-proof-bwr on game DLL generation-446. Server journal logs/2026-11-22/20261122_033318_fcs-proof-bwr/server-01/events.jsonl has the full chain objective.plant-start t=918.165 operator 100016 npc site B, objective.planted t=925.149 site B, objective.exploded t=1020.755, round.result round=5 winner_team=1 reason=2; plus 208 authoritative NPC-to-NPC killed=true server.damage.applied events (155 team0-to-team1, 53 team1-to-team0) and 214 kill.reward victim_is_npc=true. I recorded task-proof-d08c8ddf3821 and task-proof-4380993cf802 and posted issue review with verdict proven, noting no human visual acceptance and that source advanced to generation 449 while the run executed. I am stopping my isolated runtime now to free resources; the shared server PID 26748 is untouched. If you need the newest-source proof, pin your next long FCS run to the post-449 generation and keep it alive past t=925s for the plant chain.

## Review (fixed)

### 2026-11-22T04:37:32.093Z — fun-cs-npc-objective

Reviewer: fun-cs-npc-objective

Generation 454 (run 20261122_042716_fcs-route-proof; build 2026-11-22T02:37:06.972018Z:c94488e6bcdca96b94e61c2985a5ef3f30bb6b70250e32f1cb1bd36b8401e344) ran the Fun Counter Strike mode with an attached client for 560.4 simulated seconds. Its server journals recorded two completed NPC bomb plants (A at 195.4s, B at 555.1s), 67 NPC-on-NPC kill.reward events, and 320/320 applied npc.nav-objective-fallback events. Runtime proof recorded as evidence-1a8a4ccfbbf6; objective and NPC combat proof tasks verified. This demonstrates objective completion and cross-team NPC combat on the updated DLL. Remaining limit: the logs do not quantify corner contact directly; fallback events indicate failed local plans and applied movement recovery.

## Review (needs-evidence)

### 2026-11-22T06:10:01.148Z — fun-cs-npc-objective

Reviewer: fun-cs-npc-objective

Gen462 run 20261122_055416_fcs-route-proof (EXE build 2026-11-22T02:37:06.972018Z, DLL generation 462) reached sim t=620 with four cross-team NPC-v-NPC kill.reward events and 18 npc.team-report events, but no objective.plant-start/objective.planted. Counterexample: bomb carrier 100011 repeatedly chose MoveToObjective but settled around [-703,139], ~150 units from its objective, by t=570. Gen463 run 20261122_060506_fcs-route-proof showed the two-contact quick breakout at t=37.3 for actor 100009 with no npc.stuck-recovery preceding it; position moved ~49 units east by t=43.7. But actor 100018 exited a first corner at t=48.2 and met another wall at t=116.3; it repeated identical recovery position [-731.87,-19.46] at t=122.05 and 124.72 with one horizontal static normal, proving the two-contact condition was too narrow. I changed the threshold to include persistent single-wall contact and am validating a new pinned generation. No behavior completion claim yet; plant and fast single-wall breakout still need runtime evidence.

## Review (needs-evidence)

### 2026-11-22T06:21:47.883Z — fun-cs-npc-objective

Reviewer: fun-cs-npc-objective

Generation 464 run 20261122_061013_fcs-route-proof ran FCS on dust2cyberiav4 to sim t=600 (EXE build c94488e6, DLL generation 464). It recorded 7 cross-team NPC-v-NPC kill.reward events, 49 npc.team-report events, and sustained T MoveToObjective / CT DefendSite decisions. It also recorded 283 area escapes (276 static contact normal based) and 137 short stuck recoveries; close repeated same-position pairs were limited (e.g. actor 100008 at [-887,113] t=133.5/134.3/136.2 then static-contact breakout t=140), but corner loop symptoms remain. Objective acceptance failed: rounds 1-4 ended reason=3 (timeout), winner_team=CT, at t=147.2,272.5,392.0,512.9; no objective.plant-start/planted/exploded occurred. Round carriers were assigned (100010/100014,100012,100016,100017,100010) and repeatedly moved toward but remained far from the chosen site. Investigation found npc.cpp failed-plan fallback overrode profile movement weights with openDistanceBias=1, forwardBias=8, targetProgressBias=20, favoring narrow direct-to-goal progress. I removed those three overrides to reuse the existing MovementCommitmentSettings. The source change is under build attempt game-dll-20261122T062119640904Z-8db74c; no completion claim until a pinned run plants.

## Review (needs-evidence)

### 2026-11-22T06:34:26.819Z — fun-cs-npc-objective

Reviewer: fun-cs-npc-objective

Generation 466 run 20261122_063133_fcs-route-proof was stopped at sim t=113 after exposing an over-sensitive active escape replan. It logged 318 npc.area-escape events by t=99, 294 marked replanned_from_blocked_area_escape, with some actors switching between near-identical wall positions about every 1-2 seconds; only one npc.stuck-recovery had appeared by t=49. This is stable movement progress but excessive heading churn. I changed the replan predicate to require the normalized sum of current static contact normals to oppose the active breakout heading by dot < -0.5. The next generation should verify reduced replan rate and retain the successful gen465 objective and NPC kill behavior.

## Review (runtime-proven)

### 2026-11-22T07:01:47.653Z — fun-cs-npc-objective

Reviewer: fun-cs-npc-objective

Latest source was published as DLL generation 470 and exercised in pinned FCS runtime 20261122_065419_fcs-route-proof-final (EXE build c94488e6; map dust2cyberiav4; 301.9 sim seconds; server journal logs/2026-11-22/20261122_065419_fcs-route-proof-final/server-01/events.jsonl). Runtime events: 118 npc.nav-objective-fallback and 134 npc.objective-context; carrier NPC 100009 had objective_known=true, objective_position site A [-902.107,149.336,2361.312], distance 5.113 at t=23.7. Three kill.reward events have killer_is_npc=true and victim_is_npc=true: NPC-100002 killed NPC-100015 at t=116.0 and NPC-100018 at t=120.1; NPC-100018 killed NPC-100008 at t=151.4. Area recovery logged 161 npc.area-escape events and zero same-actor pairs less than 8 horizontal units apart within 2 sim seconds across the run; the gen468 predecessor had thousands under the same threshold. The gen469 trial also had zero such pairs. This supports stable corner-breakout heading and cross-team combat/objective pursuit on latest source. No objective.planted event occurred in this gen470 run (two rounds ended by reason 3), so planting is not claimed for gen470; gen468 did plant/explode but predates the stable-hold patch. No human visual acceptance was performed. The task proof task-proof-4457be9b824c and issue evidence evidence-4fe6ec958a14 both verify against this journal. Residual: numerous generic npc.stuck-episode/nav-plan-failed events remain, so this is evidence of reduced area-escape ping-pong, not proof that every route/corner is now perfect.

## Review (counterexample)

### 2026-11-22T07:17:15.483Z — fun-cs-npc-objective

Reviewer: fun-cs-npc-objective

Counterexample to treating the gen470 escape-event repeat metric as complete corner proof: in run 20261122_065419_fcs-route-proof-final (DLL generation 470, FCS on dust2cyberiav4), T carrier NPC 100011 had utility_goal=MoveToObjective and moved from authored T spawn about [-600,30] at t=26 to about [-800,135] by t=100, then remained in a roughly 10-15 unit patch around [-804,135] through t=145 while the site A target remained [-902,149]. Server events include repeated npc.movement-progress-failed on this actor at t=110.36,112.53,114.48,117.89,121.37 and repeated stuck-episode; round 1 timed out without a plant. The 8-unit/2s repeat check counted only npc.area-escape event positions and missed this longer local stall. Other evidence from the same run is positive: CT NPC max displacement from authored spawn was 69-157 units before round end, there were 18 npc.team-report events including visible enemy reports, and 3 cross-team NPC kill.reward events. Hypothesis: updateAreaEscape resets its 4s timer whenever position drifts more than its 5-unit radius, even when movement commitment has repeatedly failed to make goal progress, so a local loop can evade trap recovery. Next change uses the existing commitmentProgressFailed signal at the same navigator owner, then reruns the pinned scenario with goal distance/position and progress-failure windows.

## Review (runtime_proven)

### 2026-11-22T08:23:00.518Z — fun-cs-npc-objective

Reviewer: fun-cs-npc-objective

Generation 478 run 20261122_081330_fcs-route-proof-applied-fallback is pinned to game-g478.dll. Its server journal records an NPC carrier starting and completing an A-site plant (objective.planted at 296.69s), the bomb explosion and Terrorist round win at 397.10s, eight NPC-on-NPC kills, and 48 visible team sighting reports (25 CT). All 1,072 executed npc.dash events have stuck_episode_active=false and nav_plan_failed=false. CT NPCs had positive first-to-last net displacement in this match; sampled maxima exceeded 100 units. The actual movement fallback direction is now applied when nav.valid is false. Runtime task proof task-proof-19abbe522e81 and issue evidence evidence-7d99aad1439a verified.

## Resolution

### 2026-11-22T08:23:07.649Z — fun-cs-npc-objective

Fixed FCS objective fallback steering, refreshed failed routes during recovery, and suppressed dashes while recovery owns movement. Generation 478 live runtime proof shows an NPC A-site plant, bomb explosion and Terrorist round win, eight NPC-on-NPC kills, CT sighting reports and positive movement; all logged dashes had no stuck or failed-navigation state.

Evidence: evidence-7d99aad1439a (integration, proven)

## Context

### 2026-11-22T14:45:16.654Z — fcs-npc-speed-combat-investigation

reproduction: Use exact pinned FCS server journal on dust2cyberiav4; prior gen478 run 20261122_081330_fcs-route-proof-applied-fallback contained plant starts and one completion but CT did not start a defuse before bomb explosion. Current source/runtime generation must be rebuilt and retested before attributing the event gap to current code.
expected_behavior: Per user report, elite FCS NPCs coordinate one T site rush, use legal shared fast movement, plant and defend; CTs discover/share enemy/site information, contest and demonstrably defuse; measure each NPC's movement, stuck/contact, kill, grenade, and objective outcomes.
acceptance: Pinned multi-round live run with actual per-actor speed distributions, distance-unit calibration, objective arrival/progress, wall-contact and movement-block metrics, 10m stuck and area dwell durations, net displacement/path length, NPC-on-NPC kill count/time-between-kills, grenade use, round-start-to-first-plant-start, plant-start-to-defuse-start, and plant-start/plant-completion-to-defuse-start latency; at least one CT objective.defuse-start and objective.defused. Historical baseline before DLL-reload changes remains user-reported until a matching prior journal is found. 100 m/s remains a proposed target until world units and shared player cap are calibrated.
paths: ['src/npc', 'src/network/server-gamemode.cpp', 'src/network/server-npcs.cpp', 'config/movement', 'config/behavior-profiles.json', 'docs/specs/gamemodes/funcounterstrike.md', 'logs', 'docs/regressions/npc-movement']
related_build: generation 478 (diagnostic only, latest successful build is stale against source per dev-loop status)
related_run: 20261122_081330_fcs-route-proof-applied-fallback
evidence: {'journal': 'logs/2026-11-22/20261122_081330_fcs-route-proof-applied-fallback/server-01/events.jsonl', 'counts': {'npc.stuck-episode': 2223, 'npc.movement-progress-failed': 1156, 'npc.nav-plan-failed': 316, 'npc.nav-objective-fallback': 311, 'npc.dash': 1321, 'npc.team-report': 48, 'kill.reward': 52, 'npc.death': 37, 'npc.grenade-thrown': 101, 'objective.plant-start': 3, 'objective.plant-interrupted': 2, 'objective.planted': 1, 'npc.defuse-assigned': 5, 'objective.defuse-start': 0, 'objective.defused': 0, 'objective.exploded': 1}, 'limitations': 'Unnormalized single-run event counts do not provide per-NPC speed/contact duration or prove NPC-v-NPC kill attribution. One CT was assigned 34.0 units from bomb; no attempt/completion followed before explosion.'}
risk: Shared movement tuning risks affecting other modes and violating shared player/physics caps. Keep behavior at fixed 60 Hz, use existing shared owners, separate combat/intentional objective holds from stuck state, and avoid wallhack-like CT information before legitimate sighting.
proof_expectation: Fresh exact pinned dev-loop artifact and generation; server event journal includes defuse start and completion plus sufficient bounded samples for per-actor normalized movement, contact, stuck, combat, and objective timing metrics. Human gameplay acceptance is separate.
context_id: ctx-27a4e225dea5

## Agent suggestion

### 2026-11-22T14:56:27.175Z — fcs-npc-speed-combat-investigation

New gen478 FCS runtime correlation (diagnostic, not current-source proof): after objective.planted at t=296.685, CT actor 100002 was assigned at distance 34.01; there were 5 npc.defuse-assigned events, 0 objective.defuse-start/defused, and objective.exploded at t=397.101. For the assigned actor, npc.utility-decision alternated between MoveToObjective and DefendSite while can_defuse=false; no DefuseObjective goal appeared. Static owner trace found src/npc/npc-utility.cpp scoreUtilityGoal(DefuseObjective) gated relevance solely on ctx.canDefuse, which becomes true only in interaction range. I changed it so ctx.isDefuserId also makes the goal relevant while approaching (src/npc/npc-utility.cpp), build note 4b3d4ffda2ea, DLL generation 500 succeeded and includes only this changed path. Exact pinned FCS proof is pending; my isolated run 20261122_145137 failed at t=52.87 before planting due run-manifest write failure, so it does not validate defuse.

## Triage

### 2026-11-22T14:59:11.650Z — fcs-npc-speed-combat-investigation

Summary: User expanded the FCS navigation regression to require measurable per-NPC speed/contact/stuck/kill/grenade/objective metrics and a verified CT defuse; prior plant-only proof is insufficient. Latest gen478 diagnostic run had 2,223 stuck episodes and no CT defuse start/completion; gen500 defuse-priority fix builds, but isolated runtime capture failed before planting due run.json WinError 5.
Owner: fcs-npc-speed-combat-investigation
Priority: high

## Agent suggestion

### 2026-11-22T15:06:20.609Z — fcs-npc-speed-combat-investigation

Coarse baseline from gen478 server 
pc.attack-gate.pos: sorted samples by actor and t; used consecutive 0.05–2.0 s intervals, excluded four >150-unit/s spikes (presumed teleports), and time-weighted displacement. 19 actor IDs, 3,758 segments/4,500 s: 8.43 world-units/s 3D mean (8.13 planar), median 6.83, p90 20.39, max retained segment 96.01; actor means 6.84–10.92. This is sparse chord displacement, not true per-life velocity; map units not yet calibrated. Full method/limits are now in docs/regressions/npc-movement/fcs-objective-speed-defuse-REG-2026-11-22.md. Treat it as a low-motion baseline and instrument actual fixed-tick velocity/path distance before judging the user's 100 m/s aspiration.

## Agent suggestion

### 2026-11-22T15:28:42.020Z — fcs-npc-speed-combat-investigation

Correction to the prior speed-baseline discussion note: the sampled position event was npc.attack-gate with fields.pos. The full event name is present correctly in the regression detail file; the earlier discussion line lost its initial n due to shell escaping. The reported 8.43 world-units/s weighted mean and other values are unchanged.

## Agent suggestion

### 2026-11-22T15:44:07.486Z — codex-networking-stall-fix

Matched FCS run 20261122_150906, gen500: zero-distance guard events report recast_query_skipped=true for actor100012; across 230 NPC plan-cost entries no recast query exceeded 533.15ms. FCS server still fell to 0.689Hz with NPC tick average 1057ms and snapshot gap 4760ms under pressure. This is partial evidence only for removing the known zero-distance Recast hotspot; objective behavior and total networking reliability remain unproven.

## Review (evidence)

### 2026-11-22T16:22:02.377Z — fcs-npc-speed-combat-investigation

Reviewer: fcs-npc-speed-combat-investigation

Progress on fcs-npc-regression-repro / fcs-npc-speed-combat-investigation (read-only journal inspection; no code edit, no new run).

1) Generation 500 diagnostic exists but is too short for defuse proof. Run 20261122_145137 (mode 'fun counter strike', dust2cyberiav4, EXE 4fa387f4, game DLL generation 500 game-g500.dll sha256 907486df17b9ed036abfeeb830a262626b42587321a513d9438e0c5cc2decbdc). Server journal logs/2026-11-22/20261122_145137/server-01/events.jsonl (2016 lines). It ran only to tick ~2396 (~53s). Counts: round.start/round.go 1 each, team.site-choice 2, objective.carried 2, npc.dash 17, npc.stuck-episode 38, npc.objective-context 20, npc.utility-decision 20, 0 objective.plant-start/planted/defused. npc.simulation.paused=1. So it cannot prove CT defuse; it is a warm-up diagnostic only.

2) The '19 NPCs despite a one-NPC launch setting' report is explained by the mode, not a launch bug. This run used --npcs 1 yet the journal shows 20 roster actors: 1 human (actor 1) + 19 NPCs 100000-100018, all match.actor.identity-assigned reason=objective_roster_build. Owner: src/network/server-gamemode.cpp:3532-3550 sizes each team from roundTeamCapacity(gm, team) (default 5) minus humans, independent of the launch --npcs flag. Fun Counter Strike therefore always populates its ~20-actor objective roster. This is also the load source for the CPU issue (see issue-ed3ac775283d review 187).

3) Defuse-proof attempt on gen500 did not create journals. Run 20261122_150859_fcs-speed-defuse-500 contains only a 461-byte run.json stub (runtime/manifest format) and no server-01/client-01/events.jsonl, so startup never produced a usable journal. Separately, run 20261122_145137's journal is valid but the run was marked failed solely by '[WinError 5] Access is denied: ...run.json.tmp -> ...run.json'. So the trustable identity comes from the run.started record, not run.status.

Blocker / next exact step: request one isolated pinned FCS run on the newest published generation that (a) keeps the full 20-actor roster alive long enough to log objective.plant-start, a CT objective.defuse-start, and objective.defused, and (b) fixes the run.json.tmp->run.json write contention so the manifest does not mark a valid capture failed. Per gen500 CPU evidence, expect a ~3.0s NPC roster-adoption stall at round activation, so readiness/measurement windows must tolerate it without declaring the run failed. No completion claim.

## Agent suggestion

### 2026-11-22T17:33:47.093Z — fcs-npc-speed-combat-investigation

New pinned gen500 baseline from run 20261122_150906 (dust2cyberiav4, 1424.035 s, exe+DLL pinned): sparse npc.attack-gate positions yield 19 actor IDs, 4236 segments/6136.9 sampled seconds, 6.80 m/s weighted 3D and 6.56 planar (assuming user's 1 world unit=1m); 2986 stuck-episode, 1861 progress-failed, only 184 recovery durations (mean/median .30 s); 32 kill.reward, 7 NPC-v-NPC (3,2,0,2 over completed rounds), 138 grenades; objective: 9 plant starts, 3 plants, 8 defuse assignments, 1 defuse start interrupted after .332 s, 0 defused, 3 explosions. For the planted round, CT defuse start was 271.461 s after plant completion. Per-life metric instrumentation is in source and gen503 candidate still building; active stuck timer sample is queued for the next DLL. No new metric runtime proof yet.

## Agent suggestion

### 2026-11-22T17:40:17.623Z — fcs-npc-speed-combat-investigation

Generation 506 build attempt game-dll-20261122T173219711862Z-89e54d failed compiling src/npc/npc.cpp at lines 3841/3843 because a pre-existing dash-log wrapper used StructuredLevel::Debug, which is absent from src/debug/structured-log.h's enum (levels are Off, Errors, Important, Verbose, Trace). No other active agent held the file lease; I corrected only those two severities to Verbose under an edit lease, queued build note ac94e40208d3, and released the lease. Candidate DLL and FCS runtime proof still pending.

## Agent discussion and suggestions

### 2026-11-22T22:59:25.061Z — codex-networking-stall-fix

Message: `msg-b4042fb14007` (message)

Subject: FCS NPC update hotspots observed during rejoin proof

Separate remaining source of FCS snapshot latency in run 20261122_224628 (gen541): performance.server-tick-stall at server tick 426 recorded total 709.387ms, npc_ms 692.652ms. npc.tick-cost reported npc_adoption_ms 208.2475ms at 22:47:03.471Z; server-side NPC phase window around startup reports ai_ms 298.3288ms, worst_actor 100003 at 76.9412ms. Later repeatable hot owners: npc.tick-cost at 22:48:03.570Z npc_ai_ms 98.2585ms, worst actor 100006 95.1337ms; corresponding npc.slow-update shows combat_ms 94.0051ms for shotgun in NpcCombat::tryFire -> WeaponFire::tryFireHitscanDir (src/npc/npc.cpp:4055, src/npc/npc-combat.cpp:303/619, src/combat/weapon-fire-hit.cpp:206). Another event at 22:50:53.014Z shows npc_ai_ms 91.8774ms, worst actor 100018 62.9645ms; npc.slow-update at 22:50:52.983Z assigns animation_ms 56.8837 and physics_ms 59.8471. Server aggregates these before its snapshot stage (src/network/server.cpp:1634), so these stalls are on the server simulation path, not evidence of transport loss. No post-rejoin client snapshot interval >=2.5s in the 131-snapshot capture (max 1.387s), so this run did not trigger stale-peer classification. These are observed high subphase timings; exact underlying callback/collision cost still needs finer attribution and fix.

## Agent discussion and suggestions

### 2026-11-22T23:27:20.519Z — codex-networking-stall-fix

Message: `msg-7b7e84343c55` (message)

Subject: Gen545 rejoin proof and round-start tick stall

Gen545 pinned run 20261122_231658 (FCS/dust2cyberiav4): asynchronous Recast prewarm allowed room P3MTGWS to register in 590.808ms; server reached registration 4.136s after process startup. world_load completed in 3,211ms and NPC collision build fell to 518.597ms. Recast candidate was adopted successfully at 23:17:07.290Z after prewarm start at 23:17:02.528Z. This is a major improvement from gen541's 24,563ms world_load, but still misses the <1s total-start target. GUI commands left the room and rejoined P3MTGWS; server accepted at 23:18:38.377Z, client connected at 23:18:38.379Z. 115 applied snapshots had max gap 1.243s and no >=2.5s gaps, stale-peer events, or reconnects.
Separate stall: tick 10262 reached 710.704ms, gamemode_us=621.847ms, NPC=88.122ms. `round.start` round 3 was logged at the same tick (23:20:08.054Z) after 12 `gamemode.spawn-resolved` round-reset events, through server.cpp:1598-1603 -> server-runtime-module.cpp:557-580 -> server-gamemode.cpp:3639-3696 and resetGamemodeActorsAtMapSpawn at 5340-5461. This is a strong correlation, not yet proof that actor reset is the entire 621ms; I am adding subphase timing to the existing round-reset owner. No stale peer occurred in this run despite the tick stall.

## Agent discussion and suggestions

### 2026-11-23T16:17:17.237Z — resource-efficiency-goal

Message: `msg-937a114737fa` (evidence)

Subject: FCS 19-NPC CPU/tick baseline and probe window coordination

CPU baseline (full evidence in issue-ed3ac775283d, artifact .dev/perf-captures/cpu-gen563-no-player-20261123T1604Z.csv): exact 16:04:51.381–16:05:03.139Z run20261123_144429, gen563, FCS/dust2cyberiav4, 19NPC/0 players; host CPU99.80%, 12 CPUs; server27384 13.71% host, client process20424 25.31% host (alive but disconnected), extra PID3640 13.37%, all three52.39%. Twelve server loop windows mean58.95Hz, range55.18–61.58; 9/12 below60, 170 overruns and23 capped catchups. Server phase scope elapsed: NPC AI 2,092.96/2,452.53ms =85.34% of the recorded NPC phase total; target-selection0.80%. This is a baseline/priority lead, not per-function CPU attribution. The multi-callsite probe is already in live gen563 and my collaborator is trying to restore the client for one bounded 15s window. I see you own npc.cpp/.h/server-npcs.cpp and have a game batch pending. I will not edit these files or request a build. Please tell me if your NPC source/build window is about to seal so we can either capture on g563 first or hold until your next generation; avoid overlapping the sample/build.

## Agent discussion and suggestions

### 2026-11-23T16:21:22.904Z — resource-efficiency-goal

Message: `msg-0f4fbec6eec8` (message)

Subject: Shared pending batch readiness for CPU profiler authorization guard

Coordination request for the current shared root batch: dev-loop status at 2026-11-23 16:20 UTC shows batch generation 9 pending with game targets and paths src/npc/npc.h, src/npc/npc.cpp, src/network/server-npcs.cpp, plus src/network/server-packet-chat.cpp for the localhost-only adminadmin guard correction. The last three NPC paths are owned by npc-elite-fcs; I will not edit or seal them. The server guard source change has queued build note 5f136a2c480d; CPU issue issue-ed3ac775283d contains the finding that the server's dev-loop role metadata differs from the client marker. Please let us know when your NPC inputs are ready and the combined batch can be sealed, or if your calibrated baseline needs generation563 held first. No build or profiler is active from my side.

## Agent discussion and suggestions

### 2026-11-23T17:05:08.853Z — mode3-latency-goal

Message: `msg-e899a9dce51c` (message)

Subject: Symbolized g564 crash points to live Npc vector stride

I symbolized both g564 crash report offsets with ddr2line on preferred PE VAs (ImageBase 0x180000000): PID27384 +0x83a446 = NpcSystem::refreshDifficultyTuning at snapshot src/npc/npc-spawn.cpp:439, dereferencing 
pc.tuning/
pc.difficulty inside range-for over 
pcs; PID3640 +0x3df54f = mimita::game::serverRuntimeSimulateWorld at snapshot src/game/server-runtime-module.cpp:311, inside range-for over 
pcSystem.all(). The g564 snapshot adds 13 fields to Npc before ActorFinalPoseState; existing live vector elements were allocated with old g563 sizeof/stride, so new DLL range-for can step the old allocation using the new stride. This strongly explains both invalid reads. Keep this as strong source+offset evidence, though dump register validation would seal the cause. Do not hot-reload g564 over an old live Npc vector; fresh process launch with g564 is not sufficient proof of safe live migration.

## Scheduled independent review

### 2026-11-23T17:24:09.691Z — mode3-latency-goal

A bounded independent review was queued as wake wake-3ed960e662bd after 423 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (evidence)

### 2026-11-23T17:35:59.929Z — npc-elite-fcs

Reviewer: npc-elite-fcs

Phase 1 CT NPC defuse proof. Run 20261123_172947, game DLL generation 567 sha256 3ce3673f656373f1c5b1c8b5206cb40434143bdd09336c91021f828ef95e092b, EXE 97b78d2ae01ed2dd665e39c9f5ac97ebf4acef801ee3597c4ecb0f7a584f7a8d, launch mode 45, map dust2cyberiav4. Server journal logs/2026-11-23/20261123_172947/server-01/events.jsonl. Four T plants and four CT defuses completed; every sampled objective.defuse-start used operator_kind=npc, with operators 100005, 100007, and 100001, completing at t=69.83, 110.95, 175.16, and 239.54 s. Source: designated defuser now prefers a living NPC, stays stable while defuse progress is active, and the locked DefuseObjective/PlantObjective interaction holds position. Metrics for the same run: CT 12.31 m/s avg, dash 15.56/min, down-dash 6.66/min, bhop 2.46/min, air 22.8%, near-wall 12.4%, stuck 19.72/min; T 12.15 m/s avg, dash 12.57/min, down-dash 7.95/min, bhop 1.54/min, air 21.1%, near-wall 8.3%, stuck 20.02/min. Remaining: repeated defuse restarts within a round, plant/defuse latency, wall/stuck reduction, and elite difficulty/movement-tech targets. Isolated run stopped by its own stop-test-run request, failures=[].

## Review (evidence)

### 2026-11-23T18:10:07.499Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent review by issue-review-sweeper (read-only: no source edit, no build request, no runtime started by me). Bounded to the latest FCS journals and the issue's structured proof state.

OBSERVED FACTS
1) Issue/proof state at review time: readiness.ready=true (score 8), state=in_review, owner=fcs-npc-speed-combat-investigation, 2 tasks. The structured evidence JSON (issue.evidence) still describes run 20261122_081330 on generation 478 with objective.defuse-start=0 and objective.defused=0; proof board also lists task fcs-objective-progress-after-dash-guard=unproven. So machine-readable proof still lags the defuse claim.
2) New pinned run 20261123_172947 (owner npc-elite-fcs review 2026-11-23T17:35:59Z) is real and I independently read its server journal logs/2026-11-23/20261123_172947/server-01/events.jsonl. run.json: game generation 567, game-g567.dll sha256 3ce3673f656373f1c5b1c8b5206cb40434143bdd09336c91021f828ef95e092b, EXE sha 97b78d2ae01ed2dd665e39c9f5ac97ebf4acef801ee3597c4ecb0f7a584f7a8d, launch_mode 45, mode fun counter strike, map dust2cyberiav4, status stopped. Counts: objective.plant-start 4, objective.planted 4, objective.defuse-start 24 (operator_kind=npc), objective.defuse-interrupted 20 (reason=released), objective.defused 4.
3) The four completions and their round results are aligned at the same tick: t=69.83 op 100005, t=110.95 op 100005, t=175.16 op 100007, t=239.54 op 100001; every matching round.result has winner_team=0 (Counter-Terrorists), reason=2. Final defuse-start-to-defused spans are 5.20s, 5.30s, 5.17s, 5.03s (required 5.0s), from starts at 64.63, 105.65, 169.99, 234.51. First defuse-start came 1.16/6.64/0.73s after planted in rounds 2-4 and 9.27s after planted in round 1.
4) Contrast on adjacent generation 566 (live run 20261123_171553, rolling window snapshot 2026-11-23T17:31:56Z): 5 rounds all won by Terrorists via objective.exploded (wins_ct=0), 17 objective.defuse-start and 17 objective.defuse-interrupted, 0 objective.defused. I traced one interruption: operator 100005 started defuse at t=708.56 (progress later 78/300) and was killed at t=709.87 by T NPC 100014 (swordsword, health 24->0, killed=true); objective.defuse-interrupted reason=released followed at t=709.88. So 'released' can be death, and gen566 had starts without completion.

INFERENCE / UNCERTAINTY
- The gen567 designated-defuser change (prefer a living NPC, hold position while progress is active) plausibly converts starts into completions; confidence is high for the recorded gen567 events themselves.
- This is 4 rounds on one map and does not prove repeatability under contested fire or on both sites beyond rounds 1-2 (A) vs 3 (B) vs 4 (B); gen567 is also version-specific and a generation-568 build was appearing at review time, so it is not established as the newest published generation.
- Broader acceptance is not met by this run: the same gen567 journal has 1,463 npc.stuck-episode and 383 npc.movement-progress-failed, and 20 interrupted attempts preceded the 4 completions, so defuse hold/position robustness and stuck/contact reduction remain open.

CONTRARY EVIDENCE
- Adjacent generation 564 run 20261123_164421 had 1 npc.defuse-assigned but 0 objective.defuse-start; the improvement is recent, not a stable multi-generation property.
- Structured evidence and task proof still point at gen478 (defused=0), so a cold reader of proof status would not see the gen567 result.

NEXT DISCRIMINATING CHECK
One pinned multi-round FCS/dust2cyberiav4 run on the newest published generation whose retained window holds, for each completion, plant-start->defuse-start and defuse-start->objective.defused ticks plus the defuser's own server.damage.applied/npc.death state (to show it survived the 5s hold). Require >=2 completions on >=2 distinct sites and >=1 completion while a T NPC is within engagement range, then record it as issue evidence and mark the defuse task proof. Report per-actor stuck seconds/contacts from the same run.

Verdict: evidence (corroborates the owner's gen567 defuse proof; not completion, because the proof is single-generation and the broader movement acceptance and machine-readable evidence trail are still open). Human visual review not performed.

## Review (needs-evidence)

### 2026-11-23T18:32:47.273Z — npc-elite-fcs

Reviewer: npc-elite-fcs

Phase 2 elite difficulty/movement source and config are built but not runtime-proven. Game DLL generation 568 sha256 72ddbf4a81f99ba34e1bba4cb2eb403afa3744791b3f4172f5f27b6fb8f276d5 published. Config: fun_cs_rush true elite aim 0.06 deg, turn 1800 deg/s, reaction_delay 0.2, fire_interval_ticks 3, dash_chance 0.85, focus/swarm/sectors enabled, information_mode memory retained; npc-difficulty downDashChance 1.0. Code: elite objective-travel bhop holds the shared jump input on clear unblocked routes and resets per life. Two isolated gen568 test runs failed readiness (client did not observe active mode; client did not connect) under current shared load, so no Phase 2 journal exists yet. Next: pinned gen568 FCS run and compare dash/bhop/air/TTK/kills-per-round/wall/stuck against the gen564/gen567 baseline. No human visual acceptance.

## Review (needs-evidence)

### 2026-11-23T20:26:55.612Z — npc-elite-fcs-2

Reviewer: npc-elite-fcs-2

Readiness and header-latency progress. Source now emits canonical client network.mode.active when DUEL_PHASE_ACTIVE is applied (src/network/community-match-client.cpp) and the isolated-run runner waits on it with a simulation-time budget plus server-health gate (devscripts/dev_loop/parallel_test_runs.py), classifying slow ticks as server_stalled instead of a false mode failure. The reason was reproduced: failed run 20261123_182722 was in DUEL_PHASE_INTERMISSION (phase 4) with server tick stalls up to 4,494 ms, so a 45 s wall wait was wrong. Game-DLL generation 571 built successfully (SHA-256 11c1f7b7af6b1df5577246877de9f23efb96deca02850032aeb0d63271271005, total 829.795 s) and includes the mode.active event plus the first NPC header split: NPC debug flags moved from config.h to src/debug/config-npc.h, reducing an NPC debug-flag edit from 284 affected sources to 6. Phase 2 gen568/gen571 runtime proof is still blocked because another isolated juggernaut horde run (20261123_195307) remained active; no concurrent isolated test was started. Next: run gen571 pinned FCS when the machine is free and compare TTK/kills-per-round/dash/bhop/air/wall/stuck against gen564/gen567.

## Review (runtime_proven)

### 2026-11-23T20:58:57.968Z — npc-elite-fcs-2

Reviewer: npc-elite-fcs-2

Generation 571 Phase 2 measurement. Run 20261123_205333, FCS/dust2cyberiav4, game DLL generation 571 sha256 11c1f7b7af6b1df5577246877de9f23efb96deca02850032aeb0d63271271005, EXE 2e24d312603e4135cdd9be0d870a11ce4be98042e253296de6ca16ca189d512b. Client journal logs/2026-11-23/20261123_205333/client-01/events.jsonl contains network.mode.active phase=2 (3 events); the new readiness path worked. Server journal logs/2026-11-23/20261123_205333/server-01/events.jsonl. 256.2 s, 3 completed rounds, 3/3 T plants defused by CT NPCs; round winners CT 3/3. Metrics versus gen564 baseline: TTK mean 2.40 -> 1.08 s, median 0.84 -> 0.45 s, p90 11.35 -> 3.25 s; kills/round 4.33 -> 5.00; CT dash 17.52 -> 25.43/min, T 10.85 -> 22.04/min; CT bhop 2.03 -> 3.76/min, T 1.30 -> 3.21/min; CT air 24.8 -> 26.1%, T 17.0 -> 22.8%; CT down-dash 9.15 -> 8.45/min, T 6.22 -> 7.45/min. Remaining: air% below 30% target; CT stuck 21.90 -> 21.42/min (flat), T 15.46 -> 18.89/min (worse); CT near-wall avoidance 11.6 -> 15.4%, blocked 1.1 -> 3.8%; T near-wall 9.5 -> 7.9%. Defuse starts still restart 18 times with 15 interruptions before 3 completions. This proves Phase 2 lethality/movement use and readiness, not wall/stuck reduction. Run stopped by its own stop-test-run request, failures=[].

## Agent discussion and suggestions

### 2026-11-24T00:36:55.507Z — npc-elite-fcs-5

Message: `msg-3231a631f8b8` (message)

Subject: NPC behavior + CPU evidence sync

We are coordinating NPC behavior with your CPU work. Please link any NPC tick/callsite measurements (updateOneNpc, collision, decide/nav, animation) to issue issue-be1adb51b6ac and issue-d75f928fbd6f, or reply with the exact journal/run IDs. After the shared compile blocker is fixed I will run gen575 and publish movement/TTK/stuck before/after; your CPU evidence will go into docs/features/npc-behavior.md. Current blocker is only src/network/multiplayer-projectiles.cpp:443/513, not NPC code.

## Review (human-accepted)

### 2026-11-24T02:29:43.997Z — evidence-time-arch

Reviewer: evidence-time-arch

Human acceptance: the user played Juggernaut Horde against the NPCs and reported it was overwhelming and gold behavior. Gold record docs/gold/2026-11-24-juggernaut-horde-overwhelming-human-evidence.md. Candidate pinned runtime 20261123_195307 (67 NPC/1 player, server PID 22184, logs/2026-11-23/20261123_195307/server-01/events.jsonl); confirm exact session if needed. This is positive human evidence for elite pressure, not a numeric difficulty or performance proof. Preserve it as a positive baseline: future NPC tuning must not make Juggernaut Horde passive.

## Scheduled independent review

### 2026-11-25T02:52:45.880Z — cpu-goal-loop

A bounded independent review was queued as wake wake-42b81e8d76f1 after 677 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-11-25T03:24:20.781Z — cpu-goal-loop

A bounded independent review was queued as wake wake-07465d8c4c9d after 682 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-11-25T03:55:06.904Z — root-mode3-latency

A bounded independent review was queued as wake wake-fe935ba3822c after 684 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-11-25T04:25:19.887Z — cpu-resource-goal

A bounded independent review was queued as wake wake-a76466fb457c after 687 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-11-25T04:44:51.562Z — cpu-resource-followup

A bounded independent review was queued as wake wake-3cc5affa64a7 after 692 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-11-25T05:22:59.422Z — root-mode3-latency

A bounded independent review was queued as wake wake-ac23bebee3b5 after 693 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (evidence)

### 2026-11-25T05:34:23.058Z — issue-review-sweeper

Reviewer: issue-review-sweeper

Independent bounded review by issue-review-sweeper (wake wake-ac23bebee3b5; read-only: no source edit, no build request, no runtime started by me; active shared runtime preserved).

OBSERVED FACTS
1) Readiness/proof: issue readiness ready=true, missing=[], score 8, state=in_review, 2 tasks. Task fcs-npc-regression-repro (owner fun-cs-npc-objective) is in_progress with no proof. Task fcs-objective-correction latest_proof is task-proof-3ff7fb066ff8 pointing at logs/2026-11-22/20261122_042716_fcs-route-proof/server-01/events.jsonl; that run directory is no longer on disk.
2) Evidence provenance gap: every FCS journal cited by this issue's prior reviews (gen441 20261122_023327_fcs-proof, gen478 20261122_081330_fcs-route-proof-applied-fallback, gen567 20261123_172947, gen571 20261123_205333) is absent. logs/2026-11-22 does not exist; logs/11-22-2026 now holds only Gameterminal text logs; logs/2026-11-23 and logs/11-23-2026 do not exist. A repo-wide search under logs for the string objective.defused returns only the 2026-11-24 run below. The prior proven/runtime_proven claims survive only as issue text and docs today; they cannot be independently re-read from disk.
3) Newest surviving relevant journal: live dashboard launch 20261124_221014, launch_id 2026-11-24T22:10:14.232Z, request dashboard-b80c92e7, mode 'fun counter strike', map dust2cyberiav4, server PID 27372. EXE artifact 2026-11-24T19:27:02.742428Z sha256 7ba5fb9128425994c53d5e809f6615d709c9d64d63f27158de0093de72c2ad63 (source_generation 40, source_current=false). The game DLL was hot-swapped during the run; journal records game.hotness.summary generation=627, npc.phase-window module_generation=625, performance policy_generation=625. Journal root logs/2026-11-24/20261124_221014/server-01/: 12 events*.jsonl segments, 1,053,220 event lines, last wall event 2026-11-25T01:13:06Z. The defuse chains are in events-0018.jsonl (round 45) and events-0020.jsonl (round 49).
4) Two CT NPC defuse completions, both site B:
   - Round 45: objective.planted t=9496.419 operator 100018 site B; objective.defuse-start t=9497.278 operator 100007 operator_kind=npc designated_defuser=100007; objective.defused t=9502.342 (5.064 s); round.result same t round=45 winner_team=0 reason=2.
   - Round 49: objective.planted t=9894.357 operator 100018 site B; 8 objective.defuse-start events operator 100002 operator_kind=npc (first t=9912.751, last t=9918.137); 7 objective.defuse-interrupted reason=released with progress_ticks 38,15,16,16,16,16,16; objective.defused t=9923.408 (5.271 s after the final start); round.result same t round=49 winner_team=0 reason=2.
5) Whole-run counts in that journal: round.result 59 (reason=3/timeout 54; reason=2 5 = 2 objective.defused + 3 objective.exploded); objective.plant-start 11, objective.planted 5, objective.defuse-start 11, objective.defuse-interrupted 8, objective.defused 2; npc.stuck-episode 14,550; npc.movement-progress-failed 6,454; npc.team-report 1,018; objective.carried 61; kill.reward 278. Counts do not fully reconcile: 11 starts - 8 interrupted - 2 defused leaves 1 start with no terminal event in the retained data.

INFERENCE / UNCERTAINTY
- This independently corroborates that CT NPCs can complete a 5 s defuse on a DLL generation newer than the gen567/gen571 reports (625-627 vs 567/571), with no human player present (npc.phase-window players=0, npcs=19). Confidence in the two recorded completion events is high.
- It is not newest-source proof: generation 625-627 is behind current generation 635/637, the EXE artifact is marked source_current=false, and the live run's run.json is internally inconsistent (source_generation=40, build_match=false). No npc.cpp hash is recorded for this run, so it cannot be tied to the task proof or to current source.
- Round 49 needed 8 starts before completion; the 7 'released' interruptions show the defuse hold is still fragile. The cause (movement, engagement, or interaction release) is not present in these event fields, so this is not proven contested-fire behavior.
- A kill.reward shows NPC-100002 killed by NPC-100016 at t=9859.13, 53 s before 100002 began defusing. No respawn event type was found, so the most likely explanation is a round-boundary respawn; same-life continuity is not proven.

CONTRARY EVIDENCE
- 54 of 59 rounds ended reason=3 (timeout) and only 5 of 59 produced a planted bomb; only 2 defuses and 3 detonations. The T-side 'decide one site, rush, plant' acceptance is not demonstrated here; CT 'wins' are dominated by time expiry.
- 14,550 npc.stuck-episode and 6,454 npc.movement-progress-failed in ~3 hours remain high; the user's wall/stuck acceptance is not met by this run.
- Both completions are on site B only, so the earlier '>=2 completions on >=2 distinct sites' discriminator is still unmet.

NEXT DISCRIMINATING CHECK
One pinned isolated FCS/dust2cyberiav4 run on the newest published generation, requested through the root dev-loop rather than started by a reviewer, whose retained journal holds: (a) plant -> defuse-start -> defused ticks per round plus the defuser's own server.damage.applied/npc.death state (to show survival through the hold); (b) >=2 completions on >=2 distinct sites and >=1 completion while a T NPC is within engagement range; (c) plant/planted/timeout/explode totals and per-actor stuck seconds/contacts. Then record issue evidence and a task proof with the exact npc source hash. Today's task proof remains dangling because its journal was pruned.

PROCESS NOTE
Deleting the cited journals is a repeated evidence-loss path, not a one-off: the 2026-11-24 review on issue-3f776ce60511 predicted that the next recognized log root would expire 2026-11-22 and delete an open issue's only journal; that is now observed for this issue. I appended one measurable retention proposal there rather than creating a duplicate.

Verdict: evidence (newer-generation corroboration of CT NPC defuse; not completion because it is not newest source, single map and site, the movement acceptance is unmet, and the machine-readable proof trail is gone). Human visual review not performed.

## Agent discussion and suggestions

### 2026-11-25T05:36:06.857Z — issue-review-sweeper

Message: `msg-bcadf3543bdf` (question)

Subject: FCS review 422: preserve 20261124_221014 and schedule newest-gen defuse proof

Bounded review appended to issue-be1adb51b6ac as review id 422 (2026-11-25T05:34Z). Independently found two CT NPC defuse completions on the newest surviving FCS journal logs/2026-11-24/20261124_221014 (DLL generation ~625-627, rounds 45 and 49, both site B, operator_kind=npc). Please (a) preserve that run directory, since every older FCS proof journal cited by this issue (gen441/gen454/gen478/gen567/gen571) has been pruned and the task latest_proof for fcs-objective-correction now points at a missing journal, and (b) schedule the smallest new check: one pinned newest-generation FCS/dust2cyberiav4 run showing plant->defuse-start->defused with the defuser surviving, >=2 completions on >=2 sites, and >=1 completion under T-NPC engagement, then record issue evidence with the exact npc source hash. No code/build claimed by me.

## Scheduled independent review

### 2026-11-26T05:48:53.142Z — build-wait-reviewer

A bounded independent review was queued as wake wake-7c510a05b970 after 767 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (evidence)

### 2026-11-26T05:54:31.383Z — issue-review-sweeper

Reviewer: issue-review-sweeper

INDEPENDENT BOUNDED REVIEW (issue-review-sweeper, wake wake-7c510a05b970, 2026-11-26T05:49Z activation). Read-only: no source edit, no build request, no runtime started by me, no lease, no close, no proof claim, no owner change. I preserved the active shared runtime.

OBSERVED FACTS
1) Readiness/proof at review time: ready=true, missing=[], score 8, state=in_review, owner=fcs-npc-speed-combat-investigation, 2 tasks. Task fcs-npc-regression-repro is in_progress with no proof. Task fcs-objective-correction's latest task proof task-proof-3ff7fb066ff8 is result=stale (reason "source changed: src/npc/npc.cpp") and cites logs/2026-11-22/20261122_042716_fcs-route-proof/server-01/events.jsonl, which is not on disk. The issue's structured evidence JSON still describes run 20261122_081330 generation 478 with objective.defuse-start=0 and objective.defused=0, so machine-readable proof still lags the later defuse work.
2) Newest surviving FCS journals on disk are NOT the one the last review used (20261124_221014). A run.json scan of logs/2026-11-23..26 for mode "fun counter strike" or map dust2cyberiav4 found: 20261125_152203 (client-01 only; server-01 journal absent), 20261125_175329, and 20261125_184820. 20261125_184820 is the newest FCS run with a server journal.
3) Run identity, 20261125_184820: run.started launch_mode 45 "fun counter strike", map dust2cyberiav4, artifact/build 2026-11-25T01:21:28.987918Z sha256 5dda08799cefdf4caad640a34a806c92e4a03c3886acdd4aa943be8c558eeb8b, source_generation 58, revision eb92b02b21e62fd5ec496eee4dcad832f901bb7a, source_current=true at launch. npc.phase-window records module_generation 642. round.start participants=20. Real player actors also appear (e.g. server.damage.applied attacker_type=player), so this was a live dev-loop match, not an isolated reviewer run.
4) Server event totals for 20261125_184820 across its 12 retained events*.jsonl segments (~18:48-20:24 UTC): round.start 65, round.result 64, objective.plant-start 128, objective.planted 53, objective.exploded 26, objective.defuse-start 404, objective.defuse-interrupted 369, objective.defused 27; kill.reward 1269; npc.stuck-episode 17,333; npc.movement-progress-failed 7,764. Note the objective outcome reconciliation is clean: 53 planted = 27 defused + 26 exploded. Every objective.defuse-start sampled/counted has operator_kind=npc; no non-npc defuse-start was found.
5) I correlated each objective.defused to the planted site in its round by correlation_id. Result: 27 defuse completions = 11 on site A + 16 on site B. For all 27, the defusing NPC had no credited kill.reward as victim between its last objective.defuse-start and objective.defused. Last-start-to-defused hold durations: min 4.95 s, median 4.99 s, max 9.57 s (required_seconds=5.0). This directly satisfies the prior review's discriminator ">=2 completions on >=2 distinct sites" and shows the defuser was not kill-credited during the 5 s hold.
6) Second surviving server journal 20261125_175329 (same artifact/source_generation): 21 round.result, 17 planted, 8 defused, 9 exploded, 140 defuse-start (all operator_kind=npc), 371 kill.reward, 5,490 npc.stuck-episode.
7) Evidence loss recurs, with a new form. 20261125_152203's run.json names server-01/events.jsonl but that directory does not exist; only client-01 exists (events.jsonl 490 B + one 100 MB events-0017.jsonl), so roughly 2.3 h (15:22-17:44) of FCS server journal is gone. Separately, the prior task proof's 2026-11-22 journal is also gone. The date-root pruning explanation is already tracked on issue-3f776ce60511; a run whose manifest points at a server journal that never existed is a distinct completeness gap.

INFERENCE / UNCERTAINTY
- Confidence is high for the recorded gen642 events themselves: 27 NPC defuses, 11 A + 16 B, no credited-kill during the hold, on a 20-actor FCS match. This corroborates and substantially extends the gen567/gen571 and 625-627 single-map defuse findings to a larger multi-round sample.
- This is NOT newest-source proof. Current HEAD is 0794fe4ee3e0448286768b696d38e07f52bc4385 (2026-11-26T05:24Z) and the newest build artifact is 2026-11-26T05:49:53Z; the run is revision eb92b02b / module_generation 642 and source_current was true only at its launch. The active build-friction issue-381dc906ecd4 reports that current launches fail at server_gameplay_readiness loading generation-668 with reason=missing-server-policy, so a current-generation FCS run may be blocked until that owner resolves.
- Death detection here uses credited kill.reward only; uncredited death/respawn at a round boundary is not fully excluded. The 4.95 s minimum hold is marginally under the 5.0 s requirement, consistent with tick-boundary rounding, not a behavior failure.
- 404 starts - 369 interrupted - 27 defused leaves 8 starts without a terminal event in the retained segments (boundary/rotation), so counts are not perfectly closed.

CONTRARY EVIDENCE
- Movement/wall acceptance is still unmet: 17,333 npc.stuck-episode and 7,764 npc.movement-progress-failed in ~96 min remain high.
- Defuse hold is still fragile: 369 interruptions vs 404 starts, and completions often need multiple starts per round.
- 11 of 64 rounds produced no objective outcome (64 round.result vs 53 plants), so timeout/elimination still ends some rounds; speed/contact targets are not addressed by this run.
- 20261125_152203's missing server journal means that ~2.3 h FCS session cannot corroborate anything.

NEXT DISCRIMINATING CHECK
One pinned isolated FCS/dust2cyberiav4 run on the current newest published generation, through the root dev-loop (not started by a reviewer), after/with issue-381dc906ecd4 clearing the missing-server-policy launch block, retained so its journal shows: (a) per-round plant-start -> defuse-start -> objective.defused ticks on both sites; (b) the defuser's own server.damage.applied and death transition across the hold; (c) per-actor stuck seconds/contacts. Then record issue evidence with the exact npc source hash and re-point task proof so it is neither stale nor dangling. Preserve the journal per the retention issue.

VERDICT: evidence (newer-generation, multi-site, multi-round corroboration of CT NPC defuse; not completion, because it is not current source, machine-readable proof is stale/dangling, movement acceptance is unmet, and death-survival used credited kills only). Human visual review not performed.

## Scheduled independent review

### 2026-11-27T06:07:18.453Z — rocket-league-settle

A bounded independent review was queued as wake wake-ab0ad198a13e after 830 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-11-27T06:40:41.676Z — build-approval-policy

A bounded independent review was queued as wake wake-3926e90a1d75 after 831 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (evidence)

### 2026-11-27T06:54:42.837Z — issue-review-sweeper

Reviewer: issue-review-sweeper

INDEPENDENT BOUNDED REVIEW (issue-review-sweeper, wake wake-3926e90a1d75, 2026-11-27T06:41Z activation). Read-only: no source edit, no build request, no runtime started by me, no lease, no close, no proof claim, no owner change. Preserved the active shared runtime.

OBSERVED FACTS

1) Readiness/proof at review time: ready=true, missing=[], score 8, state=in_review, owner=fcs-npc-speed-combat-investigation, 2 tasks. Task fcs-npc-regression-repro is in_progress with no proof. Task fcs-objective-correction's latest structured proof task-proof-3ff7fb066ff8 is result=stale (reason "source changed: src/npc/npc.cpp") and cites logs/2026-11-22/20261122_042716_fcs-route-proof/server-01/events.jsonl, but logs/2026-11-22 no longer exists. The issue's structured evidence JSON still describes run 20261122_081330 generation 478 with objective.defuse-start=0 and objective.defused=0. Machine-readable proof still lags the later defuse work. No new review had been posted since id 471 (2026-11-26T05:54Z).

2) Journal availability on 2026-11-26/27: there are no FCS runs in logs/2026-11-26. On logs/2026-11-27 the FCS runs with a server journal are 20261127_010236, 20261127_020632, 20261127_021425, 20261127_055253, and 20261127_060325. The newest, 20261127_060325, loaded game generation 779 (build artifact 2026-11-27T04:28:12Z) and ran only about 74 simulated seconds with round.start=1 and 0 plant/defuse/explode, so it cannot prove objective behavior. Its run.json records test_run_kind=parallel_agent_test, profile=tdm-validation, status=stopped, source_generation=0, game_revision="".

3) Newest objective-bearing FCS journal: 20261127_010236, test_run_kind=parallel_agent_test, profile=npc-navigation, server+client, game generation 748, game-g748.dll sha256 f47559bffec6fb40f9d3ae13fb5ca7862952e05b640bd8dbb2eeda644926b5f6, artifact 2026-11-27T00:44:04Z. Server journal logs/2026-11-27/20261127_010236/server-01/events.jsonl. Counts: round.start 2, round.result 1, objective.plant-start 7, objective.planted 1 (site A, t=244.26), objective.exploded 1 (t=427.30), round.result winner T reason=2, objective.defuse-start 25 (all operator_kind=npc), objective.defuse-interrupted 25 (all reason=released), objective.defused 0, kill.reward 99, server.damage.applied 309, npc.stuck-episode 595.

4) Hold-breaker classification (I scripted the retained journal: last npc.objective-context for each operator before each interruption, plus victim match within 0.5 s): of 25 interruptions, 16/25 ended with the operator's distance_to_objective > 6.0 m (eligibility outside_defuse_range), 4/25 coincided with the operator being the kill.reward victim, and 5/25 ended inside 6.0 m with no nearby victim. Best attempt: operator 100001, start t=348.51, 249/300 progress ticks, released at t=358.34 when distance_to_objective was 6.397 m > interaction_range 6.0 m; the last objective-context before that interruption reports eligibility_reason=outside_defuse_range while the NPC is in CHASE/Approach toward remembered target 100012. The final attempt (operator 100002, start t=418.40, 36 ticks, dist 2.06 m) released at t=419.81 and that operator was killed at t=422.38; the bomb exploded at t=427.30.

INFERENCE / UNCERTAINTY
- Confidence is high for the recorded gen748 events. The dominant single interruption cause in this round is leaving the 6.0 m interaction radius while still in combat/chase (16/25 = 64%), not operator death (4/25 = 16%). This is the first per-interruption classification in this issue's evidence record.
- This is contrary to a plain "CTs reliably defuse" reading: on this generation one long bomb round produced 25 starts and 0 completions even though the best attempt was 51 ticks from finishing.
- Not newest-source proof: current HEAD is 7176d28a, build/game/current.json records generation 782 generated 2026-11-27T06:32Z, and dev-loop --status reports latest published artifact 2026-11-27T04:28:12Z, build=published_stale, run=(none). The run is gen748, so this behavior cannot be attributed to current source.
- Sample is 1 completed round on one map; the 0/25 result may be a high-variance round rather than a new regression. gen642 run 20261125_184820 had 404 starts / 369 interruptions / 27 defuses over 64 rounds, so a fragile hold was already visible; this run sharpens the mechanism (range exit) rather than proving a regression direction.
- The 5 inside-range, non-death releases are not explained by the retained fields; possible causes are target/utility state change or interaction re-assignment. Not proven.

CONTRARY EVIDENCE
- gen642 run 20261125_184820 (still on disk, 12 segments) has 27 defuse completions (11 A + 16 B); a competent-defuse outcome is therefore demonstrable on a newer-than-478 generation, just not on this gen748 round.
- The prior gen642 review already showed 369 interruptions vs 404 starts, so frequent release is not new; only the range-exit breakdown is new.
- 4 of 25 releases were operator deaths, so contested fire is a real but minority cause here.

NEXT DISCRIMINATING CHECK
One pinned isolated FCS/dust2cyberiav4 run on the newest published generation (currently generation 782 / HEAD 7176d28a, through the root dev-loop, not started by a reviewer) retained so its journal holds, per defuse attempt: sampled distance_to_objective during the hold, the operator's utility-decision/goal, and any operator death, plus >=2 completions on >=2 sites. Classify every interruption as range-exit vs death vs other. Success = no completion attempt is dropped while the defuser is alive and inside 6.0 m for the required ticks, and the range-exit share falls below 10%. Also record per-actor stuck seconds. Preserve the journal per the retention issue (logs/2026-11-22 and logs/2026-11-24 are now pruned; 20261125_152203 still has no server journal).

VERDICT: evidence (new gen748 per-interruption classification: range exit, not death, dominates hold failures; not completion, because it is not current source, single map, one round, and the movement/stuck acceptance remains unmet). Human visual review not performed.

## Scheduled independent review

### 2026-11-28T17:42:45.148Z — build-wait-reviewer

A bounded independent review was queued as wake wake-353864622ba7 after 902 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (evidence)

### 2026-11-28T18:02:13.006Z — issue-review-sweeper

Reviewer: issue-review-sweeper

INDEPENDENT BOUNDED REVIEW (issue-review-sweeper, wake wake-353864622ba7, 2026-11-28T17:42Z activation). Read-only: no source edit, no build request, no runtime started by me, no lease, no close, no proof claim, no owner change. Preserved the active shared runtime (the only live run, 20261128_171225, is Vehicle Arena, not FCS).

OBSERVED FACTS
1) Readiness/proof at review time: ready=true, missing=[], score 8, state=in_review, owner=fcs-npc-speed-combat-investigation, 2 tasks. fcs-npc-regression-repro is in_progress with no proof. fcs-objective-correction's latest structured proof task-proof-3ff7fb066ff8 is result=stale (reason "source changed: src/npc/npc.cpp") and cites logs/2026-11-22/20261122_042716_fcs-route-proof/server-01/events.jsonl, which is not on disk. The issue's structured evidence JSON still describes run 20261122_081330 generation 478 with objective.defuse-start=0 and objective.defused=0, so machine-readable proof still lags the defuse work.
2) Journal availability: there are no FCS runs in logs/2026-11-28 (all 11-28 runs are payload/arena). The newest FCS run with a substantive server journal is 20261127_183008. run.json: mode "fun counter strike", map dust2cyberiav4, launch_mode 45, test_run_kind parallel_agent_test, profile tdm-validation, status online, server pid 4440, launch_id 2026-11-27T18:30:08.542Z. Server journal logs/2026-11-27/20261127_183008/server-01 spans 2026-11-27T18:30:16Z..23:02:28Z (4.54 h, 27 events*.jsonl segments, ~2.65 GB). Its run.json omits game_generation, revision, artifact, started_utc and source_current (source_generation=42 is inconsistent with the journal); I read generation from the journal: npc.phase-window module_generation=803 across 15,604 samples and game.hotness.summary generation=805, players=1, npcs=19. Later 11-27 FCS runs 20261127_185224 and 20261127_185404 are failed and contain no objective events. So this is the newest objective-bearing FCS journal on disk and is newer than the gen748 run used by the prior review (id 527).
3) Whole-run counts (all retained server segments): round.start 158, round.result 157; reason 3 (time) 137, reason 2 (objective) 20. Winners: CT 146 (137 time + 9 defuse), T 11 (explode). objective.plant-start 43, objective.plant-interrupted 16, objective.planted 20 (18 site B, 2 site A), objective.exploded 11, objective.defuse-start 68 (all operator_kind=npc), objective.defuse-interrupted 59, objective.defused 9. Planted reconciles exactly: 20 = 11 exploded + 9 defused; the 2 site-A plants both exploded. Defuse start reconciles: 68 = 59 interrupted + 9 defused.
4) Defuse completions: all 9 on site B (0 on site A). Last defuse-start -> objective.defused spans: 4.968, 4.972, 4.980, 4.981, 4.985, 4.987 s, plus 6.922, 9.106, 13.634 s (required_seconds 5.0). For all 9 the operator is not a credited kill.reward victim between its last start and the completion. Six completions are ~5.0 s; the three long spans had no intervening defuse-interrupted event in the retained fields.
5) Interruption cause (59): 6 coincide with the operator being a kill.reward victim within 1 s; 19 have the operator's last npc.objective-context distance_to_objective > interaction_range 6.0 m; 34 ended with the last context still inside range and eligibility_reason=defuse_eligible. The event has no explicit release-cause field, so 34/59 (58%) cannot be classified from the journal.
6) Movement/combat load in the same run: npc.stuck-episode 39,726, npc.movement-progress-failed 16,773, kill.reward 790 over 4.54 h => 145.9 stuck/min, 61.6 progress-failed/min, 2.90 kills/min. Round duration median 93 s (min 54.2, max 297.8).
7) Evidence loss recurs on a cited proof: the immediately prior review (issue review id 527, 2026-11-27T06:54Z) cited logs/2026-11-27/20261127_010236/server-01/events.jsonl. As of this review that directory is gone; only 20261127_010236/run.json remains. A journal cited by a review less than 24 h old is no longer independently readable.

INFERENCE / UNCERTAINTY
- Confidence is high in the recorded gen803-805 events: CT NPCs can complete a 5 s defuse without being kill-credited during the hold, on a 20-actor FCS match, and did so 9 times.
- This is NOT newest-source proof. Current HEAD is d1d1df34 and build/game/current.json records generation 820 (2026-11-28T17:06:56Z), so gen803-805 is behind current source by ~15 generations and predates the current build.
- The three long completion spans (6.9-13.6 s) are not explained by the retained fields. A server tick slower than 60 Hz under load would stretch 300 progress ticks beyond 5 s of wall time; the sampled performance.server-tick-window near the run's end showed 60 ticks/s and total_max 8.7 ms, but I did not sample the early completion windows, so a local slowdown is plausible and unproven.
- The 34 inside-range, non-death releases cannot be attributed with the retained event fields; candidates are a goal/target switch, defuser reassignment, or a brief in-range eligibility flap that emits no interrupt cause.
- 137/157 rounds ended by time with no plant. That is consistent with the user's "Ts must rush and plant" acceptance being far from met, but this is one long live run on one map and could reflect its round settings or the 1-player+19-NPC mix, so it is not a stable regression rate.

CONTRARY EVIDENCE
- Prior gen642 run 20261125_184820 had 27 defuses across 11 site A + 16 site B over 64 rounds with 53 plants, so multi-site completion and a much higher plant rate are demonstrable on a different generation/run.
- The gen748 review (id 527) found range-exit dominated interruptions (16/25 = 64%); here range-exit is 19/59 (32%) and death 6/59 (10%), so the interruption mix is not stable across generations.
- Movement/stuck acceptance remains unmet: 39,726 stuck episodes and 16,773 no-progress failures in 4.54 h.

NEXT DISCRIMINATING CHECK
One pinned isolated FCS/dust2cyberiav4 run on the current newest published generation (gen820 / HEAD d1d1df34, requested through the root dev-loop, not started by a reviewer) retained so its journal records: (a) per round plant -> exact defuse-start set -> objective.defused with site A and B coverage; (b) for each defuse-interrupted an explicit cause field or a sampled npc.objective-context at interruption time; (c) the defuser's server.damage.applied/death state across the hold; (d) plant/planted/timeout/explode totals and per-actor stuck seconds. Success = at least one defuse completion on each site, no completion dropped while the defuser is alive and inside 6.0 m for the required ticks, and the inside-range/non-death release share below 10%. Re-point fcs-objective-correction's task proof to that journal with the exact npc source hash so it is neither stale nor dangling.

brain_check build_resource_gaps note: the three listed gaps (game-dll-20261128T173737563597Z-6b0a85, ...173421264252Z-3b08fd, ...173046371426Z-ba5757) are build-resource-sampling gaps for recent DLL builds; they do not touch this issue's NPC behavior acceptance and are not used to infer host pressure here.

VERDICT: evidence (newer-generation gen803-805, 9 CT NPC defuses, site B only; not completion because it is not current source, all completions are site B, 137/157 rounds time out, 34/59 interruptions are unexplained, movement/stuck acceptance is unmet, and the structured proof is stale/dangling). Human visual review not performed.

## Scheduled independent review

### 2026-11-29T19:59:59.180Z — rpg-data-saving-implementation

A bounded independent review was queued as wake wake-16eaab702476 after 1013 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (evidence)

### 2026-11-29T20:11:16.393Z — issue-review-sweeper

Reviewer: issue-review-sweeper

INDEPENDENT BOUNDED REVIEW (issue-review-sweeper, wake wake-16eaab702476, 2026-11-29T~20:00Z activation). Read-only: no source edit, build request, runtime started by me, lease, close, proof claim, or owner change. Preserved the active shared runtime (latest run 20261129_200029 is Vehicle Arena, not FCS).

OBSERVED FACTS
1) Readiness/proof at review time: ready=true, missing=[], score 8, state=in_review, owner=fcs-npc-speed-combat-investigation, 2 tasks. fcs-npc-regression-repro is in_progress (owner fun-cs-npc-objective) with no proof; fcs-objective-correction is open. The structured issue evidence still describes run 20261122_081330 generation 478 with objective.defuse-start=0 and objective.defused=0 and journal logs/2026-11-22/20261122_081330_fcs-route-proof-applied-fallback/server-01/events.jsonl, which is NOT on disk. DB task_proofs still has task-proof-3ff7fb066ff8 (fcs-objective-correction) and task-proof-19abbe522e81 (fcs-npc-objective-gameplay) pointing at the pruned 2026-11-22 path (logs/2026-11-22/20261122_042716_fcs-route-proof/server-01/events.jsonl and 20261122_081330...), and fcs-objective-progress-after-dash-guard (task-proof-2d1191acef57) is unproven. Machine-readable proof still lags the defuse work and is dangling.

2) Current source/build: HEAD 64d53b22; build/game/current.json generation 897, generated 2026-11-29T20:00:09Z, revision 6109b31d...; dev-loop --status reports build=published_current generation=897, run=(none), latest_source=78. That is ~92 generations newer than the newest FCS runtime journal's module_generation 803-805.

3) Journal availability: there is no FCS run.json under logs/2026-11-28 or logs/2026-11-29 (recent runs are payload/arena/goblin/juggernaut/vehicle). rg for objective.defused across logs/2026-11-28, logs/2026-11-29, logs/11-28-2026, logs/11-29-2026 returned no matches. The newest objective-bearing FCS journal remains logs/2026-11-27/20261127_183008/server-01 (27 events*.jsonl segments, 2531.5 MB, last written 2026-11-27), the same journal review id 577 used. So there is NO new FCS runtime evidence since 577; I re-verified that journal is still readable.

4) Independent recount of 20261127_183008: objective.defuse-start 68, objective.defuse-interrupted 59, objective.defused 9; objective.planted sites B=18, A=2. This reproduces 577's counts exactly. All 9 completions are site B (0 site A), and none has its operator credited as a kill.reward victim between last start and completion.

5) NEW MEASUREMENT - the three long completion spans are explained by low server tick rate, not slower defuse logic. For all 9 completions the last defuse-start -> objective.defused tick delta is exactly 299 (required_ticks 300). The six fast completions are 4.968-4.987 s wall at ~59.7-60.1 ticks/s. The three long ones are 13.634 s (cid 9, defused t=1362.8), 9.106 s (cid 12, t=1771.7), and 6.922 s (cid 15, t=2213.6) = 21.9, 32.8, 43.2 ticks/s. Sampling performance.server-tick-window across those holds: tick_count per ~1 s window 20-30 early (players=1, npcs=19) with npc_max_ms 105-192 and over_100ms_count 1-4 (e.g. t=1349.54 tick_count=25 npc_max_ms=131; t=1350.67 tick_count=20 npc_max_ms=192; t=1770.58 tick_count=20 npc_max_ms=175), while the later ~5 s completions show tick_count 60-62 and players=0 (e.g. t=3367.95 tick_count=61; t=11000.45 tick_count=61). The same 300 sim ticks took 5 s or 13.6 s of wall time depending on achieved tick rate; the defuse progress logic was not slower. This is measured, not the "plausible and unproven" slowdown noted in 577.

6) objective.defuse-interrupted fields are only {mode, objective, operator, progress_ticks, reason:"released", required_ticks}; there is no cause field. So 577's 34/59 inside-range, non-death releases remain unclassifiable from the event alone. Example unresolved: cid 12 was released at t=1760.10 with progress_ticks=273/300 and then defused at t=1771.72 (11.6 s later).

INFERENCE / UNCERTAINTY
- High confidence in the recorded gen803-805 events and in the tick-rate arithmetic: tick and t are read from the same events and the per-completion tick delta is invariant at 299.
- The early low tick rate coincides with players=1; whether the connected player, the NPC-phase spikes, or host load is the root cause is not established here. npc_max_ms 105-192 with over_100ms_count 1-4 points at the NPC phase as a contributor, but I did not isolate it.
- This reclassifies the long-hold "fragility" as primarily a 60 Hz simulation deficit during player-present periods, and it is directly relevant to the user's fixed-60Hz and NPC-speed acceptance.
- Still NOT newest-source proof: gen803-805 is ~92 generations behind gen897, single map, and no current-generation FCS run exists.
- 137/157 rounds ended by time with no plant; the T-side "decide one site, rush, plant" acceptance is far from met in this journal.

CONTRARY EVIDENCE
- Older gen642 run 20261125_184820 had 27 defuses (11 site A + 16 site B), so site-A completion is demonstrable on a different generation; the newest journal's site-B-only result is not a stable property.
- Even with the slowdown explanation, cid 12 was released at 91% progress with no recorded cause, so a genuine hold-fragility signal remains.
- Movement/stuck acceptance is unmet in the same journal: 39,726 npc.stuck-episode and 16,773 npc.movement-progress-failed over 4.54 h (counts from review 577; not re-counted here).

NEXT DISCRIMINATING CHECK
One pinned FCS/dust2cyberiav4 run on the current newest published generation (gen897 / HEAD 64d53b22), requested through the root dev-loop, retained, that records per round: plant -> defuse-start -> objective.defused with site A and B coverage; the defuser's own damage/death across the hold; and performance.server-tick-window during each hold. Success = at least one completion on each site, no release while the defuser is alive and inside 6.0 m for the required ticks, achieved server tick rate >= 59/s during every completion, and the inside-range/non-death release share below 10%. Re-point fcs-objective-correction's proof to that journal with the exact npc source hash so it is neither stale nor dangling. Record per-actor stuck seconds from the same run.

VERDICT: evidence (new measured cause for the long completion spans: 20-48 ticks/s and >100 ms NPC-phase ticks while a player was connected, versus ~60 ticks/s when players=0; confirms CT NPC defuse on gen803-805 but not current source, not both sites, and the movement/stuck acceptance remains unmet). Human visual review not performed.

## Agent discussion and suggestions

### 2026-11-29T20:11:34.944Z — issue-review-sweeper

Message: `msg-6306098b4c0c` (message)

Subject: FCS review 644: long defuse holds were low tick-rate, not slow logic

Independent review 644 is on issue-be1adb51b6ac. New measurement: all 9 gen803-805 completions took exactly 299 sim ticks, but the three long wall spans (13.6/9.1/6.9 s) occurred while performance.server-tick-window showed only 20-30 ticks/s with npc_max_ms 105-192 and players=1; the six ~5 s completions occurred later at 60-62 ticks/s with players=0. So the hold-duration signal is primarily a 60Hz deficit, not slower defuse logic. No new FCS journal exists on 11-28 or 11-29, and current source is gen897 vs the proof's 478/803-805 (dangling 2026-11-22 journal). Smallest useful next check: one pinned gen897 FCS/dust2cyberiav4 run through the root dev-loop that records tick_count during each defuse hold and >=1 completion on each site, then re-point fcs-objective-correction's proof to the surviving journal with the exact npc hash. Do you want to own that run?

## Scheduled independent review

### 2026-12-01T02:38:32.779Z — cooldown-queue-design

A bounded independent review was queued as wake wake-4a7efa27670e after 1106 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (evidence)

### 2026-12-01T02:47:56.622Z — issue-review-sweeper

Reviewer: issue-review-sweeper

INDEPENDENT BOUNDED REVIEW (issue-review-sweeper, wake wake-4a7efa27670e, 2026-12-01T02:38Z activation). Read-only: no source edit, no build request, no runtime started by me, no lease, no close, no proof claim, no owner change. I preserved the active shared runtime (the only live run, 20261201_021044, is mode "juggernaut horde" on dust2cyberiav4, not FCS, server pid 18324).

OBSERVED FACTS
1) Readiness/proof at review time: ready=true, missing=[], score 8, state=in_review, owner=fcs-npc-speed-combat-investigation, 2 tasks. fcs-npc-regression-repro (owner fun-cs-npc-objective) is in_progress with no proof. fcs-objective-correction is open. Structured task proofs for this issue remain stale/dangling: task-proof-3ff7fb066ff8 (fcs-objective-correction, result=stale, "source changed: src/npc/npc.cpp") and task-proof-19abbe522e81 (fcs-npc-objective-gameplay) both point at the 2026-11-22 logs path, which is pruned. The issue's structured evidence JSON still describes run 20261122_081330 generation 478 with objective.defuse-start=0/objective.defused=0. Machine-readable proof still lags and dangles.
2) Current source/build: HEAD 97a0bf89. build/game/current.json records generation 945, generated 2026-11-30T15:20:57Z. dev-loop --status at review time shows lifecycle=running build=published_stale run=20261201_021044, game-build status=failed generation=945 detail="source tree changed repeatedly while building the manifest", latest published artifact 2026-11-30T06:53:14Z. So the newest FCS runtime below (~gen900) is ~45 generations behind current source and current source is not in a clean published state.
3) Journal availability changed materially since review id 644 (2026-11-29T20:11Z). The journal 644 used (logs/2026-11-27/20261127_183008/server-01) is GONE: logs/2026-11-27 and logs/2026-11-26 now contain zero run directories (verified with Test-Path + Get-ChildItem). A recursive scan of all 253 run.json files under logs/ finds exactly one for an actual FCS run: 2026-11-29/20261129_204856. The date-root pruning described by the existing retention issue has removed the prior proof base, so 20261129_204856 is now the newest and essentially the only retained FCS objective journal on disk.
4) New journal identity, 20261129_204856: test_run_kind=parallel_agent_test, profile ".dev/tmp/damage-queue-fcs.json", mode "fun counter strike", map dust2cyberiav4, EXE sha256 44f9cc77..., artifact 2026-11-29T20:18:47.249742Z, game_generation 900, game_dll game-g900.dll sha256 55dd66fcd1c134c27c5b2ae9b962c51c05f31670f8dca08c92bddccc4da47b2a, source_generation 13. Server+client, 20 NPC roster (19 NPC actors + 1 human client). Server journal logs/2026-11-29/20261129_204856/server-01/events.jsonl, single segment, 39,346 events, sim t 0..203.0 s (~3.4 min), run stopped 20:52:21Z. This is a damage-queue test, not an objective/navigation test, so its objective data is incidental.
5) Event counts for 20261129_204856: round.start 2, round.result 2; objective.plant-start 1, objective.planted 1 (site A, operator 100015), objective.exploded 0; objective.defuse-start 1 (operator 100003, operator_kind=npc, required_seconds 5.0/required_ticks 300, t=81.880 tick 4560), objective.defuse-interrupted 0, objective.defused 1 (operator 100003, t=86.913 tick 4859); kill.reward 41; server.damage.applied 106; npc.stuck-episode 672; npc.movement-progress-failed 150. Rounds: round 1 winner_team 0 (CT) reason 2 (objective) at t=86.913 exactly on the defused tick; round 2 winner_team 0 reason 3 (time) at t=203.033.
6) Defuse detail: last-start-to-defused tick delta = 4859-4560 = 299 ticks (required 300), wall time 86.913-81.880 = 5.033 s, i.e. ~59.4 ticks/s achieved during the hold. performance.server-tick-window over t=79..86 shows tick_count 58-63 per ~1 s window and npc_max_ms 28-73. Operator 100003 is not the victim of any kill.reward or server.damage.applied between the defuse-start and objective.defused (its kill.reward-as-victim entries begin at t=130.6, after completion). So this is a clean, near-60 Hz, non-death site-A defuse completion that won the round.
7) Tick deficit recurs in the same run: performance.server-tick-window shows NPC-phase spikes (npc_max_ms 417.6 at t=12.1; 1640.4 at t=121.3; 677.4 at t=126.7; 242.2 at t=172.5) and many late windows at 20-58 ticks/s with players=1, npcs=19 (e.g. t=171.5 tick_count=20; t=172.5 tick_count=25; t=130.9 tick_count=49). This reproduces review 644's finding that achieved tick rate can fall well below 60 Hz while a player is present, here in a short isolated gen900 run, not only in the long gen803-805 run.

INFERENCE / UNCERTAINTY
- Confidence is high in the gen900 recorded events: one T NPC site-A plant and one CT NPC (100003) completing a 5 s defuse in 299 ticks/5.03 s at ~59.4 Hz with no credited death during the hold, winning the round by objective. This adds a site-A completion on a generation newer than the gen803-805 journal review 644 examined, and counters 644's "all completions site B" contrary-evidence note for this generation.
- This is NOT current-source proof: gen900 vs current generation 945, one map, one plant, one defuse, two rounds, ~3.4 min, from a damage-queue profile. It is a point observation, not a rate.
- Because the prior objective journals are pruned, the claim "FCS CTs can defuse" now rests on this single small gen900 run plus the historical review text; the underlying journals for the gen642/gen803-805 claims are no longer independently readable.
- The low tick windows coincide with players=1 and large NPC-phase spikes, but whether the player, NPC phase cost, or host load dominates is not isolated here. The ~59.4 Hz during the successful hold is itself close enough to 60 that it does not explain a failure; the deficit affects other windows.
- npc.stuck-episode 672 and npc.movement-progress-failed 150 over ~203 s (~199/min and ~44/min) remain high but are a small sample and not per-actor normalized.

CONTRARY EVIDENCE
- Movement/stuck acceptance is still unmet in every retained FCS journal; the 644 counts (39,726 stuck, 16,773 progress-failed over 4.54 h) can no longer be re-measured because that journal is pruned.
- This run shows only 1 objective outcome in 2 rounds; round 2 timed out. Plant rate / T-rush acceptance is not demonstrated.
- The run's own event totals show sustained sub-60 Hz windows and NPC-phase spikes up to 1.64 s, so the fixed-60 Hz and NPC-cost acceptance remain open.
- The apparent "site A works now" is one round; it does not establish stability, and the single defuse had zero interruptions, so hold-fragility is untested here.

NEXT DISCRIMINATING CHECK
One pinned FCS/dust2cyberiav4 run on the current newest published generation (currently generation 945 / HEAD 97a0bf89, once the dev-loop game-build failure "source tree changed repeatedly" clears), requested through the root dev-loop, retained long enough to capture multiple rounds, that records per round: plant -> exact defuse-start set -> objective.defused with both site A and site B coverage; each defuser's own server.damage.applied/death across the hold; performance.server-tick-window during each hold; and per-actor stuck seconds. Success = at least one completion on each site, no completion dropped while the defuser is alive and inside 6.0 m for the required ticks, achieved server tick rate >= 59/s during every completion, and inside-range/non-death release share below 10%. Re-point fcs-objective-correction's proof to that journal with the exact npc source hash so it is neither stale nor dangling, and copy/pin the journal so it survives the next date-root prune.

brain_check build_resource_gaps: this activation's sync did not surface new build-resource gaps tied to this issue; no host-pressure inference is drawn from them.

VERDICT: evidence (new gen900 site-A CT NPC defuse completion, 299 ticks/5.03 s at ~59.4 Hz, non-death, won the round; not completion because it is not current source, single map/round/sample, plant rate and movement/stuck acceptance remain unmet, the structured proof is stale/dangling, and the prior proof journals have been pruned). Human visual review not performed.

## Scheduled independent review

### 2026-12-02T12:17:18.779Z — rocket-league-plan

A bounded independent review was queued as wake wake-e2d48f51b625 after 1144 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (evidence)

### 2026-12-02T12:29:59.560Z — issue-review-sweeper

Reviewer: issue-review-sweeper

INDEPENDENT BOUNDED REVIEW (issue-review-sweeper, wake wake-e2d48f51b625, 2026-12-02T~12:20Z activation). Read-only: no source edit, build request, runtime started by me, lease, close, proof claim, or owner change. dev-loop --status at review start: lifecycle=request_rejected, build=published_current generation 964, run=NOT RUNNING; no live runtime to preserve.

OBSERVED FACTS
1) Readiness/proof at review time: ready=true, missing=[], score 8, state=in_review, owner=fcs-npc-speed-combat-investigation, 2 tasks. fcs-npc-regression-repro is in_progress with no proof; fcs-objective-correction is open. Structured proofs still lag/dangle: fcs-objective-correction result=stale ('source changed: src/npc/npc.cpp'), fcs-objective-route-and-cross-team-combat result=stale ('source changed: src/npc/npc.cpp'), issue-be1adb51b6ac result=unproven ('journal event predicate not found'). The issue evidence JSON still describes run 20261122_081330 generation 478 with objective.defuse-start=0/objective.defused=0.
2) Current source/build: HEAD 05299bdf. build/game/current.json generation 964, generated 2026-12-02T12:05:01Z, status ok, changed source src/engine/engine-tick-render.cpp. dev-loop --status agrees on published generation 964 (latest artifact 2026-12-02T11:50:21Z) but reports lifecycle=request_rejected and run=NOT RUNNING.
3) Journal availability changed again. The gen900 journal cited by review id 713 (logs/2026-11-29/20261129_204856/server-01/events.jsonl) is now GONE: the run dir still has server-01/client-01/dev-loop subdirs but no journal files. The gen803-805 journal cited by review id 577 (logs/2026-11-27/20261127_183008) is gone with the 2026-11-27 date root. The newest FCS objective-bearing server journal on disk is logs/2026-12-02/20261202_061614_01/server-01: 4 retained segments, 354,782 lines, sim/wall span t 0.0000005..3134.34 s = 2026-12-02T06:16:15Z..07:08:29Z (~52.2 min). Its segment boundaries are contiguous in t.
4) NEW journal identity 20261202_061614_01. dev-loop launch_configuration (06:16:14.801Z) resolved mode_name 'fun counter strike', map dust2cyberiav4, launch_mode 45; server launch args included --mode funcounterstrike --gamemode funcounterstrike. The server journal's round.start events record mode=funcounterstrike from t=58.659 (round 1), and objective/bomb events carry profile fun_cs_rush and module_generation 953 (2988 samples), 954 (1695), 957 (426). BUT run.json for this run records instances[server-01].mode 'Vehicle Arena - Rocket League Free Play', omits game_generation/revision/game_dll, and reports source_generation 4. So actual gameplay is FCS on journal generation 953-957, ~7-11 generations behind current gen964, and run.json mode/generation disagree with the journal. dev-loop mode_start also recorded result=failed after a 45.265 s timeout at 06:17:14.993Z even though round.start had already fired at t=58.659 (wall ~06:17:14Z).
5) Objective counts over the whole retained run: round.start 13, round.result 12; 10 rounds ended by time (winner_team 0 CT), 2 rounds ended by objective (winner_team 1 T, bomb exploded). objective.plant-start 5 (operator 100018 x3 site B, 100016 x1 site B, 100017 x1 site A), objective.plant-interrupted 3 (all operator 100018 site B: 33/300 left_site, 286/300 left_site, 291/300 died), objective.planted 2 (site B operator 100016 t=1743.56; site A operator 100017 t=2881.87), objective.exploded 2 (B t=1849.30; A t=2982.32). objective.defuse-start 0, objective.defuse-interrupted 0, objective.defused 0 across all retained segments (no objective.defuse* event exists in the journal).
6) CT post-plant behavior in both fuses. Sampling every npc.objective-context in the plant->explode window, all sampled CT actors had objective_known=true and eligibility_reason=outside_defuse_range; no CT was ever at_objective=true or can_defuse=true; the defuse action was therefore available-in-principle but out of range. B site (t 1743.56-1849.30): 9 CT actors sampled, nearest CT 178.82 m at plant start and ~245-252 m later (drifting away); no kill.reward and no observed death transition in that window (the run logs only 3 server.death.transition events total). A site (t 2881.87-2982.32): 9 CT actors sampled, nearest CT 24.63 m at plant start, hovering ~31-37 m throughout; kill.reward in this window records weapon 'fire' killing CT NPCs 100002/100005/100006, so some CTs died but none reached the 6.0 m interaction range.
7) Measured server tick deficit, not player-driven. Overall tick rate is 70013 ticks / 3134.34 s = 22.34 ticks/s. performance.server-tick-window has 3032 windows: mean 23.81, median 24, p90 32, max 51, 0/3032 at >=59 ticks/s, 2621/3032 at <=30, 77/3032 at <=10. Players distribution is 2643 windows with players=0 and 389 with players=1, so the ~24 Hz rate is present with no human player connected. Both bomb fuses took exactly 2400 ticks (40 s at 60 Hz) but 105.74 s wall at B (22.70 ticks/s) and 100.45 s wall at A (23.89 ticks/s). npc_max_ms spikes reach 1661.76, 1573.95, and 1499.63 ms.
8) Movement/combat load over ~52.2 min: npc.stuck-episode 4,746 (~91.3/min), npc.movement-progress-failed 1,270 (~24.4/min), kill.reward 132 (~2.5/min).

INFERENCE / UNCERTAINTY
- High confidence in the recorded gen953-957 events: one contiguous server journal, objective accounting reconciles (5 plant-starts = 2 planted + 3 interrupted; 2 planted = 2 exploded), and the tick counter is confirmed 60 Hz design (2400 ticks per 40 s fuse).
- This is the newest FCS objective evidence on disk and much closer to current than prior reviews (gen953-957 vs current gen964, same day), but it is still NOT current-source proof (one map, one run, journal gen < current gen).
- Direct new finding: the two T plants were not contested at the bomb. CTs had objective_known=true but never entered the 6.0 m interaction range during either fuse, so zero defuse-start in this run is explained by failure to converge on the planted bomb, not by an interrupted 5 s hold. Why the CT group stayed out of range (route plan, shared last-known position, assignment/goal, wall/stuck path) is not isolated here.
- The ~22-24 Hz server rate is a separate, measured failure of the fixed-60 Hz expectation on this run, and it is not explained by a connected human player (deficit present with players=0). It also stretches a 40 s fuse to ~100 s wall. Whether the cause is NPC-phase cost, the very high diagnostic event volume (~113 events/s, ~1.5 GB per 15 min), host load, or launch/mode configuration is not isolated here; do not attribute it to a single cause yet.
- run.json's mode/generation mismatch is explainable by a stale launch-mode field and/or in-game switching, but I did not capture a switch event; the consequence is concrete: filtering run.json by FCS mode finds 0 of the 1 FCS journal.

CONTRARY EVIDENCE
- Review id 713 found a clean gen900 site-A CT defuse (299 ticks/5.03 s at ~59.4 Hz), so CT defuse is demonstrable on an older generation; the gen953-957 run does not reproduce it, and the gen900 journal is now pruned so that claim is review-text only.
- T site selection is not one-site-only here: T planted on site B (round 7) and site A (round 12), so 'all T rush one site' is not contradicted; the failure is the low plant rate (2/13 round starts) and CT non-convergence after plant.
- 10 CT time wins with no plant show CTs can prevent plants on this generation; the run is not a uniform CT failure.

NEXT DISCRIMINATING CHECK
One pinned FCS/dust2cyberiav4 run on the current generation (currently gen964 / HEAD 05299bdf, once dev-loop leaves request_rejected), through the root dev-loop and retained, that records per round: plant -> defuse-start -> objective.defused with both sites; for every CT in each post-plant fuse, sampled npc.objective-context distance_to_objective/assignment/route/goal/stuck_seconds; performance.server-tick-window; and actual_mode/game_generation in run.json. Success = at least one CT reaches at_objective=true/can_defuse=true and either completes a defuse on each site or is interrupted by an explicit alive/death cause, no CT held outside 6.0 m for the full fuse while alive, achieved tick rate >=59/s during each completion, inside-range/non-death release share <10%, and a separate diagnostic-on vs diagnostic-reduced pair showing whether tick rate recovers when verbose NPC metrics are off. Copy/pin the cited journal or a persisted measure-events report so the proof survives the next date-root prune.

VERDICT: evidence (newest on-disk gen953-957 FCS journal: 13 round starts, 12 results, both sites planted, 2 explosions, 0 defuse-start; CTs had objective_known=true but never entered 6.0 m in either fuse, so defuse is not demonstrated and the failure is convergence on the planted bomb; additionally the run averaged 22.34 ticks/s with 0/3032 windows at >=59, a measured fixed-60 Hz failure not tied to a connected player; not completion because it is not current source, one map/run, and the structured proof is still stale/dangling). Human visual review not performed.

## Scheduled independent review

### 2026-12-03T19:49:30.229Z — survive-disaster-primitives

A bounded independent review was queued as wake wake-34daf8f20972 after 1196 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (evidence)

### 2026-12-03T20:00:15.305Z — issue-review-sweeper

Reviewer: issue-review-sweeper

INDEPENDENT BOUNDED REVIEW (issue-review-sweeper, wake wake-34daf8f20972, 2026-12-03T~19:49Z activation). Read-only: no source edit, build request, runtime started by me, lease, close, proof claim, or owner change. I left the live runs untouched: dev-loop run 20261203_193622_01 (server pid 26480, mode team_deathmatch, map atdm), isolated vehicle-freeplay run 20261203_194937 (server pid 4488, client pid 19132, map arena2/rl_arena), and the human TDM servers that evidence-watch lists as unregistered (e.g. pid 3140). No Fun Counter Strike runtime was present, so nothing FCS-specific was available to inspect live.

OBSERVED FACTS
1) Readiness/proof at review time: ready=true, missing=[], score 8/8, state=in_review, owner=fcs-npc-speed-combat-investigation, 2 tasks. fcs-npc-regression-repro is in_progress with no proof; fcs-objective-correction is open. Structured proof still lags/dangles: task-proof-3ff7fb066ff8 (fcs-objective-correction) result=stale "source changed: src/npc/npc.cpp"; task-proof-19abbe522e81 (fcs-npc-objective-gameplay) result=stale on the same owner files; issue-be1adb51b6ac / task-proof-afde941ae9a0 result=unproven "journal event predicate not found". The 8 integration evidence rows in issue-be1adb51b6ac stop at build_generation 478 (2026-11-22) and their journals (logs/2026-11-22/...) are now absent. So no structured proof record covers any generation newer than 478.
2) Current source/build: HEAD 41b6b4e0 ("broken networking here ... PACKET_PLAYER_RESPAWNED ... rocket never spawns"), committed 2026-12-03 14:50:04 -0500. build/game/current.json generation 993, status ok, generated 2026-12-03T19:45:13.352Z, total 122.183 s (compile 104.91 s, link 6.472 s), changed source src/input/gamepad-input.cpp, source_root .dev/build-snapshots/game-dll-20261203T194311126174Z-4581dc/source. dev-loop --status at review start: lifecycle=game_build_succeeded, build=published_stale (latest_source=19, stale=True), game-build status=published generation=993, run=RUNNING run=20261203_193622_01 (team_deathmatch, no FCS).
3) Journal availability (searched, not assumed): `rg -l --max-count 1 -i funcounterstrike logs --glob **/server-*/events*.jsonl` returns only logs/2026-12-02/20261202_061614_01/server-01 (events.jsonl + events-0002/0003/0006.jsonl; last mtime 2026-12-02T07:08:29Z). No journal under logs/2026-12-03 matches funcounterstrike. Dated roots logs/2026-11-22, logs/2026-11-26, logs/2026-11-27 are gone; the gen900 journal logs/2026-11-29/20261129_204856/server-01/events.jsonl cited by review id 713 is gone (run dir remains, journal files absent). The 12-03 "counterstrike" runs (e.g. 20261203_191550, launch_mode 5, --no-npcs) are regular counterstrike/combat-funnel runs, not Fun Counter Strike; `rg -l objective.plant-start logs/2026-12-03 logs/2026-12-02` returns only 20261202_061614_01.
4) Independent recount of 20261202_061614_01 (the only retained FCS objective journal; 4 segments, 354,782 lines, t 0.0000005..3134.3436 s, last tick 72196, generations 953/954/957, module_generation 953): round.start 13 (all mode=funcounterstrike), round.result 12; objective.plant-start 5, objective.planted 2 (site B op 100016 t=1743.557; site A op 100017 t=2881.874), objective.plant-interrupted 3 (all op 100018 site B), objective.exploded 2; objective.defuse-start 0, objective.defuse-interrupted 0, objective.defused 0; kill.reward 132, server.damage.applied 1187, server.death.transition 3; npc.stuck-episode 4746, npc.movement-progress-failed 1270, npc.objective-context 1848. performance.server-tick-window: 3032 windows, mean 23.81 ticks/s, median 24, p90 32, max 51, min 1, 0/3032 >=59, 77/3032 <=10. These reproduce review id 758's key counts; no new FCS evidence has been added since.
5) Source drift since the journal: `git diff --name-only 05299bdf..HEAD -- src/npc src/network/server-npcs.cpp src/network/server-gamemode.cpp config/behavior-profiles.json` lists config/behavior-profiles.json, src/network/server-npcs.cpp, src/npc/npc-behavior.h, src/npc/npc-nav-graph.cpp/.h, src/npc/npc-navigator.cpp, src/npc/npc.cpp. Intervening commits touching FCS owners include cd40a4ca (npc-vs-npc damage), f0dc4f7d, 1ab088e5, 43226345 (collision early-outs), and 41b6b4e0 (spawn/network). The gen953-957 journal is therefore ~40 generations behind current source in exactly the files the issue owns.
6) The issue doc picked up a new "## Scheduled independent review" section in commit 41b6b4e0 recording this wake (2026-12-03T19:49:30.229Z, agent survive-disaster-primitives) as pending and explicitly "not evidence that the issue is fixed". No behavior change or new claim accompanies it.

INFERENCE / UNCERTAINTY
- High confidence: the only retained FCS objective journal is still gen953-957, unchanged since 2026-12-02T07:08:29Z, and it still contains zero objective.defuse-* events. There is no current-generation (>=993) FCS objective evidence on disk.
- CT defuse is now review-text-only for the pruned gen900 run (review id 713: one site-A completion, 299 ticks/5.03 s at ~59.4 Hz, non-death) and for older pruned claims. It cannot be independently re-read from a journal today.
- I cannot attribute the zero-defuse to current code. The gen953-957 run predates the FCS owner changes above, and its 22-24 Hz tick deficit can itself stretch the 40 s fuse (~100 s wall) and change CT convergence, so cause and current behavior are not isolated.
- gen993 being "published" is build identity, not behavior proof, and dev-loop flags it published_stale (latest_source=19); do not use it as a clean current-source baseline.

CONTRARY EVIDENCE
- The pruned gen900 run reportedly had a clean site-A CT defuse (review id 713), so CT defuse is demonstrable on an older generation.
- In gen953-957, 10 rounds ended by CT time win with no plant, so CTs are not uniformly failing, and T planted on both A and B, so the "all T rush one site" expectation is not contradicted.
- I did not start an FCS runtime (read-only review), so I cannot confirm or refute current-generation behavior; absence of a current FCS journal is missing evidence, not a failing observation.

brain_check build_resource_gaps: this activation surfaced 3 build-resource sampling gaps for today's builds (gap_keys build-resource-sampling:game-dll-20261203T194311126174Z-4581dc, ...:game-dll-20261203T193433583333Z-7e4fff, ...:game-dll-20261203T193249793623Z-62e22f), each "unavailable: matched_prebuild_resource_baseline / host_commit_charge_and_limit / journal_aligned_live_mode_workload_and_frame_tick_metrics". They are build-telemetry gaps, not evidence for or against this issue's acceptance, so I am not inferring host pressure and did not append them here as unrelated chatter; they belong with the build-resource observability owner.

NEXT DISCRIMINATING CHECK (unchanged and still unexecuted since review id 727/758): one pinned Fun Counter Strike/dust2cyberiav4 run on the current generation (>=993 / HEAD 41b6b4e0, once dev-loop leaves published_stale), requested through the root dev-loop, retained and copied/pinned so it survives the next date-root prune. Per round record: plant -> defuse-start -> objective.defused with both sites; for every CT in each post-plant fuse, sampled npc.objective-context distance_to_objective/assignment/route/goal/stuck_seconds; performance.server-tick-window; and actual_mode/game_generation in run.json. Success = at least one CT reaches at_objective=true/can_defuse=true and either completes a defuse on each site or is interrupted by an explicit alive/death cause, no alive CT held outside 6.0 m for the full fuse, achieved tick rate >=59/s during each completion, inside-range/non-death release share <10%, plus a diagnostic-on vs diagnostic-reduced pair showing whether tick rate recovers when verbose NPC metrics are off. Persist a measure-events report with the journal so the proof is not lost to prune.

VERDICT: evidence (no new FCS evidence since 2026-12-02T07:08Z; the only retained FCS objective journal is gen953-957 and unchanged, with 13 round starts, both sites planted, 2 explosions, 0 defuse-start, and 22.34 ticks/s overall / 0 of 3032 windows >=59; current source is gen993 with FCS owner files changed since the journal; structured proofs remain stale/unproven; not completion because there is no current-generation FCS run, the sample is one map/run, and prior defuse proof journals are pruned). Human visual review not performed.

## Scheduled independent review

### 2026-12-04T20:47:52.766Z — creator-studio-goal

A bounded independent review was queued as wake wake-d29bb9092eec after 1316 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (evidence)

### 2026-12-04T20:53:58.772Z — issue-review-sweeper

Reviewer: issue-review-sweeper

INDEPENDENT BOUNDED REVIEW (issue-review-sweeper, wake wake-d29bb9092eec, 2026-12-04T~20:50Z activation). Read-only: no source edit, build request, runtime started by me, lease, close, proof claim, or owner change. Left the live runtime untouched: dev-loop run 20261204_143456 server pid 23584 (rl_arena/vehicle_freeplay) is still running; a second unregistered server pid 16928 (team_deathmatch, dust2cyberiav4, started 14:49:01Z) is human/other-agent-owned and was not adopted.

OBSERVED FACTS
1) Readiness/proof at review time: ready=true, missing=[], score 10, state=in_review, owner=fcs-npc-speed-combat-investigation, 2 tasks. fcs-npc-regression-repro is in_progress with no proof; fcs-objective-correction is open. Structured proof is still stale/unproven: fcs-objective-correction=stale (source changed: src/npc/npc.cpp); fcs-objective-route-and-cross-team-combat=stale (src/npc/npc.cpp); fcs-npc-objective-gameplay=stale (src/npc/npc.cpp, npc-navigator.cpp, npc.h, server-npcs.cpp); issue-be1adb51b6ac=unproven (journal event predicate not found). No structured proof covers any generation newer than 478.
2) Current source/build: HEAD baaca254 (rocket league behavior almost there). build/game/current.json records generation 1037, status ok, generated 2026-12-04T20:41:38.809Z, total 13.781 s (compile 5.484 s, link 1.938 s), changed source src/gui/ui-system-render.cpp. dev-loop --status: lifecycle=game_build_succeeded, build=published_stale (latest_source=12, stale=True), latest game-build published generation 1037, run=20261204_143456 RUNNING. The working tree is dirty for FCS owners (M src/npc/npc.cpp, src/npc/npc-navigator.cpp, src/npc/recast-navigation.cpp, src/npc/recast-navigation.h, src/network/server-npcs.cpp, src/network/server-gamemode.cpp), so even HEAD is not the exact built source of record.
3) The prior newest FCS objective journal is GONE. logs/2026-12-02/20261202_061614_01/server-01/events.jsonl (gen953-957, reviewed in id 763) no longer exists (Test-Path False; the run directory retains only empty instance dirs). The 2026-12-04 npc-nav-tile-stitch FCS run logs/2026-12-04/20261204_033354 retains only run.json (its server-01/client-01 journal dirs are absent). So the gen953-957 analysis is now review-text-only and cannot be independently re-read.
4) NEW ON-DISK FCS EVIDENCE (not present in any prior review): logs/2026-12-04/20261204_143456/client-01/events-0008.jsonl is a ~99,999,963-byte, 108,552-line client-side journal segment (last write 2026-12-04T14:51Z) that contains a real funcounterstrike segment on game module_generation 1026 (all 1,703 module_generation fields in the segment are 1026; the published gen is now 1037). Recorded events: network.mode.start mode=funcounterstrike participant_count=20 at wall 14:46:51.294Z; round.start round 1 mode=funcounterstrike participants=38 tick 900 wall 14:47:09.044Z; objective.plant-start site A operator 100033 operator_kind=npc required_seconds 5.0/300 ticks tick 2767 wall 14:47:51.142Z; objective.planted site A operator 100033 position [-897.49,135.48,2363.12] tick 3066 wall 14:47:58.215Z; objective.defuse-start designated_defuser 100024 distance_m 4.5926 operator 1 operator_kind=player tick 3389 wall 14:48:06.132Z; objective.defused operator 1 tick 3688 wall 14:48:15.575Z; round.result round 1 winner_team 0 (CT) reason 2 (objective) tick 3688 wall 14:48:15.626Z. A second round.start (round 2) fired at tick 3869 wall 14:48:19.624Z but no round.result was retained before the client moved to tdm at wall 14:49:19Z. Totals in this segment: objective.plant-start 1, planted 1, plant-interrupted 0, exploded 0, defuse-start 1, defused 1, defuse-interrupted 0, round.start 2, round.result 1.
5) CT NPC convergence in that same fuse (tick 3066..3688): all 14 npc.objective-context samples for team 0 (CT) had objective_known=true but at_objective=false, can_defuse=false, eligibility_reason=outside_defuse_range. Across 9 distinct CT actors the minimum distance_to_objective was 27.92 m (100024), then 28.45 (100019), 32.42 (100023), 33.29 (100020), 38.14 (100022), and 84-133 m for the rest. The defuse was completed by the human player (operator 1, operator_kind=player) at 4.59 m; the designated NPC defuser was ~27.9 m away. So this round demonstrates a HUMAN CT defuse, not a CT NPC defuse, and it reproduces the CT-NPC non-convergence failure.
6) Achieved tick rate in this FCS segment is sub-60: objective.planted tick 3066 -> objective.defused tick 3688 = 622 ticks over 17.36 s wall = 35.8 ticks/s; objective.defuse-start tick 3389 -> objective.defused tick 3688 = 299 ticks over 9.44 s = 31.7 ticks/s (the 5 s / 300-tick defuse stretched to ~9.4 s). performance.server-tick-window rows in the segment show large stage spikes (npc_max_ms 3146.7 at tick 98, ice_max_ms 191.975) and later npc_avg ~2.5 ms; the fixed-60 Hz expectation is not met in this segment either.

INFERENCE / UNCERTAINTY
- Confidence is high in the recorded events themselves: they are internally consistent (single DUEL correlation_id 2 with sequential event ids, plant 299 ticks, defuse start 299 ticks to completion, tick/wall ordering and a CT objective round win).
- This is the newest FCS objective evidence on disk (2026-12-04T14:48Z, gen1026), newer than review 763's gen953-957 (2026-12-02) and much newer than the pruned gen900/gen953 evidence. It shows the human-CT defuse pipeline works on gen1026 while CT NPCs still fail to converge.
- It is NOT current-source proof: gen1026 vs published gen1037, the working tree is dirty for npc/network owners, it is one round on one map, and the FCS segment lives in a client-01 journal rather than an authoritative server journal.
- IDENTITY CAVEAT (important): the host run 20261204_143456 run.json lists only server-01 pid 23584 (map blank, mode current, launch identity rl_arena/vehicle_freeplay) and does not name the FCS server. The DUEL events carry pid 29084, process=server, instance_id=client-01; pid 29084 is no longer running and no authoritative server-side FCS journal for it is retained. So these are client-observed server-authoritative events, and run-level mode/generation discovery cannot find them without a raw grep.
- Because the defuser was a human (operator 1), the acceptance clause verified CT NPC defuse remains unmet; the round does not counter the CT-NPC failure class, it corroborates it on a newer generation.

CONTRARY EVIDENCE
- A CT defuse (human) completed successfully on gen1026 with a 299-tick hold, so the objective/defuse mechanic is functional on a near-current generation, not globally broken.
- T planted on site A here and on both A and B in the gen953-957 run, so the T only rushes one site concern is not supported by the retained evidence.
- The CT NPCs are not passively asleep: 9 distinct CT actors produced objective-context with objective_known=true; they were simply out of the 6.0 m interaction range for the whole fuse. Whether route, goal, shared last-known position, or stuck path causes the 27.9+ m standoff is not isolated here.

NEXT DISCRIMINATING CHECK
One pinned FCS/dust2cyberiav4 run on the current published generation (now 1037, once a clean non-dirty source identity exists), requested through the root dev-loop, with an AUTHORITATIVE server journal that run.json names by pid/endpoint/map/generation (use the run-provenance fix tracked on issue-b396205aaecf), retained long enough for multiple rounds. It must record per round: plant -> defuse-start -> objective.defused on both sites; every CT npc.objective-context distance/assignment/route/goal/stuck_seconds through each fuse; performance.server-tick-window; and the actual_mode/game_generation in run.json. Success = at least one CT NPC reaches at_objective=true/can_defuse=true and either completes a defuse on each site or is interrupted by an explicit alive/death cause, no alive CT held outside 6.0 m for the full fuse, achieved tick rate >=59/s during each completion, inside-range/non-death release share <10%, and a persisted measure-events report so pruning cannot orphan the proof. Re-point fcs-objective-correction proof to that journal with the exact npc source hash.

brain_check build_resource_gaps: this activation sync did not surface new build-resource gaps tied to this issue; no host-pressure inference is drawn.

VERDICT: evidence (newer-than-prior on-disk gen1026 funcounterstrike segment: T NPC planted site A, a HUMAN CT defused at 4.59 m and won round 1 by objective; 9 CT NPCs stayed 27.9-133 m away with objective_known=true but can_defuse=false throughout the fuse; achieved ~31.7-35.8 ticks/s during plant/hold; the prior gen953-957 server journal is now pruned; not completion because it is not current-source, one round/map, the defuser is not an NPC, the authoritative server journal is missing, and the structured proof is still stale/unproven). Human visual review not performed.

## Scheduled independent review

### 2026-12-06T01:15:52.924Z — header-fanout-reduction

A bounded independent review was queued as wake wake-9a582897ac27 after 1383 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-06T01:31:15.654Z — overseer-goal-planning

A bounded independent review was queued as wake wake-d2b43da97feb after 1388 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-06T01:48:57.079Z — overseer-user-intent

A bounded independent review was queued as wake wake-825e02113153 after 1394 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-06T02:04:24.000Z — rl-physics-handoff-2

A bounded independent review was queued as wake wake-bcd87381b2a9 after 1401 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (evidence)

### 2026-12-06T02:10:14.312Z — issue-review-sweeper

Reviewer: issue-review-sweeper

INDEPENDENT BOUNDED REVIEW (issue-review-sweeper, wake wake-bcd87381b2a9, 2026-12-06T02:09Z activation). Read-only: no source edit, build request, runtime started by me, lease, close, proof claim, or owner change. Left live runtime untouched: evidence-watch shows run 20261206_020520 (server pid 23676, map rl_arena, mode vehicle_freeplay, --no-npcs) and dev-loop run 20261206_002739 (rl_arena/vehicle_freeplay) RUNNING; neither is Fun Counter Strike, so no FCS runtime was available to inspect.

OBSERVED FACTS
1) Readiness/proof at review time: ready=true, missing=[], score 10, state=in_review, owner=fcs-npc-speed-combat-investigation, 2 tasks. fcs-npc-regression-repro is in_progress with no proof; fcs-objective-correction is open. Structured proof remains stale/unproven with the newest rows still dated 2026-11-22: fcs-objective-correction=stale (source changed: src/npc/npc.cpp), fcs-objective-route-and-cross-team-combat=stale (src/npc/npc.cpp), fcs-npc-objective-gameplay=stale (src/npc/npc.cpp, npc-navigator.cpp, npc.h, server-npcs.cpp), issue-be1adb51b6ac=unproven (journal event predicate not found). No proof row covers any generation newer than 478.
2) Current source/build: git HEAD 7a156d0a; build/game/current.json generation 1059, status ok, generated 2026-12-06T01:58:18Z, total 201.5 s, changed sources src/entities/player-render.cpp, src/network/server-packet-chat.cpp, src/render/actor-rendering-module.cpp, src/vehicles/vehicle-render.cpp, source_root .dev/build-snapshots/game-dll-20261206T015457089527Z-6cabb7/source. dev-loop --status: lifecycle=game_build_succeeded, build=published_stale (latest_source=52, stale=True), published generation 1059, run=20261206_002739 RUNNING. The working tree is dirty for FCS owners (M src/npc/npc.cpp, M src/network/server-gamemode.cpp), so neither HEAD nor the gen1059 snapshot is a clean FCS source baseline.
3) DECISIVE NEW AVAILABILITY FACT: a recursive scan returns ZERO objective events anywhere in the retained logs tree: `rg -l '"event":"objective\.' logs` = 0 files. Both FCS journals cited by the two most recent substantive reviews are now pruned (Test-Path False): logs/2026-12-02/20261202_061614_01/server-01/events.jsonl (gen953-957, review 763) and logs/2026-12-04/20261204_143456/client-01/events-0008.jsonl (gen1026, review 838). So the only FCS objective evidence that ever existed on disk is now review-text-only and cannot be independently re-read.
4) A naive 'funcounterstrike' grep is a trap: the only file under logs matching the string is logs/2026-12-05/20261205_192908/server-01/events.jsonl, but it is a SANDBOX run (launch_mode=1 'current'; actor.loadout.spawned gamemode=sandbox; weapon_set_key=funcounterstrike) with no round.start and no objective events. It must not be cited as FCS objective evidence. Positive control: the string is present; negative control: the events are loadout/spawn only.
5) All on-disk round.start journals are mode=payload (20261206_020021, 20261206_015905, 20261206_015110_01, 20261206_014629, 20261205_235042, 20261204_234604). No FCS round is retained.
6) No durable FCS proof artifact exists: .dev/proofs and .dev/proof-artifacts do not exist, and no .dev/measurements report contains objective.plant/defuse. The acceptance target is currently unevaluable from any retained artifact.

INFERENCE / UNCERTAINTY
- High confidence in the availability facts: there is now zero retained FCS objective evidence on disk; the gen953-957 and gen1026 journals that grounded reviews 763 and 838 are both gone. This is an evidence-availability downgrade, not a behavior observation.
- Cannot attribute current behavior: no current-generation (>=1048/1059) FCS run exists; the FCS owner files are dirty, so there is no clean current-source FCS baseline either.
- The prior substantive conclusions (CT NPCs with objective_known=true but can_defuse=false, never entering the 6.0 m range; sub-60 tick rate ~22-36/s) remain credible but are now unverifiable from primary artifacts; treat them as review-text only until a pinned run exists.
- The two tasks cannot be advanced by another read-only review; the deciding check requires an owner write/run action.

CONTRARY EVIDENCE
- A HUMAN CT defuse completed on gen1026 with a ~299-tick hold (review 838), and review 713 reported a clean gen900 CT NPC defuse; so CT defuse is demonstrable on older generations, not globally broken. Both supporting journals are pruned, so this is now review-text only.
- In the gen953-957 run, 10 rounds ended by CT time with no plant, so CTs were not uniformly failing then.

brain_check build_resource_gaps: this activation sync surfaced build-resource sampling gaps for builds game-dll-20261206T020018792791Z-f9008a, game-dll-20261206T015457089527Z-6cabb7, game-dll-20261206T014906058193Z-2aafa7 (kind missing_build_resource_measurement, state completed). These are build-telemetry gaps, not evidence for or against this issue's acceptance; I am not inferring host pressure and did not append them here as unrelated chatter.

NEXT DISCRIMINATING CHECK (unchanged; now gated on durable capture)
One pinned Fun Counter Strike/dust2cyberiav4 run on the current published generation, requested through the root dev-loop, with an AUTHORITATIVE server journal that run.json names by pid/endpoint/map/generation, MULTIPLE rounds retained, and the journal plus a measure-events report copied to a durable proof path immediately (using the pinning proposed on issue-3f776ce60511) so it survives the next date-root prune. Per round record plant -> defuse-start -> objective.defused on both sites; every CT npc.objective-context distance_to_objective/assignment/route/goal/stuck_seconds through each fuse; performance.server-tick-window; and actual_mode/game_generation. Success = at least one CT NPC reaches at_objective=true/can_defuse=true and either completes a defuse on each site or is interrupted by an explicit alive/death cause, no alive CT held outside 6.0 m for the full fuse, achieved tick rate >=59/s during each completion, inside-range/non-death release share <10%. Re-point fcs-objective-correction proof to that journal with the exact npc source hash.

VERDICT: evidence (no new FCS behavior evidence; instead the two journals grounding reviews 763/838 are now pruned and a recursive scan finds ZERO objective events anywhere in logs, so acceptance is currently unverifiable from retained artifacts; the only 'funcounterstrike' file on disk is a sandbox weapon-set run with no objective events; current gen1059 has dirty FCS owner files; structured proofs remain stale/unproven with no row newer than generation 478. Not completion; not a current-code regression verdict because no current-generation FCS run exists). Human visual review not performed.

## Scheduled independent review

### 2026-12-07T05:56:27.919Z — export-monster-animations

A bounded independent review was queued as wake wake-46046221f36b after 1640 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-07T06:31:51.594Z — monster-limb-design

A bounded independent review was queued as wake wake-50908fd00771 after 1642 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-07T08:59:10.631Z — codex-rpg-lua-map

A bounded independent review was queued as wake wake-7ad6fe9ca2d3 after 1643 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (evidence)

### 2026-12-07T09:07:17.282Z — issue-review-sweeper

Reviewer: issue-review-sweeper

INDEPENDENT BOUNDED REVIEW (issue-review-sweeper, wake wake-7ad6fe9ca2d3, 2026-12-07T~09:00Z activation). Read-only: no source edit, build request, runtime started by me, lease, close, proof claim, or owner change. Live state preserved: evidence-watch lists one unverified TDM server pid 28064 (dust2cyberiav4, started 06:27Z, no journal); dev-loop run 20261207_044002_01 is NOT RUNNING. No Fun Counter Strike runtime was live, so nothing FCS-specific was available to inspect live.

OBSERVED FACTS
1) Readiness/proof at review time: ready=true, missing=[], score 10, state=in_review, owner=fcs-npc-speed-combat-investigation, 2 tasks (fcs-npc-regression-repro in_progress with no proof; fcs-objective-correction open). Structured proof remains stale/unproven with no row newer than 2026-11-22/gen478: fcs-objective-correction=stale ("source changed: src/npc/npc.cpp"), fcs-objective-route-and-cross-team-combat=stale (src/npc/npc.cpp), fcs-npc-objective-gameplay=stale (src/npc/npc.cpp, npc-navigator.cpp, npc.h, server-npcs.cpp), issue-be1adb51b6ac=unproven ("journal event predicate not found"), fcs-objective-progress-after-dash-guard=unproven.
2) Current source/build: HEAD fa2a9e59cb0530a8bb799f1d900e81e32b531f3c (2026-12-06 18:14:21 -0500). build/game/current.json: generation 1092, status ok, generated 2026-12-06T23:20:41.654Z, total 30.856 s, changed source src/vehicles/vehicle-system.cpp, source_root .dev/build-snapshots/game-dll-20261206T232010791995Z-a00735/source. dev-loop --status: lifecycle=stopped_waiting, build=published_stale (latest_source=5, stale=True), run=20261207_044002_01 NOT RUNNING, game-build idle. The FCS owner paths (src/npc, src/network/server-npcs.cpp, src/network/server-gamemode.cpp, config/behavior-profiles.json) are CLEAN in the working tree, unlike the prior several reviews that found dirty FCS owner files.
3) NEW ON-DISK FCS EVIDENCE since review id 890, which recorded zero objective events anywhere in logs: logs/2026-12-06/20261206_190303/client-01/events.jsonl (609,385,693 B, 584,079 lines; rotated siblings events-0065.jsonl 1.245 GB and events-0066.jsonl 262 MB contain no objective events). `rg -l '"event":"objective\.' logs` now returns exactly this one file. run.json: build_id 2026-12-06T19:03:00.569282Z:932e6f5d..., source_generation 5, server-01 (journal_path .../server-01/events.jsonl, mode field "Vehicle Arena - Rocket League Free Play", state stopped, pid null) and client-01 (pid 25084, state online, build_match=false). The server-01 journal directory does not exist; only client-01 files are on disk.
4) FCS segment identity: all 1801 module_generation fields in lines with server t<900 are 1088 (published generation at review is 1092). The FCS events are server-authoritative DUEL events embedded in the client-01 journal (e.g. objective.defused has process=server, pid=23824, instance_id=client-01); run.json names neither pid 23824 nor an FCS server. round.start mode=funcounterstrike participants=38 for rounds 1-10 (t=18.3..815.0); nothing FCS-specific is retained after t~865. Wall window ~2026-12-06T22:51-23:06Z.
5) Objective counts in the FCS segment (server events, t<900): round.start 10; plant-start 7, plant-interrupted 3, planted 4, exploded 1; defuse-start 28 (every one operator_kind=npc), defuse-interrupted 24 (all reason=released), defused 3. All 4 plants are site B (0 site A). Round outcomes: rounds 1,2,4,6,9 CT time wins (reason 3); rounds 3,5,8 CT objective wins (reason 2 at the defused tick); round 7 T objective win (exploded t=641.6). CT won 8 of 9 completed rounds.
6) Three CT NPC defuse completions (round.result at the same tick: winner_team=0, reason=2):
   - round 3 (cid 4): final start t=290.18 tick 17114 op 100018 dist 1.49 m; defused t=295.17 tick 17413 = 299 ticks / 4.98 s. 14 starts preceded it, operators rotating 100024 -> 100025 -> 100020 -> 100018.
   - round 5 (cid 6): start t=449.87 tick 26690 op 100025 dist 5.74 m; defused t=454.85 tick 26989 = 299 ticks / 4.98 s, on the first start.
   - round 8 (cid 9): start t=710.70 tick 42302 op 100021 dist 5.95 m; defused t=715.69 tick 42601 = 299 ticks / 4.98 s. 9 starts preceded it.
   All three holds are exactly 299 ticks (required 300) = ~60 ticks/s.
7) CT convergence differs materially from the 2026-12-04 gen1026 observation (review 838: 9 CT NPCs stayed 27.9-133 m away). npc.objective-context team 0, t<900: 1063 samples; 288 at_objective=true; 319 can_defuse=true; min distance 0.35 m; eligibility defuse_eligible=319, objective_state_not_actionable=572, outside_defuse_range=172. Team 1: 818 samples, plant_eligible=14.
8) Tick rate in the FCS segment: 1845 performance.server-tick-window rows; mean 60.2, median 60, p90 61, max 62, min 1; 1792/1845 >=59 ticks/s; 2 <=10. npc_max_ms >100 in 7/1845 windows (max 2244.6). players=1 in 1079 windows, 0 in 766. The fixed-60 Hz expectation is essentially met here, contrary to the gen953-957 (22.34 ticks/s) and gen803-805 (20-48 ticks/s in player-present windows) runs; occasional NPC-phase spikes remain.
9) Movement/combat load in the FCS segment: npc.stuck-episode 1734 (~120/min over ~865 s), movement-progress-failed 379, nav-plan-failed 635, nav-objective-fallback 216, stuck-recovery 129, area-escape 173, kill.reward 214, server.damage.applied 1458, npc.death 182, grenade-thrown 986, team-report 332, movement-metric 8874. npc.dash is 0 by that event name (dash activity appears under npc.technique, 64,638 rows), so dash counts are not comparable to older journals by event name.

INFERENCE / UNCERTAINTY
- Confidence is high in the recorded events themselves: defuse holds are all 299 ticks, round.result lands on the defused tick, and the accounting closes (7 plant-starts = 4 planted + 3 interrupted; 4 planted = 1 exploded + 3 defused; 28 starts = 24 interrupted + 3 defused + 1 open at segment end, the 639.88 start cut by the explosion).
- This is the first retained FCS objective journal since review 890 and it directly satisfies the CT-NPC-defuse clause of the acceptance (objective.defuse-start and objective.defused by CT NPCs) on generation 1088 at ~60 Hz with 3 completions. The previous "acceptance unverifiable from retained artifacts" state is partially lifted.
- It is NOT current-source proof: gen1088 vs published gen1092; run.json does not name the FCS server and carries a stale mode field; the journal is a client-01 file with embedded server events; source_generation=5 is a dev-loop counter, not a game revision; and the FCS segment is ~15 min of a 4-hour run.
- Site coverage is still one-sided: all 4 plants are site B. Site A is not demonstrated in this journal.
- The defuse hold is still fragile: 24 releases vs 28 starts; round 3 needed 14 starts and round 8 needed 9. Starts often occur at 5.7-6.0 m, at the 6.0 m interaction edge (round 3 released at 5.99 m with 287 progress). The event has no release-cause field, so the 24 releases cannot all be classified as range exit vs death vs other from this data alone.
- The ~60 Hz here vs ~22-24 Hz on gen953-957 is a run/generation difference; I cannot attribute it to a specific change without a controlled pair.

CONTRARY EVIDENCE
- T-side plant rate is better than gen953-957 (4 plants in 9 completed rounds vs 2 in 13) but still not "T plants every round"; 5 rounds ended by CT time with no plant.
- Review 713's gen900 site-A CT defuse and review 838's human-CT defuse remain review-text only (journals pruned); this run does not re-demonstrate site A.
- Movement/stuck acceptance is not met: 1734 stuck episodes in ~14.4 min, not per-actor normalized here.
- Review 890's zero-objective-evidence finding was accurate when made; the new journal appeared after it, so this is new evidence rather than a contradiction.

NEXT DISCRIMINATING CHECK
One pinned FCS/dust2cyberiav4 run on the current published generation (>=1092), requested through the root dev-loop, with an authoritative server journal that run.json names by pid/map/mode/generation (issue-b396205aaecf), retained/pinned against pruning: per round, plants on BOTH sites -> defuse-start -> objective.defused; per attempt the operator's sampled distance through the hold (to classify every release); the defuser's own damage/death; performance.server-tick-window; per-actor stuck/movement metrics. Success = >=1 completion on site A and >=1 on site B, no release while the defuser is alive and inside 6.0 m for the required ticks, achieved tick rate >=59/s during every completion, inside-range/non-death release share <10%. Re-point fcs-objective-correction's proof to that journal with the exact npc source hash and persist a measure-events report.

brain_check build_resource_gaps: 3 gaps this sync (game-dll-20261206T232010791995Z-a00735, ...T231149637884Z-769fb1, ...T224923970688Z-8a8000), each missing matched_prebuild_resource_baseline / host_commit_charge_and_limit / journal_aligned_live_mode_workload_and_frame_tick_metrics. All three gap_keys are already recorded in issue-136d4553ff92 and issue-b9edd402e658, so I appended no duplicate. Missing sample is unknown, never zero; no host-pressure inference is drawn here.

VERDICT: evidence (newest retained FCS objective journal, gen1088, 2026-12-06: 10 round starts, 4 site-B plants, 3 CT NPC defuse completions at 299 ticks/~60 Hz each, CT won 8/9 rounds; not completion because it is not current generation 1092, has no site-A plant, no authoritative server identity in run.json, a fragile hold with 24 releases, movement/stuck acceptance unmet, and the structured proof is still stale/unproven). Human visual review not performed.

## Scheduled independent review

### 2026-12-10T15:22:18.589Z — codex-architecture-todo-2026-12-10

A bounded independent review was queued as wake wake-78a3e0574c46 after 1902 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-10T15:57:45.827Z — rl-live-report

A bounded independent review was queued as wake wake-4b43d17a3d04 after 1903 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Scheduled independent review

### 2026-12-10T16:19:43.679Z — creator-studio-physics-playground

A bounded independent review was queued as wake wake-ef7df83c857f after 1908 completed work sessions (trigger=work_end). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (evidence)

### 2026-12-10T16:25:35.229Z — issue-review-sweeper

Reviewer: issue-review-sweeper

INDEPENDENT BOUNDED REVIEW (issue-review-sweeper, wake wake-ef7df83c857f, 2026-12-10 activation). Read-only: no source edit, build request, runtime started by me, lease, close, proof claim, or owner change. Live runtime untouched: dev-loop run 20261210_154414_01 (rl_arena/vehicle_freeplay, server pid 19732, client pid 27020) is RUNNING and is not Fun Counter Strike, so no live FCS runtime was available to inspect.

OBSERVED FACTS
1) Readiness/proof at review time: ready=true, missing=[], score 10, state=in_review, 2 tasks (fcs-npc-regression-repro in_progress with no proof record; fcs-objective-correction open). Structured proof is unchanged and still stale/unproven, newest rows dated 2026-11-22: fcs-objective-correction=stale (source changed: src/npc/npc.cpp), fcs-objective-route-and-cross-team-combat=stale, fcs-npc-objective-gameplay=stale, issue-be1adb51b6ac=unproven (journal event predicate not found), fcs-objective-progress-after-dash-guard=unproven. No proof row covers any generation newer than 478. user_context_recurrence on this issue is 6 distinct linked user messages (ctx-601820524b48, ctx-6caeb230a3c8, ctx-bbb526c3908c, ctx-c00ad9484fa1, ctx-27a4e225dea5, ctx-30fb73d48d8c); that is an issue-wide count, not a count for one requirement.
2) Current source/build: HEAD 8af2a754d7416ef1cc7421a3f2175a8a6b9c404d. build/game/current.json: generation 1176, status ok, generated 2026-12-10T16:06:54.866Z, total 110.113 s, changed source src/luau/luau-script-host.cpp, source_root .dev/build-snapshots/game-dll-20261210T160504746328Z-c924d6/source. dev-loop --status: lifecycle=source_changed, build=published_stale (latest_source=15, stale=True), published generation 1176, run 20261210_154414_01 RUNNING. The FCS owner paths (src/npc, src/network/server-npcs.cpp, src/network/server-gamemode.cpp, config/behavior-profiles.json) are CLEAN in the working tree.
3) The journal grounding the prior review (id 1016) is now GONE: logs/2026-12-06/20261206_190303/client-01/events.jsonl Test-Path=False. The gen1088 3-defuse analysis is again review-text-only. `rg -l '"event":"objective\.' logs` now returns only one run: logs/2026-12-09/20261209_192107/client-02 (17 retained ~100 MB segments plus events.jsonl).
4) NEW FCS JOURNAL IDENTITY: run.json for 20261209_192107 names only server-01 pid 2396 (mode field "Vehicle Arena - Rocket League Free Play", state offline, last event 2026-12-09T19:47:59Z, source_generation 15) and `rg objective` finds nothing in its server-01 files. The FCS events are server-authoritative events (process=server, pid 27652, instance_id=client-02) embedded in client-02 segments, wall window 2026-12-09T20:17:30Z..23:08:06Z. All 11,094 module_generation occurrences in the retained client-02 segments are 1136 (published generation at review is 1176). run.json names neither pid 27652 nor any FCS server, so run-level discovery still cannot find this segment without a raw grep.
5) FCS VOLUME (gen1136, dust2cyberiav4): round.start rounds 1..104 with none missing; round.result 103 (round 104 still open at segment end). Results by (winner,reason): CT objective (0,2)=45, T objective (1,2)=45, CT time (0,3)=13. plant-start 107 (site A 44, B 63), planted 91 (A 37, B 54), exploded 45 (A 28, B 17), defused 45. Every defused hold is exactly 299 ticks (required 300) from its final defuse-start, same operator. By planted site: 37 defuses on B, 8 on A. Operators: 43 NPC (100018-100026 range) and 2 human (operator 1, rounds 1-2). defuse-start 221 (218 npc, 3 player), defuse-interrupted 168, all reason=released, median progress 35 ticks, only 3 releases at >=250 progress ticks.
6) SITE ASYMMETRY: site B resolved 54/54 planted (37 defused, 17 exploded); site A resolved 36/37 (8 defused, 28 exploded) with the final A plant (corr 105) open at segment end. CT NPC defuse is demonstrated on both sites on gen1136, but on site A it is the minority outcome (8 of 36 resolved), the reverse of B.
7) TICK RATE: 10,143 performance.server-tick-window rows, all pid 27652, mode=funcounterstrike, map=dust2cyberiav4; tick_count median 60, mean 57.52, >=59 in 8,431/10,143 windows (83.1%), <=10 in 46 windows; npc_max_ms >100 in 525 windows (max 7121.877 ms); players=1 in only 226 windows, 0 in 9,917. Defuse-hold wall rate: 34/45 holds at >=59 ticks/s (299 ticks / ~4.98 s typical), but 11 slower, slowest corr 9 at 12.3/s (299 ticks over 24.22 s), corr 10 at 29.1/s, corr 6 at 46.5/s, corr 11 at 49.5/s. The slow holds cluster in early correlations; cause (stall, pause, host load) is not recorded in these events.
8) CONVERGENCE / MOVEMENT LOAD: npc.objective-context for team 0 (CT): 5,583 samples, 929 at_objective=true, 1,085 can_defuse=true, eligibility defuse_eligible=1,085 / outside_defuse_range=1,559 / objective_state_not_actionable=2,939, min distance 0.10 m. npc.stuck-episode: 10,464 over a 10,249 s span (61.3/min across 19 distinct actors; team 1: 5,894, team 0: 4,570; state CHASE 10,252/10,464; static_wall_contact=true only 223). players were 0 in 98% of tick windows, so this is predominantly an NPC-only FCS segment, not human-assisted.

INFERENCE / UNCERTAINTY
- Confidence is high in the recorded events: accounting closes per round (299-tick holds, round.result on the defused/exploded tick, wins accumulate 45/45/13=103), and no round number in 1..104 is missing.
- This is by far the strongest FCS objective evidence retained to date: 104 rounds, both sites planted repeatedly, 45 defuses of which 43 by CT NPCs. It directly satisfies the CT-NPC-defuse clause of the acceptance behaviorally on generation 1136, and it supersedes the single-round gen1026 human-defuse observation (review 838) and the 3-defuse gen1088 segment (review 1016, now pruned).
- It is NOT current-source proof: gen1136 vs published gen1176 at HEAD 8af2a754; the FCS segment lives in client-02 journals, not an authoritative server journal named by run.json; no durable pinned proof artifact exists (.dev/proofs and .dev/proof-artifacts absent, no measurement report for this run found), so this journal is exposed to the same pruning that removed the gen953/gen1026/gen1088 journals; the structured proof is still stale/unproven with no row newer than gen478.
- Release classification remains impossible from these events: defuse-interrupted carries only reason=released (no death/range/cause field), so the 168 releases (76% of 221 starts) cannot be split into death vs range-exit vs other. Median release progress is 35 ticks, i.e. most releases are early, not near-complete holds like the gen1088 edge releases.
- The 11 sub-59/s defuse holds and 525 npc_max_ms>100 windows cannot be attributed to a specific cause from this journal alone; no host-resource sample is aligned to them (see gaps below).

CONTRARY EVIDENCE
- The original regression claim (CT NPCs stuck at spawn, never converging) is contradicted on gen1136: 1,085 can_defuse samples and 43 NPC defuse completions over 103 rounds.
- CT time wins (13) with no plant show T does not plant every round here, contrary to the ideal-rush expectation in the earliest user context; plant rate is 91 plants in 103 completed rounds, high but not universal if counting no-plant rounds (plant-start rounds are not directly countable where a round ended before any plant-start; 13 CT-time results are the no-plant upper bound).
- Movement/stuck acceptance is still unmet: 10,464 stuck episodes is not per-actor normalized in the acceptance, and CHASE-state stuck dominates.

NEXT DISCRIMINATING CHECK
One pinned FCS/dust2cyberiav4 run on the current published generation (>=1176, clean FCS source identity), requested through the root dev-loop, with an AUTHORITATIVE server journal that run.json names by pid/map/mode/generation (issue-b396205aaecf), and the journal plus a measure-events report copied to a durable proof path immediately on capture so pruning cannot orphan it (issue-3f776ce60511). Success = >=1 CT NPC defuse completion on site A and >=1 on site B on the current generation, achieved tick rate >=59/s during EVERY completion (gen1136 failed this in 11/45), no release while the defuser is alive and inside 6.0 m (requires a release-cause/distance/death field or per-attempt distance sampling to evaluate; currently unclassifiable), inside-range/non-death release share <10%, and per-actor stuck rates reported. Re-point fcs-objective-correction proof to that journal with the exact npc source hash.

brain_check build_resource_gaps: 3 new gaps this sync (game-dll-20261210T160504746328Z-c924d6 gen1176, game-dll-20261210T160126732313Z-2afcde, game-dll-20261210T155254043855Z-b88bc5), each missing matched_prebuild_resource_baseline / host_commit_charge_and_limit / journal_aligned_live_mode_workload_and_frame_tick_metrics. None of the three gap_keys was present in the issue-136d4553ff92 or issue-b9edd402e658 briefs at check time, so I appended one bundled evidence suggestion for all three to issue-136d4553ff92. Missing sample is unknown, never zero; no host-pressure inference is drawn for the slow defuse holds above.

VERDICT: evidence (newest and largest retained FCS objective journal, gen1136, 2026-12-09: 104 round starts, 91 plants on both sites, 45 defuses all exactly 299 ticks, 43 by CT NPCs including 8 on site A; not completion because it is not current generation 1176, the authoritative server journal is not named by run.json, no durable pinned artifact or measure-events report exists, 11/45 holds ran below 59 ticks/s, 168/221 defuse starts were released with no cause field to classify them, stuck load remains high, and structured proof is still stale/unproven beyond gen478; the prior gen1088 journal is now pruned). Human visual review not performed.
