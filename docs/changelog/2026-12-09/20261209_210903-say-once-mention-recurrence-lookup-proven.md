// 2026-09-06 12:00 EST
/* purpose
* provide one consistent raw-evidence template for AI session changelogs
* preserve branch, commit, timestamp, path, line, and validation facts
* connect work to specifications, skills, tests, logs, features, and regressions
* this file DOES NOT replace the feature record
* this file DOES NOT rewrite historical changelogs
* this file DOES NOT claim human acceptance that did not happen
*/

# Say-once mention recurrence lookup proven

# Task

- Task ID: session-aa3403572302
- Session ID: session-aa3403572302
- Owner: npc-arrival
- Focus: issue-fdaeea93b8bb; ctx-ad8f436c072e; ctx-e6c57e5a9f2a; agent-context-contract
- Summary: Validated and completed say-once mention recurrence: brain_check surfaces current/unread issue recurrence, context move returns destination recurrence, focused tests pass except one pre-existing build-policy expectation failure in HEAD. Broader issue-fdaeea93b8bb RL audit/live proof remains open.
- Status: in-progress
- Date, time, timezone: 2026-12-09T21:09:03+00:00
- Branch: codex/creative-studio
- Base commit: efe18126ccb1e4bc3b987a2cda47040166220a5d
- Final commit: efe18126ccb1e4bc3b987a2cda47040166220a5d

# Pre-existing changes

- Exact status output:
- Files not created or modified by this session:

# Requested behavior

# Decision record (required for every source or config change)

Repeat this block once per change. A source or config change with no rejected
alternative or no falsifiable check is incomplete.

## Change: brain_check surfaces recurrence for latest, unread, and current-activity issues; context move returns destination recurrence
- Problem and observed evidence (run/issue link): issue-fdaeea93b8bb / ctx-ad8f436c072e ("can u implement that") and ctx-e6c57e5a9f2a ("say something 1 time ... N times"). Isolated-store probe 2026-12-09: after linking 2 distinct messages and moving 1 to a second issue, `user_context_move` returned no `issue_context_recurrence`, and a reader whose activity issue had 1 linked message got `brain_check.user_context_recurrence=[]` after 6 newer unrelated contexts pushed it out of latest-5. The other leased agents (`client-ai-plan`, `rl-physics-evidence`) landed the move-return fix, recurrence tests, wake-prompt text, and the equivalent brain_check union during this activation.
- Options considered:
  1. Direct-write `devscripts/agent_coord.py` and `devscripts/quality/test_agent_coord.py` while leased by other woken agents - rejected because leases serialize shared files and a full-file save can overwrite another region.
  2. File disjoint `edit propose` patches (proposal-2ab61a36e877 for brain_check union), apply the test patch only after acquiring the test-file lease, and let the coord lease owner land the equivalent union - chosen; patch subsequently failed `git apply --check` because the equivalent change was already present, and the new test passed.
- Why this option: It preserves lease serialization, leaves a red-to-green falsifiable test (`test_user_context_recurrence_surfaces_for_current_issue`: failed `None != 1` before the union, passes after), and does not duplicate the owners' work.
- Falsifiable check (event or metric that proves it worked): `python -m unittest devscripts.quality.test_agent_coord devscripts.quality.test_agent_wake` - 81 tests ran; all recurrence/wake/context tests pass; the only failure is pre-existing in HEAD (`test_build_auto_approves_under_idle_host_pressure`: expected `resource_pressure_idle`, code returns `no_peers` because resource pressure is advisory in current `build_policy`). Distinct `source_ref` with identical text counts twice; same `source_ref` replay counts once; live brain brief for issue-fdaeea93b8bb reports 6 linked user messages.
- Rollback: Revert only this session's test method in `devscripts/quality/test_agent_coord.py` and the brain_check-union/spec sentences; preserve the other agents' uncommitted recurrence work in `agent_coord.py`, `agent-wake.py`, and `AGENTS.md`.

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
| `.opencode/plugins/mimita-user-context.ts` |  |  |  | git checkout -- .opencode/plugins/mimita-user-context.ts |
| `AGENTS.md` |  |  |  | git checkout -- AGENTS.md |
| `config/accounts/default.json` |  |  |  | git checkout -- config/accounts/default.json |
| `config/analytics.json` |  |  |  | git checkout -- config/analytics.json |
| `config/animations/settings.json` |  |  |  | git checkout -- config/animations/settings.json |
| `config/audio/music-settings.json` |  |  |  | git checkout -- config/audio/music-settings.json |
| `config/crosshair.json` |  |  |  | git checkout -- config/crosshair.json |
| `config/dev-loop/dashboard-resource-policy.json` |  |  |  | git checkout -- config/dev-loop/dashboard-resource-policy.json |
| `config/gui/community-menu.json` |  |  |  | git checkout -- config/gui/community-menu.json |
| `config/gui/hud.json` |  |  |  | git checkout -- config/gui/hud.json |
| `config/hot-reload/packet-ledger.json` |  |  |  | git checkout -- config/hot-reload/packet-ledger.json |
| `config/maps/grasslands.json` |  |  |  | git checkout -- config/maps/grasslands.json |
| `config/movement/movement-source.json` |  |  |  | git checkout -- config/movement/movement-source.json |
| `config/server-presets.json` |  |  |  | git checkout -- config/server-presets.json |
| `config/video-settings.json` |  |  |  | git checkout -- config/video-settings.json |
| `devscripts/agent-wake.py` |  |  |  | git checkout -- devscripts/agent-wake.py |
| `devscripts/agent_coord.py` |  |  |  | git checkout -- devscripts/agent_coord.py |
| `devscripts/blender-ai` |  |  |  | git checkout -- devscripts/blender-ai |
| `devscripts/dev-loop.py` |  |  |  | git checkout -- devscripts/dev-loop.py |
| `devscripts/dev_loop/build_postmortem.py` |  |  |  | git checkout -- devscripts/dev_loop/build_postmortem.py |
| `devscripts/dev_loop/game_build.py` |  |  |  | git checkout -- devscripts/dev_loop/game_build.py |
| `devscripts/dev_loop/gui.py` |  |  |  | git checkout -- devscripts/dev_loop/gui.py |
| `devscripts/packet_registry_codegen.py` |  |  |  | git checkout -- devscripts/packet_registry_codegen.py |
| `devscripts/quality/test_agent_coord.py` |  |  |  | git checkout -- devscripts/quality/test_agent_coord.py |
| `devscripts/quality/test_agent_wake.py` |  |  |  | git checkout -- devscripts/quality/test_agent_wake.py |
| `docs/architecture/naming/canonical-names.md` |  |  |  | git checkout -- docs/architecture/naming/canonical-names.md |
| `docs/changelog/2026-12-08/20261208_1730-rl-wheel-contact-adhesion-and-prompt.md` |  |  |  | git checkout -- docs/changelog/2026-12-08/20261208_1730-rl-wheel-contact-adhesion-and-prompt.md |
| `docs/handoffs/2026-12-08-rl-wheel-contact-adhesion-handoff.md` |  |  |  | git checkout -- docs/handoffs/2026-12-08-rl-wheel-contact-adhesion-handoff.md |
| `docs/handoffs/2026-12-08-rpg-windows-shop-drops-handoff.md` |  |  |  | git checkout -- docs/handoffs/2026-12-08-rpg-windows-shop-drops-handoff.md |
| `docs/issues/README.md` |  |  |  | git checkout -- docs/issues/README.md |
| `docs/issues/bug/20261120-visible-melee-contact-passes-through-and-is-not--issue-04079f42c6f9.md` |  |  |  | git checkout -- docs/issues/bug/20261120-visible-melee-contact-passes-through-and-is-not--issue-04079f42c6f9.md |
| `docs/issues/bug/20261121-dev-loop-daemon-is-alive-but-its-control-endpoin-issue-80dfb9ab9c5c.md` |  |  |  | git checkout -- docs/issues/bug/20261121-dev-loop-daemon-is-alive-but-its-control-endpoin-issue-80dfb9ab9c5c.md |
| `docs/issues/bug/20261121-payload-arcade-npcs-fall-through-the-world-issue-1d1b9c62ac08.md` |  |  |  | git checkout -- docs/issues/bug/20261121-payload-arcade-npcs-fall-through-the-world-issue-1d1b9c62ac08.md |
| `docs/issues/bug/20261121-payload-cart-is-not-collidable-in-arcade-mode-issue-87d8c9c7ffb1.md` |  |  |  | git checkout -- docs/issues/bug/20261121-payload-cart-is-not-collidable-in-arcade-mode-issue-87d8c9c7ffb1.md |
| `docs/issues/bug/20261122-root-dev-loop-drops-runtime-journal-events-wait--issue-6e2d7b91e7d9.md` |  |  |  | git checkout -- docs/issues/bug/20261122-root-dev-loop-drops-runtime-journal-events-wait--issue-6e2d7b91e7d9.md |
| `docs/issues/bug/20261123-late-join-to-a-live-team-match-has-no-team-no-ho-issue-5d82fc58a875.md` |  |  |  | git checkout -- docs/issues/bug/20261123-late-join-to-a-live-team-match-has-no-team-no-ho-issue-5d82fc58a875.md |
| `docs/issues/bug/20261126-arena-ball-loses-speed-5x-faster-than-rocket-lea-issue-2ba48bb85d4a.md` |  |  |  | git checkout -- docs/issues/bug/20261126-arena-ball-loses-speed-5x-faster-than-rocket-lea-issue-2ba48bb85d4a.md |
| `docs/issues/bug/20261126-settling-fuzz-car-ends-on-its-side-after-a-rando-issue-a4958b2df5e5.md` |  |  |  | git checkout -- docs/issues/bug/20261126-settling-fuzz-car-ends-on-its-side-after-a-rando-issue-a4958b2df5e5.md |
| `docs/issues/bug/20261127-socket-lock-all-limbs-global-crouch-tick-advance-issue-2d4032ac8044.md` |  |  |  | git checkout -- docs/issues/bug/20261127-socket-lock-all-limbs-global-crouch-tick-advance-issue-2d4032ac8044.md |
| `docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md` |  |  |  | git checkout -- docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md |
| `docs/issues/bug/20261204-rocket-league-ball-contact-client-visible-hits-m-issue-2beb0d13af90.md` |  |  |  | git checkout -- docs/issues/bug/20261204-rocket-league-ball-contact-client-visible-hits-m-issue-2beb0d13af90.md |
| `docs/issues/bug/20261204-rocket-league-controls-ground-powerslide-dodge-c-issue-326334491b04.md` |  |  |  | git checkout -- docs/issues/bug/20261204-rocket-league-controls-ground-powerslide-dodge-c-issue-326334491b04.md |
| `docs/issues/bug/20261204-rocket-league-vehicle-handling-powerslide-wheel--issue-9fcd3d35c0bc.md` |  |  |  | git checkout -- docs/issues/bug/20261204-rocket-league-vehicle-handling-powerslide-wheel--issue-9fcd3d35c0bc.md |
| `docs/issues/bug/20261206-payload-npcs-seek-the-cart-position-as-home-figh-issue-676d43d88c5a.md` |  |  |  | git checkout -- docs/issues/bug/20261206-payload-npcs-seek-the-cart-position-as-home-figh-issue-676d43d88c5a.md |
| `docs/issues/bug/20261208-rl-car-loses-wheel-contact-at-the-floor-to-wall--issue-3a955ae11568.md` |  |  |  | git checkout -- docs/issues/bug/20261208-rl-car-loses-wheel-contact-at-the-floor-to-wall--issue-3a955ae11568.md |
| `docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md` |  |  |  | git checkout -- docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md |
| `docs/issues/build-friction/20261204-dll-build-sample-reached-95-host-cpu-with-1-44-g-issue-97eab3566b98.md` |  |  |  | git checkout -- docs/issues/build-friction/20261204-dll-build-sample-reached-95-host-cpu-with-1-44-g-issue-97eab3566b98.md |
| `docs/issues/build-friction/20261206-game-dll-build-dies-in-2-2-s-on-a-stale-generate-issue-209f91471708.md` |  |  |  | git checkout -- docs/issues/build-friction/20261206-game-dll-build-dies-in-2-2-s-on-a-stale-generate-issue-209f91471708.md |
| `docs/issues/build-friction/20261208-pre-worker-packet-ledger-check-fails-after-packe-issue-9672ae310802.md` |  |  |  | git checkout -- docs/issues/build-friction/20261208-pre-worker-packet-ledger-check-fails-after-packe-issue-9672ae310802.md |
| `docs/issues/build-friction/20261208-whole-game-dll-build-fails-at-manifest-snapshot--issue-ac48a812c0f6.md` |  |  |  | git checkout -- docs/issues/build-friction/20261208-whole-game-dll-build-fails-at-manifest-snapshot--issue-ac48a812c0f6.md |
| `docs/issues/build-friction/20261208-whole-game-dll-build-fails-at-manifest-snapshot--issue-e11ecc9deda7.md` |  |  |  | git checkout -- docs/issues/build-friction/20261208-whole-game-dll-build-fails-at-manifest-snapshot--issue-e11ecc9deda7.md |
| `docs/issues/capability/20261124-automatically-show-host-resource-use-and-reasons-issue-b9edd402e658.md` |  |  |  | git checkout -- docs/issues/capability/20261124-automatically-show-host-resource-use-and-reasons-issue-b9edd402e658.md |
| `docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md` |  |  |  | git checkout -- docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md |
| `docs/issues/capability/20261204-disaster-systems-prove-current-disasters-and-exp-issue-bd35df734e99.md` |  |  |  | git checkout -- docs/issues/capability/20261204-disaster-systems-prove-current-disasters-and-exp-issue-bd35df734e99.md |
| `docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md` |  |  |  | git checkout -- docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md |
| `docs/issues/capability/20261204-rocket-league-mode-freeze-current-good-behavior--issue-52c98d955e08.md` |  |  |  | git checkout -- docs/issues/capability/20261204-rocket-league-mode-freeze-current-good-behavior--issue-52c98d955e08.md |
| `docs/issues/capability/20261207-rocket-league-end-to-end-implementation-backlog-issue-76c1a6c2ff82.md` |  |  |  | git checkout -- docs/issues/capability/20261207-rocket-league-end-to-end-implementation-backlog-issue-76c1a6c2ff82.md |
| `docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md |
| `docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md |
| `docs/issues/improvement/20261120-make-small-desktop-behavior-fixes-discoverable-a-issue-0cdac76fb006.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-make-small-desktop-behavior-fixes-discoverable-a-issue-0cdac76fb006.md |
| `docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md` |  |  |  | git checkout -- docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md |
| `docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md` |  |  |  | git checkout -- docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md |
| `docs/issues/improvement/20261121-require-shared-issue-updates-for-findings-and-cr-issue-70cbf4d13c02.md` |  |  |  | git checkout -- docs/issues/improvement/20261121-require-shared-issue-updates-for-findings-and-cr-issue-70cbf4d13c02.md |
| `docs/issues/improvement/20261206-npc-3d-navigation-route-spine-cart-rendezvous-an-issue-a2f28921218c.md` |  |  |  | git checkout -- docs/issues/improvement/20261206-npc-3d-navigation-route-spine-cart-rendezvous-an-issue-a2f28921218c.md |
| `docs/issues/improvement/20261208-2026-12-08-mimita-roadmap-preserve-intent-and-tr-issue-bf0c615a0c1c.md` |  |  |  | git checkout -- docs/issues/improvement/20261208-2026-12-08-mimita-roadmap-preserve-intent-and-tr-issue-bf0c615a0c1c.md |
| `docs/issues/improvement/20261208-investigate-repeated-spoken-requirements-missing-issue-fdaeea93b8bb.md` |  |  |  | git checkout -- docs/issues/improvement/20261208-investigate-repeated-spoken-requirements-missing-issue-fdaeea93b8bb.md |
| `docs/issues/performance/20261125-dev-loop-dashboard-should-cost-under-1-percent-c-issue-acf28dc22c85.md` |  |  |  | git checkout -- docs/issues/performance/20261125-dev-loop-dashboard-should-cost-under-1-percent-c-issue-acf28dc22c85.md |
| `docs/issues/regression/20261127-regression-keyboard-and-controller-stop-reaching-issue-dbff2cfc9a6c.md` |  |  |  | git checkout -- docs/issues/regression/20261127-regression-keyboard-and-controller-stop-reaching-issue-dbff2cfc9a6c.md |
| `docs/issues/tech-debt/20261122-wait-issue-reason-field-stores-raw-truncated-wor-issue-6e08d89b55e3.md` |  |  |  | git checkout -- docs/issues/tech-debt/20261122-wait-issue-reason-field-stores-raw-truncated-wor-issue-6e08d89b55e3.md |
| `docs/specs/animations/animations.md` |  |  |  | git checkout -- docs/specs/animations/animations.md |
| `docs/specs/creators/npc-dialogue-and-shop.md` |  |  |  | git checkout -- docs/specs/creators/npc-dialogue-and-shop.md |
| `docs/specs/data-saving/rpg-world-profile-sync.md` |  |  |  | git checkout -- docs/specs/data-saving/rpg-world-profile-sync.md |
| `docs/specs/dev-loop/agent-context-contract.md` |  |  |  | git checkout -- docs/specs/dev-loop/agent-context-contract.md |
| `docs/specs/dev-loop/build-time-observability.md` |  |  |  | git checkout -- docs/specs/dev-loop/build-time-observability.md |
| `docs/specs/dev-loop/dashboard.md` |  |  |  | git checkout -- docs/specs/dev-loop/dashboard.md |
| `docs/specs/gamemodes/bloodtest.md` |  |  |  | git checkout -- docs/specs/gamemodes/bloodtest.md |
| `docs/specs/gamemodes/payload.md` |  |  |  | git checkout -- docs/specs/gamemodes/payload.md |
| `docs/specs/gamemodes/rpg.md` |  |  |  | git checkout -- docs/specs/gamemodes/rpg.md |
| `docs/specs/gamemodes/survive-the-disasters.md` |  |  |  | git checkout -- docs/specs/gamemodes/survive-the-disasters.md |
| `docs/specs/gui/guiv2.md` |  |  |  | git checkout -- docs/specs/gui/guiv2.md |
| `docs/specs/gui/inventory.md` |  |  |  | git checkout -- docs/specs/gui/inventory.md |
| `docs/specs/input/host-window-capability.md` |  |  |  | git checkout -- docs/specs/input/host-window-capability.md |
| `docs/specs/networking/networking.md` |  |  |  | git checkout -- docs/specs/networking/networking.md |
| `docs/specs/networking/replicated-entity-pose.md` |  |  |  | git checkout -- docs/specs/networking/replicated-entity-pose.md |
| `docs/specs/vehicles/bullet-vs-mimita-parity-audit.md` |  |  |  | git checkout -- docs/specs/vehicles/bullet-vs-mimita-parity-audit.md |
| `docs/specs/vehicles/rl-freeplay-1to1.md` |  |  |  | git checkout -- docs/specs/vehicles/rl-freeplay-1to1.md |
| `docs/specs/weapons/reload-modes.md` |  |  |  | git checkout -- docs/specs/weapons/reload-modes.md |
| `src/engine/engine-tick-ui-game-hud.cpp` |  |  |  | git checkout -- src/engine/engine-tick-ui-game-hud.cpp |
| `src/entities/player-animation.cpp` |  |  |  | git checkout -- src/entities/player-animation.cpp |
| `src/entities/player-avatar-animations.cpp` |  |  |  | git checkout -- src/entities/player-avatar-animations.cpp |
| `src/entities/player-avatar-animations.h` |  |  |  | git checkout -- src/entities/player-avatar-animations.h |
| `src/entities/player.h` |  |  |  | git checkout -- src/entities/player.h |
| `src/game/server-runtime-module.cpp` |  |  |  | git checkout -- src/game/server-runtime-module.cpp |
| `src/gamemode/gamemode-runtime-resolver.cpp` |  |  |  | git checkout -- src/gamemode/gamemode-runtime-resolver.cpp |
| `src/gamemode/payload-runtime.cpp` |  |  |  | git checkout -- src/gamemode/payload-runtime.cpp |
| `src/gamemode/payload-runtime.h` |  |  |  | git checkout -- src/gamemode/payload-runtime.h |
| `src/gui/gui-editor-commands.cpp` |  |  |  | git checkout -- src/gui/gui-editor-commands.cpp |
| `src/gui/gui-layout.cpp` |  |  |  | git checkout -- src/gui/gui-layout.cpp |
| `src/gui/gui-layout.h` |  |  |  | git checkout -- src/gui/gui-layout.h |
| `src/gui/gui-main.cpp` |  |  |  | git checkout -- src/gui/gui-main.cpp |
| `src/gui/gui-main.h` |  |  |  | git checkout -- src/gui/gui-main.h |
| `src/gui/menus/online-menu.cpp` |  |  |  | git checkout -- src/gui/menus/online-menu.cpp |
| `src/gui/menus/online-menu.h` |  |  |  | git checkout -- src/gui/menus/online-menu.h |
| `src/host/generated/packet-registry-v1.h` |  |  |  | git checkout -- src/host/generated/packet-registry-v1.h |
| `src/host/host-window-registry.cpp` |  |  |  | git checkout -- src/host/host-window-registry.cpp |
| `src/host/host-window-registry.h` |  |  |  | git checkout -- src/host/host-window-registry.h |
| `src/input/input-poll.cpp` |  |  |  | git checkout -- src/input/input-poll.cpp |
| `src/interaction/world-interaction-runtime.cpp` |  |  |  | git checkout -- src/interaction/world-interaction-runtime.cpp |
| `src/network/multiplayer-context.h` |  |  |  | git checkout -- src/network/multiplayer-context.h |
| `src/network/multiplayer-physical-entities.cpp` |  |  |  | git checkout -- src/network/multiplayer-physical-entities.cpp |
| `src/network/multiplayer-shop.cpp` |  |  |  | git checkout -- src/network/multiplayer-shop.cpp |
| `src/network/multiplayer-tick.cpp` |  |  |  | git checkout -- src/network/multiplayer-tick.cpp |
| `src/network/server-gamemode.cpp` |  |  |  | git checkout -- src/network/server-gamemode.cpp |
| `src/network/server-packet-chat.cpp` |  |  |  | git checkout -- src/network/server-packet-chat.cpp |
| `src/network/server-packets.cpp` |  |  |  | git checkout -- src/network/server-packets.cpp |
| `src/network/server-presets.cpp` |  |  |  | git checkout -- src/network/server-presets.cpp |
| `src/network/server-presets.h` |  |  |  | git checkout -- src/network/server-presets.h |
| `src/network/server-rpg-shop.cpp` |  |  |  | git checkout -- src/network/server-rpg-shop.cpp |
| `src/network/server.h` |  |  |  | git checkout -- src/network/server.h |
| `src/renderer/renderer.cpp` |  |  |  | git checkout -- src/renderer/renderer.cpp |
| `src/rpg/rpg-profile-store.cpp` |  |  |  | git checkout -- src/rpg/rpg-profile-store.cpp |
| `src/rpg/rpg-profile-store.h` |  |  |  | git checkout -- src/rpg/rpg-profile-store.h |
| `src/rpg/rpg-shop.cpp` |  |  |  | git checkout -- src/rpg/rpg-shop.cpp |
| `src/rpg/rpg-shop.h` |  |  |  | git checkout -- src/rpg/rpg-shop.h |
| `src/terminal/network-commands.cpp` |  |  |  | git checkout -- src/terminal/network-commands.cpp |
| `src/terminal/rpg-profile-commands.cpp` |  |  |  | git checkout -- src/terminal/rpg-profile-commands.cpp |
| `src/terminal/weapon-commands.cpp` |  |  |  | git checkout -- src/terminal/weapon-commands.cpp |
| `src/vehicles/vehicle-system.cpp` |  |  |  | git checkout -- src/vehicles/vehicle-system.cpp |
| `"config/accounts/default (2).json"` |  |  |  | Remove-Item -LiteralPath '"config/accounts/default (2).json"' |
| `config/gui/rpg-windows.json` |  |  |  | Remove-Item -LiteralPath 'config/gui/rpg-windows.json' |
| `devscripts/quality/dashboard-resource-regression.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/quality/dashboard-resource-regression.py' |
| `devscripts/quality/test_dashboard_resource_budget.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/quality/test_dashboard_resource_budget.py' |
| `devscripts/quality/test_user_context_recurrence.py` |  |  |  | Remove-Item -LiteralPath 'devscripts/quality/test_user_context_recurrence.py' |
| `devscripts/scenarios/rpg_endless_world_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/rpg_endless_world_v1.json' |
| `devscripts/scenarios/rpg_inventory_ui_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/rpg_inventory_ui_v1.json' |
| `devscripts/scenarios/rpg_item_drop_pickup_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/rpg_item_drop_pickup_v1.json' |
| `devscripts/scenarios/rpg_shop_interaction_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/rpg_shop_interaction_v1.json' |
| `devscripts/scenarios/rpg_shop_purchase_matrix_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/rpg_shop_purchase_matrix_v1.json' |
| `devscripts/scenarios/rpg_window_model_v1.json` |  |  |  | Remove-Item -LiteralPath 'devscripts/scenarios/rpg_window_model_v1.json' |
| `docs/changelog/2026-12-08/20261208_180744-hard-cap-dashboard-cpu-and-bound-queues.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-08/20261208_180744-hard-cap-dashboard-cpu-and-bound-queues.md' |
| `docs/changelog/2026-12-08/20261208_1808-failed-stage-observability.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-08/20261208_1808-failed-stage-observability.md' |
| `docs/changelog/2026-12-08/20261208_1822-manifest-failure-stage-timing.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-08/20261208_1822-manifest-failure-stage-timing.md' |
| `docs/changelog/2026-12-08/20261208_1831-natural-failed-attempt-e45d4a.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-08/20261208_1831-natural-failed-attempt-e45d4a.md' |
| `docs/changelog/2026-12-08/20261208_2025-rpg-windows-shop-drops.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-08/20261208_2025-rpg-windows-shop-drops.md' |
| `docs/changelog/2026-12-08/20261208_2114-attempt-640283-partial-build-evidence.md` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-08/20261208_2114-attempt-640283-partial-build-evidence.md' |
| `docs/changelog/2026-12-09/` |  |  |  | Remove-Item -LiteralPath 'docs/changelog/2026-12-09/' |
| `docs/handoffs/2026-12-09-rpg-phases-2-3-handoff.md` |  |  |  | Remove-Item -LiteralPath 'docs/handoffs/2026-12-09-rpg-phases-2-3-handoff.md' |
| `docs/issues/bug/20261209-authored-shop-interaction-target-is-not-register-issue-e584bcd29f13.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261209-authored-shop-interaction-target-is-not-register-issue-e584bcd29f13.md' |
| `docs/issues/bug/20261209-vehicle-landing-is-missed-when-the-car-settles-q-issue-8dae6f73881c.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/bug/20261209-vehicle-landing-is-missed-when-the-car-settles-q-issue-8dae6f73881c.md' |
| `docs/issues/build-friction/20261208-wait-over-budget-game-dll-build-at-game-build-issue-a855a3be03ea.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261208-wait-over-budget-game-dll-build-at-game-build-issue-a855a3be03ea.md' |
| `docs/issues/build-friction/20261208-wait-over-budget-game-dll-build-at-game-build-issue-ecc193574cc7.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261208-wait-over-budget-game-dll-build-at-game-build-issue-ecc193574cc7.md' |
| `docs/issues/build-friction/20261209-cold-exe-link-fails-resident-renderer-calls-game-issue-79cacd8c85d9.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261209-cold-exe-link-fails-resident-renderer-calls-game-issue-79cacd8c85d9.md' |
| `docs/issues/build-friction/20261209-wait-over-budget-exe-build-at-compiling-issue-03abb0d27e63.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261209-wait-over-budget-exe-build-at-compiling-issue-03abb0d27e63.md' |
| `docs/issues/build-friction/20261209-wait-over-budget-exe-build-at-compiling-issue-5a96a19563b8.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261209-wait-over-budget-exe-build-at-compiling-issue-5a96a19563b8.md' |
| `docs/issues/build-friction/20261209-wait-over-budget-exe-build-queue-at-build-pendin-issue-9d10e85d7820.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261209-wait-over-budget-exe-build-queue-at-build-pendin-issue-9d10e85d7820.md' |
| `docs/issues/build-friction/20261209-wait-over-budget-exe-build-queue-at-build-pendin-issue-dfaa70948f6e.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261209-wait-over-budget-exe-build-queue-at-build-pendin-issue-dfaa70948f6e.md' |
| `docs/issues/build-friction/20261209-wait-over-budget-game-dll-build-at-game-build-issue-037bb52da257.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261209-wait-over-budget-game-dll-build-at-game-build-issue-037bb52da257.md' |
| `docs/issues/build-friction/20261209-wait-over-budget-game-dll-build-at-game-build-issue-1125f4c06903.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261209-wait-over-budget-game-dll-build-at-game-build-issue-1125f4c06903.md' |
| `docs/issues/build-friction/20261209-wait-over-budget-game-dll-build-at-game-build-issue-2157f953ef72.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261209-wait-over-budget-game-dll-build-at-game-build-issue-2157f953ef72.md' |
| `docs/issues/build-friction/20261209-wait-over-budget-game-dll-build-at-game-build-issue-2ba3772aaceb.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261209-wait-over-budget-game-dll-build-at-game-build-issue-2ba3772aaceb.md' |
| `docs/issues/build-friction/20261209-wait-over-budget-game-dll-build-at-game-build-issue-6fc509f33989.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261209-wait-over-budget-game-dll-build-at-game-build-issue-6fc509f33989.md' |
| `docs/issues/build-friction/20261209-wait-over-budget-game-dll-build-at-game-build-issue-94baca40e50a.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261209-wait-over-budget-game-dll-build-at-game-build-issue-94baca40e50a.md' |
| `docs/issues/build-friction/20261209-wait-over-budget-game-dll-build-at-game-build-issue-a901c812e404.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261209-wait-over-budget-game-dll-build-at-game-build-issue-a901c812e404.md' |
| `docs/issues/build-friction/20261209-wait-over-budget-game-dll-build-at-game-build-issue-fbc19d03a60a.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261209-wait-over-budget-game-dll-build-at-game-build-issue-fbc19d03a60a.md' |
| `docs/issues/build-friction/20261209-wait-over-budget-game-dll-build-at-game-build-issue-fccf7c930280.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/build-friction/20261209-wait-over-budget-game-dll-build-at-game-build-issue-fccf7c930280.md' |
| `docs/issues/capability/20261209-arena-ball-trail-always-on-10-tick-history-fadin-issue-0fd0831c05af.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/capability/20261209-arena-ball-trail-always-on-10-tick-history-fadin-issue-0fd0831c05af.md' |
| `docs/issues/feature/20261209-community-server-preset-browser-with-playstyle-c-issue-b3a7c1b697ff.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/feature/20261209-community-server-preset-browser-with-playstyle-c-issue-b3a7c1b697ff.md' |
| `docs/issues/feature/20261209-community-server-preset-browser-with-playstyle-c-issue-d0fe89ce4769.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/feature/20261209-community-server-preset-browser-with-playstyle-c-issue-d0fe89ce4769.md' |
| `docs/issues/feature/20261209-infinite-world-movement-first-presentation-and-h-issue-9badc87f2ef9.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/feature/20261209-infinite-world-movement-first-presentation-and-h-issue-9badc87f2ef9.md' |
| `docs/issues/improvement/20261209-build-approval-can-stay-blocked-behind-a-peer-th-issue-4473b5c79eac.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/improvement/20261209-build-approval-can-stay-blocked-behind-a-peer-th-issue-4473b5c79eac.md' |
| `docs/issues/improvement/20261209-build-approval-can-stay-blocked-behind-a-peer-th-issue-8e6813073ea0.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/improvement/20261209-build-approval-can-stay-blocked-behind-a-peer-th-issue-8e6813073ea0.md' |
| `docs/issues/improvement/20261209-rl-flip-availability-indicator-fade-over-90-tick-issue-5e898ec927e5.md` |  |  |  | Remove-Item -LiteralPath 'docs/issues/improvement/20261209-rl-flip-availability-indicator-fade-over-90-tick-issue-5e898ec927e5.md' |
| `docs/specs/gui/community-server-presets.md` |  |  |  | Remove-Item -LiteralPath 'docs/specs/gui/community-server-presets.md' |
| `docs/workflows/rocket-league-evidence-fix-prompt.md` |  |  |  | Remove-Item -LiteralPath 'docs/workflows/rocket-league-evidence-fix-prompt.md' |
| `src/gui/gui-window.cpp` |  |  |  | Remove-Item -LiteralPath 'src/gui/gui-window.cpp' |
| `src/gui/gui-window.h` |  |  |  | Remove-Item -LiteralPath 'src/gui/gui-window.h' |
| `src/network/server-rpg-drops.cpp` |  |  |  | Remove-Item -LiteralPath 'src/network/server-rpg-drops.cpp' |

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

- Owner: npc-arrival
- Focus: issue-fdaeea93b8bb; ctx-ad8f436c072e; ctx-e6c57e5a9f2a; agent-context-contract
- Files to check:
- What another agent should not redo:
- Next exact step:

# Automatic evidence

- Branch/base/final: codex/creative-studio / efe18126ccb1e4bc3b987a2cda47040166220a5d / efe18126ccb1e4bc3b987a2cda47040166220a5d
- Git status: captured below
- Diff stat: captured below
- Build identity: {"dev_loop": {"build_authority": "dev-loop", "build_status": "published_stale", "latest_build_stale": true, "latest_successful_build": "2026-12-09T06:49:27.878121Z", "latest_successful_build_id": "2026-12-09T06:49:27.878121Z:549b48b5ea2bba3dd6e34d6a311694dbc6bb39641f5c376ebac687e02681d610", "latest_successful_source_generation": 15}, "game_current": {"build_mode": "debug", "code_hash": "079e1b99d6a5d748189f5898d0daea3c7fa9046a8aa9451b54493033ba838efe", "dll": "build\\game\\generation-1138\\game-g1138.dll", "generation": 1138, "revision": "7d3d2a799a040eb6cadcf976b9dba188ae728852c354eb47c6d159223253d4c3", "status": "ok"}, "game_ready": {"dll": "build\\game\\generation-1138\\game-g1138.dll", "generation": 1138, "published_utc": "2026-12-09T20:50:21.631Z", "revision": "7d3d2a799a040eb6cadcf976b9dba188ae728852c354eb47c6d159223253d4c3", "status": "ready"}, "progress": {"compiled": 11, "elapsed_s": 55.657, "phase": "build_complete", "result": "success", "skipped": 76, "updated_utc": "2026-12-09T06:49:25.850Z"}}
- Generation: 1138
- Artifact: build\game\generation-1138\game-g1138.dll
- Journal path: C:\mimita-v9\logs\2026-12-09\20261209_192107\client-02\events.jsonl
- Session ID: session-aa3403572302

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
M .opencode/plugins/mimita-user-context.ts
 M AGENTS.md
 M config/accounts/default.json
 M config/analytics.json
 M config/animations/settings.json
 M config/audio/music-settings.json
 M config/crosshair.json
 M config/dev-loop/dashboard-resource-policy.json
 M config/gui/community-menu.json
 M config/gui/hud.json
 M config/hot-reload/packet-ledger.json
 M config/maps/grasslands.json
 M config/movement/movement-source.json
 M config/server-presets.json
 M config/video-settings.json
 M devscripts/agent-wake.py
 M devscripts/agent_coord.py
 m devscripts/blender-ai
 M devscripts/dev-loop.py
 M devscripts/dev_loop/build_postmortem.py
 M devscripts/dev_loop/game_build.py
 M devscripts/dev_loop/gui.py
 M devscripts/packet_registry_codegen.py
 M devscripts/quality/test_agent_coord.py
 M devscripts/quality/test_agent_wake.py
 M docs/architecture/naming/canonical-names.md
 M docs/changelog/2026-12-08/20261208_1730-rl-wheel-contact-adhesion-and-prompt.md
 M docs/handoffs/2026-12-08-rl-wheel-contact-adhesion-handoff.md
 M docs/handoffs/2026-12-08-rpg-windows-shop-drops-handoff.md
 M docs/issues/README.md
 M docs/issues/bug/20261120-visible-melee-contact-passes-through-and-is-not--issue-04079f42c6f9.md
 M docs/issues/bug/20261121-dev-loop-daemon-is-alive-but-its-control-endpoin-issue-80dfb9ab9c5c.md
 M docs/issues/bug/20261121-payload-arcade-npcs-fall-through-the-world-issue-1d1b9c62ac08.md
 M docs/issues/bug/20261121-payload-cart-is-not-collidable-in-arcade-mode-issue-87d8c9c7ffb1.md
 M docs/issues/bug/20261122-root-dev-loop-drops-runtime-journal-events-wait--issue-6e2d7b91e7d9.md
 M docs/issues/bug/20261123-late-join-to-a-live-team-match-has-no-team-no-ho-issue-5d82fc58a875.md
 M docs/issues/bug/20261126-arena-ball-loses-speed-5x-faster-than-rocket-lea-issue-2ba48bb85d4a.md
 M docs/issues/bug/20261126-settling-fuzz-car-ends-on-its-side-after-a-rando-issue-a4958b2df5e5.md
 M docs/issues/bug/20261127-socket-lock-all-limbs-global-crouch-tick-advance-issue-2d4032ac8044.md
 M docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md
 M docs/issues/bug/20261204-rocket-league-ball-contact-client-visible-hits-m-issue-2beb0d13af90.md
 M docs/issues/bug/20261204-rocket-league-controls-ground-powerslide-dodge-c-issue-326334491b04.md
 M docs/issues/bug/20261204-rocket-league-vehicle-handling-powerslide-wheel--issue-9fcd3d35c0bc.md
 M docs/issues/bug/20261206-payload-npcs-seek-the-cart-position-as-home-figh-issue-676d43d88c5a.md
 M docs/issues/bug/20261208-rl-car-loses-wheel-contact-at-the-floor-to-wall--issue-3a955ae11568.md
 M docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md
 M docs/issues/build-friction/20261204-dll-build-sample-reached-95-host-cpu-with-1-44-g-issue-97eab3566b98.md
 M docs/issues/build-friction/20261206-game-dll-build-dies-in-2-2-s-on-a-stale-generate-issue-209f91471708.md
 M docs/issues/build-friction/20261208-pre-worker-packet-ledger-check-fails-after-packe-issue-9672ae310802.md
 M docs/issues/build-friction/20261208-whole-game-dll-build-fails-at-manifest-snapshot--issue-ac48a812c0f6.md
 M docs/issues/build-friction/20261208-whole-game-dll-build-fails-at-manifest-snapshot--issue-e11ecc9deda7.md
 M docs/issues/capability/20261124-automatically-show-host-resource-use-and-reasons-issue-b9edd402e658.md
 M docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
 M docs/issues/capability/20261204-disaster-systems-prove-current-disasters-and-exp-issue-bd35df734e99.md
 M docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md
 M docs/issues/capability/20261204-rocket-league-mode-freeze-current-good-behavior--issue-52c98d955e08.md
 M docs/issues/capability/20261207-rocket-league-end-to-end-implementation-backlog-issue-76c1a6c2ff82.md
 M docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md
 M docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md
 M docs/issues/improvement/20261120-make-small-desktop-behavior-fixes-discoverable-a-issue-0cdac76fb006.md
 M docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md
 M docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md
 M docs/issues/improvement/20261121-require-shared-issue-updates-for-findings-and-cr-issue-70cbf4d13c02.md
 M docs/issues/improvement/20261206-npc-3d-navigation-route-spine-cart-rendezvous-an-issue-a2f28921218c.md
 M docs/issues/improvement/20261208-2026-12-08-mimita-roadmap-preserve-intent-and-tr-issue-bf0c615a0c1c.md
 M docs/issues/improvement/20261208-investigate-repeated-spoken-requirements-missing-issue-fdaeea93b8bb.md
 M docs/issues/performance/20261125-dev-loop-dashboard-should-cost-under-1-percent-c-issue-acf28dc22c85.md
 M docs/issues/regression/20261127-regression-keyboard-and-controller-stop-reaching-issue-dbff2cfc9a6c.md
 M docs/issues/tech-debt/20261122-wait-issue-reason-field-stores-raw-truncated-wor-issue-6e08d89b55e3.md
 M docs/specs/animations/animations.md
 M docs/specs/creators/npc-dialogue-and-shop.md
 M docs/specs/data-saving/rpg-world-profile-sync.md
 M docs/specs/dev-loop/agent-context-contract.md
 M docs/specs/dev-loop/build-time-observability.md
 M docs/specs/dev-loop/dashboard.md
 M docs/specs/gamemodes/bloodtest.md
 M docs/specs/gamemodes/payload.md
 M docs/specs/gamemodes/rpg.md
 M docs/specs/gamemodes/survive-the-disasters.md
 M docs/specs/gui/guiv2.md
 M docs/specs/gui/inventory.md
 M docs/specs/input/host-window-capability.md
 M docs/specs/networking/networking.md
 M docs/specs/networking/replicated-entity-pose.md
 M docs/specs/vehicles/bullet-vs-mimita-parity-audit.md
 M docs/specs/vehicles/rl-freeplay-1to1.md
 M docs/specs/weapons/reload-modes.md
 M src/engine/engine-tick-ui-game-hud.cpp
 M src/entities/player-animation.cpp
 M src/entities/player-avatar-animations.cpp
 M src/entities/player-avatar-animations.h
 M src/entities/player.h
 M src/game/server-runtime-module.cpp
 M src/gamemode/gamemode-runtime-resolver.cpp
 M src/gamemode/payload-runtime.cpp
 M src/gamemode/payload-runtime.h
 M src/gui/gui-editor-commands.cpp
 M src/gui/gui-layout.cpp
 M src/gui/gui-layout.h
 M src/gui/gui-main.cpp
 M src/gui/gui-main.h
 M src/gui/menus/online-menu.cpp
 M src/gui/menus/online-menu.h
 M src/host/generated/packet-registry-v1.h
 M src/host/host-window-registry.cpp
 M src/host/host-window-registry.h
 M src/input/input-poll.cpp
 M src/interaction/world-interaction-runtime.cpp
 M src/network/multiplayer-context.h
 M src/network/multiplayer-physical-entities.cpp
 M src/network/multiplayer-shop.cpp
 M src/network/multiplayer-tick.cpp
 M src/network/server-gamemode.cpp
 M src/network/server-packet-chat.cpp
 M src/network/server-packets.cpp
 M src/network/server-presets.cpp
 M src/network/server-presets.h
 M src/network/server-rpg-shop.cpp
 M src/network/server.h
 M src/renderer/renderer.cpp
 M src/rpg/rpg-profile-store.cpp
 M src/rpg/rpg-profile-store.h
 M src/rpg/rpg-shop.cpp
 M src/rpg/rpg-shop.h
 M src/terminal/network-commands.cpp
 M src/terminal/rpg-profile-commands.cpp
 M src/terminal/weapon-commands.cpp
 M src/vehicles/vehicle-system.cpp
?? "config/accounts/default (2).json"
?? config/gui/rpg-windows.json
?? devscripts/quality/dashboard-resource-regression.py
?? devscripts/quality/test_dashboard_resource_budget.py
?? devscripts/quality/test_user_context_recurrence.py
?? devscripts/scenarios/rpg_endless_world_v1.json
?? devscripts/scenarios/rpg_inventory_ui_v1.json
?? devscripts/scenarios/rpg_item_drop_pickup_v1.json
?? devscripts/scenarios/rpg_shop_interaction_v1.json
?? devscripts/scenarios/rpg_shop_purchase_matrix_v1.json
?? devscripts/scenarios/rpg_window_model_v1.json
?? docs/changelog/2026-12-08/20261208_180744-hard-cap-dashboard-cpu-and-bound-queues.md
?? docs/changelog/2026-12-08/20261208_1808-failed-stage-observability.md
?? docs/changelog/2026-12-08/20261208_1822-manifest-failure-stage-timing.md
?? docs/changelog/2026-12-08/20261208_1831-natural-failed-attempt-e45d4a.md
?? docs/changelog/2026-12-08/20261208_2025-rpg-windows-shop-drops.md
?? docs/changelog/2026-12-08/20261208_2114-attempt-640283-partial-build-evidence.md
?? docs/changelog/2026-12-09/
?? docs/handoffs/2026-12-09-rpg-phases-2-3-handoff.md
?? docs/issues/bug/20261209-authored-shop-interaction-target-is-not-register-issue-e584bcd29f13.md
?? docs/issues/bug/20261209-vehicle-landing-is-missed-when-the-car-settles-q-issue-8dae6f73881c.md
?? docs/issues/build-friction/20261208-wait-over-budget-game-dll-build-at-game-build-issue-a855a3be03ea.md
?? docs/issues/build-friction/20261208-wait-over-budget-game-dll-build-at-game-build-issue-ecc193574cc7.md
?? docs/issues/build-friction/20261209-cold-exe-link-fails-resident-renderer-calls-game-issue-79cacd8c85d9.md
?? docs/issues/build-friction/20261209-wait-over-budget-exe-build-at-compiling-issue-03abb0d27e63.md
?? docs/issues/build-friction/20261209-wait-over-budget-exe-build-at-compiling-issue-5a96a19563b8.md
?? docs/issues/build-friction/20261209-wait-over-budget-exe-build-queue-at-build-pendin-issue-9d10e85d7820.md
?? docs/issues/build-friction/20261209-wait-over-budget-exe-build-queue-at-build-pendin-issue-dfaa70948f6e.md
?? docs/issues/build-friction/20261209-wait-over-budget-game-dll-build-at-game-build-issue-037bb52da257.md
?? docs/issues/build-friction/20261209-wait-over-budget-game-dll-build-at-game-build-issue-1125f4c06903.md
?? docs/issues/build-friction/20261209-wait-over-budget-game-dll-build-at-game-build-issue-2157f953ef72.md
?? docs/issues/build-friction/20261209-wait-over-budget-game-dll-build-at-game-build-issue-2ba3772aaceb.md
?? docs/issues/build-friction/20261209-wait-over-budget-game-dll-build-at-game-build-issue-6fc509f33989.md
?? docs/issues/build-friction/20261209-wait-over-budget-game-dll-build-at-game-build-issue-94baca40e50a.md
?? docs/issues/build-friction/20261209-wait-over-budget-game-dll-build-at-game-build-issue-a901c812e404.md
?? docs/issues/build-friction/20261209-wait-over-budget-game-dll-build-at-game-build-issue-fbc19d03a60a.md
?? docs/issues/build-friction/20261209-wait-over-budget-game-dll-build-at-game-build-issue-fccf7c930280.md
?? docs/issues/capability/20261209-arena-ball-trail-always-on-10-tick-history-fadin-issue-0fd0831c05af.md
?? docs/issues/feature/20261209-community-server-preset-browser-with-playstyle-c-issue-b3a7c1b697ff.md
?? docs/issues/feature/20261209-community-server-preset-browser-with-playstyle-c-issue-d0fe89ce4769.md
?? docs/issues/feature/20261209-infinite-world-movement-first-presentation-and-h-issue-9badc87f2ef9.md
?? docs/issues/improvement/20261209-build-approval-can-stay-blocked-behind-a-peer-th-issue-4473b5c79eac.md
?? docs/issues/improvement/20261209-build-approval-can-stay-blocked-behind-a-peer-th-issue-8e6813073ea0.md
?? docs/issues/improvement/20261209-rl-flip-availability-indicator-fade-over-90-tick-issue-5e898ec927e5.md
?? docs/specs/gui/community-server-presets.md
?? docs/workflows/rocket-league-evidence-fix-prompt.md
?? src/gui/gui-window.cpp
?? src/gui/gui-window.h
?? src/network/server-rpg-drops.cpp
```

## Captured diff stat

```text
.opencode/plugins/mimita-user-context.ts           |  52 ++-
 AGENTS.md                                          |  10 +-
 config/accounts/default.json                       |   8 +-
 config/analytics.json                              |   4 +-
 config/animations/settings.json                    |  10 +-
 config/audio/music-settings.json                   |   6 +-
 config/crosshair.json                              |   4 +-
 config/dev-loop/dashboard-resource-policy.json     |   5 +-
 config/gui/community-menu.json                     |  84 ++++
 config/gui/hud.json                                |   6 +
 config/hot-reload/packet-ledger.json               | 270 +++++------
 config/maps/grasslands.json                        |   2 +-
 config/movement/movement-source.json               |   4 +-
 config/server-presets.json                         |  76 +++-
 config/video-settings.json                         |   2 +-
 devscripts/agent-wake.py                           |  15 +
 devscripts/agent_coord.py                          | 231 +++++++++-
 devscripts/blender-ai                              |   0
 devscripts/dev-loop.py                             |  20 +-
 devscripts/dev_loop/build_postmortem.py            |  68 +++
 devscripts/dev_loop/game_build.py                  |  19 +
 devscripts/dev_loop/gui.py                         | 152 +++----
 devscripts/packet_registry_codegen.py              |  18 +-
 devscripts/quality/test_agent_coord.py             | 102 +++++
 devscripts/quality/test_agent_wake.py              |   9 +
 docs/architecture/naming/canonical-names.md        |   4 +
 ...08_1730-rl-wheel-contact-adhesion-and-prompt.md |  60 ++-
 ...2026-12-08-rl-wheel-contact-adhesion-handoff.md |  58 ++-
 .../2026-12-08-rpg-windows-shop-drops-handoff.md   | 105 ++++-
 docs/issues/README.md                              | 107 +++--
 ...asses-through-and-is-not--issue-04079f42c6f9.md |  88 ++++
 ...e-but-its-control-endpoin-issue-80dfb9ab9c5c.md |  24 +
 ...cs-fall-through-the-world-issue-1d1b9c62ac08.md |  50 ++
 ...collidable-in-arcade-mode-issue-87d8c9c7ffb1.md |  59 +++
 ...time-journal-events-wait--issue-6e2d7b91e7d9.md |   6 +
 ...m-match-has-no-team-no-ho-issue-5d82fc58a875.md |  52 +++
 ...5x-faster-than-rocket-lea-issue-2ba48bb85d4a.md |  18 +
 ...on-its-side-after-a-rando-issue-a4958b2df5e5.md |  22 +
 ...lobal-crouch-tick-advance-issue-2d4032ac8044.md |   6 +
 ...between-client-and-server-issue-1510df0047db.md | 262 +++++++++++
 ...act-client-visible-hits-m-issue-2beb0d13af90.md |   6 +
 ...ground-powerslide-dodge-c-issue-326334491b04.md |  15 +
 ...andling-powerslide-wheel--issue-9fcd3d35c0bc.md |  15 +
 ...art-position-as-home-figh-issue-676d43d88c5a.md |  18 +
 ...act-at-the-floor-to-wall--issue-3a955ae11568.md |  12 +
 ...kes-dispatch-late-codex-p-issue-84c584957e65.md |  12 +
 ...d-95-host-cpu-with-1-44-g-issue-97eab3566b98.md |   6 +
 ...2-2-s-on-a-stale-generate-issue-209f91471708.md |  12 +
 ...r-check-fails-after-packe-issue-9672ae310802.md |  32 ++
 ...ils-at-manifest-snapshot--issue-ac48a812c0f6.md |   6 +
 ...ils-at-manifest-snapshot--issue-e11ecc9deda7.md |  22 +
 ...-resource-use-and-reasons-issue-b9edd402e658.md |   8 +
 ...onsters-worlds-economy-ch-issue-f671d8d149fd.md | 502 +++++++++++++++++++++
 ...current-disasters-and-exp-issue-bd35df734e99.md |   6 +
 ...1-physics-contract-rocket-issue-9a83c12db29a.md |  27 ++
 ...ze-current-good-behavior--issue-52c98d955e08.md |  18 +
 ...nd-implementation-backlog-issue-76c1a6c2ff82.md | 227 ++++++++++
 ...d-continuous-issue-progre-issue-91e3384b219b.md | 135 ++++++
 ...opment-and-networking-con-issue-cf9cd77eb056.md |  26 ++
 ...vior-fixes-discoverable-a-issue-0cdac76fb006.md |  47 ++
 ...nd-keep-log-retention-bou-issue-3f776ce60511.md |   8 +
 ...uild-stage-and-investigat-issue-136d4553ff92.md | 452 +++++++++++++++++++
 ...dates-for-findings-and-cr-issue-70cbf4d13c02.md |   6 +
 ...-spine-cart-rendezvous-an-issue-a2f28921218c.md |  12 +
 ...ap-preserve-intent-and-tr-issue-bf0c615a0c1c.md |  39 ++
 ...oken-requirements-missing-issue-fdaeea93b8bb.md | 152 +++++++
 ...ld-cost-under-1-percent-c-issue-acf28dc22c85.md |  42 ++
 ...-controller-stop-reaching-issue-dbff2cfc9a6c.md |   6 +
 ...-stores-raw-truncated-wor-issue-6e08d89b55e3.md |   6 +
 docs/specs/animations/animations.md                |  99 +++-
 docs/specs/creators/npc-dialogue-and-shop.md       |  30 ++
 docs/specs/data-saving/rpg-world-profile-sync.md   |  13 +
 docs/specs/dev-loop/agent-context-contract.md      |  85 +++-
 docs/specs/dev-loop/build-time-observability.md    |  28 ++
 docs/specs/dev-loop/dashboard.md                   | 146 +++---
 docs/specs/gamemodes/bloodtest.md                  | 184 ++++++++
 docs/specs/gamemodes/payload.md                    |   7 +
 docs/specs/gamemodes/rpg.md                        |  90 +++-
 docs/specs/gamemodes/survive-the-disasters.md      |  10 +
 docs/specs/gui/guiv2.md                            |  29 ++
 docs/specs/gui/inventory.md                        |  21 +-
 docs/specs/input/host-window-capability.md         |  26 ++
 docs/specs/networking/networking.md                |  32 ++
 docs/specs/networking/replicated-entity-pose.md    |  37 +-
 .../vehicles/bullet-vs-mimita-parity-audit.md      | 180 ++++++++
 docs/specs/vehicles/rl-freeplay-1to1.md            | 116 +++++
 docs/specs/weapons/reload-modes.md                 |  26 +-
 src/engine/engine-tick-ui-game-hud.cpp             | 354 ++++++++++++---
 src/entities/player-animation.cpp                  |  26 +-
 src/entities/player-avatar-animations.cpp          |   6 +
 src/entities/player-avatar-animations.h            |   2 +
 src/entities/player.h                              |   2 +
 src/game/server-runtime-module.cpp                 |   3 +
 src/gamemode/gamemode-runtime-resolver.cpp         |  21 +
 src/gamemode/payload-runtime.cpp                   |  87 +++-
 src/gamemode/payload-runtime.h                     |   3 +-
 src/gui/gui-editor-commands.cpp                    |   4 +-
 src/gui/gui-layout.cpp                             |  17 +
 src/gui/gui-layout.h                               |   9 +
 src/gui/gui-main.cpp                               |  67 ++-
 src/gui/gui-main.h                                 |   2 +
 src/gui/menus/online-menu.cpp                      |  83 ++++
 src/gui/menus/online-menu.h                        |   2 +
 src/host/generated/packet-registry-v1.h            | 186 ++++----
 src/host/host-window-registry.cpp                  |  15 +
 src/host/host-window-registry.h                    |   4 +
 src/input/input-poll.cpp                           |  11 +-
 src/interaction/world-interaction-runtime.cpp      |  65 ++-
 src/network/multiplayer-context.h                  |   6 +-
 src/network/multiplayer-physical-entities.cpp      |  14 +-
 src/network/multiplayer-shop.cpp                   |  14 +-
 src/network/multiplayer-tick.cpp                   |  13 +-
 src/network/server-gamemode.cpp                    |  90 +++-
 src/network/server-packet-chat.cpp                 |  53 ++-
 src/network/server-packets.cpp                     |  61 ++-
 src/network/server-presets.cpp                     |  98 +++-
 src/network/server-presets.h                       |   6 +
 src/network/server-rpg-shop.cpp                    |  39 +-
 src/network/server.h                               |  18 +
 src/renderer/renderer.cpp                          |   7 +-
 src/rpg/rpg-profile-store.cpp                      |  78 +++-
 src/rpg/rpg-profile-store.h                        |  19 +-
 src/rpg/rpg-shop.cpp                               |  31 --
 src/rpg/rpg-shop.h                                 |  10 +-
 src/terminal/network-commands.cpp                  |  32 +-
 src/terminal/rpg-profile-commands.cpp              |  62 ++-
 src/terminal/weapon-commands.cpp                   |  75 ++-
 src/vehicles/vehicle-system.cpp                    |  94 +++-
 128 files changed, 6143 insertions(+), 778 deletions(-)
```

## Captured changed paths

```text
M	.opencode/plugins/mimita-user-context.ts
M	AGENTS.md
M	config/accounts/default.json
M	config/analytics.json
M	config/animations/settings.json
M	config/audio/music-settings.json
M	config/crosshair.json
M	config/dev-loop/dashboard-resource-policy.json
M	config/gui/community-menu.json
M	config/gui/hud.json
M	config/hot-reload/packet-ledger.json
M	config/maps/grasslands.json
M	config/movement/movement-source.json
M	config/server-presets.json
M	config/video-settings.json
M	devscripts/agent-wake.py
M	devscripts/agent_coord.py
M	devscripts/blender-ai
M	devscripts/dev-loop.py
M	devscripts/dev_loop/build_postmortem.py
M	devscripts/dev_loop/game_build.py
M	devscripts/dev_loop/gui.py
M	devscripts/packet_registry_codegen.py
M	devscripts/quality/test_agent_coord.py
M	devscripts/quality/test_agent_wake.py
M	docs/architecture/naming/canonical-names.md
M	docs/changelog/2026-12-08/20261208_1730-rl-wheel-contact-adhesion-and-prompt.md
M	docs/handoffs/2026-12-08-rl-wheel-contact-adhesion-handoff.md
M	docs/handoffs/2026-12-08-rpg-windows-shop-drops-handoff.md
M	docs/issues/README.md
M	docs/issues/bug/20261120-visible-melee-contact-passes-through-and-is-not--issue-04079f42c6f9.md
M	docs/issues/bug/20261121-dev-loop-daemon-is-alive-but-its-control-endpoin-issue-80dfb9ab9c5c.md
M	docs/issues/bug/20261121-payload-arcade-npcs-fall-through-the-world-issue-1d1b9c62ac08.md
M	docs/issues/bug/20261121-payload-cart-is-not-collidable-in-arcade-mode-issue-87d8c9c7ffb1.md
M	docs/issues/bug/20261122-root-dev-loop-drops-runtime-journal-events-wait--issue-6e2d7b91e7d9.md
M	docs/issues/bug/20261123-late-join-to-a-live-team-match-has-no-team-no-ho-issue-5d82fc58a875.md
M	docs/issues/bug/20261126-arena-ball-loses-speed-5x-faster-than-rocket-lea-issue-2ba48bb85d4a.md
M	docs/issues/bug/20261126-settling-fuzz-car-ends-on-its-side-after-a-rando-issue-a4958b2df5e5.md
M	docs/issues/bug/20261127-socket-lock-all-limbs-global-crouch-tick-advance-issue-2d4032ac8044.md
M	docs/issues/bug/20261130-animation-pose-jitters-between-client-and-server-issue-1510df0047db.md
M	docs/issues/bug/20261204-rocket-league-ball-contact-client-visible-hits-m-issue-2beb0d13af90.md
M	docs/issues/bug/20261204-rocket-league-controls-ground-powerslide-dodge-c-issue-326334491b04.md
M	docs/issues/bug/20261204-rocket-league-vehicle-handling-powerslide-wheel--issue-9fcd3d35c0bc.md
M	docs/issues/bug/20261206-payload-npcs-seek-the-cart-position-as-home-figh-issue-676d43d88c5a.md
M	docs/issues/bug/20261208-rl-car-loses-wheel-contact-at-the-floor-to-wall--issue-3a955ae11568.md
M	docs/issues/build-friction/20261122-over-budget-reviewer-wakes-dispatch-late-codex-p-issue-84c584957e65.md
M	docs/issues/build-friction/20261204-dll-build-sample-reached-95-host-cpu-with-1-44-g-issue-97eab3566b98.md
M	docs/issues/build-friction/20261206-game-dll-build-dies-in-2-2-s-on-a-stale-generate-issue-209f91471708.md
M	docs/issues/build-friction/20261208-pre-worker-packet-ledger-check-fails-after-packe-issue-9672ae310802.md
M	docs/issues/build-friction/20261208-whole-game-dll-build-fails-at-manifest-snapshot--issue-ac48a812c0f6.md
M	docs/issues/build-friction/20261208-whole-game-dll-build-fails-at-manifest-snapshot--issue-e11ecc9deda7.md
M	docs/issues/capability/20261124-automatically-show-host-resource-use-and-reasons-issue-b9edd402e658.md
M	docs/issues/capability/20261129-rpg-vertical-authored-monsters-worlds-economy-ch-issue-f671d8d149fd.md
M	docs/issues/capability/20261204-disaster-systems-prove-current-disasters-and-exp-issue-bd35df734e99.md
M	docs/issues/capability/20261204-rl-freeplay-car-ball-1-1-physics-contract-rocket-issue-9a83c12db29a.md
M	docs/issues/capability/20261204-rocket-league-mode-freeze-current-good-behavior--issue-52c98d955e08.md
M	docs/issues/capability/20261207-rocket-league-end-to-end-implementation-backlog-issue-76c1a6c2ff82.md
M	docs/issues/improvement/20261120-agent-awareness-gaps-and-continuous-issue-progre-issue-91e3384b219b.md
M	docs/issues/improvement/20261120-end-to-end-mimita-development-and-networking-con-issue-cf9cd77eb056.md
M	docs/issues/improvement/20261120-make-small-desktop-behavior-fixes-discoverable-a-issue-0cdac76fb006.md
M	docs/issues/improvement/20261120-measure-storage-usage-and-keep-log-retention-bou-issue-3f776ce60511.md
M	docs/issues/improvement/20261121-account-for-every-dll-build-stage-and-investigat-issue-136d4553ff92.md
M	docs/issues/improvement/20261121-require-shared-issue-updates-for-findings-and-cr-issue-70cbf4d13c02.md
M	docs/issues/improvement/20261206-npc-3d-navigation-route-spine-cart-rendezvous-an-issue-a2f28921218c.md
M	docs/issues/improvement/20261208-2026-12-08-mimita-roadmap-preserve-intent-and-tr-issue-bf0c615a0c1c.md
M	docs/issues/improvement/20261208-investigate-repeated-spoken-requirements-missing-issue-fdaeea93b8bb.md
M	docs/issues/performance/20261125-dev-loop-dashboard-should-cost-under-1-percent-c-issue-acf28dc22c85.md
M	docs/issues/regression/20261127-regression-keyboard-and-controller-stop-reaching-issue-dbff2cfc9a6c.md
M	docs/issues/tech-debt/20261122-wait-issue-reason-field-stores-raw-truncated-wor-issue-6e08d89b55e3.md
M	docs/specs/animations/animations.md
M	docs/specs/creators/npc-dialogue-and-shop.md
M	docs/specs/data-saving/rpg-world-profile-sync.md
M	docs/specs/dev-loop/agent-context-contract.md
M	docs/specs/dev-loop/build-time-observability.md
M	docs/specs/dev-loop/dashboard.md
M	docs/specs/gamemodes/bloodtest.md
M	docs/specs/gamemodes/payload.md
M	docs/specs/gamemodes/rpg.md
M	docs/specs/gamemodes/survive-the-disasters.md
M	docs/specs/gui/guiv2.md
M	docs/specs/gui/inventory.md
M	docs/specs/input/host-window-capability.md
M	docs/specs/networking/networking.md
M	docs/specs/networking/replicated-entity-pose.md
M	docs/specs/vehicles/bullet-vs-mimita-parity-audit.md
M	docs/specs/vehicles/rl-freeplay-1to1.md
M	docs/specs/weapons/reload-modes.md
M	src/engine/engine-tick-ui-game-hud.cpp
M	src/entities/player-animation.cpp
M	src/entities/player-avatar-animations.cpp
M	src/entities/player-avatar-animations.h
M	src/entities/player.h
M	src/game/server-runtime-module.cpp
M	src/gamemode/gamemode-runtime-resolver.cpp
M	src/gamemode/payload-runtime.cpp
M	src/gamemode/payload-runtime.h
M	src/gui/gui-editor-commands.cpp
M	src/gui/gui-layout.cpp
M	src/gui/gui-layout.h
M	src/gui/gui-main.cpp
M	src/gui/gui-main.h
M	src/gui/menus/online-menu.cpp
M	src/gui/menus/online-menu.h
M	src/host/generated/packet-registry-v1.h
M	src/host/host-window-registry.cpp
M	src/host/host-window-registry.h
M	src/input/input-poll.cpp
M	src/interaction/world-interaction-runtime.cpp
M	src/network/multiplayer-context.h
M	src/network/multiplayer-physical-entities.cpp
M	src/network/multiplayer-shop.cpp
M	src/network/multiplayer-tick.cpp
M	src/network/server-gamemode.cpp
M	src/network/server-packet-chat.cpp
M	src/network/server-packets.cpp
M	src/network/server-presets.cpp
M	src/network/server-presets.h
M	src/network/server-rpg-shop.cpp
M	src/network/server.h
M	src/renderer/renderer.cpp
M	src/rpg/rpg-profile-store.cpp
M	src/rpg/rpg-profile-store.h
M	src/rpg/rpg-shop.cpp
M	src/rpg/rpg-shop.h
M	src/terminal/network-commands.cpp
M	src/terminal/rpg-profile-commands.cpp
M	src/terminal/weapon-commands.cpp
M	src/vehicles/vehicle-system.cpp
```

## Captured build identity

```json
{
  "dev_loop": {
    "build_authority": "dev-loop",
    "build_status": "published_stale",
    "latest_build_stale": true,
    "latest_successful_build": "2026-12-09T06:49:27.878121Z",
    "latest_successful_build_id": "2026-12-09T06:49:27.878121Z:549b48b5ea2bba3dd6e34d6a311694dbc6bb39641f5c376ebac687e02681d610",
    "latest_successful_source_generation": 15
  },
  "game_current": {
    "build_mode": "debug",
    "code_hash": "079e1b99d6a5d748189f5898d0daea3c7fa9046a8aa9451b54493033ba838efe",
    "dll": "build\\game\\generation-1138\\game-g1138.dll",
    "generation": 1138,
    "revision": "7d3d2a799a040eb6cadcf976b9dba188ae728852c354eb47c6d159223253d4c3",
    "status": "ok"
  },
  "game_ready": {
    "dll": "build\\game\\generation-1138\\game-g1138.dll",
    "generation": 1138,
    "published_utc": "2026-12-09T20:50:21.631Z",
    "revision": "7d3d2a799a040eb6cadcf976b9dba188ae728852c354eb47c6d159223253d4c3",
    "status": "ready"
  },
  "progress": {
    "compiled": 11,
    "elapsed_s": 55.657,
    "phase": "build_complete",
    "result": "success",
    "skipped": 76,
    "updated_utc": "2026-12-09T06:49:25.850Z"
  }
}
```
