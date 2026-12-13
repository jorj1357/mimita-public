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

## Agent suggestion

### 2026-12-13T17:41:40.077Z — gold-issue-proof-contract

Cross-link for applying the two-gate workflow: the user's current stale-damage report is in issue-91d829eed477 and is now being upgraded to a worked proof-matrix example under rule R-NET-SESSION-DAMAGE-01. Reuse issue-3100aa7b5807 for shared issue readiness and the general ordered-event assertion evaluator; reuse docs/workflows/issue-intake-and-triage.md for proof design, Gate 1, Gate 2, and postmortem. Existing contract already requires proof design before code and deliberate mutation failure; no new general runner is needed for this user's request. The remaining systemic gap is to make readiness/brief require a per-requirement proof matrix (or an explicit class-appropriate reason it does not apply), ensure the issue's regression suite command is actually executed and recorded, and distinguish evaluator fixtures from real runtime proof. Keep this issue's own TDM work separate from the generic quality contract.

## Agent suggestion

### 2026-12-13T17:47:28.942Z — universal-proof-issue-contract

Issue-wide proof-readiness proposal based on the user's clarification: every issue should aim for this rigor, scaled to applicable requirements. For every requirement, add a row with: stable requirement/assertion ID; user-visible expected and forbidden result; scope/mode/actor/platform; exact reproduction state, seed/map, setup vs experiment, action schedule and duration; exact dev-loop command and arguments plus proof the input was accepted; pinned EXE/DLL/config/script identity, run/PID/instance, actor/request IDs, journal path, tick window and saved report; event provenance (canonical event, producer file:line, function/call/branch, field's source variable/argument and unit, why emitted, consumer, implemented/gated/absent status); ordered causal chain with explicit cross-event/cross-journal identity links; predicate (field/operator/expected/actual/unit/tolerance/sample count/window/stable assertion ID/setup exclusion/matched record refs); independent observation; positive/negative controls; evaluator and behavior mutations with expected result and restoration; linked regression command/results; performance baseline and candidate measurements; residual unknowns/risk/rollback; Gate 1, Gate 2 and postmortem status.

Missing instrumentation must be recorded as a prerequisite, never treated as a pass. Event names and source paths must be verified in current HEAD, not guessed. Fixture mutation proves the evaluator only; runtime mutation proves the behavior oracle reaches the game path. Every assertion result must preserve expected/actual/tolerance/refs as the existing scenario contract specifies.

Proposed candidate order: pin and check baseline identity; run the applicable existing tests; execute the affected-domain and shared performance/lifecycle gates; run the real behavior scenario; challenge the assertions and (where safe) behavior with deliberate mutation; restore and rerun on the exact final candidate. Report every check as PASS, FAIL, NOT TESTED, INCONCLUSIVE, or BLOCKED. For 240 FPS and 60 Hz, measure a named workload before and after; a baseline miss stays visible and prevents a claim that the candidate preserved the target. User preference is that all relevant regressions pass on every issue candidate. The wider repo currently lacks one demonstrated command that runs every feature regression, so universal-suite automation should be tracked as a dependency rather than presented as already working. Keep the suite scoped and named so “all tests passed” always states what tests.

Readiness proposal: no issue enters implementation-ready without the per-requirement matrix or a reasoned evidence exemption. No behavior issue closes without runtime proof, mutation/negative-control result, relevant regression outcomes, and human acceptance when feel/appearance matters. Use existing issue records, dev-loop scenario evaluator, event schema and proof ledger; do not add another issue database/logger/runner. Link implementation/readiness automation to issue-3100aa7b5807. This is a proposal, not a claim those readiness checks or a universal suite runner are implemented.

## User context

### 2026-12-13T17:48:05.816Z — universal-proof-issue-contract

<!-- user-context:ctx-531cb6a792f1 -->
Context: `ctx-531cb6a792f1`
Source reference: `workmode:2026-12-13:universal-proof-issue-contract`

> how ot mkae it so  every issue gets that  treatment like evrey single one or as much as is needed
> 
> can u suggest them? like 
> explain how events.jsonl  what events, what order of events would prove somethign worwking not working
> and why and where they come frmo the exact file and line nubmer adn funciton etc and args and wht it comes frmo and why and where like getting super duper detariled
> then assert tests like idk pthon scripts to test them? and agent commmands like the script runs cmds like agnet move or agent shoot etc to check for the results in events.jsonl
> mutate the tests to make it so we expect 10 get 10, expect -10 get like fail bc whaetvr it is we cant make it negative, execpt 999 get 999 etc for everything every littel part of the isuse we are doing 
> then regresion tests i think these first but  these important to pass all of them every single time whatevr isuse we solving
> 
> this is how issues are liek all issues aimt o belike this?  how to make it so thats how all issues aim to be if not? 
> can u suggest those fields etc for this juggernaut isssue aim issue bc  the issue is like animations  as a whole not threr eyet, im juittering me as the  client plauer i want to be 100% smooth all the time 
> npcs jitter thier animatins back and forth their animatons not good needs to be total smooth
> arms rotate much too fast  like up down super quick liek unrealsitic 
> etc
> 
> i want to get like super ultra plan proof 
> and act like a scientist proving smoethign works not working thru evidence and repoducing it and ensure no regrssions etc i want to do that for all future issues and then do it like here with thsi

## Agent suggestion

### 2026-12-13T18:10:46.809Z — animation-cold-issue-review

Cold-start workflow gap found while preparing issue-7c963343e9bf: issue brief --prompt includes the parent quote, desired behavior, reproduction, acceptance, risk, evidence, child task IDs/titles and a next action, but omits each child task's acceptance and method/dependency graph. This means the advertised do-issue payload is not yet fully self-contained for a cold implementation agent. Track the brief generator/readiness contract here or in linked issue-3100aa7b5807: include each linked task's ID, order/dependencies, acceptance, method, proof requirements, latest attempt/first error, artifact/journal identity, blocker and one next discriminating check; include relevant discussion/design decisions or a direct issue-local section. Add a fixture with a cold issue whose agent receives only the generated brief and verify it can identify the first task, requirements, exact proof gates and blocked unknowns without reading chat. A one-pass success metric should count only issues that pass runtime and human gates without a reopened/reworked requirement, not builds that merely compile. Do not claim the current brief already provides this.

## Agent suggestion

### 2026-12-13T18:12:08.083Z — avalanche-config-attempt-records

USER PREFERENCE — durable attempt-by-attempt learning, 2026-12-13. Apply the two-gate issue workflow to preserve each substantive attempt rather than rediscovering the same facts. For every config or code attempt, append an `issue attempt add` record to the existing issue with a falsifiable hypothesis, files changed, pinned build/run identity where applicable, pass/fail/blocked result, first failure, evidence path, lesson learned, and next discriminating step. Link a concise per-attempt Markdown note that records the exact before/after configuration or code, command/scenario, expected vs actual values/events, what worked, what failed, citations to the owning source/spec/logs, decision to keep/revert/iterate, and what to try next. Keep the note append-only or immutable once recorded; preserve failed attempts as learning.

Reuse the existing measurement hypothesis template and issue attempt ledger; do not create a second issue database or logger. The session changelog records each agent session and links its issue attempt/evidence. A regression document is for a confirmed regression and its lasting lesson, not a bucket for every experimental attempt; link it from the issue when a regression is confirmed. The issue's final postmortem should summarize the attempt chain and what should change next time. Make this contract cold-start usable: an agent receiving only the issue plus linked attempt notes can identify current behavior, attempts already tried, current best-known result, first remaining unknown, and next step without repeating completed experiments.

Avalanche application: the first likely config hypothesis is that `minimum_speed_mps: 1.0` suppresses a contact episode for overlapping actors when approach speed is below 1 m/s. Test this as one-variable attempt and preserve before/after evidence. Important limit: `damage_base` is 0 and damage is speed-scaled, so setting the threshold to 0 alone still predicts zero damage at exactly zero relative speed. Treat config-only as a hypothesis to measure, not a confirmed fix; if the intended behavior is damage from any overlap including zero relative speed, resolve the formula/contract before implementation. Track the attempt under `issue-460f1bdcbd1f` and cross-link this workflow issue.

## Agent suggestion

### 2026-12-13T18:12:17.618Z — animation-cold-issue-review

Parent-child closure and permanent-regression proposal: a parent behavior issue is not solved merely because all current child tasks say “done.” Every child must have a verified proof record pinned to the final candidate source/build/run and linked to its stable assertion IDs and event journal. Parent close must be rejected while any required child is open, blocked, NOT TESTED, stale, or has an unverified proof. Before the parent can close, the named regression suite must pass on the final candidate and the test must have demonstrated sensitivity through its required negative control/mutation.

For regressions after closure, keep the accepted test/scenario IDs in the existing regression registry. Every later candidate must run the registered universal checks plus the suites affected by its changed owners; a relevant failure marks the candidate blocked and links/reopens the owning issue rather than silently replacing the accepted baseline. Record exact candidate identity, command, result and journal/report. Baseline changes require a deliberate reviewed update with before/after evidence and a reason. Never treat a missing run, missing event, compile success or skipped suite as green. The current repository does not demonstrate one global suite command or automatic reopen-on-regression path; track both as explicit capabilities with paired positive/negative verification before claiming regression protection. This is intended to make a fixed behavior stay fixed in future work, within the workloads the regression suite actually covers.

## Agent suggestion

### 2026-12-13T18:13:55.714Z — damage-issue-intake-repro

Add an automatic reproduction block to every issue at intake, before assignment. Reuse the existing required `reproduction` field in docs/specs/dev-loop/agent-issue-contract.md; do not invent another issue system. The block is assembled from the verbatim report and evidence, using explicit labels: USER-REPORTED (exact user steps/outcome), AGENT-REPRODUCED (pinned run/build/journal and observed result), BEST-GUESS (actionable proposed steps where the user did not specify enough), and UNKNOWN (missing facts that could change the next check). For bug issues require: prerequisites/mode/map/config; numbered actions; expected result; actual user-reported result; exact observed-vs-inferred labels; environment/build/run/journal when available; and the next discriminating check. If the report is incomplete, generate a safe best-guess reproduction plus a short missing-facts list; never block issue creation or fabricate specificity. Preserve the raw quote unchanged. Example now recorded on issue-91d829eed477: Juggernaut Horde, `juggernaut6`, shoot, leave, try to start another game; user reports next game fails and attributes it to uncleared damage, while queue counts/run identity remain unknown. Update issue readiness/brief rendering so this repro block is visible to a cold agent; measure missing-repro rate and first-attempt reproduction success before/after rollout.

## Agent suggestion

### 2026-12-13T18:20:21.362Z — tiered-cold-readiness-contract

User decision (2026-12-13): use the deep two-gate evidence workflow for work whose risk/scope justifies it, such as Rocket League's new vehicle/physics/networking capability or proving broad Luau capabilities. Do not enforce the full workflow on every small issue yet. Keep the full process as the target; use a tier selected during triage and improve it from real issue postmortems.

Proposed tiers:
- QUICK: local, low-risk, one-owner edit. Required: exact outcome, affected path/owner, one falsifiable check, relevant regression or reason N/A, rollback if behavior changes. No forced event graph or mutation campaign for a docs typo.
- STANDARD: bounded user-visible behavior or a few files/one subsystem. Required: reproduction, current behavior vs expected, source owner, observable check, relevant regression, and negative control when it can distinguish a false pass.
- DEEP: new capability, multiple owners/systems, physics/networking/replication, broad runtime behavior, hard-to-reproduce bug, or user requests scientific-grade proof. Required full requirement matrix, source/event provenance, causal IDs/order, pinned baseline, independent observation, assertion boundaries, evaluator and behavior mutation, dependency DAG, regression/performance suite, Gate 1/2, and postmortem. Rocket League backend/vehicle capability and general live-Luau capability qualify; this animation issue qualifies because local prediction, NPC pose, remote interpolation, IK, and weapon aim are separate paths.

A cold handoff has two states, rather than one misleading green:
- COLD_START_READY means an agent can begin the next task without asking what the user meant or repeating known work. Check: 100% of issue requirements have stable IDs and acceptance; 100% of tasks have an action method and acceptance; dependency graph is acyclic and names one unblocked next step; quote, prior attempts, current evidence/artifact identities, source/spec links, blockers, and applicable test commands are on the issue or linked task records. Unresolved facts may remain if explicitly marked unknown and assigned as the first investigation task.
- IMPLEMENTATION_READY means the cold-start package also supports safe code changes. Check: 100% of behavior requirements map to current spec owners and verified source functions/arguments; every required runtime assertion names an actual event/field/unit/threshold/window and setup exclusion; any absent event or evaluator ability is a prerequisite task; negative/mutation controls and relevant regression commands are defined; no decision-blocking unknown remains. Baselines are pinned when the domain needs them. If a decision is still open, implementation_ready=false, but investigation can still be cold_start_ready=true.
Use applicable-field denominators: every required field is complete or explicitly N/A with a reason (100%); 0 unowned blocking questions; 0 cyclic dependencies; 1 next task. These are readiness indicators, not a probability that the code is correct. Do not claim one-pass success is guaranteed.

Available task commands in the existing tracker:
agent-coord task add <task-id> --issue <issue-id> --title <title> --acceptance <acceptance>
agent-coord task method <task-id> <method>
agent-coord task dep <task-id> <predecessor-id>
agent-coord issue link-task <issue-id> <task-id>
Leave future implementation tasks unowned until claimed; recording an owner is not required for readiness.

Regression permanence proposal: close only after relevant registered regressions pass on the pinned candidate and their mutation sensitivity is verified. Run universal/shared gates and affected-domain suites according to tier; a small edit need not run unrelated vehicle/animation test sets. A later failure of a registered regression blocks that candidate and links/reopens the owning issue. This remains a proposal/manual practice for now; automatic enforcement/reopen behavior and a single broad suite runner are not claimed implemented.

## User context

### 2026-12-13T18:20:55.669Z — tiered-cold-readiness-contract

<!-- user-context:ctx-c5e9021261f6 -->
Context: `ctx-c5e9021261f6`
Source reference: `workmode:2026-12-13:tiered-cold-readiness`

> its ok to not enforce i think for now? cuz smoe issues are small but 
> this is good workflow for smthlike rocket leauge mode beacuse that invovles baseline thing elike collisons and phsics and networking liek a total new capability vehicels
> andn its epxnded since doing it  like  into lookinga t other repos how they do it etc 
> so this workflow woudlb e good for that, or like lua general capabilites proving all new lua things work and behave as expected tec
> 
> task methods adn dependnceis how to get those? how to get 
> how to have a clear numbers and true/false  definition of an issue being cold start ready for a agent  or contributor to implement/fix like end to end all issues subissues 
> and then work toward that 
> or , might not need that for evert issue cuz some tihngs not that big of a deal like this animationn might be big? cuz animatons idk but

## Agent suggestion

### 2026-12-13T18:29:00.708Z — animation-regression-scope

Universal regression-memory proposal based on the animation choppiness recurrence: when a behavior is accepted, preserve a stable feature/check ID, its accepted spec numbers, scenario and exact candidate/run/journal plus measured report. Map source owners/changed paths to relevant registered suites. For each new candidate run shared smoke/performance invariants and every suite mapped to changed owners; for a new behavior require its focused scenario and mutation. This gives every feature a regression guard without forcing every tiny unrelated change to run every unrelated subsystem test. A failure blocks the candidate, links to the original issue and preserves the previous known-good baseline; never silently update expected values to make a red test green. On issue completion append hypothesis, attempts including failed ones, measured before/after, first divergence, source/function, build/run/journal, lesson, and regression ID. When a behavior regresses later, append a new attempt/regression occurrence; do not erase the fix history. Current coverage search: only one animation regression note exists, no animation scenario file/index was found, and no universal path-to-suite auto-run is proven. Keep this as a capability gap and measure: registered behavior-to-regression coverage percent, affected-suite execution percent, mutation-detection percent, repeat-regression count, and lost/repeated-investigation count.
