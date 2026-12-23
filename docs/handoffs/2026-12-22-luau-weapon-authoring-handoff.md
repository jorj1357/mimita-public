# Luau weapon authoring handoff

Research the existing weapon registry, Luau capabilities, actor representation, hit authority, visual replication, and live-edit paths. Start with docs/specs/weapons/weapons.md and docs/specs/mods/luau-scripting.md. Search for WeaponRegistry and api_player_grant_weapon. Write the spec and decision log before implementation.

Implement reusable Luau definitions for melee, hitscan, projectile, explosive and combinations. Creators must add weapons and editable models/effects live without per-weapon JSON or C++ changes. Reuse server authority for validated damage and existing rendering owners. Verify stable shooter and shot identities for local and remote visuals.

Prove in ffatest with Tracking Laser. Latest magazine 300, reserve 9999, zero recoil, one ammo per held server tick, one damage per intersected actor per tick for every body region. Thin ray stops at world geometry. Render a long blue block locally and for other shooters. Audit actor objects and live map-editor selection of humans and NPCs.

Verify external VS Code saves activate in the running game and refresh the in-game editor using existing update tips. Record revisions and runtime journals. Test multiple shooters and world obstruction.

Separate work: audit inventory persistence across game and PC restart, including profile ownership and weapon IDs. Public hosting already has issue-9c242c68ef4b; verify My Creations HOST PUBLIC creates a joinable room and displays its code at the top. Coordinate with those owners.

Follow AGENTS.md build authority and live proof gates. Record source, build, runtime and human visual evidence separately. Do not close without proof or explicit exemption.
