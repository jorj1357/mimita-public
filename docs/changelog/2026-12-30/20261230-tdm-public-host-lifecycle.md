# Public TDM lifecycle and HUD

## Task

Fix Host Public for the bundled TDM creation and verify repeated rounds and NPC rosters.
Issue `issue-734b62c71cd1`, context `ctx-b980d93a3058`, rule
`R-TDM-LUAU-HOST-01`.

# Decision record

- Problem and evidence. The generated creation had no working mode file.
  Hosting selected sandbox, so the TDM Lua lifecycle and roster did not start.
  An initial public-host screenshot also showed the native 99999 goal and clock
  while the Lua round ended at 30 kills.
- Rejected alternative. A second NPC spawner or match loop would duplicate the
  existing roster and Lua lifecycle owners.
- Rejected alternative. Hardcoded HUD limits would diverge after live Lua edits.
- Chosen option. Seed the missing mode file, preserve existing mode files,
  retain the bundled creation map, and replicate the limits through
  `game.commit_match`. The durable decision is in the
  [TDM specification](../../specs/gamemodes/luau-authored-teamdeathmatch.md).
- Falsifiable check. Public hosting must report TDM, five actors per team,
  the complete phase cycle and a HUD matching the Lua limits.

## Evidence

- Generation 1717, run `20261230_063613`, exercised the same
  `MapEditor::playTest(true)` owner used by Host Public through the game
  command. The journal reports `public_host=true`, `mode_id=tdm`,
  `actual_per_team=[5,5]`, `human_per_team=[1,0]`, and nine NPCs.
- The normal round reached 30 kills, showed results for five seconds, returned
  to intermission, then countdown, GO and active. A temporary live edit set
  the limit to eight seconds and the goal to 100000. Results followed at
  5/10 kills. The original script was restored and another normal round ran.
- [Persisted events and build identity](../../evidence/luau-tdm/20261230-public-host-lifecycle.json).
  [Intermission](../../evidence/luau-tdm/20261230-public-intermission.png) and
  [active HUD](../../evidence/luau-tdm/20261230-public-active.png) show the
  rendered game. The active HUD showed 30 and 2:52.
- Build 1717 published successfully. Generation 1718 also published in 39.858s
  and run `20261230_064159` verified public hosting, two 30-kill results,
  and a third active round. Its postmortem is
  `.dev/build-timings/game-dll-20261230T064057986998Z-6f5b4d.json`.
- The isolated test processes were stopped. The existing user game was left
  running. Remote joining and the physical menu click remain unverified.
  The existing mode file was restored before testing, so fresh automatic
  seeding was compiled but not independently exercised.

## Changed files

The diff below quotes this session's exact source and documentation changes.
Hunk headers give line numbers. Unrelated working-tree changes are excluded.

The following new files had no prior content.

- `docs/evidence/luau-tdm/20261230-public-host-lifecycle.json` contains the
  linked full event evidence. Its opening fields include
  `"run_id": "20261230_063613"` and `"game_generation": 1717`.
- `docs/evidence/luau-tdm/20261230-public-intermission.png` and
  `docs/evidence/luau-tdm/20261230-public-active.png` are binary framebuffer
  captures with hashes recorded in the evidence JSON.
- This changelog is new.

The existing user project received a new `working/mode.json` containing the
parsed `config/gamemodes/tdm.json` definition. Its working
`scripts/tdm.luau` was updated to match the bundled script and restored
after the temporary timeout check.

```diff
--- a/config/luau/capabilities.json
+++ b/config/luau/capabilities.json
@@ -1188,7 +1188,7 @@
       "args": [
         {
           "name": "state",
-          "type": "table {phase, red_score?, blue_score?, round?, phase_timer_seconds?, winner_team?, match_over?, respawn_seconds?, team_capacity?={red,blue}, team_assignments?={[actor_id]=team}}",
+          "type": "table {phase, red_score?, blue_score?, round?, phase_timer_seconds?, winner_team?, match_over?, respawn_seconds?, goal_value?, time_limit_seconds?, team_capacity?={red,blue}, team_assignments?={[actor_id]=team}}",
           "required": true,
           "default": null,
           "description": "Authoritative match state committed by the mode script, including optional Luau-owned team capacity and actor team assignments."
--- a/docs/specs/mods/luau-api-reference.md
+++ b/docs/specs/mods/luau-api-reference.md
@@ -905,7 +905,7 @@
 
 Commit Luau-owned match lifecycle, team capacity/assignments, team score, timer, result and respawn policy; native code validates and applies spawn/freeze/replication primitives.
 
-`game.commit_match(state: table {phase, red_score?, blue_score?, round?, phase_timer_seconds?, winner_team?, match_over?, respawn_seconds?, team_capacity?={red,blue}, team_assignments?={[actor_id]=team}}) -> bool`
+`game.commit_match(state: table {phase, red_score?, blue_score?, round?, phase_timer_seconds?, winner_team?, match_over?, respawn_seconds?, goal_value?, time_limit_seconds?, team_capacity?={red,blue}, team_assignments?={[actor_id]=team}}) -> bool`
 
 - Namespace: `game`
 - Kind: lua
@@ -923,7 +923,7 @@
 
 | Arg | Type | Required | Default | Description |
 |---|---|---|---|---|
-| `state` | `table {phase, red_score?, blue_score?, round?, phase_timer_seconds?, winner_team?, match_over?, respawn_seconds?, team_capacity?={red,blue}, team_assignments?={[actor_id]=team}}` | yes | `` | Authoritative match state committed by the mode script, including optional Luau-owned team capacity and actor team assignments. |
+| `state` | `table {phase, red_score?, blue_score?, round?, phase_timer_seconds?, winner_team?, match_over?, respawn_seconds?, goal_value?, time_limit_seconds?, team_capacity?={red,blue}, team_assignments?={[actor_id]=team}}` | yes | `` | Authoritative match state committed by the mode script, including optional Luau-owned team capacity and actor team assignments. |
 
 ### `game.assign_team` (v1)
 
--- a/scripts/modes/tdm/init.luau
+++ b/scripts/modes/tdm/init.luau
@@ -47,7 +47,7 @@
     match = {
         goal_value = 30,
         time_limit_seconds = 180.0,
-        intermission_seconds = 10.0,
+        intermission_seconds = 5.0,
         countdown_seconds = 3.0,
         go_seconds = 0.75,
         results_seconds = 5.0,
@@ -617,6 +617,8 @@
         winner_team = match.winner,
         match_over = match.over,
         respawn_seconds = CONFIG.match.respawn_seconds,
+        goal_value = CONFIG.match.goal_value,
+        time_limit_seconds = CONFIG.match.time_limit_seconds,
         team_capacity = CONFIG.match.team_capacity,
         team_assignments = teamAssignmentPayload(),
     })
@@ -698,7 +700,13 @@
 -- requests the authoritative map change. Clients vote through the client
 -- script UI and replicated snapshot.
 local lastMapVoteRound = nil
+-- Keep the bundled creation on its authored map across public rounds.
+local function isHostedTdmCreation()
+    local state = mimita.game.match_state()
+    return state and state.map == "tdm-luau"
+end
 local function ensureMapVote()
+    if isHostedTdmCreation() then return end
     if match.phase ~= "intermission" then return end
     if #CONFIG.maps == 0 then return end
     -- Keep the startup map for the pre-match intermission so joining clients
@@ -718,6 +726,7 @@
 end
 
 local function updateMapVote()
+    if isHostedTdmCreation() then return end
     if match.phase ~= "intermission" then return end
     local state = mimita.game.map_vote_state()
     if not state or not state.active then return end
--- a/src/luau/luau-script-host.cpp
+++ b/src/luau/luau-script-host.cpp
@@ -30,6 +30,7 @@
 #include "update/update-client.h"
 #include "ai/model-service.h"
 #include "vehicles/vehicle-script-capabilities.h"
+#include "utils/json-comments.h"
 
 #include <algorithm>
 #include <atomic>
@@ -5582,6 +5583,10 @@
     const bool over = payload.value("match_over", false);
     const float respawn = std::clamp(
         payload.value("respawn_seconds", 0.01f), 0.01f, 60.0f);
+    // R-TDM-LUAU-HOST-01: mirror authored limits for the existing HUD.
+    const int goal = std::clamp(payload.value("goal_value", d.goalValue), 1, 1000000);
+    const int timeLimit = std::clamp(
+        payload.value("time_limit_seconds", d.timeLimitSeconds), 0, 86400);
     int capacityRed = d.luauTeamCapacity[0];
     int capacityBlue = d.luauTeamCapacity[1];
     if (payload.contains("team_capacity") &&
@@ -5624,10 +5629,15 @@
         capacityBlue != d.luauTeamCapacity[1] ||
         (assignmentsProvided && assignments != d.luauTeamAssignments);
     const bool changed = !d.luauMatchControlled || d.luauPhase != phase ||
+        d.goalValue != goal || d.timeLimitSeconds != timeLimit ||
         d.luauRedScore != red || d.luauBlueScore != blue ||
         d.luauRound != static_cast<std::uint32_t>(round) ||
         d.luauWinnerTeam != winner || d.luauMatchOver != over ||
         std::fabs(d.luauRespawnSeconds - respawn) > 0.0001f || teamChanged;
+    if (phase == "active" && d.luauPhase != "active")
+        d.matchStartTick = d.currentServerTick;
+    d.goalValue = goal;
+    d.timeLimitSeconds = timeLimit;
     d.luauMatchControlled = true;
     d.luauPhase = phase;
     d.luauRedScore = red;
@@ -5651,6 +5661,7 @@
                         {"phase_timer_seconds", timer},
                         {"winner_team", winner}, {"match_over", over},
                         {"respawn_seconds", respawn},
+                        {"goal_value", goal}, {"time_limit_seconds", timeLimit},
                         {"team_capacity",
                          {{"red", capacityRed}, {"blue", capacityBlue}}},
                         {"team_assignment_count",
@@ -14776,6 +14787,33 @@
             return false;
         }
     }
+    // R-TDM-LUAU-HOST-01: Host Public resolves the working mode file
+    // before the server starts. Seed old and new bundled projects without
+    // replacing a creator's existing mode definition.
+    const fs::path modePath = fs::path(WorldProjectStore::instance().root()) /
+        projectId / "working" / "mode.json";
+    std::error_code modeError;
+    if (!fs::exists(modePath, modeError))
+    {
+        try
+        {
+            std::ifstream modeInput(findRepoScriptSource("config/gamemodes/tdm.json"));
+            if (!modeInput) throw std::runtime_error("TDM mode definition unavailable");
+            const nlohmann::json mode = parseJsonConfig(modeInput);
+            if (mode.value("id", std::string()) != "tdm")
+                throw std::runtime_error("TDM mode definition has invalid id");
+            std::ofstream modeOutput(modePath);
+            modeOutput << mode.dump(2) << "\n";
+            modeOutput.close();
+            if (!modeOutput) throw std::runtime_error("cannot write TDM mode file");
+        }
+        catch (const std::exception& error)
+        {
+            Terminal::instance().addLog(
+                "[LUAU] TDM mode seed failed: " + std::string(error.what()));
+            return false;
+        }
+    }
     std::vector<MimitaWorldProject::WorldProjectScriptDocument> docs;
     docs.push_back(makeDoc("tdm-main", "scripts/tdm.luau", "world", "server",
                            header.capabilities, source.c_str()));
--- a/src/mapeditor/map-editor-commands.cpp
+++ b/src/mapeditor/map-editor-commands.cpp
@@ -644,7 +644,8 @@
                 return;
             }
             if (command == "playtest") {
-                editor.playTest();
+                // R-TDM-LUAU-HOST-01: exercise the public hosting owner from the game.
+                editor.playTest(args.size() > 1 && args[1] == "public");
                 return;
             }
             if (command == "return") {
--- a/config/hot-reload/packet-ledger.json
+++ b/config/hot-reload/packet-ledger.json
@@ -1450,7 +1450,7 @@
       "client": "dll",
       "client_handler": "",
       "client_inbound": false,
-      "client_line": 2056,
+      "client_line": 2057,
       "client_owner": "game",
       "client_source": "src/luau/luau-script-host.cpp",
       "id": 87,
@@ -1509,7 +1509,7 @@
       "server": "dll",
       "server_handler": "",
       "server_inbound": false,
-      "server_line": 5421,
+      "server_line": 5422,
       "server_owner": "game",
       "server_source": "src/luau/luau-script-host.cpp"
     },
@@ -1535,7 +1535,7 @@
       "client": "dll",
       "client_handler": "",
       "client_inbound": false,
-      "client_line": 5839,
+      "client_line": 5850,
       "client_owner": "game",
       "client_source": "src/luau/luau-script-host.cpp",
       "id": 92,
@@ -1584,5 +1584,5 @@
   ],
   "protocol_version": 56,
   "schema_version": 1,
-  "source_sha256": "032be65fd5576541637af5666ff71ea46d0cb74a95ea8570c1aac3920abef7ca"
+  "source_sha256": "6f17213225a48b5f3c28d3a9720e1494d5c2e821efb167edc5d7eabedf3fd8bd"
 }
--- a/docs/specs/gamemodes/luau-authored-teamdeathmatch.md
+++ b/docs/specs/gamemodes/luau-authored-teamdeathmatch.md
@@ -37,6 +37,26 @@
 responsibility has moved and which native path is still temporary.
 
 ## Rules
+
+### `R-TDM-LUAU-HOST-01` — Host Public starts the TDM lifecycle
+
+The bundled Team Deathmatch creation has a working `mode.json` seeded from
+the TDM mode definition when absent. Existing creator-authored mode files
+remain untouched. Host Public resolves this file to `tdm`, starts the
+authoritative server and loads the Luau policy. It retains the creation map
+through repeated rounds. A five-second intermission precedes the three-second
+countdown, GO, active play until the time or score limit, and five-second
+results. The next intermission starts another round. The existing roster
+owner fills vacant slots to five actors on each team.
+The HUD receives the score and time limits
+from the same Luau match settings and starts its clock at active play.
+
+Proof: `map-editor.playtest.started` has `public_host=true` and
+`mode_id=tdm`; `gamemode.creation-mode.loaded` and
+`luau.tdm.project_loaded` identify the mode and script. Match commits and
+phase events show intermission, countdown, GO, active, results and the next
+intermission. Roster events show four allied and five opposing NPCs for one
+human. A missing or invalid mode file must be visible in diagnostics.
 
 ### `R-TDM-LUAU-PROJECT-01` — Bundled TDM project and identity
 
@@ -386,6 +406,20 @@
   one connected RED player, four RED NPCs and five BLUE NPCs, with a
   player-owned beam sample reducing an NPC's health.
 
+- **2026-12-30 — Public TDM lifecycle (`ctx-b980d93a3058`).**
+  The generated TDM creation lacked a working mode file, so Host Public
+  selected the sandbox fallback and disabled generic NPC startup. Seed the
+  existing TDM mode definition when missing and retain the creation map
+  during rounds. Reuse the roster and Luau lifecycle owners. Falsify with
+  a public-host launch that lacks TDM phase transitions or the 5/5 roster.
+
+- **2026-12-30 — Public HUD limits (issue-734b62c71cd1).**
+  The public-host screenshot showed a 99999 goal and clock while Luau ended
+  at 30 kills. Replicate the script limits through the existing match commit
+  and start the clock at active play. Static mode-file limits would drift
+  after live edits. Falsify with a HUD that disagrees with the committed
+  goal or time limit.
+
 ## Slice status
 
 1. **Slice 1 — bundled TDM Luau project, authored movement policy, NPC input,
```
