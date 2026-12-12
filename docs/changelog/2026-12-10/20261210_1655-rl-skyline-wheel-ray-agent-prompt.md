// 2026-12-10 11:55 EST
# Rocket League: paste-ready agent prompt for Skyline visual and true wheel-ray collision debug

# Task

- Task ID: wake-c45393d06100
- Session ID: wake-c45393d06100
- Owner: overseer-rl-ball-parity
- Focus: make prompt for another agent to investigate and do fixes; Skyline car visual, wireframe hitbox, wheel rays with arrow tips at real contact points
- Summary: Merged the earlier draft prompt (ctx-95fab8d211df) into one paste-ready prompt file, rechecked against the live issue/spec/tree state at 2026-12-10T16:51Z, recorded it on issue-76c1a6c2ff82, acked ctx-2c5425b8af42, and filed three new build-resource gaps once on issue-136d4553ff92. No game code, physics values, config, or build were changed.
- Status: prompt delivered; Skyline wiring, arrowhead overlay, and all physics fixes still unimplemented and unproven in this session
- Date, time, timezone: 2026-12-10T16:55:00Z
- Branch: codex/creative-studio (shared checkout, current branch preserved)

# Pre-existing changes

- The shared tree was already heavily dirty with other agents' uncommitted work (vehicle specs incl. R-RL-COLLISION-VISUAL-01, rocketsim-parity decision rows, src/network/server-body-contact.cpp damage gates, configs, other changelogs). None of that is claimed by this session; this session only added the prompt handoff file, its issue suggestions (which regenerate issue docs), and this changelog.
- Verified pre-existing facts used, not created here: Skyline GLB exists under assets/objects/things/gamemode-objects/vehicles/nissan-skyline-gt-r-r34/source/; config/vehicles/octane_rl.json:66 still uses assets/textureshq/240sx.png; vehicle_wheels exists at src/vehicles/vehicle-commands.cpp:1310; vehicle.wheel.contact at src/vehicles/vehicle-system.cpp:3626; leases=0 at check time.

# Decision record

## Change: Deliver one superseding paste-ready prompt instead of a second competing prompt

- Problem and observed evidence: User ctx-2c5425b8af42 asked for a prompt for another agent to investigate/do fixes, plus Skyline visual + wireframe hitbox + wheel-ray arrows with hit tip = real contact. A draft prompt already existed as ctx-95fab8d211df (2026-12-10T16:37Z, appended to issue-76c1a6c2ff82), a read-only overlay audit was launched at 16:41Z (ctx-27443e401fe8), and a gen1177 damage fix was claimed at 16:39Z while the dev-loop at 16:49Z reported published_stale with game-build failed generation 1177. Issuing a fresh prompt blind would duplicate in-flight work and could restate stale build state.
- Options considered:
  1. Write a brand-new prompt from scratch and ignore ctx-95fab8d211df - rejected because it would compete with the prompt already on the canonical issue and likely re-trigger the overlay audit already running.
  2. Just tell the user to reuse the 16:37Z draft - rejected because that draft predates the 16:41Z audit launch and the 16:39Z damage changelog/dev-loop stale contradiction, and it was only buried inside the issue doc/context store, not a clean paste-ready file.
  3. Merge: keep the draft's mission/order, add current-state recheck flags (audit in flight, gen1177 contradiction, dirty tree/leases, live run 20261210_154414_01 read-only), and save one superseding paste-ready file linked from the issue - chosen
- Why this option: The user gets one copy-paste prompt that already knows what is in flight, so the next agent spends its effort on the Skyline/overlay/physics fixes instead of rediscovering state or colliding with other agents.
- Falsifiable check: The saved prompt names R-RL-COLLISION-VISUAL-01 bounds verbatim (hit tip = contact point and wireframe within 0.01 m of vehicle.wheel.contact/solver box, miss at query limit with no marker, fallback labelled separately); a reviewer can grep the prompt file for those clauses and for the recheck flags (ctx-27443e401fe8, gen1177 stale/failed, 240sx still at octane_rl.json:66). Runtime falsifier remains the one in the spec: a matched-tick capture+journal pair showing the overlay cannot be mapped to the authoritative shape/rays.
- Rollback: Remove docs/handoffs/2026-12-10-rl-skyline-wheel-ray-agent-prompt.md and this changelog; the ctx-95fab8d211df draft on issue-76c1a6c2ff82 remains the fallback prompt. No runtime behavior was changed, so nothing else rolls back.

# Specification alignment

- Current specification path: docs/specs/vehicles/rl-freeplay-1to1.md
- Exact requirement: R-RL-COLLISION-VISUAL-01 (lines 169-201) plus the wheel-geometry notes at lines 145-167; task order from docs/specs/vehicles/rocket-league-recovery-plan.md. The design decision (Skyline render-only, physics unchanged) was already recorded in that spec's 2026-12-10 Decision log entry by rl-agent-prompt; this session promotes no new design decision, it packages the existing one into the agent prompt and references it.
- Issue discussion: issue-76c1a6c2ff82 (suggestion appended 2026-12-10, pointing at the prompt file); damage slice stays on issue-d1f8fbc9e984; build-resource gaps filed on issue-136d4553ff92.

# Validation and proof

- Prompt file created at docs/handoffs/2026-12-10-rl-skyline-wheel-ray-agent-prompt.md; keywords/clauses verified by reading it back.
- agent-coord: context ctx-2c5425b8af42 acknowledged by overseer-rl-ball-parity; issue suggestions appended to issue-76c1a6c2ff82 and issue-136d4553ff92 (bundled gap_keys game-dll-20261210T164027882099Z-aa50a0, game-dll-20261210T163241239224Z-5c670d, game-dll-20261210T162237305856Z-a318c1; grepped first, no prior hits; missing sample = unknown, never zero).
- Prior-mention check: issue-76c1a6c2ff82 brief reported 28 linked user messages issue-wide; only ctx-2c5425b8af42 is a confirmed mention of this exact Skyline+wireframe+wheel-ray requirement. Related wheel-visibility mentions (ctx-e2a98978485b, ctx-acaa88771f13) are semantically uncertain matches and were not counted.
- Build/runtime proof: not applicable and not claimed — this session changed no compiler input, started no build/run, and only read the live run 20261210_154414_01 identity via evidence-watch list (no journal-based behavior claim). Skyline shell wiring, arrowhead overlay, and every physics fix remain unimplemented/unproven; human visual acceptance pending.
- Human review still needed: paste the prompt to the next agent; that agent must recheck all 16:51Z state before editing.
