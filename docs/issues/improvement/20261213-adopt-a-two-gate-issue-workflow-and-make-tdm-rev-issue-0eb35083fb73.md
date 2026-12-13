# issue-0eb35083fb73: Adopt a two-gate issue workflow and make TDM revolver and shotgun fire fast projectiles

## Human report (verbatim, immutable)

> 1. what do i want e.g. survive the disaster mode => come up with it self mostly but sometimes chatgpt
> 2. turn into code ish, e.g. survive the dissters = lua stuff => ask chat gpt about it  chat not agent
> 3. what do ew have vs not have to do that, e.g. we have some lua things not all  => chat gpt not agent, general look at HEAD of repo
> 4. how to prove it would work if we did do it, events fire , asserts pass, regression tests pass, etc other things . rpeserve this step so that  this is where we ensure that our events and stuff are strong and acccuraete, if all tests pass then it should be like 99.99999% implemented => chat gpt comes up with them? e.g. surivve the disaster works when game loads , game made , etc
> 5. what needs to change/add/remove, what files, what functions, before/after =>
> 6. make changes => agnet for read and write code
> 7. prove it works thru tests and events , do experimnts like does it compile/work, do we get events to fire expected vs actual, break the tests in a way that we expect smth new we get taht new expected and prove test workign bc it breaks in a epxected way when breokne, then after that we do performance and other things or preformance is on all the time => agent for read and write code , gate 1 passes here = all events good tests good
> 8. gate 2 = human pass, so i findlike little random things that might get missed, if missed gate 1 = need better testinga nd proving method system, if missed gate 2 = its workign but its just not feelings right? so .json editable for config, or, prob .lua editing live
> 9. gate 1 and 2 pass, issue is implement done as of iso 8601 time, but need post mortem : what was fricitony, whats diffcut, what we learned what we will do diffrent next time, what issue we ahd doing this issue wliek what sucked doing it, how ot make time between idea and gates pass small as possible
> 
> how to use this so 1. this is how we work with isues and then 2 use it to make it so tdm mode the revovler and shotgun are boht projectile weapons like they shoot projectile instea dof hitscan just super fast


## Agent suggestion

### 2026-12-13T01:04:38.898Z — codex-tdm-projectile-weapons

Repository findings and implementation plan (2026-12-13): Observed: config/weaponsets.json entry 29 selects the shared IDs revolver and shotgun. Their current definition files set behavior_type=hitscan and uses_physics_projectile=false; existing configured projectile_speed values are 350 and 400 respectively; shotgun pellet_count=15, spread=10, square_spread=true. Other modes also select the shared IDs, so editing their global configs would violate the TDM-only requirement. Current owners: GamemodeRegistry::loadFile in src/gamemode/gamemode.cpp parses mode data; Gamemode is in src/gamemode/gamemode.h; gamemode-runtime-resolver.cpp currently applies mode presentation only; ActorPresetWeapons::applyOverride in src/combat/actor-preset-weapons.cpp merges per-preset overrides, but no TDM firearm actor preset exists and team roles are elite_fighter/tdm_elite_npc; weapon execution dispatch reads behaviorType/executionType in src/combat/weapon-system.cpp and src/network/server-projectiles.cpp. Existing events include weapon.attack.fired, server.projectile.spawn, server.damage.applied; actual payload fields and a travel event still need source-level verification. Proposed before/after: add mode-scoped resolved execution overrides that both client and server receive; change only the TDM revolver/shotgun execution to Projectile and enable physical simulation; preserve damage, cadence, spread and pellet count; implement all 15 shotgun pellets as independently identified projectiles; preserve global definitions for other modes. Before code, verify the projectile request protocol can carry deterministic pellet count/spread and correlate IDs, and confirm scenario assertions can exclude setup and test the mutation. Risks: prediction/server mismatch, high per-shot projectile cost, stale active definitions on mode switch, insufficient lifetime/radius defaults, or accidental cross-mode mutation. Rationale: this is the smallest design that preserves mode isolation without copying weapon definitions. State: specification added in docs/specs/gamemodes/teamdeathmatch.md and docs/specs/weapons/weapons.md; source implementation and runtime proof remain unperformed.

## Agent suggestion

### 2026-12-13T01:06:13.831Z — codex-tdm-projectile-weapons

Gate 1 proof prerequisite confirmed (2026-12-13): existing audit report docs/investigations/2026-12-12-scenario-runner-capability-report.md shows scenario runner has event/count/field/numeric checks and can scope only by consistently marked where fields, but lacks general order checks, cross-event ID joins, causal links, and explicit setup/experiment boundary. The required implementation is tracked in issue-3100aa7b5807. Source-only fixtures there are not runtime proof. Do not begin projectile code until the current runner can assert the required causal chain and mutation failure, or until the issue explicitly records an evidence-based exemption; the user asked this proof-design step to be strong before code.

## Agent suggestion

### 2026-12-13T01:06:14.459Z — codex-tdm-projectile-weapons

Issue closeout: this issue is intentionally not done. Process/spec work is recorded, but Gate 1, Gate 2 and the postmortem are outstanding. Preserve unrelated dirty config changes: config/gamemodes/tdm.json, config/weapons/revolver/config.json and config/weapons/shotgun/config.json. Their observed edits predate this task. Current suggested dependency is issue-3100aa7b5807 for scenario runner proof capability.

## Plan ready

### 2026-12-13T01:08:56.779Z — codex-tdm-projectile-weapons

Packet: docs/handoffs/2026-12-13-tdm-projectile-gates-handoff.md
Estimate hours: 8.00
Next check: Inspect issue-3100aa7b5807 runner ownership/status and verify actual attack/projectile/damage event payload fields; implement the causal assertion prerequisite before TDM compiler-input edits

## Agent suggestion

### 2026-12-13T01:33:38.714Z — scenario-event-order-contract

Scenario proof-oracle dependency update: the existing evaluator now supports stable assertion IDs, same-journal byte-offset event sequences with captured IDs, cross-event identity and causal links, exact journal refs, setup/experiment scoping, and decimal-safe tolerance with paired fixtures. TDM task also explicitly requires suite invocation/reporting; no generic suite-manifest runner has been implemented, so tdm-proof-oracle remains blocked on that acceptance item.
