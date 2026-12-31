// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Rotate website production credentials

# Task

- Task ID: session-20261231-001556
- Session ID: session-20261231-001556
- Owner: production-credential-rotation
- Focus: website-security
- Summary: Rotated database and session credentials on the verified live VPS; external credential rotation requires provider access.
- Status: BLOCKED
- Date, time, timezone: 2026-12-31T00:16:01+00:00
- Branch: codex/creative-studio
- Base commit: 6cf2756ca031fc8001464703d0a2de12dcecc983
- Final commit: 6cf2756ca031fc8001464703d0a2de12dcecc983

# Pre-existing changes

- Exact status output:
- Files not created or modified by this session:

# Requested behavior

# Decision record (required for every source or config change)

Repeat this block once per change. A source or config change with no rejected
alternative or no falsifiable check is incomplete.

## Change: Production credential rotation

- Problem and observed evidence: Exposed website environment credentials require rotation.
- Options considered:
  1. Restart with unchanged credentials - rejected because compromised credentials remain valid.
  2. Rotate database and session credentials in place - chosen.
- Why this option: Preserves the database role and avoids schema changes.
- Falsifiable check: Fresh database authentication succeeds with the replacement and fails with the previous password.

# Specification alignment

- Current specification paths:
- Exact requirements:
- Why the change follows the specification:
- Conflicts or decisions:

# Exact implementation changes

## File: `path/to/file`

- Lines/functions/headings:
- Old content or behavior:
- New content or behavior:
- Reason:
- Why unrelated behavior is preserved:

# Changed files and reverse steps

| File | Before | After | Why | Reverse |
|---|---|---|---|---|
| `config/analytics.json` |  |  |  | git checkout -- config/analytics.json |
| `config/hot-reload/packet-ledger.json` |  |  |  | git checkout -- config/hot-reload/packet-ledger.json |
| `config/luau/capabilities.json` |  |  |  | git checkout -- config/luau/capabilities.json |
| `config/luau/mimita-api.luau` |  |  |  | git checkout -- config/luau/mimita-api.luau |
| `config/maps/dust2cyberiav4.json` |  |  |  | git checkout -- config/maps/dust2cyberiav4.json |
| `config/world-projects/templates/aimtrainer/map.json` |  |  |  | git checkout -- config/world-projects/templates/aimtrainer/map.json |
| `config/world-projects/templates/aimtrainer/scripts/main.luau` |  |  |  | git checkout -- config/world-projects/templates/aimtrainer/scripts/main.luau |
| `config/world-projects/templates/aimtrainer/template.json` |  |  |  | git checkout -- config/world-projects/templates/aimtrainer/template.json |
| `devscripts/blender-ai` |  |  |  | git checkout -- devscripts/blender-ai |
| `devscripts/dev-loop-watch.py` |  |  |  | git checkout -- devscripts/dev-loop-watch.py |
| `devscripts/dev-loop.py` |  |  |  | git checkout -- devscripts/dev-loop.py |
| `devscripts/dev_loop/control_retry.py` |  |  |  | git checkout -- devscripts/dev_loop/control_retry.py |
| `devscripts/dev_loop/dashboard_host.py` |  |  |  | git checkout -- devscripts/dev_loop/dashboard_host.py |
| `devscripts/dev_loop/parallel_test_runs.py` |  |  |  | git checkout -- devscripts/dev_loop/parallel_test_runs.py |
| `devscripts/dev_loop/terminal.py` |  |  |  | git checkout -- devscripts/dev_loop/terminal.py |
| `devscripts/quality/test_control_retry.py` |  |  |  | git checkout -- devscripts/quality/test_control_retry.py |
| `devscripts/quality/test_dashboard_themes.py` |  |  |  | git checkout -- devscripts/quality/test_dashboard_themes.py |
| `devscripts/quality/test_dev_loop_watch.py` |  |  |  | git checkout -- devscripts/quality/test_dev_loop_watch.py |
| `docs/handoffs/2026-12-28-multiplayer-aim-trainer-handoff.md` |  |  |  | git checkout -- docs/handoffs/2026-12-28-multiplayer-aim-trainer-handoff.md |
| `docs/issues/README.md` |  |  |  | git checkout -- docs/issues/README.md |
| `docs/issues/bug/20261206-dashboard-launch-failed-while-dev-loop-control-r-issue-601b415c9ecc.md` |  |  |  | git checkout -- docs/issues/bug/20261206-dashboard-launch-failed-while-dev-loop-control-r-issue-601b415c9ecc.md |
| `docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md` |  |  |  | git checkout -- docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md |
| `docs/issues/capability/20261221-prove-end-to-end-creator-workflows-and-physics-t-issue-df8a47013261.md` |  |  |  | git checkout -- docs/issues/capability/20261221-prove-end-to-end-creator-workflows-and-physics-t-issue-df8a47013261.md |
| `docs/issues/capability/20261223-luau-authored-live-gui-throughout-mimita-with-se-issue-abf78ac324d9.md` |  |  |  | git checkout -- docs/issues/capability/20261223-luau-authored-live-gui-throughout-mimita-with-se-issue-abf78ac324d9.md |
| `docs/issues/capability/20261224-connect-mimita-friends-game-presence-and-opt-in--issue-c658bdbc80f1.md` |  |  |  | git checkout -- docs/issues/capability/20261224-connect-mimita-friends-game-presence-and-opt-in--issue-c658bdbc80f1.md |
| `docs/issues/capability/20261224-map-editor-authored-actor-spawning-and-editable--issue-e449b56a4e8b.md` |  |  |  | git checkout -- docs/issues/capability/20261224-map-editor-authored-actor-spawning-and-editable--issue-e449b56a4e8b.md |
| `docs/issues/capability/20261228-make-team-deathmatch-fully-luau-authored-issue-734b62c71cd1.md` |  |  |  | git checkout -- docs/issues/capability/20261228-make-team-deathmatch-fully-luau-authored-issue-734b62c71cd1.md |
| `docs/issues/capability/20261228-specify-and-research-multiplayer-luau-aim-traine-issue-61d8a9f0c427.md` |  |  |  | git checkout -- docs/issues/capability/20261228-specify-and-research-multiplayer-luau-aim-traine-issue-61d8a9f0c427.md |
| `docs/issues/feature/20261220-publish-unstable-builds-and-notify-launcher-game-issue-0bff776475f1.md` |  |  |  | git checkout -- docs/issues/feature/20261220-publish-unstable-builds-and-notify-launcher-game-issue-0bff776475f1.md |
| `docs/issues/feature/20261228-discord-play-together-presence-friends-joining-a-issue-d93a6284563b.md` |  |  |  | git checkout -- docs/issues/feature/20261228-discord-play-together-presence-friends-joining-a-issue-d93a6284563b.md |
| `docs/issues/readable/capability/20261228-specify-and-research-multiplayer-luau-aim-traine-issue-61d8a9f0c427.md` |  |  |  | git checkout -- docs/issues/readable/capability/20261228-specify-and-research-multiplayer-luau-aim-traine-issue-61d8a9f0c427.md |
| `docs/operations/youtube-discord-announcements.md` |  |  |  | git checkout -- docs/operations/youtube-discord-announcements.md |
| `docs/specs/creators/monster-spawner-luau.md` |  |  |  | git checkout -- docs/specs/creators/monster-spawner-luau.md |
| `docs/specs/dev-loop/dashboard.md` |  |  |  | git checkout -- docs/specs/dev-loop/dashboard.md |
| `docs/specs/dev-loop/dev-loop.md` |  |  |  | git checkout -- docs/specs/dev-loop/dev-loop.md |
| `docs/specs/entity-editor/entity-editor.md` |  |  |  | git checkout -- docs/specs/entity-editor/entity-editor.md |
| `docs/specs/gamemodes/aim-trainer-luau.md` |  |  |  | git checkout -- docs/specs/gamemodes/aim-trainer-luau.md |
| `docs/specs/gamemodes/aim-trainer-multiplayer.md` |  |  |  | git checkout -- docs/specs/gamemodes/aim-trainer-multiplayer.md |
| `docs/specs/gamemodes/luau-authored-teamdeathmatch.md` |  |  |  | git checkout -- docs/specs/gamemodes/luau-authored-teamdeathmatch.md |
| `docs/specs/gui/guiv2.md` |  |  |  | git checkout -- docs/specs/gui/guiv2.md |
| `docs/specs/mods/luau-api-reference.md` |  |  |  | git checkout -- docs/specs/mods/luau-api-reference.md |
| `docs/specs/mods/luau-scripting.md` |  |  |  | git checkout -- docs/specs/mods/luau-scripting.md |
| `docs/specs/website/portfolio-and-local-development.md` |  |  |  | git checkout -- docs/specs/website/portfolio-and-local-development.md |
| `docs/specs/website/youtube-discord-announcements.md` |  |  |  | git checkout -- docs/specs/website/youtube-discord-announcements.md |
| `scripts/creators/monsterspawner.luau` |  |  |  | git checkout -- scripts/creators/monsterspawner.luau |
| `scripts/modes/tdm/init.luau` |  |  |  | git checkout -- scripts/modes/tdm/init.luau |
| `src/combat/weapon-config.cpp` |  |  |  | git checkout -- src/combat/weapon-config.cpp |
| `src/combat/weapon-config.h` |  |  |  | git checkout -- src/combat/weapon-config.h |
| `src/combat/weapon-json-config.cpp` |  |  |  | git checkout -- src/combat/weapon-json-config.cpp |
| `src/combat/weapon-json-config.h` |  |  |  | git checkout -- src/combat/weapon-json-config.h |
| `src/combat/weapon-registry.cpp` |  |  |  | git checkout -- src/combat/weapon-registry.cpp |
| `src/combat/weapon-registry.h` |  |  |  | git checkout -- src/combat/weapon-registry.h |
| `src/editor/creative-authoring.cpp` |  |  |  | git checkout -- src/editor/creative-authoring.cpp |
| `src/engine/engine-tick-camera.cpp` |  |  |  | git checkout -- src/engine/engine-tick-camera.cpp |
| `src/engine/engine-tick-net.cpp` |  |  |  | git checkout -- src/engine/engine-tick-net.cpp |
| `src/entities/player-animation.cpp` |  |  |  | git checkout -- src/entities/player-animation.cpp |
| `src/gamemode/map-config.cpp` |  |  |  | git checkout -- src/gamemode/map-config.cpp |
| `src/gui/gui-element-render.cpp` |  |  |  | git checkout -- src/gui/gui-element-render.cpp |
| `src/gui/ui-system-buttons.cpp` |  |  |  | git checkout -- src/gui/ui-system-buttons.cpp |
| `src/gui/ui-system.h` |  |  |  | git checkout -- src/gui/ui-system.h |
| `src/host/generated/packet-registry-v1.h` |  |  |  | git checkout -- src/host/generated/packet-registry-v1.h |
| `src/input/input-poll.cpp` |  |  |  | git checkout -- src/input/input-poll.cpp |
| `src/input/input-poll.h` |  |  |  | git checkout -- src/input/input-poll.h |
| `src/input/input-router.cpp` |  |  |  | git checkout -- src/input/input-router.cpp |
| `src/input/input-state.h` |  |  |  | git checkout -- src/input/input-state.h |
| `src/luau/luau-app-ui.cpp` |  |  |  | git checkout -- src/luau/luau-app-ui.cpp |
| `src/luau/luau-app-ui.h` |  |  |  | git checkout -- src/luau/luau-app-ui.h |
| `src/luau/luau-script-host.cpp` |  |  |  | git checkout -- src/luau/luau-script-host.cpp |
| `src/luau/luau-script-host.h` |  |  |  | git checkout -- src/luau/luau-script-host.h |
| `src/mapeditor/map-editor-commands.cpp` |  |  |  | git checkout -- src/mapeditor/map-editor-commands.cpp |
| `src/mapeditor/map-editor-projects.cpp` |  |  |  | git checkout -- src/mapeditor/map-editor-projects.cpp |
| `src/mapeditor/map-editor.cpp` |  |  |  | git checkout -- src/mapeditor/map-editor.cpp |
| `src/network/multiplayer-context.h` |  |  |  | git checkout -- src/network/multiplayer-context.h |
| `src/network/multiplayer-tick.cpp` |  |  |  | git checkout -- src/network/multiplayer-tick.cpp |
| `src/network/physical-entity-replication.cpp` |  |  |  | git checkout -- src/network/physical-entity-replication.cpp |
| `src/network/schema/packet-ids.h` |  |  |  | git checkout -- src/network/schema/packet-ids.h |
| `src/network/schema/packet-input.h` |  |  |  | git checkout -- src/network/schema/packet-input.h |
| `src/network/schema/packet-luau.h` |  |  |  | git checkout -- src/network/schema/packet-luau.h |
| `src/network/server-damage.cpp` |  |  |  | git checkout -- src/network/server-damage.cpp |
| `src/network/server-gamemode.cpp` |  |  |  | git checkout -- src/network/server-gamemode.cpp |
| `src/network/server-gamemode.h` |  |  |  | git checkout -- src/network/server-gamemode.h |
| `src/network/server-npcs.cpp` |  |  |  | git checkout -- src/network/server-npcs.cpp |
| `src/network/server-packets.cpp` |  |  |  | git checkout -- src/network/server-packets.cpp |
| `src/network/server-players.cpp` |  |  |  | git checkout -- src/network/server-players.cpp |
| `src/network/server.h` |  |  |  | git checkout -- src/network/server.h |
| `src/npc/npc-internal.h` |  |  |  | git checkout -- src/npc/npc-internal.h |
| `src/npc/npc.cpp` |  |  |  | git checkout -- src/npc/npc.cpp |
| `website/server/server.js` |  |  |  | git checkout -- website/server/server.js |
| `website/src/pages/Portfolio.jsx` |  |  |  | git checkout -- website/src/pages/Portfolio.jsx |
| `website/src/styles/portfolio.css` |  |  |  | git checkout -- website/src/styles/portfolio.css |
| `.github/workflows/dashboard-startup.yml` |  |  |  | Remove-Item -LiteralPath '.github/workflows/dashboard-startup.yml' |
| `board.tmp.json` |  |  |  | Remove-Item -LiteralPath 'board.tmp.json' |
| `builds.tmp.json` |  |  |  | Remove-Item -LiteralPath 'builds.tmp.json' |
| `builds2.tmp.json` |  |  |  | Remove-Item -LiteralPath 'builds2.tmp.json' |
| `builds3.tmp.json` |  |  |  | Remove-Item -LiteralPath 'builds3.tmp.json' |
| `builds4.tmp.json` |  |  |  | Remove-Item -LiteralPath 'builds4.tmp.json' |
| `config/world-projects/templates/aimtrainer/scripts/menu.luau` |  |  |  | Remove-Item -LiteralPath 'config/world-projects/templates/aimtrainer/scripts/menu.luau' |
| `config/world-projects/templates/aimtrainer/scripts/multiplayer.luau` |  |  |  | Remove-Item -LiteralPath 'config/world-projects/templates/aimtrainer/scripts/multiplayer.luau' |
| `config/world-projects/templates/rpg-spawner-proof/` |  |  |  | Remove-Item -LiteralPath 'config/world-projects/templates/rpg-spawner-proof/' |
| `devscripts/check-dashboard-startup.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/check-dashboard-startup.py' |
| `devscripts/dev_loop/control_transport.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/dev_loop/control_transport.py' |
| `devscripts/quality/test_control_transport.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/quality/test_control_transport.py' |
| `devscripts/quality/test_dashboard_startup.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/quality/test_dashboard_startup.py' |
| `devscripts/scenarios/agent_ui_addressability_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/agent_ui_addressability_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_beam_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_beam_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_bow_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_bow_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_cleanup_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_cleanup_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_creator_workflow_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_creator_workflow_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_duel_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_duel_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_feedback_share_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_feedback_share_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_grapple_moving_anchor_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_grapple_moving_anchor_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_grapple_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_grapple_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_gui_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_gui_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_host_departure_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_host_departure_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_isolation_private_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_isolation_private_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_isolation_shared_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_isolation_shared_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_isolation_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_isolation_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_join_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_join_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_load_stage_100_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_load_stage_100_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_load_stage_32_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_load_stage_32_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_load_stage_8_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_load_stage_8_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_metrics_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_metrics_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_modes_targets_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_modes_targets_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_npc_parity_beam_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_npc_parity_beam_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_npc_parity_bow_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_npc_parity_bow_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_npc_parity_grapple_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_npc_parity_grapple_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_npc_parity_rifle_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_npc_parity_rifle_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_npc_parity_scoped_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_npc_parity_scoped_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_npc_policy_anti_mirror_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_npc_policy_anti_mirror_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_npc_policy_left_right_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_npc_policy_left_right_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_npc_policy_mirror_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_npc_policy_mirror_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_npc_tools_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_npc_tools_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_npc_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_npc_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_scope_render_rate_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_scope_render_rate_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_scope_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_scope_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_session_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_session_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_target_bounds_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_target_bounds_v1.json' |
| `devscripts/scenarios/aimtrainer_mp_vote_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/aimtrainer_mp_vote_v1.json' |
| `devscripts/scenarios/rpg_spawner_part_proof_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/rpg_spawner_part_proof_v1.json' |
| `devscripts/spawner-proof.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/spawner-proof.py' |
| `docs/changelog/2026-12-28-aim-trainer-decisions-proof.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-28-aim-trainer-decisions-proof.md' |
| `docs/changelog/2026-12-28-aim-trainer-team-prompt.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-28-aim-trainer-team-prompt.md' |
| `docs/changelog/2026-12-28/20261228-youtube-discord-live-alerts.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-28/20261228-youtube-discord-live-alerts.md' |
| `docs/changelog/2026-12-28/20261228_224716-luau-tdm-lifecycle-weapons-npc-combat-and-two-client-proof.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-28/20261228_224716-luau-tdm-lifecycle-weapons-npc-combat-and-two-client-proof.md' |
| `docs/changelog/2026-12-28/20261228_2345-aim-trainer-multiplayer-integration-proof.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-28/20261228_2345-aim-trainer-multiplayer-integration-proof.md' |
| `docs/changelog/2026-12-28/20261228_2355-worker-b-aim-trainer-tools-simulation.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-28/20261228_2355-worker-b-aim-trainer-tools-simulation.md' |
| `docs/changelog/2026-12-28/20261228_235800-aim-trainer-multiplayer-session-gui-proof.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-28/20261228_235800-aim-trainer-multiplayer-session-gui-proof.md' |
| `docs/changelog/2026-12-29/` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-29/' |
| `docs/changelog/2026-12-30/` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-30/' |
| `docs/evidence/aim-trainer-mp-20261228-proof-ledger.md` |  |  |  | Remove-Item -LiteralPath 'docs/evidence/aim-trainer-mp-20261228-proof-ledger.md' |
| `docs/evidence/luau-tdm/20261228-225104-measure.json` |  |  |  | Remove-Item -LiteralPath 'docs/evidence/luau-tdm/20261228-225104-measure.json' |
| `docs/evidence/luau-tdm/20261228-lifecycle-pose-two-client.md` |  |  |  | Remove-Item -LiteralPath 'docs/evidence/luau-tdm/20261228-lifecycle-pose-two-client.md' |
| `docs/evidence/luau-tdm/20261228-weapons-npc-mapvote.md` |  |  |  | Remove-Item -LiteralPath 'docs/evidence/luau-tdm/20261228-weapons-npc-mapvote.md' |
| `docs/evidence/luau-tdm/20261230-public-active.png` |  |  |  | Remove-Item -LiteralPath 'docs/evidence/luau-tdm/20261230-public-active.png' |
| `docs/evidence/luau-tdm/20261230-public-host-lifecycle.json` |  |  |  | Remove-Item -LiteralPath 'docs/evidence/luau-tdm/20261230-public-host-lifecycle.json' |
| `docs/evidence/luau-tdm/20261230-public-intermission.png` |  |  |  | Remove-Item -LiteralPath 'docs/evidence/luau-tdm/20261230-public-intermission.png' |
| `docs/evidence/rpg-spawner/` |  |  |  | Remove-Item -LiteralPath 'docs/evidence/rpg-spawner/' |
| `docs/handoffs/2026-12-28-aim-trainer-ownership-and-contracts.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-28-aim-trainer-ownership-and-contracts.md' |
| `docs/handoffs/2026-12-28-aim-trainer-three-agent-prompt.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-28-aim-trainer-three-agent-prompt.md' |
| `docs/handoffs/2026-12-30-game-authoring-capability-inventory.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-30-game-authoring-capability-inventory.md' |
| `docs/handoffs/2026-12-30-game-authoring-implementation-plan.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-30-game-authoring-implementation-plan.md' |
| `docs/issues/bug/20261229-world-script-reconciliation-can-lose-main-luau-a-issue-3eb6fc359e3d.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261229-world-script-reconciliation-can-lose-main-luau-a-issue-3eb6fc359e3d.md' |
| `docs/issues/bug/20261230-inherited-spawns-remain-after-deletion-issue-515f95e451e1.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261230-inherited-spawns-remain-after-deletion-issue-515f95e451e1.md' |
| `docs/issues/bug/20261230-rpg-local-playtest-crashes-after-teleport-near-s-issue-c665496f3fec.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261230-rpg-local-playtest-crashes-after-teleport-near-s-issue-c665496f3fec.md' |
| `docs/issues/bug/20261230-tdm-luau-controlled-branch-lifecycle-cleanup-and-issue-001bcfd0a0e5.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261230-tdm-luau-controlled-branch-lifecycle-cleanup-and-issue-001bcfd0a0e5.md' |
| `docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-32a84b88cf35.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-32a84b88cf35.md' |
| `docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-8367ae77aa65.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-8367ae77aa65.md' |
| `docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-83e4c7e28687.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-83e4c7e28687.md' |
| `docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-9646e8047892.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-9646e8047892.md' |
| `docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-ac3890601e9d.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-ac3890601e9d.md' |
| `docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-b1e05fb7a0ac.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-b1e05fb7a0ac.md' |
| `docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-bf869e02eb0b.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-bf869e02eb0b.md' |
| `docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-cb795f7ba7cc.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-cb795f7ba7cc.md' |
| `docs/issues/build-friction/20261230-wait-over-budget-game-dll-build-at-game-build-issue-1cf12e13b563.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261230-wait-over-budget-game-dll-build-at-game-build-issue-1cf12e13b563.md' |
| `docs/issues/build-friction/20261230-wait-over-budget-game-dll-build-at-game-build-issue-8f6204ed00a7.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261230-wait-over-budget-game-dll-build-at-game-build-issue-8f6204ed00a7.md' |
| `docs/issues/build-friction/20261230-wait-over-budget-game-dll-build-at-game-build-issue-cd5ccef5e2c7.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261230-wait-over-budget-game-dll-build-at-game-build-issue-cd5ccef5e2c7.md' |
| `docs/issues/build-friction/20261230-wait-over-budget-game-dll-build-at-game-build-issue-ec891bafecb5.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261230-wait-over-budget-game-dll-build-at-game-build-issue-ec891bafecb5.md' |
| `docs/issues/capability/20261229-expose-interactive-lua-api-and-button-proof-issue-551d13c0da34.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261229-expose-interactive-lua-api-and-button-proof-issue-551d13c0da34.md' |
| `docs/issues/capability/20261230-agent-addressable-ui-elements-for-map-editor-and-issue-a73b9cba3000.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261230-agent-addressable-ui-elements-for-map-editor-and-issue-a73b9cba3000.md' |
| `docs/issues/capability/20261230-author-npc-health-using-head-attached-billboardg-issue-711d17bff3bd.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261230-author-npc-health-using-head-attached-billboardg-issue-711d17bff3bd.md' |
| `docs/issues/capability/20261230-luau-capability-authority-reload-cleanup-and-per-issue-e81cbdbe36ed.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261230-luau-capability-authority-reload-cleanup-and-per-issue-e81cbdbe36ed.md' |
| `docs/issues/feature/20261230-authored-ladders-authoring-climbing-npc-traversa-issue-85972a461f00.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/feature/20261230-authored-ladders-authoring-climbing-npc-traversa-issue-85972a461f00.md' |
| `docs/issues/feature/20261230-authored-physical-constraints-weld-rod-spring-mo-issue-eb696e143a41.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/feature/20261230-authored-physical-constraints-weld-rod-spring-mo-issue-eb696e143a41.md' |
| `docs/issues/feature/20261230-notify-mimita-discord-when-the-mimita-youtube-ch-issue-ef25bc489af1.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/feature/20261230-notify-mimita-discord-when-the-mimita-youtube-ch-issue-ef25bc489af1.md' |
| `docs/specs/gamemodes/aim-trainer-multiplayer-proof.md` |  |  |  | Remove-Item -LiteralPath 'docs/specs/gamemodes/aim-trainer-multiplayer-proof.md' |
| `scripts/modes/tdm/client.luau` |  |  |  | Remove-Item -LiteralPath 'scripts/modes/tdm/client.luau' |
| `src/luau/luau-session-state.cpp` |  |  |  | Remove-Item -LiteralPath 'src/luau/luau-session-state.cpp' |
| `src/luau/luau-session-state.h` |  |  |  | Remove-Item -LiteralPath 'src/luau/luau-session-state.h' |
| `src/metrics/` |  |  |  | Remove-Item -LiteralPath 'src/metrics/' |
| `src/network/server-player-aux.h` |  |  |  | Remove-Item -LiteralPath 'src/network/server-player-aux.h' |
| `src/npc/npc-aim-policy.cpp` |  |  |  | Remove-Item -LiteralPath 'src/npc/npc-aim-policy.cpp' |
| `src/npc/npc-aim-policy.h` |  |  |  | Remove-Item -LiteralPath 'src/npc/npc-aim-policy.h' |
| `src/npc/npc-script-action.cpp` |  |  |  | Remove-Item -LiteralPath 'src/npc/npc-script-action.cpp' |
| `src/npc/npc-script-action.h` |  |  |  | Remove-Item -LiteralPath 'src/npc/npc-script-action.h' |
| `src/tools/` |  |  |  | Remove-Item -LiteralPath 'src/tools/' |
| `sync_c10.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c10.tmp.json' |
| `sync_c11.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c11.tmp.json' |
| `sync_c12.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c12.tmp.json' |
| `sync_c13.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c13.tmp.json' |
| `sync_c14.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c14.tmp.json' |
| `sync_c15.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c15.tmp.json' |
| `sync_c16.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c16.tmp.json' |
| `sync_c17.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c17.tmp.json' |
| `sync_c18.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c18.tmp.json' |
| `sync_c2.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c2.tmp.json' |
| `sync_c3.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c3.tmp.json' |
| `sync_c4.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c4.tmp.json' |
| `sync_c5.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c5.tmp.json' |
| `sync_c6.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c6.tmp.json' |
| `sync_c7.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c7.tmp.json' |
| `sync_c8.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c8.tmp.json' |
| `sync_c9.tmp.json` |  |  |  | Remove-Item -LiteralPath 'sync_c9.tmp.json' |
| `website/server/youtube-live-alerts.js` |  |  |  | Remove-Item -LiteralPath 'website/server/youtube-live-alerts.js' |
| `website/server/youtube-live-alerts.test.js` |  |  |  | Remove-Item -LiteralPath 'website/server/youtube-live-alerts.test.js' |
| `website/src/data/portfolio-code-examples.js` |  |  |  | Remove-Item -LiteralPath 'website/src/data/portfolio-code-examples.js' |

# Contract / ABI changes

- Contract:
- Version bump:
- Compatibility:
- Reverse:

# State / schema changes

- Domain:
- Old schema:
- New schema:
- Migration:
- Reverse:

# Deleted paths

- Path:
- Before:
- Why:
- Reverse:

# Diagnostics

- Owner/category:
- Input:
- Decision:
- Output:
- Failure or rejection reason:
- Rate limiting:

# Validation

- Focused skill paths and results:
- Tests and exact commands:
- Build status:
- Runtime or hot-reload evidence:
- Output files:

# Measured evidence

- Before values:
- After values:
- Timestamps:
- Tick/frame/network measurements:

# Regression review

- Regression entry appended: yes/no
- Why this is or is not a confirmed regression:
- Related regression paths:

# Human acceptance

- Visual review:
- Gameplay review:
- Multiplayer review:
- Still unverified:

# Agent handoff context

- Owner: production-credential-rotation
- Focus: website-security
- Files to check:
- What another agent should not redo:
- Next exact step:

# Automatic evidence

- Branch/base/final: codex/creative-studio / 6cf2756ca031fc8001464703d0a2de12dcecc983 / 6cf2756ca031fc8001464703d0a2de12dcecc983
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-27T19:28:18.986367Z", "latest_successful_build_id": "2026-12-27T19:28:18.986367Z:96df71e6d7c91deafc7d13e43603116b4b7b6df92c63e77c143836e1243b9aec", "latest_successful_source_generation": 1}, "game_current": {"build_mode": "debug", "code_hash": "3d88c12f5115b5b248f0181b862c202e6e9668b4a9c9c940e59557cc8e7091bf", "dll": "build\\game\\generation-1720\\game-g1720.dll", "generation": 1720, "revision": "f67cd359f4de6ef2fe00d6af176e10e888fb6b82f9f685266f937db88b6b8ba6", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1720\\game-g1720.dll", "generation": 1720, "published_utc": "2026-12-30T07:46:00.059Z", "revision": "f67cd359f4de6ef2fe00d6af176e10e888fb6b82f9f685266f937db88b6b8ba6", "status": "ready"}, "progress": {"compiled": 5, "elapsed_s": 31.699, "phase": "build_complete", "result": "success", "skipped": 85, "updated_utc": "2026-12-27T19:28:14.867Z"}}
- Generation: 1720
- Artifact: build\game\generation-1720\game-g1720.dll
- Journal path: C:\mimita-v9\logs\2026-12-30\20261230_231546_01\client-02\events.jsonl
- Session ID: session-20261231-001556

# How to reverse

- Uncommitted source file: `git checkout -- <file>`
- Deleted file: `git restore --source=<base> -- <file>`
- Committed change: `git revert <commit>`
- Generated file: rerun its generator
- ABI/state/schema change: restore the old generation and state backup; do not
  assume a migration reverse is automatic.
- Reverse only files touched by this session. Preserve pre-existing changes.

# Related feature record

- Feature path:

## Captured git state

```text
M config/analytics.json
 M config/hot-reload/packet-ledger.json
 M config/luau/capabilities.json
 M config/luau/mimita-api.luau
 M config/maps/dust2cyberiav4.json
 M config/world-projects/templates/aimtrainer/map.json
 M config/world-projects/templates/aimtrainer/scripts/main.luau
 M config/world-projects/templates/aimtrainer/template.json
 m devscripts/blender-ai
 M devscripts/dev-loop-watch.py
 M devscripts/dev-loop.py
 M devscripts/dev_loop/control_retry.py
 M devscripts/dev_loop/dashboard_host.py
 M devscripts/dev_loop/parallel_test_runs.py
 M devscripts/dev_loop/terminal.py
 M devscripts/quality/test_control_retry.py
 M devscripts/quality/test_dashboard_themes.py
 M devscripts/quality/test_dev_loop_watch.py
 M docs/handoffs/2026-12-28-multiplayer-aim-trainer-handoff.md
 M docs/issues/README.md
 M docs/issues/bug/20261206-dashboard-launch-failed-while-dev-loop-control-r-issue-601b415c9ecc.md
 M docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
 M docs/issues/capability/20261221-prove-end-to-end-creator-workflows-and-physics-t-issue-df8a47013261.md
 M docs/issues/capability/20261223-luau-authored-live-gui-throughout-mimita-with-se-issue-abf78ac324d9.md
 M docs/issues/capability/20261224-connect-mimita-friends-game-presence-and-opt-in--issue-c658bdbc80f1.md
 M docs/issues/capability/20261224-map-editor-authored-actor-spawning-and-editable--issue-e449b56a4e8b.md
 M docs/issues/capability/20261228-make-team-deathmatch-fully-luau-authored-issue-734b62c71cd1.md
 M docs/issues/capability/20261228-specify-and-research-multiplayer-luau-aim-traine-issue-61d8a9f0c427.md
 M docs/issues/feature/20261220-publish-unstable-builds-and-notify-launcher-game-issue-0bff776475f1.md
 M docs/issues/feature/20261228-discord-play-together-presence-friends-joining-a-issue-d93a6284563b.md
 M docs/issues/readable/capability/20261228-specify-and-research-multiplayer-luau-aim-traine-issue-61d8a9f0c427.md
 M docs/operations/youtube-discord-announcements.md
 M docs/specs/creators/monster-spawner-luau.md
 M docs/specs/dev-loop/dashboard.md
 M docs/specs/dev-loop/dev-loop.md
 M docs/specs/entity-editor/entity-editor.md
 M docs/specs/gamemodes/aim-trainer-luau.md
 M docs/specs/gamemodes/aim-trainer-multiplayer.md
 M docs/specs/gamemodes/luau-authored-teamdeathmatch.md
 M docs/specs/gui/guiv2.md
 M docs/specs/mods/luau-api-reference.md
 M docs/specs/mods/luau-scripting.md
 M docs/specs/website/portfolio-and-local-development.md
 M docs/specs/website/youtube-discord-announcements.md
 M scripts/creators/monsterspawner.luau
 M scripts/modes/tdm/init.luau
 M src/combat/weapon-config.cpp
 M src/combat/weapon-config.h
 M src/combat/weapon-json-config.cpp
 M src/combat/weapon-json-config.h
 M src/combat/weapon-registry.cpp
 M src/combat/weapon-registry.h
 M src/editor/creative-authoring.cpp
 M src/engine/engine-tick-camera.cpp
 M src/engine/engine-tick-net.cpp
 M src/entities/player-animation.cpp
 M src/gamemode/map-config.cpp
 M src/gui/gui-element-render.cpp
 M src/gui/ui-system-buttons.cpp
 M src/gui/ui-system.h
 M src/host/generated/packet-registry-v1.h
 M src/input/input-poll.cpp
 M src/input/input-poll.h
 M src/input/input-router.cpp
 M src/input/input-state.h
 M src/luau/luau-app-ui.cpp
 M src/luau/luau-app-ui.h
 M src/luau/luau-script-host.cpp
 M src/luau/luau-script-host.h
 M src/mapeditor/map-editor-commands.cpp
 M src/mapeditor/map-editor-projects.cpp
 M src/mapeditor/map-editor.cpp
 M src/network/multiplayer-context.h
 M src/network/multiplayer-tick.cpp
 M src/network/physical-entity-replication.cpp
 M src/network/schema/packet-ids.h
 M src/network/schema/packet-input.h
 M src/network/schema/packet-luau.h
 M src/network/server-damage.cpp
 M src/network/server-gamemode.cpp
 M src/network/server-gamemode.h
 M src/network/server-npcs.cpp
 M src/network/server-packets.cpp
 M src/network/server-players.cpp
 M src/network/server.h
 M src/npc/npc-internal.h
 M src/npc/npc.cpp
 M website/server/server.js
 M website/src/pages/Portfolio.jsx
 M website/src/styles/portfolio.css
?? .github/workflows/dashboard-startup.yml
?? board.tmp.json
?? builds.tmp.json
?? builds2.tmp.json
?? builds3.tmp.json
?? builds4.tmp.json
?? config/world-projects/templates/aimtrainer/scripts/menu.luau
?? config/world-projects/templates/aimtrainer/scripts/multiplayer.luau
?? config/world-projects/templates/rpg-spawner-proof/
?? devscripts/check-dashboard-startup.py
?? devscripts/dev_loop/control_transport.py
?? devscripts/quality/test_control_transport.py
?? devscripts/quality/test_dashboard_startup.py
?? devscripts/scenarios/agent_ui_addressability_v1.json
?? devscripts/scenarios/aimtrainer_mp_beam_v1.json
?? devscripts/scenarios/aimtrainer_mp_bow_v1.json
?? devscripts/scenarios/aimtrainer_mp_cleanup_v1.json
?? devscripts/scenarios/aimtrainer_mp_creator_workflow_v1.json
?? devscripts/scenarios/aimtrainer_mp_duel_v1.json
?? devscripts/scenarios/aimtrainer_mp_feedback_share_v1.json
?? devscripts/scenarios/aimtrainer_mp_grapple_moving_anchor_v1.json
?? devscripts/scenarios/aimtrainer_mp_grapple_v1.json
?? devscripts/scenarios/aimtrainer_mp_gui_v1.json
?? devscripts/scenarios/aimtrainer_mp_host_departure_v1.json
?? devscripts/scenarios/aimtrainer_mp_isolation_private_v1.json
?? devscripts/scenarios/aimtrainer_mp_isolation_shared_v1.json
?? devscripts/scenarios/aimtrainer_mp_isolation_v1.json
?? devscripts/scenarios/aimtrainer_mp_join_v1.json
?? devscripts/scenarios/aimtrainer_mp_load_stage_100_v1.json
?? devscripts/scenarios/aimtrainer_mp_load_stage_32_v1.json
?? devscripts/scenarios/aimtrainer_mp_load_stage_8_v1.json
?? devscripts/scenarios/aimtrainer_mp_metrics_v1.json
?? devscripts/scenarios/aimtrainer_mp_modes_targets_v1.json
?? devscripts/scenarios/aimtrainer_mp_npc_parity_beam_v1.json
?? devscripts/scenarios/aimtrainer_mp_npc_parity_bow_v1.json
?? devscripts/scenarios/aimtrainer_mp_npc_parity_grapple_v1.json
?? devscripts/scenarios/aimtrainer_mp_npc_parity_rifle_v1.json
?? devscripts/scenarios/aimtrainer_mp_npc_parity_scoped_v1.json
?? devscripts/scenarios/aimtrainer_mp_npc_policy_anti_mirror_v1.json
?? devscripts/scenarios/aimtrainer_mp_npc_policy_left_right_v1.json
?? devscripts/scenarios/aimtrainer_mp_npc_policy_mirror_v1.json
?? devscripts/scenarios/aimtrainer_mp_npc_tools_v1.json
?? devscripts/scenarios/aimtrainer_mp_npc_v1.json
?? devscripts/scenarios/aimtrainer_mp_scope_render_rate_v1.json
?? devscripts/scenarios/aimtrainer_mp_scope_v1.json
?? devscripts/scenarios/aimtrainer_mp_session_v1.json
?? devscripts/scenarios/aimtrainer_mp_target_bounds_v1.json
?? devscripts/scenarios/aimtrainer_mp_vote_v1.json
?? devscripts/scenarios/rpg_spawner_part_proof_v1.json
?? devscripts/spawner-proof.py
?? docs/changelog/2026-12-28-aim-trainer-decisions-proof.md
?? docs/changelog/2026-12-28-aim-trainer-team-prompt.md
?? docs/changelog/2026-12-28/20261228-youtube-discord-live-alerts.md
?? docs/changelog/2026-12-28/20261228_224716-luau-tdm-lifecycle-weapons-npc-combat-and-two-client-proof.md
?? docs/changelog/2026-12-28/20261228_2345-aim-trainer-multiplayer-integration-proof.md
?? docs/changelog/2026-12-28/20261228_2355-worker-b-aim-trainer-tools-simulation.md
?? docs/changelog/2026-12-28/20261228_235800-aim-trainer-multiplayer-session-gui-proof.md
?? docs/changelog/2026-12-29/
?? docs/changelog/2026-12-30/
?? docs/evidence/aim-trainer-mp-20261228-proof-ledger.md
?? docs/evidence/luau-tdm/20261228-225104-measure.json
?? docs/evidence/luau-tdm/20261228-lifecycle-pose-two-client.md
?? docs/evidence/luau-tdm/20261228-weapons-npc-mapvote.md
?? docs/evidence/luau-tdm/20261230-public-active.png
?? docs/evidence/luau-tdm/20261230-public-host-lifecycle.json
?? docs/evidence/luau-tdm/20261230-public-intermission.png
?? docs/evidence/rpg-spawner/
?? docs/handoffs/2026-12-28-aim-trainer-ownership-and-contracts.md
?? docs/handoffs/2026-12-28-aim-trainer-three-agent-prompt.md
?? docs/handoffs/2026-12-30-game-authoring-capability-inventory.md
?? docs/handoffs/2026-12-30-game-authoring-implementation-plan.md
?? docs/issues/bug/20261229-world-script-reconciliation-can-lose-main-luau-a-issue-3eb6fc359e3d.md
?? docs/issues/bug/20261230-inherited-spawns-remain-after-deletion-issue-515f95e451e1.md
?? docs/issues/bug/20261230-rpg-local-playtest-crashes-after-teleport-near-s-issue-c665496f3fec.md
?? docs/issues/bug/20261230-tdm-luau-controlled-branch-lifecycle-cleanup-and-issue-001bcfd0a0e5.md
?? docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-32a84b88cf35.md
?? docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-8367ae77aa65.md
?? docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-83e4c7e28687.md
?? docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-9646e8047892.md
?? docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-ac3890601e9d.md
?? docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-b1e05fb7a0ac.md
?? docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-bf869e02eb0b.md
?? docs/issues/build-friction/20261228-wait-over-budget-game-dll-build-at-game-build-issue-cb795f7ba7cc.md
?? docs/issues/build-friction/20261230-wait-over-budget-game-dll-build-at-game-build-issue-1cf12e13b563.md
?? docs/issues/build-friction/20261230-wait-over-budget-game-dll-build-at-game-build-issue-8f6204ed00a7.md
?? docs/issues/build-friction/20261230-wait-over-budget-game-dll-build-at-game-build-issue-cd5ccef5e2c7.md
?? docs/issues/build-friction/20261230-wait-over-budget-game-dll-build-at-game-build-issue-ec891bafecb5.md
?? docs/issues/capability/20261229-expose-interactive-lua-api-and-button-proof-issue-551d13c0da34.md
?? docs/issues/capability/20261230-agent-addressable-ui-elements-for-map-editor-and-issue-a73b9cba3000.md
?? docs/issues/capability/20261230-author-npc-health-using-head-attached-billboardg-issue-711d17bff3bd.md
?? docs/issues/capability/20261230-luau-capability-authority-reload-cleanup-and-per-issue-e81cbdbe36ed.md
?? docs/issues/feature/20261230-authored-ladders-authoring-climbing-npc-traversa-issue-85972a461f00.md
?? docs/issues/feature/20261230-authored-physical-constraints-weld-rod-spring-mo-issue-eb696e143a41.md
?? docs/issues/feature/20261230-notify-mimita-discord-when-the-mimita-youtube-ch-issue-ef25bc489af1.md
?? docs/specs/gamemodes/aim-trainer-multiplayer-proof.md
?? scripts/modes/tdm/client.luau
?? src/luau/luau-session-state.cpp
?? src/luau/luau-session-state.h
?? src/metrics/
?? src/network/server-player-aux.h
?? src/npc/npc-aim-policy.cpp
?? src/npc/npc-aim-policy.h
?? src/npc/npc-script-action.cpp
?? src/npc/npc-script-action.h
?? src/tools/
?? sync_c10.tmp.json
?? sync_c11.tmp.json
?? sync_c12.tmp.json
?? sync_c13.tmp.json
?? sync_c14.tmp.json
?? sync_c15.tmp.json
?? sync_c16.tmp.json
?? sync_c17.tmp.json
?? sync_c18.tmp.json
?? sync_c2.tmp.json
?? sync_c3.tmp.json
?? sync_c4.tmp.json
?? sync_c5.tmp.json
?? sync_c6.tmp.json
?? sync_c7.tmp.json
?? sync_c8.tmp.json
?? sync_c9.tmp.json
?? website/server/youtube-live-alerts.js
?? website/server/youtube-live-alerts.test.js
?? website/src/data/portfolio-code-examples.js
```

## Captured diff stat

```text
config/analytics.json                              |    4 +-
 config/hot-reload/packet-ledger.json               |  345 +-
 config/luau/capabilities.json                      | 8553 +++++++++++++-------
 config/luau/mimita-api.luau                        |   58 +-
 config/maps/dust2cyberiav4.json                    |    8 +
 .../world-projects/templates/aimtrainer/map.json   |   30 +-
 .../templates/aimtrainer/scripts/main.luau         |   23 +-
 .../templates/aimtrainer/template.json             |  110 +-
 devscripts/blender-ai                              |    0
 devscripts/dev-loop-watch.py                       |   10 +-
 devscripts/dev-loop.py                             |   95 +-
 devscripts/dev_loop/control_retry.py               |    4 +-
 devscripts/dev_loop/dashboard_host.py              |    5 +-
 devscripts/dev_loop/parallel_test_runs.py          |   10 +-
 devscripts/dev_loop/terminal.py                    |    6 +-
 devscripts/quality/test_control_retry.py           |    2 +-
 devscripts/quality/test_dashboard_themes.py        |   15 +-
 devscripts/quality/test_dev_loop_watch.py          |    2 +-
 .../2026-12-28-multiplayer-aim-trainer-handoff.md  |   40 +-
 docs/issues/README.md                              |   43 +-
 ...-while-dev-loop-control-r-issue-601b415c9ecc.md |   18 +
 ...onsters-worlds-economy-ch-issue-f671d8d149fd.md |   72 +
 ...r-workflows-and-physics-t-issue-df8a47013261.md |  139 +
 ...throughout-mimita-with-se-issue-abf78ac324d9.md |   59 +
 ...game-presence-and-opt-in--issue-c658bdbc80f1.md |    6 +
 ...or-spawning-and-editable--issue-e449b56a4e8b.md |   56 +
 ...match-fully-luau-authored-issue-734b62c71cd1.md |  538 ++
 ...ltiplayer-luau-aim-traine-issue-61d8a9f0c427.md | 5558 +++++++++++++
 ...-and-notify-launcher-game-issue-0bff776475f1.md |    6 +
 ...resence-friends-joining-a-issue-d93a6284563b.md |   88 +
 ...ltiplayer-luau-aim-traine-issue-61d8a9f0c427.md |   40 +
 docs/operations/youtube-discord-announcements.md   |   36 +
 docs/specs/creators/monster-spawner-luau.md        |   58 +
 docs/specs/dev-loop/dashboard.md                   |   27 +
 docs/specs/dev-loop/dev-loop.md                    |   19 +
 docs/specs/entity-editor/entity-editor.md          |   16 +-
 docs/specs/gamemodes/aim-trainer-luau.md           |   27 +-
 docs/specs/gamemodes/aim-trainer-multiplayer.md    |  146 +-
 .../gamemodes/luau-authored-teamdeathmatch.md      |  279 +-
 docs/specs/gui/guiv2.md                            |   33 +
 docs/specs/mods/luau-api-reference.md              | 1316 +++
 docs/specs/mods/luau-scripting.md                  |   19 +
 .../website/portfolio-and-local-development.md     |   18 +
 .../specs/website/youtube-discord-announcements.md |   32 +-
 scripts/creators/monsterspawner.luau               |  120 +-
 scripts/modes/tdm/init.luau                        |  606 +-
 src/combat/weapon-config.cpp                       |   20 +
 src/combat/weapon-config.h                         |    8 +
 src/combat/weapon-json-config.cpp                  |  230 +
 src/combat/weapon-json-config.h                    |   15 +
 src/combat/weapon-registry.cpp                     |   32 +
 src/combat/weapon-registry.h                       |    8 +
 src/editor/creative-authoring.cpp                  |  199 +-
 src/engine/engine-tick-camera.cpp                  |   10 +-
 src/engine/engine-tick-net.cpp                     |   19 +-
 src/entities/player-animation.cpp                  |   63 +-
 src/gamemode/map-config.cpp                        |    5 +-
 src/gui/gui-element-render.cpp                     |    4 +-
 src/gui/ui-system-buttons.cpp                      |   36 +-
 src/gui/ui-system.h                                |    6 +-
 src/host/generated/packet-registry-v1.h            |    5 +-
 src/input/input-poll.cpp                           |   21 +-
 src/input/input-poll.h                             |    5 +
 src/input/input-router.cpp                         |    4 +-
 src/input/input-state.h                            |    4 +
 src/luau/luau-app-ui.cpp                           |  381 +-
 src/luau/luau-app-ui.h                             |    9 +
 src/luau/luau-script-host.cpp                      | 2711 ++++++-
 src/luau/luau-script-host.h                        |   16 +
 src/mapeditor/map-editor-commands.cpp              |    3 +-
 src/mapeditor/map-editor-projects.cpp              |    6 +-
 src/mapeditor/map-editor.cpp                       |   89 +-
 src/network/multiplayer-context.h                  |    3 +
 src/network/multiplayer-tick.cpp                   |   92 +
 src/network/physical-entity-replication.cpp        |   87 +-
 src/network/schema/packet-ids.h                    |    9 +
 src/network/schema/packet-input.h                  |    5 +
 src/network/schema/packet-luau.h                   |   62 +
 src/network/server-damage.cpp                      |   16 +-
 src/network/server-gamemode.cpp                    |  566 +-
 src/network/server-gamemode.h                      |   67 +
 src/network/server-npcs.cpp                        |   39 +-
 src/network/server-packets.cpp                     |  197 +-
 src/network/server-players.cpp                     |   14 +
 src/network/server.h                               |    5 +
 src/npc/npc-internal.h                             |   20 +
 src/npc/npc.cpp                                    |  134 +-
 website/server/server.js                           |    2 +
 website/src/pages/Portfolio.jsx                    |   23 +
 website/src/styles/portfolio.css                   |   14 +
 90 files changed, 20358 insertions(+), 3601 deletions(-)
```

## Captured changed paths

```text
M	config/analytics.json
M	config/hot-reload/packet-ledger.json
M	config/luau/capabilities.json
M	config/luau/mimita-api.luau
M	config/maps/dust2cyberiav4.json
M	config/world-projects/templates/aimtrainer/map.json
M	config/world-projects/templates/aimtrainer/scripts/main.luau
M	config/world-projects/templates/aimtrainer/template.json
M	devscripts/blender-ai
M	devscripts/dev-loop-watch.py
M	devscripts/dev-loop.py
M	devscripts/dev_loop/control_retry.py
M	devscripts/dev_loop/dashboard_host.py
M	devscripts/dev_loop/parallel_test_runs.py
M	devscripts/dev_loop/terminal.py
M	devscripts/quality/test_control_retry.py
M	devscripts/quality/test_dashboard_themes.py
M	devscripts/quality/test_dev_loop_watch.py
M	docs/handoffs/2026-12-28-multiplayer-aim-trainer-handoff.md
M	docs/issues/README.md
M	docs/issues/bug/20261206-dashboard-launch-failed-while-dev-loop-control-r-issue-601b415c9ecc.md
M	docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
M	docs/issues/capability/20261221-prove-end-to-end-creator-workflows-and-physics-t-issue-df8a47013261.md
M	docs/issues/capability/20261223-luau-authored-live-gui-throughout-mimita-with-se-issue-abf78ac324d9.md
M	docs/issues/capability/20261224-connect-mimita-friends-game-presence-and-opt-in--issue-c658bdbc80f1.md
M	docs/issues/capability/20261224-map-editor-authored-actor-spawning-and-editable--issue-e449b56a4e8b.md
M	docs/issues/capability/20261228-make-team-deathmatch-fully-luau-authored-issue-734b62c71cd1.md
M	docs/issues/capability/20261228-specify-and-research-multiplayer-luau-aim-traine-issue-61d8a9f0c427.md
M	docs/issues/feature/20261220-publish-unstable-builds-and-notify-launcher-game-issue-0bff776475f1.md
M	docs/issues/feature/20261228-discord-play-together-presence-friends-joining-a-issue-d93a6284563b.md
M	docs/issues/readable/capability/20261228-specify-and-research-multiplayer-luau-aim-traine-issue-61d8a9f0c427.md
M	docs/operations/youtube-discord-announcements.md
M	docs/specs/creators/monster-spawner-luau.md
M	docs/specs/dev-loop/dashboard.md
M	docs/specs/dev-loop/dev-loop.md
M	docs/specs/entity-editor/entity-editor.md
M	docs/specs/gamemodes/aim-trainer-luau.md
M	docs/specs/gamemodes/aim-trainer-multiplayer.md
M	docs/specs/gamemodes/luau-authored-teamdeathmatch.md
M	docs/specs/gui/guiv2.md
M	docs/specs/mods/luau-api-reference.md
M	docs/specs/mods/luau-scripting.md
M	docs/specs/website/portfolio-and-local-development.md
M	docs/specs/website/youtube-discord-announcements.md
M	scripts/creators/monsterspawner.luau
M	scripts/modes/tdm/init.luau
M	src/combat/weapon-config.cpp
M	src/combat/weapon-config.h
M	src/combat/weapon-json-config.cpp
M	src/combat/weapon-json-config.h
M	src/combat/weapon-registry.cpp
M	src/combat/weapon-registry.h
M	src/editor/creative-authoring.cpp
M	src/engine/engine-tick-camera.cpp
M	src/engine/engine-tick-net.cpp
M	src/entities/player-animation.cpp
M	src/gamemode/map-config.cpp
M	src/gui/gui-element-render.cpp
M	src/gui/ui-system-buttons.cpp
M	src/gui/ui-system.h
M	src/host/generated/packet-registry-v1.h
M	src/input/input-poll.cpp
M	src/input/input-poll.h
M	src/input/input-router.cpp
M	src/input/input-state.h
M	src/luau/luau-app-ui.cpp
M	src/luau/luau-app-ui.h
M	src/luau/luau-script-host.cpp
M	src/luau/luau-script-host.h
M	src/mapeditor/map-editor-commands.cpp
M	src/mapeditor/map-editor-projects.cpp
M	src/mapeditor/map-editor.cpp
M	src/network/multiplayer-context.h
M	src/network/multiplayer-tick.cpp
M	src/network/physical-entity-replication.cpp
M	src/network/schema/packet-ids.h
M	src/network/schema/packet-input.h
M	src/network/schema/packet-luau.h
M	src/network/server-damage.cpp
M	src/network/server-gamemode.cpp
M	src/network/server-gamemode.h
M	src/network/server-npcs.cpp
M	src/network/server-packets.cpp
M	src/network/server-players.cpp
M	src/network/server.h
M	src/npc/npc-internal.h
M	src/npc/npc.cpp
M	website/server/server.js
M	website/src/pages/Portfolio.jsx
M	website/src/styles/portfolio.css
```

## Captured build identity

```json
{
  "dev_loop": {
    "build_authority": "dev-loop",
    "build_status": "published_stale",
    "latest_build_stale": true,
    "latest_successful_build": "2026-12-27T19:28:18.986367Z",
    "latest_successful_build_id": "2026-12-27T19:28:18.986367Z:96df71e6d7c91deafc7d13e43603116b4b7b6df92c63e77c143836e1243b9aec",
    "latest_successful_source_generation": 1
  },
  "game_current": {
    "build_mode": "debug",
    "code_hash": "3d88c12f5115b5b248f0181b862c202e6e9668b4a9c9c940e59557cc8e7091bf",
    "dll": "build\\game\\generation-1720\\game-g1720.dll",
    "generation": 1720,
    "revision": "f67cd359f4de6ef2fe00d6af176e10e888fb6b82f9f685266f937db88b6b8ba6",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1720\\game-g1720.dll",
    "generation": 1720,
    "published_utc": "2026-12-30T07:46:00.059Z",
    "revision": "f67cd359f4de6ef2fe00d6af176e10e888fb6b82f9f685266f937db88b6b8ba6",
    "status": "ready"
  },
  "progress": {
    "compiled": 5,
    "elapsed_s": 31.699,
    "phase": "build_complete",
    "result": "success",
    "skipped": 85,
    "updated_utc": "2026-12-27T19:28:14.867Z"
  }
}
```

## Production credential rotation evidence

DB_PASSWORD and SESSION_SECRET were rotated on the active environment symlink target. A fresh PostgreSQL connection succeeded and the old password was rejected. Only mimita-api was restarted. Existing sessions will require sign-in again because token hashes use SESSION_SECRET.

Homepage HTTP 200 before and after. Readiness HTTP 503 before and after. Storage has 4.87 GiB free, below the 5 GiB readiness threshold. No timed downtime measurement was made. No application data or schema was modified.

SMTP_USER and SMTP_PASS remain unrotated. SES region is us-east-1. AWS administrative credentials were unavailable on the workstation and VPS. Stripe live key and webhook secret are configured and remain unrotated pending Stripe access and exposure confirmation. No AWS activity review, delivery verification or Stripe webhook verification was possible. No recovery copy remains.
