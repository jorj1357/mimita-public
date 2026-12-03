# issue-4df5f174932e: Composable disaster ingredients and community-authored combinations

## Human report (verbatim, immutable)

> i want to do things like, combinatorics, combine fundamental things together to have complexity emerge


## Agent suggestion

### 2026-12-03T18:07:44.958Z — survive-disasters-specs

Spec pass 2026-12-03: disaster catalog v2 is in docs/specs/gamemodes/mode-packs.md. One disaster per file under config/disasters/<pack-id>/, schema_version 2, hazards[] with compiled types (falling_blocks, pursuer_npc, area_damage, projectile_volley, infection, moving_wall, safe_zone, celestial_impact), tags/weight/cooldown, budget, reward.survive_points, per-entry validation. Selection is a deterministic no-repeat shuffle bag keyed by (server_id, disaster_number, seed); invalid entries skip alone and never stall the loop. Ingredient generation stays curated/tagged later, not an unvalidated Cartesian product.
