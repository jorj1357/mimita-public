# Fun Counter Strike Luau NPC capability gap

- Date/time: `2026-12-15T03:27:33Z` (UTC)
- Issue: `issue-b3d7a9a0efb8`
- Scope: NPC/Luau/replay specifications and handoff; no source implementation

## Decision record

- Problem and evidence: The user needs to know what remains before Fun Counter
  Strike NPCs run all behavior in Luau, whether current capabilities are enough,
  and whether player movement recordings should be replayed tick-for-tick.
  `config/luau/capabilities.json` contains 69 entries; the four NPC-specific
  registered operations are `npc.request_goal`, `npc.clear_goal`,
  `npc.set_behavior`, and `npc.set_loadout`. Other actor/world calls provide
  useful observation and generic interactions but do not expose
  player-equivalent NPC movement/weapon policy controls. Search results and
  hit counts are appended to the issue.
- Options considered:
  1. Treat current `npc.request_goal` and presets as full Luau NPC control —
     rejected because the NPC still follows native policy and lacks
     player-equivalent movement/weapon action requests.
  2. Make live NPCs replay one recorded input/position trace exactly — rejected
     as the runtime policy because fixed traces cannot choose a route or adapt
     to changed starts, goals, contacts or geometry.
  3. Capture fixed-tick demonstrations as references, author reusable
     state-conditioned Luau skills, expose generic native facts/action
     capabilities, and validate dynamic choices against varied scenarios —
     chosen.
- Why chosen: It uses recordings to learn intent, technique preconditions and
  movement outcomes while keeping route choice and adaptation in the live
  script. Exact replay remains the reference/regression behavior.
- Falsifiable check: With a changed start/goal/world, Luau selects a legal
  skill/route from current observations, the shared native owner executes the
  requested input/action, and movement progresses toward the current goal. A
  blind coordinate/input replay, native policy fallback, or missing causal
  decision-to-outcome trace disproves completion.
- Durable decisions: `docs/specs/npc-behavior/npc-behavior.md`,
  `R-NPC-DEMO-01` and Decision log; `docs/specs/mods/luau-scripting.md`,
  Decision log; `docs/specs/replay/replay.md`, Decision log. Context:
  `issue-b3d7a9a0efb8`.

## Files changed

| Path | Change |
|---|---|
| `docs/specs/npc-behavior/npc-behavior.md` | Added the registered/current versus target NPC capability inventory, missing actuation and policy surface, demonstration-to-dynamic-skill contract, coverage numbers and evidence requirements; aligned NPC tuning values with Luau ownership. |
| `docs/specs/mods/luau-scripting.md` | Assigned NPC destination, route, traversal and replan policy to Luau while retaining native bounded path search and movement execution. |
| `docs/specs/replay/replay.md` | Distinguished exact input/state playback from dynamic NPC policy and added the decision log. |
| `docs/handoffs/2026-12-14-luau-npc-cold-agent-handoff.md` | Marked the source/spec capability audit complete and set the implementation packet plus recorder-field inspection as the next deliverable. |
| `docs/issues/capability/20261213-redesign-melee-and-lua-authored-npc-combat-behav-issue-b3d7a9a0efb8.md` | Added the verbatim request, capability registry/API gap, recursive search commands and counts, replay conversion gap, and ordered remaining work. |
| `docs/changelog/2026-12-15/20261215_032733-fcs-luau-npc-capability-and-demonstration-gap.md` | This session record. |

## Evidence and validation

- `config/luau/capabilities.json`: 69 entries total; four registered NPC-specific
  entries. `src/luau/luau-script-host.cpp` consumers and manifest proof events
  were checked.
- Exact recursive `rg` commands and counts, including positive controls and
  searches for missing movement/weapon/route/blackboard operations, are
  preserved in the issue discussion.
- `docs/specs/replay/replay.md` says per-tick replay is a staged target and
  implementation is partial; no replay was captured in this activation.
- No source/config implementation, build, gameplay run, test, or human Gate 2
  review occurred. Gate 1 and Gate 2 behavior proof remain open.
