# Juggernaut Horde constant-movement agent prompt

- Timestamp: `2026-11-29T18:10:00Z`
- Agent: `payload-falls-acceptance`
- User context: `ctx-8e694ae5b2a0`
- Issue: `issue-73dd62d8fcae`
- Result: wrote the dispatch-ready prompt
  `docs/handoffs/2026-11-29-horde-npc-constant-movement-fix-prompt.md` and
  appended a source-level lead to the issue discussion. No source edits, build,
  or runtime proof were performed.

The prompt requires the next owner to pin a live Horde run and separate no
intent (brain/state) from intent-with-no-progress (navigation/collision) from a
correct authoritative capsule rendered wrong on the client. It adds two
verified source leads: `juggernaut_limited` can settle into HoldPosition/Aim at
its 16 m preferred range, and the per-life movement metrics are currently gated
to `fun_cs_rush` profiles so Horde lacks that measurement. It preserves the
user's requirement that performance work may bound decisions but may never
freeze NPC locomotion, and it keeps build-approval and pinned-runtime proof
gates.
