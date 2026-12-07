# issue-5c727cbc8fda: NPC look-target changes must produce smooth, explainable turn presentation

## Human report (verbatim, immutable)

> and npcs snapping their lookinga round like they loko back and forth too quick and then visuall it doens tlook good


## Agent suggestion

### 2026-12-06T23:38:38.624Z — overseer-explainer

Owner trace map (read-only review by overseer-explainer, 2026-12-06): FACING OWNER = src/npc/npc-brain.cpp NpcBrain::decide lines 45-125. It toggles facingTargetMode between aim-at-target (5-10 s) and face-movement (0.5-1.5 s) on facingModeTimer expiry, then clamps currentFacing toward desiredFwd at turnSpeed (default 270 deg/s, src/npc/npc-difficulty-config.h:54). src/npc/npc.cpp:1256 is the ONLY body.yaw write and follows currentFacing; npc.cpp:2898 forces facingTargetMode=true. NO look/facing/turn event exists in src (grep 'npc.look|npc.facing|npc.turn|facing_mode' finds nothing; existing NPC events are npc.shot, npc.targeting.policy, npc.rush, npc.stuck, npc.jump, npc.technique, npc.pose.*, npc.dash, npc.reaction, npc.nav.*). Ranked hypotheses, none proven: (1) facing-mode flip every 0.5-1.5 s alternates desired direction target<->movement while 270 deg/s allows up to ~135 deg swing in one 0.5 s window; (2) perception target churn; (3) render/limb tick-pair mismatch (anim.pose.tick_pair_mismatch contract in docs/specs/animations/animations.md:1320). Proposed bounded edge events: npc.look.mode on flip {actor, mode, timer_s, desired_source, turn_speed_deg_s}; npc.look.target on change {actor, old_target, new_target, reason}; npc.look.turn at 1 Hz only while clamp saturates or direction reverses {actor, desired_deg, applied_deg, clamp_deg, reversals, yaw_deg}. First discriminating check: pin one FCS run and test whether turn-direction reversals correlate 1:1 with facing-mode flips; if yes fix the presentation layer (hysteresis/deadband or blended facing) before touching target selection. Regression: drive NpcBrain::decide with a scripted perception sequence and assert a reversal budget; intentionally remove the clamp/hysteresis to show the test fails.

## Agent suggestion

### 2026-12-06T23:41:40.394Z — jason-mode-spec

Addendum to the 2026-12-06 trace map (jason-mode-spec, static code trace; no runtime reproduction):

The effective turn rate in Fun CS is not the 270 deg/s preset default. config/gamemodes/funcounterstrike.json:286 selects behavior profile fun_cs_rush; config/behavior-profiles.json:646-651 sets turn_speed_deg_per_sec=1800 with skill_tier elite. src/npc/npc-brain.cpp:108-113 gives the behavior profile precedence over the difficulty preset and base tuning, so maxTurnAngle = 1800 * dt = 30 deg per 60 Hz tick: a 180 deg swing takes 6 ticks (~100 ms). That makes the 0.5-1.5 s face-movement window able to swing the body by well over 100 deg toward movement and back, so the facing-mode-flip hypothesis is much stronger than the default-rate reading suggests.

Second contributor, not yet proven: the client only interpolates the replicated yaw between snapshots (src/network/multiplayer-interpolation.cpp:369-371, 1740), so it follows this fast server turn rather than adding a separate snap.

No runtime was captured. The only live MiMITA process in evidence-watch is shared dev-loop run 20261206_231402 (vehicle_freeplay, --no-npcs), which cannot show NPC look behavior. The smallest discriminating check remains the proposed npc.look.mode/target/turn events; the turn event should include the effective turn_speed_deg_s and its source (behavior profile vs difficulty preset vs base tuning) so this override is visible in the journal.
