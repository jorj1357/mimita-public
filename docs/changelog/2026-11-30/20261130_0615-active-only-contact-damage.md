# Active-only contact damage for authored melee

- Timestamp: `2026-11-30T06:15:00Z`
- Agent: `anim-contact-gate`
- Issue: `issue-f671d8d149fd`
- Generation 931 (`src/network/server-physical-contact-actors.cpp` in
  `changed_sources`)
- Pinned runtime `20261130_060945_anim-gate-proof`
- Proof: `evidence-bd18d2e73d2d`, task proof `task-proof-fcd3e948a423`

## Change

Server physical-contact damage now enforces the action phase contract for
**authored presentation-only melee** (`MeleeMoveSet::animationOnly`):

- after resolving the attacker's current action phase, if the move set is
  animation-only and the phase is not `active`, the contact is skipped before
  any claim, episode, damage, or knockback is created;
- continuous-contact weapons without an authored action keep their existing
  behavior;
- the decision is server-owned — client prediction cannot enable it;
- no packet, collision shape, or movement change.

This closes the gap where goblin claws damaged any time the hand overlapped a
target even though the authored swing was windup/active/recovery/return.

## Runtime evidence (gen 931, runtime 20261130_060945_anim-gate-proof)

Correlated `weapon.action.start` (actor + tick, `claw_swing`) with
`server.damage.applied` (attacker_id + tick) in the same server journal, using
the authored window `[start + windup(6), start + windup + active(14))`:

```
claw action starts: {200004: 11, 200005: 2, 200006: 3, 200007: 3, 200008: 8}
damage events: 13 by actors [200004, 200006, 200008]
claw damage inside active windows: 13
claw damage OUTSIDE active windows: 0
```

Damage still lands (13 applied events); none lands outside the active phase.
Generated script: `C:\Users\guita\AppData\Local\Temp\opencode\gate_check.py`
(journals are the durable copy).

## Still open

- **Override-aware marker retiming**: retimed clip markers are not yet consumed
  by the melee clip-timeline index (library JSON), so editor retiming remains a
  later slice.
- **1c in-world monster preview + attack timeline**: not started. The avatar
  preview player renders only in the avatar-creator screen; a visible preview
  needs an in-world spawn/render path and the attack-timeline editor.
- **Test-run blocker**: the root dev-loop still reports a pending EXE build
  whose link fails (`issue-32c0f38eb701`), so this proof used
  `--request start-runtime` on the published EXE artifact. Isolated test runs
  remain blocked until that clears.
