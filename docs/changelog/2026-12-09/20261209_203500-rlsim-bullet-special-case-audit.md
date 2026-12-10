// 2026-12-09
/* purpose
* record the RLSim/Bullet vs MiMITA physics special-case audit session
* preserve context, journal, and issue linkage for the next fix slice
* this file DOES NOT claim any behavior change or human acceptance
*/

# RLSim/Bullet special-case audit

# Task

- Task ID: wake-680534cdf04e
- Session ID: wake-680534cdf04e
- Owner: payload-cart-contact-probe
- Focus: Rocket League physics parity audit (ctx-d8ed21e965d6)
- Summary: Compared MiMITA vehicle/physical-entity/ball code against RocketSim c2baacb8 and vendored Bullet 3.24; inventoried remaining special cases with file:line, verified top claims in source, and mined pinned RL journals (20261209_202037 gen 1136, 20261209_065040_01 long run). Appended ranked fix order F1-F6 and gravity-gun prerequisites to docs/specs/vehicles/bullet-vs-mimita-parity-audit.md. No source behavior changed.
- Status: completed; audit only, fix slices pending creator drive-test
- Date, time, timezone: 2026-12-09T20:35:00+00:00
- Branch: codex/creative-studio
- Base commit: efe18126ccb1e4bc3b987a2cda47040166220a5d
- Final commit: efe18126ccb1e4bc3b987a2cda47040166220a5d

# Requested behavior

- Compare RLsim and Bullet physics code to our code; list special cases we still have that Bullet does not, and what is wrong.
- Look at live/pinned journal events for issues.
- Explain how to get it right according to the reference code; strengthen the physical-entity system so a GMod-style gravity gun is possible later, Rocket League first.
- Note the gravity-gun idea as a repeated request in the AI workflow.

# Decision record

## Change: Audit-only delivery with ranked fix slices F1-F6 (no code fix this session)
- Problem and observed evidence: ctx-d8ed21e965d6 on issue-76c1a6c2ff82; verified dodge accel units error (rl_soccar.json:74-75 ships 224/260 vs converted 21.50/24.96 in its own comment), clipInv x10 branch (vehicle-system.cpp:3272), ball midpoint lever (physical-entity.cpp:3054); journals run 20261209_202037 (landing FAIL, bounce rebound 0.34 m/s) and 20261209_065040_01 (wall.gap x224, bounce x10 to 1.98 m/s).
- Options considered:
  1. Fix the dodge units bug immediately in code - rejected because the recovery plan requires creator-selected slices with visible drive-test before behavior changes, and a code fix needs the build-approval flow plus a pinned run.
  2. Audit-only with falsifiable fix order F1-F6 in the parity spec - chosen because it satisfies the issue acceptance (every special listed with owner/reference/proof gap, no fix claimed from source alone) and sequences the shared-solver work gravity gun needs.
- Why this option: it keeps one diagnosed owner per slice, avoids stacking unreviewed physics changes, and leaves exact next steps for the creator's first drive-test.
- Falsifiable check: F1 slice passes only when vehicle.flip shows uncapped ramp to cap (time-to-cap ~0.26s at 5.5 or creator-chosen 9.5 behaviour) and actual_rotation_deg_total >=350 uncancelled in a pinned rl_arena run; audit itself is falsified if any listed special case is found unreachable on rl_soccar profiles.
- Rollback: revert the spec addendum commit; no runtime behavior was changed.

# Evidence

- Spec: docs/specs/vehicles/bullet-vs-mimita-parity-audit.md (Addendum 2026-12-09)
- Issues: issue-76c1a6c2ff82 (audit suggest appended), issue-bd35df734e99 (gravity-gun repeat mention + RL-first sequencing), issue-fdaeea93b8bb (workflow routing note)
- Journals: logs/2026-12-09/20261209_202037 (scenario-results rocket_landing_rear_wheels_v1 FAIL), logs/2026-12-09/20261209_065040_01/server-01 (rg counts + sampled rows)
- Live run at intake 20261209_192107 was grasslands RPG, not RL; no live RL proof claimed. Human acceptance: none (creator drive-test still required per slice).
