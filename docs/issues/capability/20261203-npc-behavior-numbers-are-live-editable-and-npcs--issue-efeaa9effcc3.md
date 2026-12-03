# issue-efeaa9effcc3: NPC behavior numbers are live-editable and NPCs navigate vertical objectives and varied movement

## Human report (verbatim, immutable)

> can u help figure out how to  make it so npc behavior values are never  in .cpp  like all numbers are editable live, and npcs know that u have to go up/down to find the enemy, on mimita-pipes map  npcs are on the rigth x/y level, but Z is up/down and they are not on tehsame Z level so the need to go there
> 
> 
> so the elite npcs in tdm i can edit their dashchnace and fire cadence multiplier etc  bc
> 
> too muhc dashing , not enough like
> rocket jumping, bunnyhopping, air strafing, down dashing onto valid slopes to gain speed, need to maek it so npcs dont just spam dash they also do those other movment things


## Agent suggestion

### 2026-12-03T19:28:32.869Z — npc-spec-tuning

Spec amendment applied 2026-12-03 (docs only; no code or build).

Permanent rule now recorded in docs/specs/npc-behavior/npc-behavior.md: decision logic is C++, every tunable gameplay number is JSON and hot-reloaded, and no gameplay-facing numeric literal may appear in an NPC decision branch. Structural values, array bounds, math constants, and RNG normalization are the only C++ exemptions.

Ownership recorded:
- Per-profile NPC decision numbers and skill-tier baselines: config/behavior-profiles.json (skill_tiers + techniques).
- Global fallback: config/npc-difficulty.json.
- Physical movement values: config/movement/*.json.
- No parallel NPC tuning file.
- Movement-technique arbitration: hot npc-behavior module; host provides eligibility facts and executes.

Spec contradictions corrected:
- npc-behavior.md: removed "code-owned skill_tier baseline" and "C++ tier owns every competence value; JSON only opts in". Tier values are now config-authored.
- npc-behavior.md: removed the JSON-authored move-library/sequence contract. C++ owns selection/sequencing; JSON owns numbers and enable flags.
- npc-behavior.md: rocket-jump HP/cooldown and ultra aim/cadence are now starting defaults owned by config fields.
- teamdeathmatch.md: TDM now selects the config-authored ultra_elite tier; movement is a configured technique mix, not dash-only.
- funcounterstrike.md: profile numbers are starting defaults; behavior-profiles.json is authoritative; techniques.* is the tuning surface.
- payload.md: bhop/rocket/slope numbers are starting defaults; the "tried and did not work" list is historical constraints, not tuning rules.
- actor-presets.md: explicit behavior-profiles vs movement-config ownership and live-reload rule.
- movement.md: NPC technique numbers are not movement physics; down-dash slope launch remains intentional.
- docs/architecture/player-npc-systems/npc-movement.md: live numeric tuning, hot-module technique arbitration, and the level-aware 3D arrival rule.

3D navigation rule now recorded: arrival requires planar + vertical tolerance; a cached path is complete only on the goal's level; horizontal arrival with vertical error must create up/down step or replan, never "finished"; add climb/drop step and npc.nav.level-mismatch.

Next: implementation build per the amended spec. No runtime proof yet; this comment is documentation evidence only.
