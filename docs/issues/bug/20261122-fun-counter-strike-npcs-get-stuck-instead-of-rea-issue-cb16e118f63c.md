# issue-cb16e118f63c: Fun Counter Strike NPCs get stuck instead of reaching objectives

## Human report (verbatim, immutable)

> can u amke it so npcs in fun counter strike mode dont run into corners and instead chase the objective and kill each other no rnning into corners, just behave like how spec  sas


## Scheduled independent review

### 2026-11-30T00:16:38.628Z — rpg-profile-sync

A bounded independent review was queued as wake wake-68d99e8c09b9 after 1051 completed work sessions (trigger=sync). The review is pending; this scheduling event is not evidence that the issue is fixed. The reviewer is instructed to append evidence, counterevidence, and a next check.

## Review (evidence)

### 2026-11-30T02:25:08.162Z — issue-review-sweeper

Reviewer: issue-review-sweeper

INDEPENDENT BOUNDED REVIEW (issue-review-sweeper, wake wake-68d99e8c09b9, 2026-11-30T00:16Z activation). Read-only: no source edit, build request, runtime started, lease, close, owner change, or proof claim. Only existing journals and coordination state were inspected.

SCOPE NOTE
This issue overlaps the canonical FCS tracker issue-be1adb51b6ac, which already has an owner (fcs-npc-speed-combat-investigation), tasks, and far more history. issue-cb16e118f63c is ready (score 8, missing=[]) but has state=new, owner empty, 0 tasks, 0 linked proofs. Treat this review as evidence for the shared FCS behavior, not a new parallel fix track.

OBSERVED FACTS
1) Proof/evidence state: no task_proof record points at issue-cb16e118f63c. Its structured evidence still cites run 20261122_011031 / server-01 / generation 437, but that run directory does not exist on disk (logs/11-22-2026 holds only flat Server_log_*.txt / Gameterminal_log_*.txt, no per-run journals). The original cited artifact is gone, so that evidence is unreproducible from disk.
2) Journal availability: I searched all logs for JSON run manifests whose mode is fun counter strike. Only ONE FCS run.json survives: logs/2026-11-29/20261129_204856/run.json (mode "fun counter strike", map dust2cyberiav4, launch_mode 45). The earlier canonical-issue review at 2026-11-29T20:11Z had correctly reported no FCS journal on 11-29; this run was created at 20:48Z, 37 min later, so it is newly discoverable evidence, not a contradiction of that review.
3) Newest surviving FCS run identity: run 20261129_204856, game_generation 900, game-g900.dll sha256 55dd66fcd1c134c27c5b2ae9b962c51c05f31670f8dca08c92bddccc4da47b2a, EXE 2026-11-29T20-18-47.249742Z sha256 44f9cc77..., profile .dev/tmp/damage-queue-fcs.json, 20-NPC roster, started 20:48:56Z, stopped 20:52:21Z, ~203 s simulated. Journal logs/2026-11-29/20261129_204856/server-01/events.jsonl (39.5 MB). It was a damage-queue test by another agent, not an objective/defuse acceptance run.
4) Movement/objective behavior in that run: npc.nav.goal-reached=77 events across 14 distinct actors (of ~19 live); total_count in npc.trace reached 19. So a majority reached at least one navigation goal and not all actors were spawn-trapped.
5) Stuck signal is still present but transient: npc.stuck-episode=672, and ALL 672 have reason=recovered (states CHASE 649, PATROL 18, RETREAT 5). net_displacement average 7.9 units (min 0.016, max 161); static_wall_contact=true on only 25/672 (3.7%); wall_avoid_count>0 on 300/672 (44.6%). The 12 episodes with net_displacement<0.5 units are spread across 8 different actors and different times (e.g. actor 100016 at t=33.9 and t=37.9; actor 100013 at t=17.2 and t=194.6), i.e. no single indefinite corner hold in this window.
6) Combat: server.damage.applied=106, all attacker_type=npc/target_type=npc and all cross-team, source=physical_contact; npc.projectile-created=274; npc.grenade-thrown=149. kill.reward=41 (all victim_is_npc); only 4 are killer_is_npc (2 revolver, 1 swordsword, 1 chainsaw); 37 kills are weapon=fire (environment/other). Two rounds resolved, both winner_team=0 (CT).

INFERENCE / UNCERTAINTY
- High confidence in the gen900 counts above (direct recount of the exact journal).
- The gen900 run is 19 generations behind current source (build/game/current.json generation 919, generated 2026-11-30T00:10:49Z), so it does NOT prove the current tree. It is diagnostic only.
- The recovery-labeled stuck episodes and broad goal-reached coverage are consistent with the corner-lock symptom being largely mitigated as of gen900, but the 39.5 MB journal and a single ~3 min damage-queue profile are not an acceptance run.
- Whether NPC-vs-NPC lethality (only 4 direct kills) meets the user's "kill each other" bar is unresolved; most kills were fire-sourced.

CONTRARY EVIDENCE
- 672 recovered stuck episodes in 203 s (~0.17/actor/s) is a high background rate; 25 static-wall-contact and 12 near-zero-displacement episodes show corner contact still occurs, just briefly.
- 6 of ~19 live actors logged no npc.nav.goal-reached, so "every NPC reaches objectives" is not demonstrated.
- Only 4 direct NPC-on-NPC kills; not enough to claim combat acceptance.

NEXT DISCRIMINATING CHECK
One pinned FCS/dust2cyberiav4 run on the current published generation (>=919), requested through the root dev-loop and kept alive long enough for >=2 rounds. Success = (a) >=90% of rostered NPCs log npc.nav.goal-reached or a plant/defuse interaction; (b) no single actor holds net displacement <2 units for >5 s while state=CHASE; (c) at least 8 direct killer_is_npc + victim_is_npc kill.reward events. Persist a measure-events report immediately (journal rotation already deleted the 20261122 artifact). Re-point any task proof to that journal with the exact npc source hash.

VERDICT: evidence (new gen900 FCS journal is real and shows broad goal progress plus cross-team NPC damage, but it is 19 generations stale, is not an acceptance run, and the issue's originally cited journal is pruned). Human visual review not performed.

## Agent suggestion

### 2026-12-04T03:11:52.521Z — npc-nav-tile-stitch

Root-cause evidence 2026-12-04 (agent npc-nav-tile-stitch): run 20261204_023526, game DLL generation 1017, map dust2cyberiav4, mode funcounterstrike. Objective selection is correct: team.site-choice B, T goal MoveToObjective, objective_known=true. The tiled Recast bake never set borderSize, so its 32 m tiles do not stitch: all 4,108 successful npc.nav.result routes are 8.8 m median / 44.6 m max (one 32 m tile diagonal); T spawn to site A is a 10.6 m 'success' for a 292 m goal. T actors hold at x approx -705 for 120 s and replan 'finished' into the same stub. Fix in progress: tile border (walkableRadius+3), reject DT_PARTIAL_RESULT corridors as non-authoritative, and add a startup npc.navmesh.connectivity canary.
