# Header fanout reduction

- Session ID: work-6e00cd120a5e
- Owner: header-fanout-reduction
- Issue: issue-196c3045b4cb
- Context: ctx-b639c8ec138b
- Status: compiled and linked in generation 1576, isolated network smoke passed

# Decision record

- Problem and evidence: compiler depfiles showed 338 physics, 420 structured logging and 201 packet umbrella dependents. Reference-only and facade includes propagated these dependencies.
- Options considered
  1. Split wire structs rejected because layout changes would expand protocol risk.
  2. Forward-declare every packet-related type rejected because the community owner stores procedural state by value.
  3. Narrow the includes at their consumers chosen.
- Why this option: it preserves the existing type definitions, signatures, packing and packet IDs.
- Falsifiable check: compile and link the DLL, compare compiler depfile source sets, and verify a pinned client joins and applies snapshots.
- Specification: docs/architecture/headers/header-hygiene.md, R-HEADER-USAGE-01.

# Measurements

| Header | Baseline | Generation 1573 | Generation 1576 |
|---|---:|---:|---:|
| physics-types.h | 338 | 326 | 326 |
| structured-log.h | 420 | 420 | 268 |
| packets.h | 201 | 201 | 197 |

The baseline and final source sets have 12, 152 and 4 removed dependencies
respectively, with no additions for these headers. Graphs contain 24 stale
source records in the final scan. Other checkout activity changed the overall
source inventory, so these counts describe the recorded compiler graph.

- Generation 1573 took 681.587s, with 135 compiled and 637.711s in compilation.
- Generation 1576 took 728.014s, with 280 compiled and 703.747s in compilation.
- The 12 removed physics dependencies consumed 116.401 summed TU seconds in
  generation 1573. Parallel TU seconds are not wall time saved.
- The two builds cover different edits. A matched before/after header edit
  wall-time experiment has not been performed.
- Attempts 838eec and 0f84df failed early on missing schema prerequisites.
  Those includes were corrected before the successful publication.

# Validation

- 16 focused Python tests passed for packet registry, network trace and header cost.
- Build postmortems are under .dev/build-timings/game-dll-20261225T063652065380Z-87a246.json
  and .dev/build-timings/game-dll-20261225T070724946200Z-7b1430.json.
- Generation 1576 isolated run 20261225_072542 joined atdm and applied snapshots.
  Client terminal commands collision_draw_triangles 1 and 0 completed successfully.
  Journals are under logs/2026-12-25/20261225_072542. The owned run was stopped.
  Visual appearance and exhaustive protocol compatibility were not tested.
- The build averaged 96.71% host CPU and reached 109.1 MiB available RAM.
  Resource evidence is in issue-136d4553ff92 and the matching .resource.jsonl.

# Exact file changes

| File | Change |
|---|---|
| `src/debug/debug-visuals.h` | Forward-declare physics reference types. |
| `src/debug/debug-visuals.cpp` | Include physics definitions directly. |
| `src/debug/debug-log.h` | Remove the structured logging umbrella include. |
| `src/combat/death-system.cpp` | Include structured logging directly. |
| `src/engine/engine-tick-ui.cpp` | Include structured logging directly. |
| `src/network/coordinator-client.cpp` | Include structured logging directly. |
| `src/network/server-packet-handlers.cpp` | Include structured logging directly. |
| `src/npc/npc-spawn.cpp` | Include structured logging directly. |
| `src/vehicles/vehicle-profile.cpp` | Include structured logging directly. |
| `src/network/community-match-client.h` | Include required packet schemas. |
| `src/network/community-match-client.cpp` | Include the gamemode schema. |
| `docs/architecture/headers/header-hygiene.md` | Record decisions and evidence. |

The diffs quote the previous and new text with line numbers.

```diff
diff --git a/docs/architecture/headers/header-hygiene.md b/docs/architecture/headers/header-hygiene.md
index 45bc9aa03..af342d3cc 100644
--- a/docs/architecture/headers/header-hygiene.md
+++ b/docs/architecture/headers/header-hygiene.md
@@ -2,6 +2,40 @@
 
 ## R-HEADER-USAGE-01 — Header usage analysis
 
+Decision 2026-12-25, `issue-196c3045b4cb`. Pilot the removal of
+`physics-types.h` from `debug-visuals.h`. Its two physics types occur only
+in reference parameters, so forward declarations preserve the function
+signatures. Include the definitions in the implementation. The baseline
+compiler graph reports 338 physics dependents and 138 debug-visuals dependents.
+The expected reduction is limited to consumers with no other path to the
+physics header. Verify the rebuilt dependency graph and DLL link before
+claiming a reduction. Existing wire structs and object layouts stay unchanged.
+
+Decision 2026-12-25, `issue-196c3045b4cb`. Review the Debug facade's
+`structured-log.h` include as the next tranche. The facade's declarations use
+no structured logging types. The project include graph predicts 162 sources
+could lose that dependency, with six apparent direct structured API users
+requiring explicit includes. Move those includes to their users and retain
+all existing function signatures and logger definitions. This is a broad
+one-time rebuild. Validate the full DLL link and actual compiler depfiles;
+lexical analysis cannot establish all transitive requirements.
+
+Decision 2026-12-25, `issue-196c3045b4cb`. Narrow
+`community-match-client.h` to forward declarations of its three packet
+reference parameters. Include the gamemode schema in the implementation.
+The umbrella currently reaches 201 sources and this header reaches 28.
+Verify packet fanout after compilation. Packet definitions, packing and IDs
+remain unchanged.
+
+Build 838eec exposed that the community header also stores
+`ProceduralWorldNetworkState` by value and uses `DUEL_PHASE_WAITING`.
+Include the gamemode schema there, with its current snapshot and combat
+assertion prerequisites. The narrower dependency is verified by the next build.
+
+Attempt 0f84df also exposed player packet size assertions in the gamemode
+schema. Include `packet-player.h` before the gamemode schema. All external
+`sizeof` references in that schema have been checked against their owners.
+
 The dependency graph tool should report which declarations in a selected
 header are mentioned by files that directly include it. Report source and
 header consumers separately, alongside the compiler-derived affected-source
diff --git a/src/combat/death-system.cpp b/src/combat/death-system.cpp
index 914a5ea44..e14dd1437 100644
--- a/src/combat/death-system.cpp
+++ b/src/combat/death-system.cpp
@@ -13,6 +13,7 @@
 
 #include "config.h"
 #include "debug/debug-log.h"
+#include "debug/structured-log.h"
 #include "perf/perf-spike.h"
 #include "perf/perf-frame.h"
 #include "debug/debug-visuals.h"
diff --git a/src/debug/debug-log.h b/src/debug/debug-log.h
index 936f828dd..977ec4a81 100644
--- a/src/debug/debug-log.h
+++ b/src/debug/debug-log.h
@@ -2,7 +2,6 @@
 
 #include <cstdarg>
 #include "../config.h"
-#include "structured-log.h"
 
 namespace Debug
 {
diff --git a/src/debug/debug-visuals.cpp b/src/debug/debug-visuals.cpp
index b0743c297..11804884e 100644
--- a/src/debug/debug-visuals.cpp
+++ b/src/debug/debug-visuals.cpp
@@ -9,6 +9,7 @@
 
 #include "camera.h"
 #include "physics/config.h"
+#include "physics/physics-types.h"
 #include "entities/player.h"
 #include "renderer/renderer.h"
 #include "render/render-command.h"
diff --git a/src/debug/debug-visuals.h b/src/debug/debug-visuals.h
index a83aa5880..89f769213 100644
--- a/src/debug/debug-visuals.h
+++ b/src/debug/debug-visuals.h
@@ -20,13 +20,14 @@
 #define GLFW_INCLUDE_NONE
 #endif
 #include <GLFW/glfw3.h>
-#include "physics/physics-types.h"
 
 // forward declatrions so we can use them elsewhere i think idk 
 // jan 30 2026 
 class Player;
 class Camera;
 class World;   // forward declare
+struct CollisionTriangle;
+struct Capsule;
 
 extern bool gDebugVisEnabled;
 
diff --git a/src/engine/engine-tick-ui.cpp b/src/engine/engine-tick-ui.cpp
index 9c4416cfd..8de0e1114 100644
--- a/src/engine/engine-tick-ui.cpp
+++ b/src/engine/engine-tick-ui.cpp
@@ -63,6 +63,7 @@
 #include "network/community-match-client.h"
 
 #include "debug/debug-log.h"
+#include "debug/structured-log.h"
 #include "config/player-settings.h"
 #include "npc/npc-combat.h"
 #include "network/server.h"
diff --git a/src/network/community-match-client.cpp b/src/network/community-match-client.cpp
index 0b3466a2c..5d28d4bff 100644
--- a/src/network/community-match-client.cpp
+++ b/src/network/community-match-client.cpp
@@ -9,6 +9,7 @@
 * Does not accept client-authored scores or win conditions.
 */
 #include "network/community-match-client.h"
+#include "network/schema/packet-gamemode.h"
 #include "npc/npc.h"
 #include "network/multiplayer-context.h"
 #include "physics/physical-entity.h"
diff --git a/src/network/community-match-client.h b/src/network/community-match-client.h
index 02e9e5055..d455001cc 100644
--- a/src/network/community-match-client.h
+++ b/src/network/community-match-client.h
@@ -13,7 +13,10 @@
 #include <deque>
 #include <string>
 #include <vector>
-#include "network/packets.h"
+#include "network/schema/packet-snapshot.h"
+#include "network/schema/packet-combat.h"
+#include "network/schema/packet-player.h"
+#include "network/schema/packet-gamemode.h"
 #include "gui/hud/match-leaderboard.h"
 #include "physics/movement/movement-types.h"
 #include <glm/glm.hpp>
diff --git a/src/network/coordinator-client.cpp b/src/network/coordinator-client.cpp
index f023debff..a5eb978b6 100644
--- a/src/network/coordinator-client.cpp
+++ b/src/network/coordinator-client.cpp
@@ -19,6 +19,7 @@
 #include <winhttp.h>
 #include <nlohmann/json.hpp>
 #include "debug/debug-log.h"
+#include "debug/structured-log.h"
 
 #pragma comment(lib, "winhttp.lib")
 
diff --git a/src/network/server-packet-handlers.cpp b/src/network/server-packet-handlers.cpp
index 44d118930..9017eeead 100644
--- a/src/network/server-packet-handlers.cpp
+++ b/src/network/server-packet-handlers.cpp
@@ -27,6 +27,7 @@
 #include "combat/spyknife-damage.h"
 #include "physics/movement/physics-collision.h"
 #include "debug/debug-log.h"
+#include "debug/structured-log.h"
 
 #include <algorithm>
 #include <cmath>
diff --git a/src/npc/npc-spawn.cpp b/src/npc/npc-spawn.cpp
index 8fbe5995f..709078083 100644
--- a/src/npc/npc-spawn.cpp
+++ b/src/npc/npc-spawn.cpp
@@ -20,6 +20,7 @@
 
 #include "config.h"
 #include "debug/debug-log.h"
+#include "debug/structured-log.h"
 #include "perf/perf-spike.h"
 #include "perf/perf-frame.h"
 #include "physics/config.h"
diff --git a/src/vehicles/vehicle-profile.cpp b/src/vehicles/vehicle-profile.cpp
index 66666a3e1..35829fc42 100644
--- a/src/vehicles/vehicle-profile.cpp
+++ b/src/vehicles/vehicle-profile.cpp
@@ -15,6 +15,7 @@
 #include <nlohmann/json.hpp>
 
 #include "debug/debug-log.h"
+#include "debug/structured-log.h"
 #include "utils/json-comments.h"
 
 using json = nlohmann::json;
```
