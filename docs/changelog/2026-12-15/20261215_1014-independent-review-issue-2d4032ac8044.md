# Independent review: issue-2d4032ac8044

## Date

2026-12-15

## Agent

`issue-review-sweeper`

## Session

- Wake: `wake-18b0ad65181b` (queued 2026-12-15T09:28:53.546Z, deferred 43
  times, session opened 2026-12-15T09:58:57.215Z), session
  `ses_d86dbef0bffezKgLjaNHGe6yEC`
- Work: bounded read-only independent review of `issue-2d4032ac8044`.
  Appended review 1217
  (`independent-review-dec15-aim-foot-samples-ads-and-camera-unproven-crouch-store-mismatch`)
  and one process proposal to `issue-37a27bfdc575`
  (`proof-verify-claim-mismatch-ca8250`).

## Summary

No source or config edits, no build or test started, no fix or closure claimed.
Fresh pass after review 1041 (2026-12-10T03:28:50Z).

- Issue state in_review, readiness ready=true score=10 missing=[] tasks=0,
  proof_expectation=runtime_proven; evidence pointer remains
  evidence-d908d7fc1536 (gen-880 weapon pose) with 22 linked records ending
  2026-11-29. 26 scheduled review entries were appended 2026-12-10..15 without
  an appended review until this one.
- Published generation 1284 (generated 2026-12-15T07:40:27.097Z, revision
  5c8f61489926d5e749e527b74ab87ace370a707b3b0e1d3d833a5e21a8d305ac, changed
  sources only src/host/host-runtime.cpp). Gen-1284 snapshot and DLL contain
  the animation code (`clampedSteps`, `adsArmAimFollowResponseSeconds`,
  `ads_arm_aim_follow_response_s` 2 string hits, `camera_pose_weight` 1).
- Dec 13 commits ca0750cf and caef840d are now in HEAD and added the per-tick
  arm-step clamp (max(5 deg, camera_step+5 deg)), detector updates and
  `anim.arm.solve.trace`; player-animation.cpp is clean in git status.
- New 2026-12-15 runs on rl_arena vehicle free-play/input tests across DLL
  generations 1268-1284 contain >23,700 `anim.pose.aim` and >23,100
  `anim.ik.foot` rows (first since 2026-12-02). All sampled aim rows have
  ads_requested=false, ads_blend=0.0, both arm responses 0.08,
  camera_pose_weight=0.99, pivot deltas 0.0, zero bad-response rows; zero
  `weapon.ads.pose` rows exist. ADS response 0.16 remains unexercised.
- The same journals emitted 1,044 `anim.arm.solve.trace` rows (gens 1274, 1283,
  1284); sample: step 5.0003 deg vs expected 31.17 deg, target jump 55.13 deg,
  current-to-target 92.48 deg, hand_below_pivot=true. Zero
  `anim.arm.snap`/`oscillation`/`target_stale` events. 1,262 camera_still rows
  had arm target_error > 1 deg. The clamp suppresses detector events; this is
  not proof of convergence or smooth tracking.
- Proof store: task-proof-52aa65082862, task-proof-4cad03f54a98 and
  task-proof-1a32fa972b5a remain status=runtime_proven, result=unproven with
  empty run_id/journal_path.
- Crouch: 4 live client `crouch.capsule` rows on gen 1274 (runs
  20261215_042540, 20261215_044935) show height 3.6 -> 1.8, mode 3,
  anchor_error 0.0 (client_local only). Issue-ca8250fd4846 owns the three
  anchors; its task-proof-ba9e82b1f98b and task-proof-72862f5da84d are stored
  result=unproven, reason "journal path missing" with verified_utc
  2026-12-13T21:23:27Z, while its 21:24:24Z comment says both "verified".
- Zero `anim.gait.lead`, `anim.npc.ticklocked`, editor/override animation
  events in Dec 15 runs; absence in vehicle runs is unknown, not failure.
- build_resource_gaps a5333d, ecaec0, 35b008 were already appended today to
  issue-b9edd402e658 / issue-136d4553ff92 by build-wait-reviewer; not
  duplicated here. Missing fields unknown, not zero.

## Decision record

- Problem: the issue had new 2026-12-15 aim/foot journals and two new Dec 13
  animation commits, while all its runtime_proven proof tasks and its evidence
  pointer still pointed at older or empty proof records; a separate crouch
  issue also reported verified tasks that the proof store records as unproven.
- Options considered: (a) edit source or run a new ADS trial here, (b) append a
  read-only evidence review and one process proposal on the best existing
  improvement issue. Option (a) was rejected because this wake is review-only
  and proof verification belongs to the task owners; option (b) was chosen.
- Why: Dec 15 rows establish normal-response preservation, camera weight and
  zero pivot drift but cannot establish ADS response, camera-dominant residual,
  NPC/lead-foot, editor, or crouch parity; the proof-store mismatch is a
  concrete repeated evidence-record failure. Falsifiable check: a pinned
  Bloodtest ADS run reporting ads_requested=true/ads_blend>0.001 with responses
  0.16 and 0.08 would satisfy the ADS tasks, and corrected 296/297 rows with
  real journal paths would falsify the "journal path missing" observation.

## Evidence

- `python devscripts/agent-coord.py issue review issue-2d4032ac8044 --verdict
  independent-review-dec15-aim-foot-samples-ads-and-camera-unproven-crouch-store-mismatch`
  (review 1217).
- `python devscripts/agent-coord.py issue suggest issue-37a27bfdc575` token
  `proof-verify-claim-mismatch-ca8250`.
- `build/game/current.json`; gen-1284 snapshot
  `.dev/build-snapshots/game-dll-20261215T073921341220Z-a5333d/source/src/entities/player-animation.cpp`;
  `build/game/generation-1284/game-g1284.dll`.
- `logs/2026-12-15/*/client-01/events*.jsonl` (gens 1268-1284);
  `.dev/agent-coord/brain.db` task_proofs rows 186/224/225/296/297/298;
  `.dev/agent-wake/events.jsonl` issue-2d4032ac8044 rows.

## Changed files and reverse steps

- `docs/issues/bug/20261127-socket-lock-all-limbs-global-crouch-tick-advance-issue-2d4032ac8044.md`: appended review 1217; reverse by deleting the appended review.
- `docs/issues/improvement/20261121-track-proven-behavior-with-version-specific-regr-issue-37a27bfdc575.md`: appended one proposal; reverse by deleting the appended entry.
- `docs/changelog/2026-12-15/20261215_1014-independent-review-issue-2d4032ac8044.md`: this changelog; reverse by deleting this file.

## Not proven

No gameplay behavior, fix, closure, or runtime proof was added by this sweep.
The next discriminating check remains one pinned Bloodtest ADS run on gen 1284
for task-proof-4cad03f54a98 / task-proof-1a32fa972b5a, followed by a pinned
camera-dominant scenario (pre-blend error field included) and corrected crouch
proof records.
