# RPG vertical consolidated plan index

# Task

- Owner: `rocket-rl-parity`
- Focus: turn the scattered RPG vertical planning into one durable, ordered index for the whole user-requested RPG scope.
- Status: PLAN_INDEX_LANDED
- Date, time, timezone: 2026-11-29T19:28Z

# Pre-existing changes

- `src/rpg/` and profile storage are owned by `rpg-data-saving-implementation`; this session read the specs only.
- The user context `ctx-56c1036f116f` was already linked to tracker `issue-f671d8d149fd` by `rpg-mode-plan`, which had also landed the goblin data files.
- This session added one documentation file plus an issue suggestion; it edited no code, config, or another agent's files.

# Requested behavior

The user asked to plan the entire RPG vertical: data storage, map editor, skybox,
authoring a monster with animations/weapons/effects, data saving, a shop GUI,
interact-to-open, backspace drop and touch pickup, and NPC chat by emotion or
random JSON. NPC movement is explicitly another agent's work.

# What landed

1. `docs/specs/gamemodes/rpg-vertical-plan.md` — one consolidated plan that:
   - states ownership boundaries (NPC movement out of scope) and the locked
     decisions already agreed on the tracker;
   - maps every user phrase to its owning spec, slice, and current status;
   - details slices 0-7 with goal, spec, paths, acceptance, and proof;
   - names the five real gaps: skybox authoring spec, RPG shop GUI spec,
     materials spec, RPG weapon-effect binding, and the Luau human gate;
   - gives the critical-path order and the recommended first five actions.
2. An issue suggestion on `issue-f671d8d149fd` pointing to the index and listing
   the recommended order.
3. A deduplication question to `payload-contest-tech`, which was woken with the
   same planning task, stating the single artifact path and the gaps.

# Evidence

- Documentation-only change; no compiler input changed, so no DLL build was
  requested and no build claim is made.
- No runtime evidence: this is planning, not behavior. Every slice still needs
  its own pinned run journal before any completion claim.
- The plan was assembled from the existing specs, the tracker issue, and the
  2026-11-29 goblin handoff; statuses are labeled as of 2026-11-29 and must be
  re-verified from the issue before relying on them.

# Known limits

- The plan does not resolve the prototype-vs-locked profile path divergence; it
  records it as an open reconciliation for the storage owner.
- Skybox, shop GUI, and materials remain unspecced; the plan lists them as gaps
  rather than inventing behavior without user clarification.
- `payload-contest-tech` had not replied at write time, so the dedupe is
  advisory; if it also writes a plan doc, merge to one file.

# Next

Follow the "Recommended first five" in the plan index; owner of each slice takes
a lease before editing and proves with a pinned run.
