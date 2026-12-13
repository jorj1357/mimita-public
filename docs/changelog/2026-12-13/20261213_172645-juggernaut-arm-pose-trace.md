// 2026-09-06 12:00 EST
/* purpose
* record exact source-trace evidence and the runtime blocker for the Juggernaut arm pose report
* separate observed implementation from unverified live behavior
* preserve the next discriminating check for the claimed issue task
* this file DOES NOT claim the arm behavior is fixed
* this file DOES NOT replace the animation specification or issue evidence ledger
* this file DOES NOT claim human visual acceptance
*/

# Juggernaut arm pose trace

# Task

- Task ID: pose-aim-build-runtime-proof
- Session ID: session-72ffb5062b03
- Owner: juggernaut-arm-pose-fix
- Focus: Trace why Juggernaut player arms look low while walking
- Summary: Traced the configured role, avatar animation set, arm-aim gates, and existing runtime probe. The shared animator already targets camera direction at 0.99. No live Juggernaut player process was available, so the first failed runtime stage is not yet known. Recorded the source trace and next discriminating runtime check in issue-7c963343e9bf.
- Status: BLOCKED: no live player pose sample; published dev-loop artifact is stale and a batch is pending
- Date, time, timezone: 2026-12-13T17:26:45Z (UTC)
- Branch: codex/creative-studio
- Base commit: 93b972e721c248efcc3f9b45388acd380947eb82
- Final commit: 93b972e721c248efcc3f9b45388acd380947eb82

# Pre-existing changes

- The shared checkout already contained many unrelated modified and untracked files at task start, including work in Luau, RocketSim, networking, vehicle physics, dev-loop, and other issue/spec files. Those paths were not edited by this session.
- This session appended one source-trace note through `agent-coord issue suggest` to issue-7c963343e9bf. No C++ source, animation asset, gamemode config, or player setting was changed.

# Finding

Juggernaut role `juggernaut_mode_juggernaut` resolves to avatar `monsternormal`, weapon set `juggernaut_mode`, and starting weapon `heavy_shotgun`. The `juggernaut_arcade` actor preset forces first-person perspective. `monsternormal` uses the imported `mimita_sizing_6_walk` clip and has no per-avatar procedural override, so the procedural aim defaults apply (`enabled=true`, `absoluteArms=true`).

`Player::updateProceduralAnimation` applies a camera-facing arm correction with `cameraPoseWeight=0.99`, but only when all four conditions pass: `aimCfg.enabled`, `aimCfg.absoluteArms`, the selected clip permits `aimLayer`, and `hasAimData`. The walking clip has no `aimLayer:false` override. Increasing a global JSON aim weight is therefore not an evidence-backed fix; the active code already uses 99% camera-facing orientation.

The existing `anim.pose.aim` event includes camera-to-arm angular error, and `anim_tether_probe` selects the local actor for one-hertz animation diagnostics. The event does not report the four arm-aim gate values. A future source change can make those gates visible and trigger the probe automatically for Juggernaut, but no such code was changed in this trace.

# Runtime evidence

- `python devscripts/evidence-watch.py list --json` returned no live MiMITA processes.
- Existing run `20261213_171649` resolved to `juggernaut_duel`, but the server journal reports it waiting for required clients. Its client journal contains no `anim.pose.aim` event. It cannot prove the reported player's walking pose.
- `python devscripts/dev-loop.py --status --json` reports `build_status=published_stale`, `latest_build_stale=true`, and `batch_pending=true`. The currently published artifact is from 2026-12-10. No behavior claim is based on that stale artifact.

# Decision record (no source or config change)

## Change: require a live arm-gate and barrel sample before tuning

- Problem and observed evidence: The user reports low arms and excessive upward aiming in Juggernaut. Source already applies 0.99 camera-facing arm orientation. The four conditions that enable it and the final barrel orientation have not been measured in a live Juggernaut player run. Issue: `issue-7c963343e9bf`.
- Options considered:
  1. Raise a global arm-aim JSON weight: rejected because the visible camera-facing correction is currently hardcoded at 0.99 and the trace did not show that this value is the failed stage.
  2. Change the walk clip's arm rotations: rejected because the clip permits AimBody and changing it could mask a missing aim gate or weapon attachment error.
  3. Capture the arm gates, final camera-to-arm error, and camera-to-barrel error in a pinned Juggernaut player run, then change only the first proven failing owner: chosen.
- Why this option: It distinguishes a skipped aim layer from a correctly aimed arm with a misaligned held weapon, without adding a global pitch fudge or changing other modes.
- Falsifiable check: In a pinned Juggernaut player run, the aim gate fields are all true during standing and walking; camera-to-arm and camera-to-barrel errors remain within the declared measurement tolerance; a centered target is hit through the authoritative path. If the arms still appear low while these measurements pass, the rig/mesh orientation is the remaining owner.
- Rollback: No behavior was changed; remove only this changelog and the appended issue discussion note if this trace is rejected.

# Changed work

- `issue-7c963343e9bf`: recorded mode/avatar/loadout trace, the existing 0.99 arm correction, the gated runtime sample, and the next proof steps.
- No source or config changes. No build or runtime proof was performed in this session.

# Validation

- Read routed animation and runtime validation requirements.
- `python devscripts/changelog.py --validate docs/changelog/2026-12-13/20261213_172645-juggernaut-arm-pose-trace.md` must pass before completion.
