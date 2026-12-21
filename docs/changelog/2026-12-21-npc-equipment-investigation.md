# Task

- Session ID: work-7d99fd435f5f
- Owner: npc-equipment-investigation
- Status: investigation complete, TDM runtime proof pending
- Scope: read-only source and journal investigation

# Findings

- TDM selects `tdm_ultra`, which inherits `ultra_elite` and `elite`.
- The effective `fastest_kill_weapon` flag disables the fixed cycle in `src/npc/npc.cpp`. The module's scored selection uses the highest score, with a switching threshold. The fallback path has a separate scoring rule. Neither is uniform random selection.
- Mode weapon set 29 defines the available set subject to role loadout precedence. The set alone does not define selection probabilities.
- Discovery found run `20261221_041708`, server PID 21104, mode Fun Counter Strike. The sampled cycle records identify `fun_cs_rush`. Process liveness could not be independently verified. The user's visual observation remains unverified for TDM.
- User observation and source findings linked to `issue-b18e63894585` and context `ctx-03fd48a214d2`.

# Specification review

`docs/skills/spec-behavior-review-v1.md` review found a gap between the requested equal selection and the current scored policy. The NPC specification allows weighted choice and fixed cycles. Independent equal draws versus shuffled cycles remains a product decision.

# Validation

Ran `evidence-watch.py list`, `show`, and `tail`, and inspected the profile loader and selection owners. No source or configuration was changed. No build or gameplay run was started. A pinned TDM server journal with resolved profile, eligible set, and selection events is still needed to measure distribution. Human acceptance remains open.
