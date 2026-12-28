# Team Deathmatch

Status: current native behavior while migration to
[Luau-authored Team Deathmatch](luau-authored-teamdeathmatch.md) proceeds
under `issue-734b62c71cd1`.

## Match contract

- RED and BLUE each have a capacity of five actors. The server fills open slots
  with NPC teammates or opponents so a one-player match still starts as 5v5.
- The team is the scoring unit. Each confirmed kill of an actor on the opposing
  team adds one point to the killer's team. Same-team kills do not score.
- The first team to the JSON-configured `goal_value` wins. The current value is
  30.
- A match lasts the JSON-configured `time_limit_seconds`. The current value is
  180 seconds. If the score goal was not reached when time expires, the result
  is a stalemate, including when scores are tied.
- The repeat lifecycle is: 10-second intermission, three-second frozen
  countdown (`3`, `2`, `1`), `GO`, active match, five-second results, then the
  next intermission.
- Actors remain frozen during the countdown. They and NPC simulation resume
  as soon as `GO` is shown. The active timer starts when the match enters
  ACTIVE.
- Team capacity, score goal, timer, respawn and heal rules, countdown, GO
  display, intermission, results, spawn settings, maps, and NPC targeting are
  owned by `config/gamemodes/tdm.json`.
- Players and NPCs share the mode's weapon set. The current TDM set is
  revolver, shotgun, rocket launcher, swordsword, chainsaw, mace, and
  deathball. Role entries must not override the mode set with a different
  loadout. The mode set applies automatically even when the launch UI still
  shows its default set; only an explicit host override or live command may
  replace it.

- RED and BLUE use separate `red_spawn` and `blue_spawn` groups for initial
  placement, round reset, and every respawn. Authored team points must carry
  the matching group tag. If those groups are unavailable, the runtime uses
  separated map spawn points; if fewer than two distinct points exist, it
  derives two fallback anchors around the map anchor.
- TDM keeps health bars visible and requests green teammate and red enemy
  player mesh outlines through its JSON presentation settings. Wireframes stay
  off for normal TDM play so the team color reads as a silhouette instead of a
  filled or dense mesh overlay. Death
  ragdolls are enabled for TDM.
- TDM selects player and NPC avatars from the masterlist's
  `competitive_no_headless` group. The allow list is authoritative; deny
  patterns only subtract from it. A rejected avatar is replaced with a permitted
  fallback at spawn and by the client presentation policy, so a monster or
  headless avatar cannot persist in TDM. Each NPC keeps its own selected avatar
  across deaths and respawns. A different mode may choose another named group
  and `reroll_each_spawn` through its `npc_avatar` block; the shared spawn owner
  applies both choices.

Death ragdolls are shown by default through the global ragdoll-death setting.
A gamemode may explicitly set `ragdoll_enabled: false` to suppress them; TDM
explicitly enables them so its mode override cannot turn off the default.

## TDM fast projectile firearms (2026-12-13)

The TDM revolver and shotgun are fast physical projectile weapons. This is a
mode-scoped behavior: TDM MUST NOT change the behavior of the shared revolver
or shotgun in other modes.

- Each revolver trigger creates one authoritative projectile using the
  configured 350 m/s starting speed, existing damage and cadence, and existing
  projectile simulation/collision owners.
- Each shotgun trigger creates 15 authoritative pellet projectiles using the
  configured 400 m/s starting speed, the existing deterministic spread pattern
  and spread value, and the existing per-pellet damage. Pellet projectiles
  travel and collide independently; one press is not a 15-ray hitscan attack.
- The client's immediate prediction and the server's authoritative result use
  the same resolved TDM weapon definition. Damage, ammo, cadence, and team
  scoring remain under their existing owners.
- Other modes continue resolving their own current weapon definitions. No
  shared global weapon JSON is changed solely to achieve TDM behavior.

Proof must correlate each attack with its projectile spawn, subsequent travel
and contact, and any resulting damage through stable request/projectile/target
identity. Expected and observed speed, position over simulation time, pellet
count, collision, and damage are recorded with units. A no-hit shot must still
show travel and expiry/world contact as appropriate. A deliberate mutation that
prevents TDM projectile creation must fail Gate 1, and a control run in a mode
that still uses hitscan must retain that behavior. Existing weapon attack and
projectile event owners are reused; if their current event payload cannot prove
this chain, improve those diagnostics at the owner before claiming proof.

Human acceptance separately checks that both weapons feel like extremely fast
projectiles in TDM. Numeric speeds are initial config values; the human may
identify a feel miss, which must be recorded and retuned through the supported
weapon configuration path before Gate 2 passes.

Decision log — 2026-12-13, issue `issue-0eb35083fb73`: keep TDM projectile
behavior mode-scoped; preserve the shared firearm definitions for other modes.
Use the existing configured projectile speeds and shotgun pellet/spread values
as starting points. Rationale: the user asked for TDM-only behavior, and the
current TDM weapon set references the same global IDs other modes use. The
falsifiable check is a pinned TDM run showing traveled pellet/projectile
entities and damage, plus a non-TDM control retaining hitscan behavior.

## Team focus-fire and continuous engagement (2026-11-28)

TDM is an elite squad mode. Its intended pressure is continuous: both teams keep
fighting for the whole match, and the human is always a valid target in the same
pool as every NPC.

- Each team shares one focus actor. All living NPCs on that team engage the same
  enemy while it is a valid living hostile, and reacquire on the next decision
  tick when it dies or leaves.
- The squad moves as a unit toward the focus (existing squad anchor, slots, and
  approach sectors). Focus is also the shared aim target; line of sight is still
  required to fire.
- With no perception report, TDM uses the nearest living enemy to the team
  centroid as the focus. It does not park the squad at an enemy spawn.
- **No human priority by default.** Human and NPC enemies are scored and rotated
  identically. Damage to a team makes the attacker that team's next
  stale-priority focus candidate, whether the attacker is human or NPC.
- If a living enemy within the rotation radius has been ignored for the
  configured window (starting point: 8 seconds), the nearest such enemy becomes
  the focus. This is the mechanism that lets the human re-enter the target set
  after a death or respawn without a special case.
- A focus for a dead or teamless actor is invalid and must not be retained.

Runtime acceptance: a pinned TDM run must show one shared target per team for at
least 80% of sampled ticks, reacquisition of a respawned human within one second,
NPC-vs-NPC damage continuing across the match, and no long window where a team
with living enemies has no target.

## TDM ultra-elite profile (2026-11-28)

TDM selects the config-authored `ultra_elite` behavior tier through the
`tdm_ultra` profile. The tier values live in
`config/behavior-profiles.json` under `skill_tiers.ultra_elite`; `tdm_ultra` may
override any field. This is deliberately stronger than Fun Counter Strike's
elite agents: fast acquisition, tighter aim error, faster turn/fire/weapon
switching, and the TDM-only knowledge/aggression flags. The starting defaults
are documented in `docs/specs/npc-behavior/npc-behavior.md` section 16; the
resolved profile values are authoritative.

- A human shot at an NPC causes that NPC to retaliate immediately; teammates
  that see the attacker join.
- Inside the configured `awareness_radius_m` (starting default 50 m), a clear
  line of sight makes the NPC aware of the human regardless of facing. Fire
  still requires the NPC's own legal line of sight.
- The team shares exact enemy positions for target and route knowledge.
- NPCs move toward the focus/squad slot on a safe route using the configured
  optional technique mix (dash, bunny-hop, air strafe, slope launch, downhill
  down-dash chain, rocket jump). Dash is one option, not the default action, and
  the squad does not pace or orbit while closing.
- The missile/rocket/melee rules are unchanged; only the decision layer is
  stronger. This is an NPC-only gameplay-cheat flag, default off outside TDM.

## Live late join

A human who joins while the TDM match is in COUNTDOWN, GO, or ACTIVE is
assigned before the first team spawn is applied. If the connection's initial
placement used the neutral fallback, one authoritative respawn applies the team
spawn; no manual action is required. The joiner receives:

- the playing team with the fewest humans (lower team index on a tie);
- that team's role, avatar, loadout, and `red_spawn`/`blue_spawn` group;
- a participant roster entry so team hostility, HUD, scoreboard, and
  friendly/enemy outlines resolve immediately.

If the chosen team is at its configured capacity, exactly one roster NPC on
that team is replaced. Surviving NPCs are not teleported or healed. When every
team is full of humans and no roster NPC can be replaced, the joiner remains
unassigned; this preserves the two-human limit in Duel. FFA and teamless modes
are unchanged.

The authoritative team must exist before NPC targeting, friendly-fire, or
client outline identity is evaluated. With `opposite_team` targeting, an actor
whose team is `-1` is not hostile, and an outline whose local or actor team is
unknown is not drawn.

## Runtime ownership

`GamemodeRegistry` loads and polls `config/gamemodes/tdm.json`. The shared
server match lifecycle owns phases and authoritative score changes. The
configured `team_roster` policy fills team capacities; player and NPC actors
use the same team identity and kill scoring. The community match client reads
the replicated team score, winner, and phase to update the HUD.

A build proves only that the source compiled and linked. Runtime proof still
requires a fresh executable and journal evidence for a ten-actor roster, one
point per opposing-team kill, countdown freeze and GO release, score-limit
victory, time-limit stalemate, five-second results, and repeated intermission.
Human confirmation is required for visible phase and result presentation.

## Destructible map lifecycle (2026-10-30)

**Current status (2026-10-31): disabled by default.** `world.enabled` is
`false` and TDM inherits it with `destructible_world: null`; static authored
geometry is the TDM default. The lifecycle below is the re-enable contract, not
current behavior. See `docs/specs/destructible-world/destructible-world.md`
section 72.

TDM uses the shared imported-map destruction rules in
`docs/specs/destructible-world/destructible-world.md` section 71.

- Every map in the configured TDM rotation uses the same rules. Dust2 is the
  first validation map, not a special case.
- Hitscan, projectile, melee, and explosion sources all damage the world through
  the single persistent destruction entry point.
- Player and NPC sources use the same physical path.
- The map is reset to its authored baseline at each 3-minute match/round start.
  Damage from one match must not carry into the next.
- Reset removes map-derived fragments. It does not disable destruction for the
  next match; cutting resumes from the restored baseline.
- The `features.destructible_world` mode override is nullable and inherits the
  global `config/destructible-world.json` `world.enabled` value.
- TDM sets its reset policy to `match`.
- The foundation material must resist sustained highest-energy TDM fire, while
  concrete walls, doorways, and corners cut normally.
- Clients must converge on the same cut, and the runtime must stay at or above
  240 FPS in the defined destruction stress scenario.

Human visual acceptance is still required for wall/door/corner cuts, physical
chunks, and reset readability.

## Shared actor loadout decision (2026-12-06)

TDM assigns NPCs a TDM-specific elite role with no `weapon_set` or
`starting_weapon`. This allows the shared actor-profile resolver to apply the
configured TDM set, or an explicit host-selected set, to both humans and NPCs.
The generic `elite_npc` role retains its `elite_arsenal` loadout for modes that
intentionally use it.

- Context: `issue-da3a9f92679f`.
- Rationale: TDM's contract requires one shared loadout; changing generic
  `elite_npc` would alter other modes, while forcing the mode set would block
  explicit host weapon-set overrides.
