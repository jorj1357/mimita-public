# issue-e861af9f7a13: External neural vehicle bots and Lua-owned repeating Vehicle Match

## Human report (verbatim, immutable)

> Investigate the entire MiMITA repository and produce an exhaustive, implementation-ready plan for:
> 
> 1. Lua-controlled vehicle NPCs using existing externally trained neural networks.
> 2. A universal vehicle bot adapter supporting interchangeable AI models.
> 3. Configurable human/bot team compositions.
> 4. Vehicle Freeplay with configurable bots.
> 5. A new Vehicle Match mode with infinitely repeating rounds.
> 6. Maximum Lua ownership of gameplay behavior and match rules.


## Agent suggestion

### 2026-12-15T23:45:32.637Z — vehicle-ai-plan

Stage 0 evidence: Whiskers V5 c301ec4 weight SHA-256 49b757e0...f3ef7; real PyTorch/ONNX parity passed 3 deterministic cases with identical top actions and max abs error 1.678e-4. Pinned manifest, action table, licence, requirements, spec contracts, kickoff/touch rules, event schema and cold review are in docs/specs/gamemodes/vehicle-ai.md and devscripts/experiments/vehicle_ai/. No product build or runtime proof yet; stage 1 has not been compiled.

## User context

### 2026-12-15T23:48:11.740Z — opencode

<!-- user-context:ctx-447aa601ca2b -->
Context: `ctx-447aa601ca2b`
Source reference: `ses_d84034a42ffeN46LFYK6xcDtCo:msg_27c1b4286001EtNAFOLOjoR0r7`

> Implement issue `issue-e861af9f7a13` using `docs/specs/gamemodes/vehicle-ai.md` as the authoritative specification.
> 
> Stage 0 is complete. Do not repeat the investigation or produce another plan.
> 
> First preserve the existing Stage 0 artifacts in version control, without including unrelated agents' changes.
> 
> Proceed through the implementation stages in dependency order.
> 
> Prioritize the shortest verified path to:
> 
> 1. A Whiskers V5 bot dynamically controlling a vehicle in Vehicle Freeplay.
> 2. Bot control and model selection through Luau.
> 3. Configurable human and bot populations on either team.
> 4. Vehicle Match with scoring, kickoffs, overtime and infinitely repeating rounds.
> 5. Multiplayer and performance verification.
> 
> Use parallel agents for independent implementation tasks where appropriate. Coordinate shared file ownership and builds through the existing development loop.
> 
> For each stage:
> - Implement the required capabilities.
> - Execute automated verification.
> - Record runtime evidence.
> - Fix discovered failures.
> - Update the issue with actual progress.
> - Continue to the next unblocked stage.
> 
> Do not stop solely because a stage has been implemented or compiled.
> 
> Do not allow the unresolved question of competitive 10v10 neural network behavior to block the initial playable release. Whiskers V5 supports a maximum of 3v3; larger team infrastructure must remain model-independent.
> 
> Continue until all actionable implementation stages and Gate 1 verification are complete.
> 
> Then provide exact instructions for me to launch the game, spawn bots, configure teams and play Vehicle Match for Gate 2.
