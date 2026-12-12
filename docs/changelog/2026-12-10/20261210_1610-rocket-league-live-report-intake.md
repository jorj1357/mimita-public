# Rocket League live report intake — 2026-12-10

## Summary

- Routed the reported damage/blood symptom into `issue-d1f8fbc9e984` with reproduction, expected behavior, acceptance, evidence limits, risk, and proof expectations. Exact supporting excerpts and context `ctx-2d019bbbfa25` are linked.
- Appended the creator's handling, wall contact, rear/side landing, camera, ball contact, sound, collision visualization, and Skyline shell requirements to the discussion for `issue-76c1a6c2ff82`. The complete comparison matrix follow-up is linked as `ctx-4fdf77ef33db`.
- Recorded the intake and unresolved ball-speed conflict in `docs/specs/vehicles/rocketsim-parity.md`. No gameplay source, config, or physics values changed.
- Confirmed `config/command-aliases.json` already contains `vb` → `va_infboost 1`.

## Evidence

- `python devscripts/evidence-watch.py list --json` returned no matching MiMITA process. No live controller gameplay journal was available to identify the damage source or reproduce the reported handling symptoms.
- `python devscripts/dev-loop.py --status --json` described run `20261210_154414_01` on `rl_arena`, but only `server-01` was online with `roster_count=0`; the artifact was stale and a game batch was pending. It is not evidence of the creator's current client gameplay.
- Prior issue evidence reports five consecutive gen1159 ball-handoff scenarios with zero snap divergence and a separate car-hit scenario with zero snaps (`issue-76c1a6c2ff82`). The newly reported snap remains to be reproduced.
- Source check: `rlParityWheels` uses three lateral current-pose ray origins per wheel; when those miss and the wheel was previously grounded, it tries two samples along the previous-to-current hub path. The existing source audit also lists wall/ceiling extended reach, arena containment, velocity limits, and client ball correction as distinct MiMITA-only behaviors. Reference: `docs/specs/vehicles/bullet-vs-mimita-parity-audit.md`.
- Ball speed conflict: `config/maps/rl_arena.json` sets `maxSpeed` to `0.0`, and map/network code maps non-positive values to no speed override. The parity spec also lists RocketSim's 60 m/s constant and a 2026-12-07 decision saying the ball has no linear cap by default. The supplied matrix and latest request to preserve RocketSim numbers make this an unresolved creator decision; no value was changed.
- **Damage root cause verified after intake:** inspection of rotated server journals in `logs/2026-12-10/20261210_154414_01/server-01/events*.jsonl` found 2,478 `impact.body_contact.applied` events. `events-0002.jsonl` seq 966 (tick 361) records actor 1 receiving 80 damage from moving part 2 / network id 1000 (mass 180 kg) at 3.2637 m/s, leaving 20 health. Tick 373 at 1.9233 m/s records 80 damage, health 0, and `killed=true`; client-01 records authoritative deaths at ticks 373, 397, and 421. The event owner is `src/network/server-body-contact.cpp::applyPartActorDamage`. Issue owner `overseer-rl-ball-parity` identifies the moving part as the driver's own Rocket League car chassis. This is archived run evidence, not a currently running session. The issue owner is implementing a mode-safe fix; this session made no source/config edits and claims no after-fix proof.

## Decision record

- **Problem and evidence:** The creator reports unexplained damage on movement, plus several handling, camera, contact, visual, and sound symptoms. No matching live client was observable. A full agent comparison matrix was provided; the repository already has a source audit, and inspection confirmed the wheel-ray details and a ball-cap specification/config conflict.
- **Options considered:** (1) tune wheel, landing, wall, camera, and speed values from the report; rejected because the current run does not reproduce the behavior and the mechanism/owner is not established; (2) treat every matrix row as a new behavior rule; rejected because many rows duplicate the existing parity audit and the ball-speed row conflicts with current config and recorded decisions; (3) record the symptoms and evidence, preserve current runtime values, and require a pinned visible reproduction before changing behavior; chosen.
- **Chosen option:** Preserve the current physics/config while routing unexplained damage separately and adding the user's requirements plus the ball-speed conflict to the durable issue/spec record.
- **Why:** This keeps the report actionable without changing shared vehicle/contact behavior on unverified assumptions. The `vb` alias already matches the spoken shortcut, so editing it would add no capability.
- **Falsifiable check:** In a pinned visible `rl_arena` client/server run, movement either emits damage with a first incorrect owner/attacker/effect event or it does not. For the matrix, compare the stated cap with the actual post-contact ball speed and owner-level clamp event. Creator driving review remains separate from journal proof.

## Validation and limits

- Verified the alias by reading `config/command-aliases.json`.
- Verified matrix claims against the existing parity audit and inspected `src/vehicles/vehicle-system.cpp`, `config/maps/rl_arena.json`, `src/physics/physical-body.cpp`, and `src/network/multiplayer-physical-entities.cpp`.
- Verified the damage path using rotated server/client event journals and appended exact counts/samples to `issue-d1f8fbc9e984`. The assigned issue owner is handling implementation; no overlapping edit was made.
- No source/config edit, build, gameplay test, visual inspection, or human acceptance was performed. Runtime proof is still required for damage, camera framing, landings, wall driving, dodge, ball contact/sound, and the Skyline visual shell.
- Follow-up: resolve the ball speed cap against the creator's current intended parity target before any tuning. Keep the design in the established behavior contract and issue thread; no new owner or numeric physics limit was created here.
