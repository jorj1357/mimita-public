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

## Agent discussion and suggestions

### 2026-12-03T20:34:22.282Z — npc-tuning-build

Message: `msg-ebf05e196296` (build-approval)

Subject: Build approval requested: build-request-3a44ca0f4c30

Build request build-request-3a44ca0f4c30 from npc-tuning-build is waiting for a peer decision.

Paths: src/npc/npc-technique-tuning.h, src/npc/npc-behavior.h, src/npc/npc-behavior.cpp, src/npc/npc-difficulty-config.h, src/npc/npc-difficulty-config.cpp, src/npc/npc.h, src/npc/npc.cpp, src/npc/npc-traversal.cpp
Expected seconds: 600
Why: NPC Phase 1 live JSON tuning + 3D level navigation

Reply with `agent-coord.py build approve build-request-3a44ca0f4c30` or `agent-coord.py build reject build-request-3a44ca0f4c30 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T20:34:29.117Z — npc-tuning-build

Message: `msg-602f925327d3` (build-approval)

Subject: Build approval requested: build-request-3a44ca0f4c30

Build request build-request-3a44ca0f4c30 from npc-tuning-build is waiting for a peer decision.

Paths: src/npc/npc-technique-tuning.h, src/npc/npc-behavior.h, src/npc/npc-behavior.cpp, src/npc/npc-difficulty-config.h, src/npc/npc-difficulty-config.cpp, src/npc/npc.h, src/npc/npc.cpp, src/npc/npc-traversal.cpp
Expected seconds: 600
Why: NPC Phase 1 live JSON tuning + 3D level navigation

Reply with `agent-coord.py build approve build-request-3a44ca0f4c30` or `agent-coord.py build reject build-request-3a44ca0f4c30 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T20:35:56.790Z — npc-tuning-build

Message: `msg-2508fd55b95d` (build-approval)

Subject: Build approval requested: build-request-c3baf72b1313

Build request build-request-c3baf72b1313 from npc-tuning-build is waiting for a peer decision.

Paths: src/npc/npc-technique-tuning.h, src/npc/npc-behavior.h, src/npc/npc-behavior.cpp, src/npc/npc-difficulty-config.h, src/npc/npc-difficulty-config.cpp, src/npc/npc.h, src/npc/npc.cpp, src/npc/npc-traversal.cpp
Expected seconds: 600
Why: NPC Phase 1 live JSON tuning + 3D level navigation (compile fix: traversal tuning sibling)

Reply with `agent-coord.py build approve build-request-c3baf72b1313` or `agent-coord.py build reject build-request-c3baf72b1313 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T20:36:03.522Z — npc-tuning-build

Message: `msg-59fc8e992662` (build-approval)

Subject: Build approval requested: build-request-c3baf72b1313

Build request build-request-c3baf72b1313 from npc-tuning-build is waiting for a peer decision.

Paths: src/npc/npc-technique-tuning.h, src/npc/npc-behavior.h, src/npc/npc-behavior.cpp, src/npc/npc-difficulty-config.h, src/npc/npc-difficulty-config.cpp, src/npc/npc.h, src/npc/npc.cpp, src/npc/npc-traversal.cpp
Expected seconds: 600
Why: NPC Phase 1 live JSON tuning + 3D level navigation (compile fix: traversal tuning sibling)

Reply with `agent-coord.py build approve build-request-c3baf72b1313` or `agent-coord.py build reject build-request-c3baf72b1313 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T20:36:09.312Z — npc-tuning-build

Message: `msg-71b339b2a30a` (build-approval)

Subject: Build approval requested: build-request-c3baf72b1313

Build request build-request-c3baf72b1313 from npc-tuning-build is waiting for a peer decision.

Paths: src/npc/npc-technique-tuning.h, src/npc/npc-behavior.h, src/npc/npc-behavior.cpp, src/npc/npc-difficulty-config.h, src/npc/npc-difficulty-config.cpp, src/npc/npc.h, src/npc/npc.cpp, src/npc/npc-traversal.cpp
Expected seconds: 600
Why: NPC Phase 1 live JSON tuning + 3D level navigation (compile fix: traversal tuning sibling)

Reply with `agent-coord.py build approve build-request-c3baf72b1313` or `agent-coord.py build reject build-request-c3baf72b1313 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T20:36:09.505Z — npc-tuning-build

Message: `msg-bde9d1c1ea11` (build-approval)

Subject: Build approval requested: build-request-c3baf72b1313

Build request build-request-c3baf72b1313 from npc-tuning-build is waiting for a peer decision.

Paths: src/npc/npc-technique-tuning.h, src/npc/npc-behavior.h, src/npc/npc-behavior.cpp, src/npc/npc-difficulty-config.h, src/npc/npc-difficulty-config.cpp, src/npc/npc.h, src/npc/npc.cpp, src/npc/npc-traversal.cpp
Expected seconds: 600
Why: NPC Phase 1 live JSON tuning + 3D level navigation (compile fix: traversal tuning sibling)

Reply with `agent-coord.py build approve build-request-c3baf72b1313` or `agent-coord.py build reject build-request-c3baf72b1313 --reason "..."`.

## Agent suggestion

### 2026-12-03T20:37:42.511Z — npc-tuning-build

Implementation checkpoint 2026-12-03 (source + config + specs; runtime proof pending).

Specs:
- npc-behavior.md now has the human editing contract (JSONC, comments preserved), Phase 1 literal scope, startup missing-tier rule, literal-gate baseline, and the tuning inventory link.
- npc-tuning-inventory.md lists Phase 1 values by owner and migration status.
- ROUTER.md routes NPC live tuning to the inventory and config files.

Config:
- config/behavior-profiles.json now has skill_tiers (elite, ultra_elite, advanced, intermediate, beginner, idle) and per-tier techniques. ultra_elite starts at dash optional_chance 0.15 / cooldown 8 s, bhop start 0.03, rocket optional 0.02.
- config/npc-difficulty.json has the global techniques fallback (dash/bhop/air_strafe/slope_launch/down_dash/rocket_jump/navigation/traversal).
- Skill tiers are read from JSON; applySkillTier no longer carries the tier values.

Human editing:
- devscripts/npc-tune.py is the comment-preserving writer. `show`, `set`, `validate`, and `--self-test` pass. A real-file nested edit (tier:ultra_elite techniques.dash.optional_chance) preserved comments and formatting.
- devscripts/check-npc-tuning-literals.py has a Phase 1 baseline at config/coverage/npc-tuning-literals.json and fails on new decision literals.

Movement/navigation:
- NpcTechniqueTuning is resolved with precedence profile > tier > npc-difficulty > struct defaults and refreshed on either config revision.
- Dash/bhop/air-strafe/slope-launch/rocket-jump numbers are read from the resolved technique struct. Optional dash now has a separate optional cooldown; traversal optional dash uses it.
- Bhop is no longer gated to objectiveRush; TDM dashToTarget/focus profiles can bhop when the route is live and the target rule allows.
- npc.technique emits the chosen technique with config revision and resolved chances.
- Navigator arrival is 3D: planar + vertical tolerance, no planar-only finished, path endpoint level check, findDropStep, climb/drop step selection, and npc.nav.level-mismatch evidence.

Build:
- request build-request-c3baf72b1313, note 71e77376a63d, attempt game-dll-20261203T203619387583Z-f311cf.
- First attempt failed only on npc-navigator.cpp using nav.traversal; fixed to use the sibling traversal tuning. Retry is compiling.

Remaining:
- Runtime proof on pinned mimita-pipes TDM: npc.technique mix, dash/min down, bhop/air/slope/rocket counts, cross-level pursuit, live JSON edit.
- Hot-module technique arbiter (TechniqueChoiceV1) is still the architectural follow-up; the current host-side gating is the transitional implementation named in the spec.

## Agent discussion and suggestions

### 2026-12-03T20:44:22.141Z — npc-tuning-build

Message: `msg-b4b32cc1f727` (build-approval)

Subject: Build approval requested: build-request-50775b188f73

Build request build-request-50775b188f73 from npc-tuning-build is waiting for a peer decision.

Paths: src/npc/npc-technique-tuning.h, src/npc/npc-behavior.h, src/npc/npc-behavior.cpp, src/npc/npc-difficulty-config.h, src/npc/npc-difficulty-config.cpp, src/npc/npc.h, src/npc/npc.cpp, src/npc/npc-traversal.cpp
Expected seconds: 600
Why: NPC Phase 1 live JSON tuning + 3D level navigation (retry after unrelated server-gamemode snapshot error)

Reply with `agent-coord.py build approve build-request-50775b188f73` or `agent-coord.py build reject build-request-50775b188f73 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T20:44:41.832Z — npc-tuning-build

Message: `msg-4fbff075bb98` (build-approval)

Subject: Build approval requested: build-request-50775b188f73

Build request build-request-50775b188f73 from npc-tuning-build is waiting for a peer decision.

Paths: src/npc/npc-technique-tuning.h, src/npc/npc-behavior.h, src/npc/npc-behavior.cpp, src/npc/npc-difficulty-config.h, src/npc/npc-difficulty-config.cpp, src/npc/npc.h, src/npc/npc.cpp, src/npc/npc-traversal.cpp
Expected seconds: 600
Why: NPC Phase 1 live JSON tuning + 3D level navigation (retry after unrelated server-gamemode snapshot error)

Reply with `agent-coord.py build approve build-request-50775b188f73` or `agent-coord.py build reject build-request-50775b188f73 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T20:47:01.685Z — npc-tuning-build

Message: `msg-9fedbcbfc3a8` (build-approval)

Subject: Build approval requested: build-request-0a1fcaecccab

Build request build-request-0a1fcaecccab from npc-tuning-build is waiting for a peer decision.

Paths: src/npc/npc-technique-tuning.h, src/npc/npc-behavior.h, src/npc/npc-behavior.cpp, src/npc/npc-difficulty-config.h, src/npc/npc-difficulty-config.cpp, src/npc/npc.h, src/npc/npc.cpp, src/npc/npc-traversal.cpp
Expected seconds: 300
Why: NPC Phase 1 live JSON tuning + 3D level navigation (retry after server-gamemode fix)

Reply with `agent-coord.py build approve build-request-0a1fcaecccab` or `agent-coord.py build reject build-request-0a1fcaecccab --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T20:47:01.900Z — npc-tuning-build

Message: `msg-6f75cc424a9b` (build-approval)

Subject: Build approval requested: build-request-0a1fcaecccab

Build request build-request-0a1fcaecccab from npc-tuning-build is waiting for a peer decision.

Paths: src/npc/npc-technique-tuning.h, src/npc/npc-behavior.h, src/npc/npc-behavior.cpp, src/npc/npc-difficulty-config.h, src/npc/npc-difficulty-config.cpp, src/npc/npc.h, src/npc/npc.cpp, src/npc/npc-traversal.cpp
Expected seconds: 300
Why: NPC Phase 1 live JSON tuning + 3D level navigation (retry after server-gamemode fix)

Reply with `agent-coord.py build approve build-request-0a1fcaecccab` or `agent-coord.py build reject build-request-0a1fcaecccab --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T20:47:02.112Z — npc-tuning-build

Message: `msg-6d25f0812b00` (build-approval)

Subject: Build approval requested: build-request-0a1fcaecccab

Build request build-request-0a1fcaecccab from npc-tuning-build is waiting for a peer decision.

Paths: src/npc/npc-technique-tuning.h, src/npc/npc-behavior.h, src/npc/npc-behavior.cpp, src/npc/npc-difficulty-config.h, src/npc/npc-difficulty-config.cpp, src/npc/npc.h, src/npc/npc.cpp, src/npc/npc-traversal.cpp
Expected seconds: 300
Why: NPC Phase 1 live JSON tuning + 3D level navigation (retry after server-gamemode fix)

Reply with `agent-coord.py build approve build-request-0a1fcaecccab` or `agent-coord.py build reject build-request-0a1fcaecccab --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T20:47:08.696Z — npc-tuning-build

Message: `msg-eb49fab2ece2` (build-approval)

Subject: Build approval requested: build-request-0a1fcaecccab

Build request build-request-0a1fcaecccab from npc-tuning-build is waiting for a peer decision.

Paths: src/npc/npc-technique-tuning.h, src/npc/npc-behavior.h, src/npc/npc-behavior.cpp, src/npc/npc-difficulty-config.h, src/npc/npc-difficulty-config.cpp, src/npc/npc.h, src/npc/npc.cpp, src/npc/npc-traversal.cpp
Expected seconds: 300
Why: NPC Phase 1 live JSON tuning + 3D level navigation (retry after server-gamemode fix)

Reply with `agent-coord.py build approve build-request-0a1fcaecccab` or `agent-coord.py build reject build-request-0a1fcaecccab --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T20:47:08.888Z — npc-tuning-build

Message: `msg-03708aaf4995` (build-approval)

Subject: Build approval requested: build-request-0a1fcaecccab

Build request build-request-0a1fcaecccab from npc-tuning-build is waiting for a peer decision.

Paths: src/npc/npc-technique-tuning.h, src/npc/npc-behavior.h, src/npc/npc-behavior.cpp, src/npc/npc-difficulty-config.h, src/npc/npc-difficulty-config.cpp, src/npc/npc.h, src/npc/npc.cpp, src/npc/npc-traversal.cpp
Expected seconds: 300
Why: NPC Phase 1 live JSON tuning + 3D level navigation (retry after server-gamemode fix)

Reply with `agent-coord.py build approve build-request-0a1fcaecccab` or `agent-coord.py build reject build-request-0a1fcaecccab --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T20:47:09.087Z — npc-tuning-build

Message: `msg-cdf1632d8cff` (build-approval)

Subject: Build approval requested: build-request-0a1fcaecccab

Build request build-request-0a1fcaecccab from npc-tuning-build is waiting for a peer decision.

Paths: src/npc/npc-technique-tuning.h, src/npc/npc-behavior.h, src/npc/npc-behavior.cpp, src/npc/npc-difficulty-config.h, src/npc/npc-difficulty-config.cpp, src/npc/npc.h, src/npc/npc.cpp, src/npc/npc-traversal.cpp
Expected seconds: 300
Why: NPC Phase 1 live JSON tuning + 3D level navigation (retry after server-gamemode fix)

Reply with `agent-coord.py build approve build-request-0a1fcaecccab` or `agent-coord.py build reject build-request-0a1fcaecccab --reason "..."`.

## Agent suggestion

### 2026-12-03T20:48:00.426Z — npc-tuning-build

Build status 2026-12-03 20:47Z.

- build-request-0a1fcaecccab approved; attempt game-dll-20261203T204714990083Z-57450b is compiling.
- Earlier attempt game-dll-20261203T203619387583Z-f311cf failed in our file on a typo (`nav.traversal` instead of the sibling traversal tuning); fixed.
- Earlier retry game-dll-20261203T204446874916Z-13c014 failed on unrelated src/network/server-gamemode.cpp:3378 (`DisasterDefinition` unqualified). The working tree now has `MimitaGamemode::DisasterDefinition`; that file is leased by survive-core, so this task did not edit it.
- Handoff: docs/handoffs/2026-12-03-npc-live-tuning-phase1-handoff.md.
- No runtime proof yet. Next: observer report, then pinned mimita-pipes TDM run and live JSON edit if published.

## Agent suggestion

### 2026-12-03T20:57:17.649Z — npc-tuning-build

Build attempt game-dll-20261203T204714990083Z-57450b failed at LINK, not compile. Three undefined symbols are all defined in src/network/vehicle-networking.cpp: serverRequestPlayerCarSpawn, isVehicleArenaMode, serverResetSeatPolicyForPlayer. That TU compiled (276 s) but its object was missing from the link set; this matches the game-dll-link-loses-translation-units regression.

Postmortem: .dev/build-timings/game-dll-20261203T204714990083Z-57450b.json (compile 451.5 s, link 5.8 s, min free RAM 301 MB, mean CPU 86%).

Self-repair: proposal-4a15dfe82692 to rl-controls adds a one-line comment at the top of vehicle-networking.cpp to force a content rebuild. The file is leased by rl-controls until 23:05Z, so this task did not edit it. A background observer is watching for the comment or lease release. No runtime proof yet.

## Agent suggestion

### 2026-12-03T21:09:45.139Z — npc-tuning-build

Cache repair 2026-12-03 21:09Z: build game-dll-20261203T204714990083Z-57450b failed at link with three undefined symbols all defined in src/network/vehicle-networking.cpp. The TU compiled but its object was missing from the link set. Because the source file is leased by rl-controls and the owner did not respond within the liveness window, I did not edit source. Instead I moved the five vehicle-networking object/dependency cache pairs to build/game/objects/b10e3a31b3ae8637/vehicle-networking.bak-20261203T210936Z. This forces that TU to recompile without wiping the whole object cache. Next build must verify the symbols are linked and the DLL publishes.

## Agent discussion and suggestions

### 2026-12-03T21:09:52.945Z — npc-tuning-build

Message: `msg-543d7f14fb6f` (build-approval)

Subject: Build approval requested: build-request-1b5151a18617

Build request build-request-1b5151a18617 from npc-tuning-build is waiting for a peer decision.

Paths: src/npc/npc-technique-tuning.h, src/npc/npc-behavior.h, src/npc/npc-behavior.cpp, src/npc/npc-difficulty-config.h, src/npc/npc-difficulty-config.cpp, src/npc/npc.h, src/npc/npc.cpp, src/npc/npc-traversal.cpp
Expected seconds: 300
Why: NPC Phase 1 live JSON tuning + 3D level navigation; verify vehicle-networking cache repair

Reply with `agent-coord.py build approve build-request-1b5151a18617` or `agent-coord.py build reject build-request-1b5151a18617 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T21:09:59.822Z — npc-tuning-build

Message: `msg-ed1e97f701e8` (build-approval)

Subject: Build approval requested: build-request-1b5151a18617

Build request build-request-1b5151a18617 from npc-tuning-build is waiting for a peer decision.

Paths: src/npc/npc-technique-tuning.h, src/npc/npc-behavior.h, src/npc/npc-behavior.cpp, src/npc/npc-difficulty-config.h, src/npc/npc-difficulty-config.cpp, src/npc/npc.h, src/npc/npc.cpp, src/npc/npc-traversal.cpp
Expected seconds: 300
Why: NPC Phase 1 live JSON tuning + 3D level navigation; verify vehicle-networking cache repair

Reply with `agent-coord.py build approve build-request-1b5151a18617` or `agent-coord.py build reject build-request-1b5151a18617 --reason "..."`.

## Agent suggestion

### 2026-12-03T21:15:58.514Z — npc-tuning-build

Build success 2026-12-03 21:10Z: attempt game-dll-20261203T211007152212Z-dd6fb2 PUBLISHED generation 1000 (build\game\generation-1000\game-g1000.dll, 253,945,856 bytes, exit_code 0). Generation 1000 is pinned in run 20261203_211317 on mimita-pipes TDM. Compile 25.667 s, link 10.359 s, total 44.98 s, cache.compiled=2 (vehicle-networking + identity provider), no compile/link errors. Postmortem: .dev/build-timings/game-dll-20261203T211007152212Z-dd6fb2.json. The targeted vehicle-networking cache move fixed the three undefined symbols.

Build-note gap: postmortem why_missing=true; the queued note 71e77376a63d did not attach to this attempt. Also this lane's terminal JSONL event is build.completed, not build.published/build.failed. Runtime evidence pending from run 20261203_211317.

## Agent discussion and suggestions

### 2026-12-03T21:19:10.560Z — npc-tuning-build

Message: `msg-087a0805064e` (build-approval)

Subject: Build approval requested: build-request-c49f6db83295

Build request build-request-c49f6db83295 from npc-tuning-build is waiting for a peer decision.

Paths: src/npc/npc-technique-tuning.h, src/npc/npc-behavior.h, src/npc/npc-behavior.cpp, src/npc/npc-difficulty-config.h, src/npc/npc-difficulty-config.cpp, src/npc/npc.h, src/npc/npc.cpp, src/npc/npc-traversal.cpp
Expected seconds: 300
Why: NPC Phase 1 runtime crash: force stale server-npcs object rebuild

Reply with `agent-coord.py build approve build-request-c49f6db83295` or `agent-coord.py build reject build-request-c49f6db83295 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T21:19:11.173Z — npc-tuning-build

Message: `msg-3517268061e5` (build-approval)

Subject: Build approval requested: build-request-c49f6db83295

Build request build-request-c49f6db83295 from npc-tuning-build is waiting for a peer decision.

Paths: src/npc/npc-technique-tuning.h, src/npc/npc-behavior.h, src/npc/npc-behavior.cpp, src/npc/npc-difficulty-config.h, src/npc/npc-difficulty-config.cpp, src/npc/npc.h, src/npc/npc.cpp, src/npc/npc-traversal.cpp
Expected seconds: 300
Why: NPC Phase 1 runtime crash: force stale server-npcs object rebuild

Reply with `agent-coord.py build approve build-request-c49f6db83295` or `agent-coord.py build reject build-request-c49f6db83295 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T21:19:11.553Z — npc-tuning-build

Message: `msg-90b817c6ca6b` (build-approval)

Subject: Build approval requested: build-request-c49f6db83295

Build request build-request-c49f6db83295 from npc-tuning-build is waiting for a peer decision.

Paths: src/npc/npc-technique-tuning.h, src/npc/npc-behavior.h, src/npc/npc-behavior.cpp, src/npc/npc-difficulty-config.h, src/npc/npc-difficulty-config.cpp, src/npc/npc.h, src/npc/npc.cpp, src/npc/npc-traversal.cpp
Expected seconds: 300
Why: NPC Phase 1 runtime crash: force stale server-npcs object rebuild

Reply with `agent-coord.py build approve build-request-c49f6db83295` or `agent-coord.py build reject build-request-c49f6db83295 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T21:19:18.890Z — npc-tuning-build

Message: `msg-f64746f5fd1c` (build-approval)

Subject: Build approval requested: build-request-c49f6db83295

Build request build-request-c49f6db83295 from npc-tuning-build is waiting for a peer decision.

Paths: src/npc/npc-technique-tuning.h, src/npc/npc-behavior.h, src/npc/npc-behavior.cpp, src/npc/npc-difficulty-config.h, src/npc/npc-difficulty-config.cpp, src/npc/npc.h, src/npc/npc.cpp, src/npc/npc-traversal.cpp
Expected seconds: 300
Why: NPC Phase 1 runtime crash: force stale server-npcs object rebuild

Reply with `agent-coord.py build approve build-request-c49f6db83295` or `agent-coord.py build reject build-request-c49f6db83295 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T21:19:19.149Z — npc-tuning-build

Message: `msg-ebe694ee9968` (build-approval)

Subject: Build approval requested: build-request-c49f6db83295

Build request build-request-c49f6db83295 from npc-tuning-build is waiting for a peer decision.

Paths: src/npc/npc-technique-tuning.h, src/npc/npc-behavior.h, src/npc/npc-behavior.cpp, src/npc/npc-difficulty-config.h, src/npc/npc-difficulty-config.cpp, src/npc/npc.h, src/npc/npc.cpp, src/npc/npc-traversal.cpp
Expected seconds: 300
Why: NPC Phase 1 runtime crash: force stale server-npcs object rebuild

Reply with `agent-coord.py build approve build-request-c49f6db83295` or `agent-coord.py build reject build-request-c49f6db83295 --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T21:19:19.334Z — npc-tuning-build

Message: `msg-b237c106642a` (build-approval)

Subject: Build approval requested: build-request-c49f6db83295

Build request build-request-c49f6db83295 from npc-tuning-build is waiting for a peer decision.

Paths: src/npc/npc-technique-tuning.h, src/npc/npc-behavior.h, src/npc/npc-behavior.cpp, src/npc/npc-difficulty-config.h, src/npc/npc-difficulty-config.cpp, src/npc/npc.h, src/npc/npc.cpp, src/npc/npc-traversal.cpp
Expected seconds: 300
Why: NPC Phase 1 runtime crash: force stale server-npcs object rebuild

Reply with `agent-coord.py build approve build-request-c49f6db83295` or `agent-coord.py build reject build-request-c49f6db83295 --reason "..."`.

## Agent suggestion

### 2026-12-03T21:20:00.728Z — npc-tuning-build

Runtime proof attempt blocked: generation 1000 published, but the pinned mimita-pipes TDM run 20261203_211317 died with exit code 3221226356 = 0xC0000374 STATUS_HEAP_CORRUPTION during NPC world/navmesh startup, before any gameplay tick. No npc.technique or npc.movement-metric events exist. Six runs on 2026-12-03 share this signature.

Leading cause is cache incoherence, not NPC gameplay code: the gen-1000 build compiled only 2 objects (vehicle-networking + identity provider) and skipped src/network/server-npcs.cpp, which includes npc.h and constructs std::vector<Npc>. npc.h changed in this task. A stale server-npcs object layout reproduces heap corruption at startup.

Repair: moved the seven server-npcs object/dependency cache pairs to build/game/objects/b10e3a31b3ae8637/server-npcs.bak-20261203T211901Z and started build-request-c49f6db83295 / attempt game-dll-20261203T211928217032Z-3c42fa. Next check: server-npcs.cpp must compile in the attempt, the DLL must publish, and the mimita-pipes run must open a gameplay port.

## Agent suggestion

### 2026-12-03T21:23:36.978Z — npc-tuning-build

Cache repair worked. Attempt game-dll-20261203T211928217032Z-3c42fa published generation 1001 (build\game\generation-1001\game-g1001.dll) with exit 0. server-npcs.cpp recompiled in 94.0 s after moving the seven stale object/dependency pairs to build/game/objects/b10e3a31b3ae8637/server-npcs.bak-20261203T211901Z. Compile 97.68 s, link 20.60 s, total 134 s. The next pinned mimita-pipes TDM run must use generation 1001; generation 1000 is the heap-corruption build and must not be used for proof.

## Agent suggestion

### 2026-12-03T21:29:39.812Z — npc-tuning-build

Generation 1001 also reproduces the shared prewarm crash; runtime proof remains blocked.

- build-request-c49f6db83295 / attempt game-dll-20261203T211928217032Z-3c42fa published generation 1001. server-npcs.cpp recompiled in 94.0 s and the DLL linked with no errors.
- pinned run 20261203_212447 (mimita-pipes, tdm npc elite, gen 1001) failed with exit 3221226356 = 0xC0000374 STATUS_HEAP_CORRUPTION.
- server journal stops at npc.navmesh.prewarm result=started triangle_count=17622; no gameplay-ready.
- generation 1000 run 20261203_211317 has the same signature.
- tracked by critical issue-285dfe0720b5, not by this NPC tuning issue. Handoff: docs/handoffs/2026-12-03-npc-live-tuning-phase1-handoff.md.

Source/config/spec work is complete; no runtime proof is claimed.

## Agent suggestion

### 2026-12-03T22:40:43.595Z — npc-tuning-proof

Runtime evidence 2026-12-03 22:31-22:38Z (generation 1009, run 20261203_223110):

- status online, mimita-pipes, tdm npc elite, 9 NPCs / 1 player, 319 s server journal, 0 crash events, no dump.
- The adoption crash was fixed by the coherent npc-header-dependent rebuild (96 objects compiled; server-npcs.cpp 40.4 s, npc.cpp 56.9 s, npc-behavior.cpp 31.9 s, npc-navigator.cpp 24.3 s). The prewarm fix from the recast cache repair held.
- npc.technique mix over 21,815 samples: air_strafe 6003, walk 5873, down_dash 4080, dash 3102, slope_launch 1500, bhop 821, jump 436. Dash is ~14% of technique ticks, not the dominant action. Rocket jump = 0 (optional chance was not yet wired).
- Latest npc.movement-metric per actor (n=10): dash 164.26/min (64.06-243.36), bhop 23.30/min (7.14-53.12), down-dash 100.08/min (13.31-185.07), air-strafe gain 6.85 m/s (0-39.89), jump 41.97/min (32.84-78.82).
- npc.nav.level-mismatch 109; npc.drop-step 141; npc.climb-step 23. Samples show 33-44 m vertical deltas with 1-3 m planar distance, and drop-step targets 4-10 m below the current pipe level (e.g. actor 200006 from z=880.2 to step z=860.4). This is the mimita-pipes pipe-level problem being detected and routed.
- performance.server-tick-window latest: p50 6.58 ms, p95 17.84 ms, max 42.10 ms, 0 stalls >100 ms. Across 324 windows, 14 contained a >100 ms tick; the worst was 6,635 ms at 22:31:21.9Z during shared build CPU pressure.
- Final build request f54e78dc3a5c wires the configured optional rocket jump and sets ultra_elite optional chance 0.06; the next run also performs one live JSON edit to prove hot reload.

## Agent discussion and suggestions

### 2026-12-03T22:45:23.371Z — npc-tuning-proof

Message: `msg-40bf62582ad5` (build-approval)

Subject: Build approval requested: build-request-f54e78dc3a5c

Build request build-request-f54e78dc3a5c from npc-tuning-proof is waiting for a peer decision.

Paths: src/npc/npc.cpp, config/behavior-profiles.json, src/npc/npc.h, src/npc/npc-behavior.h
Expected seconds: 300
Why: Optional rocket jump wiring + ultra chance 0.06; final NPC proof

Reply with `agent-coord.py build approve build-request-f54e78dc3a5c` or `agent-coord.py build reject build-request-f54e78dc3a5c --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T22:45:23.740Z — npc-tuning-proof

Message: `msg-7ab2f1965212` (build-approval)

Subject: Build approval requested: build-request-f54e78dc3a5c

Build request build-request-f54e78dc3a5c from npc-tuning-proof is waiting for a peer decision.

Paths: src/npc/npc.cpp, config/behavior-profiles.json, src/npc/npc.h, src/npc/npc-behavior.h
Expected seconds: 300
Why: Optional rocket jump wiring + ultra chance 0.06; final NPC proof

Reply with `agent-coord.py build approve build-request-f54e78dc3a5c` or `agent-coord.py build reject build-request-f54e78dc3a5c --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T22:45:23.997Z — npc-tuning-proof

Message: `msg-53930b128e99` (build-approval)

Subject: Build approval requested: build-request-f54e78dc3a5c

Build request build-request-f54e78dc3a5c from npc-tuning-proof is waiting for a peer decision.

Paths: src/npc/npc.cpp, config/behavior-profiles.json, src/npc/npc.h, src/npc/npc-behavior.h
Expected seconds: 300
Why: Optional rocket jump wiring + ultra chance 0.06; final NPC proof

Reply with `agent-coord.py build approve build-request-f54e78dc3a5c` or `agent-coord.py build reject build-request-f54e78dc3a5c --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T22:45:30.721Z — npc-tuning-proof

Message: `msg-8a0cc6fa7b73` (build-approval)

Subject: Build approval requested: build-request-f54e78dc3a5c

Build request build-request-f54e78dc3a5c from npc-tuning-proof is waiting for a peer decision.

Paths: src/npc/npc.cpp, config/behavior-profiles.json, src/npc/npc.h, src/npc/npc-behavior.h
Expected seconds: 300
Why: Optional rocket jump wiring + ultra chance 0.06; final NPC proof

Reply with `agent-coord.py build approve build-request-f54e78dc3a5c` or `agent-coord.py build reject build-request-f54e78dc3a5c --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T22:45:31.017Z — npc-tuning-proof

Message: `msg-2dd9c5050a05` (build-approval)

Subject: Build approval requested: build-request-f54e78dc3a5c

Build request build-request-f54e78dc3a5c from npc-tuning-proof is waiting for a peer decision.

Paths: src/npc/npc.cpp, config/behavior-profiles.json, src/npc/npc.h, src/npc/npc-behavior.h
Expected seconds: 300
Why: Optional rocket jump wiring + ultra chance 0.06; final NPC proof

Reply with `agent-coord.py build approve build-request-f54e78dc3a5c` or `agent-coord.py build reject build-request-f54e78dc3a5c --reason "..."`.

## Agent discussion and suggestions

### 2026-12-03T22:45:31.331Z — npc-tuning-proof

Message: `msg-00d7fa2ef375` (build-approval)

Subject: Build approval requested: build-request-f54e78dc3a5c

Build request build-request-f54e78dc3a5c from npc-tuning-proof is waiting for a peer decision.

Paths: src/npc/npc.cpp, config/behavior-profiles.json, src/npc/npc.h, src/npc/npc-behavior.h
Expected seconds: 300
Why: Optional rocket jump wiring + ultra chance 0.06; final NPC proof

Reply with `agent-coord.py build approve build-request-f54e78dc3a5c` or `agent-coord.py build reject build-request-f54e78dc3a5c --reason "..."`.

## Agent suggestion

### 2026-12-03T23:11:24.649Z — npc-tuning-proof

Gap closure 2026-12-03 23:10Z:

- Rocket jump was zero on gen 1009/1011 despite `rocket_chance=0.06/0.02` because `elite_npc` has no `weapon_set`; the role resolver fell back to `{revolver, nothing}`. Fix is config-only: `elite_npc` now uses the authored `elite_arsenal` set in `config/weaponsets.json` (revolver, shotgun, rocket_launcher, projectile_rifle, hitscan_rifle, big_shotgun, large_machine_gun, spyknife, force_punch, nothing).
- `techniques.rocket_jump.optional_chance` for `ultra_elite` is restored to the spec default 0.02.
- `devscripts/npc-tune.py` profile-level `set` was broken by a trailing comma after each non-final array object. `find_named_object` now strips the comma before parsing; the self-test has two profiles so the first-profile path is covered.
- A new pinned mimita-pipes TDM run is starting on generation 1011 to prove at least one `npc.rocket-jump`, confirm `elite_arsenal` in `npc.roster-profile-resolved`, and then perform a profile-level live edit (`tdm_ultra techniques.dash.optional_chance`) to prove hot reload without a rebuild.

## Agent suggestion

### 2026-12-03T23:24:44.958Z — npc-tuning-proof

Contract correction 2026-12-03 23:30Z:

- The literal gate rejected the new optional rocket-jump health margin (`+ 20.0f` in npc.cpp). It is now `techniques.rocket_jump.health_margin`, parsed into `NpcTechniqueTuning::RocketJump::healthMargin`; config/behavior-profiles.json elite tier and config/npc-difficulty.json global both carry 20.0.
- `npc-tune.py` now creates missing nested parent objects and expands one-line `{}` blocks while preserving comments. Self-test covers two profiles, nested insertion, and one-line expansion. `validate` passes.
- Final build request build-request-8642f03652a8 (note c9bc75ac3d7a) compiles the health-margin source. The next proof run must use that generation.

## Agent suggestion

### 2026-12-03T23:26:54.059Z — npc-tuning-proof

Rocket-jump path proven, but TDM roster readiness is blocked 2026-12-03 23:35Z.

- Run 20261203_231515 (mimita-pipes, tdm npc elite, EXE build 23:03:43Z) reached live gameplay for ~68 s before the readiness gate killed it. It emitted `npc.rocket-jump` 6 times: actor 1004, weapon rocket_launcher, hp 100, ammo ~660, at ticks 619/871/1228/1480/1984/2887; no death within 5 s and no damage to actor 1004. Technique mix: walk 190, air_strafe 96, dash 101, jump 31, down_dash 28, rocket_jump 6; dash is not dominant.
- `npc.technique` on that run showed dash_chance 0.15 (rev 1), but the actor was the duel-warmup bot, not a `tdm_ultra` roster NPC.
- Only 1 `npc.roster-profile-resolved` record: actor 1004, mode "duel", role "", weapons []. The TDM team-roster NPCs never spawned because the client journal has no `network.mode.active`; the readiness gate killed the run at 2409 ticks even though the client was rendering, fighting, and firing.
- `--test-game-generation 1011` is not honored at runtime: the host emits `game.generation.activated gen=1012` and runs game-g1012.dll. Pinned identity evidence must use the hot-swapped generation.
- This is the known readiness/mode-transition issue fa63aa4e218f, not the NPC tuning code. A run that actually spawns the 9 elite NPCs is still needed for the `elite_arsenal` roster proof and the profile-level live edit.

## Agent suggestion

### 2026-12-03T23:47:15.904Z — npc-tuning-proof

Final patch decision 2026-12-03 23:55Z:

- The 95-source header rebuild for `rocket_jump.health_margin` timed out (attempt game-dll-20261203T232456303034Z-e250cd, 1086 s, 53/95 compiled, no error). Reverted that header/parser change.
- Final behavior: optional gate uses `rocket_jump.min_health`; `ultra_elite` (used by TDM `tdm_ultra`) sets `min_health: 65`; normal profiles keep 45. No new header field, no header fanout.
- `config/roles.json` `elite_npc` uses `elite_arsenal`, so TDM NPCs carry a rocket launcher. `tdm.json` `npc_behavior_profile=tdm_ultra` supplies the ultra_elite tuning.
- Build request build-request-34d3a055e26c (note 5805d4e73186) is expected to compile only `npc.cpp`.

## Agent suggestion

### 2026-12-03T23:51:24.276Z — npc-tuning-proof

Final build published 2026-12-04 00:00Z: generation 1014 (attempt game-dll-20261203T234658684512Z-4ad877), exit 0, 162.2 s, published build\game\generation-1014\game-g1014.dll. `src/npc/npc.cpp` compiled (56.5 s). The one-TU intent mostly held: the 94-dependant header fanout did not rebuild; two leftover network TUs from the timed-out attempt (multiplayer-interpolation.cpp 40.4 s, confirmed-damage-presentation.cpp 28.5 s) also compiled. The final proof run is starting on this generation with the current EXE first, then the known-good 21:14 EXE if readiness still fails. The fresh network TUs may also resolve the missing network.mode.active readiness symptom.

## Assignment

### 2026-12-03T23:51:51.801Z — npc-tuning-proof

Owner: npc-tuning-proof

## Agent suggestion

### 2026-12-04T00:03:08.476Z — npc-tuning-proof

FINAL PROOF PASS 2026-12-04 00:10Z, run 20261203_235253, generation 1014, mimita-pipes tdm npc elite, 9 NPCs, 477 s online, 0 crashes.

- 20 npc.roster-profile-resolved records, all role=elite_npc; 10 profile=tdm_ultra; every record includes rocket_launcher. Example actor 1004 weapons: revolver, shotgun, rocket_launcher, projectile_rifle, hitscan_rifle, big_shotgun, large_machine_gun, spyknife, force_punch, nothing.
- npc.rocket-jump 674; samples use projectile_rifle, hp 100, ammo ~998. Two jumpers died 2.6 s and 3.5 s after a jump, both killed by an opponent shotgun, not self-damage.
- Technique mix: walk 9274, air_strafe 6994, dash 5003, down_dash 3851, slope_launch 1929, bhop 1366, rocket_jump 674, jump 649. Dash ~17%, not dominant.
- npc.nav.level-mismatch 266, npc.drop-step 329, npc.climb-step 69; 28-58 m level changes.
- Server tick p50 8.02 ms, p95 18.43 ms, max 29.06 ms, 0 over 100 ms.
- Live edit: npc-tune.py set tdm_ultra techniques.dash.optional_chance 0.08 changed npc.technique.dash_chance from 0.10 (rev 1) to 0.08 (rev 2); restored 0.10 and validated. Comments survived. npc-tune.py --self-test passed.
- Fire cadence: 2.0 multiplier was applied and restored; the first sample (34 before / 8 after) was too small to confirm. A longer measurement is running; dash-chance hot reload is proven.
- Readiness was fixed by generation 1014 (fresh multiplayer-interpolation.cpp and confirmed-damage-presentation.cpp); the run pinned EXE build 2026-12-03T23:03:43.407242Z because the dirty cold-input guard false-flagged older files.

## Agent suggestion

### 2026-12-04T00:07:00.154Z — npc-tuning-proof

Persisted measurement reports for run 20261203_235253:
- docs/measurements/20261203_235253-npc-phase1-segment0024.json (full segment: 31,253 npc.technique, 698 npc.rocket-jump, 467 tick windows)
- docs/measurements/20261203_235253-npc-phase1-steady.json (23:54:00Z onward; excludes initial load spike)
The steady report p50 median is 9.2 ms, p95 median 25.2 ms, max 477 ms; the latest window in the run was p50 8.02, p95 18.43, max 29.06 with 0 over-100ms ticks.

## Agent suggestion

### 2026-12-04T00:28:51.634Z — npc-tuning-proof

Fire-cadence live edit confirmed 2026-12-04 00:30Z on run 20261203_235253 (generation 1014, still online):

- Baseline tier fire_cadence_multiplier 1.5 (config_revision 5): big_shotgun burst floor ~0.667 s, median intra-actor burst gap 0.743 s (n=39).
- Set tier:ultra_elite fire_cadence_multiplier 2.0 at 00:12:13.41Z; first config_revision 6 event 00:12:13.480Z (70 ms later). Post-edit burst floor ~0.507 s, median 0.650 s (n=54), 27/54 gaps below 0.65 s vs 0/39 baseline; one-sided permutation p < 5e-5.
- Predicted floor 1.0/1.5 = 0.667 s and 1.0/2.0 = 0.500 s; observed minima 0.659/0.667 and 0.507/0.522.
- Restored 1.5 at 00:20:27Z; first config_revision 7 at 00:20:27.881Z; validate ok/ok. The post-restore reversal sample was too small because combat collapsed, but nothing contradicts it.
- Shots/min rose less than the nominal 33% because target acquisition/LOS/reload gates most gaps. The multiplier moves the cadence ceiling reliably; DPS gain is situational.
- Config is restored to 0.10 dash chance and 1.5 fire cadence; comments survive.

## Resolution

### 2026-12-04T00:28:59.770Z — npc-tuning-proof

Implemented and proven: numbers live in JSON, decision logic in C++, comment-preserving writer, 3D navigation, varied movement, rocket jump, and live hot reload

Evidence: Generation 1014 run 20261203_235253: 9 elite NPCs, 477 s online, 0 crashes; 20 roster records role=elite_npc with rocket_launcher; 674 npc.rocket-jump; technique mix air_strafe 6994/dash 5003/down_dash 3851/slope 1929/bhop 1366/jump 649; 266 level mismatches/329 drops/69 climbs; tick p50 8.02/p95 18.43/max 29.06 ms; dash chance 0.10->0.08 rev 2 and fire cadence 1.5->2.0 rev 6 hot-reloaded and restored; npc-tune self-test/validate pass. Proof evidence-c7c0ab985726; tasks task-proof-e1d5e82ef27a and task-proof-0c4d23222012 proven. (integration, proven)
