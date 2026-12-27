# Delete inherited GLB objects from mixed selections

- Session ID: codex-glb-delete
- Owner: codex-glb-delete
- Status: source implemented, build blocked by disk preflight

## Requested behavior

Delete editable objects from the map and make the game stop treating them as
present. Built-in GLB changes belong to the open world project as overrides.

## Decision record

- Problem and evidence: the screenshot shows a live actor in the selection and the status “live actors are read-only”. deleteSelection returned before processing any item. Inherited spawn points also lacked a deletion branch.
- Reject editing the source GLB because other projects share it.
- Reject deleting live actors because their runtime owner controls them.
- Choose compatible authored deletion in one undo transaction, preserving live actors, using the existing GLB tombstone and spawn manifest owners.
- Falsifiable check: deleting a mixed selection leaves live actors intact, removes effective GLB collision and rendering, excludes the spawn from policy, and survives project reload. Undo restores the previous state.
- Design decision: R-MAP-EDITOR-DELETE-03 in docs/specs/entity-editor/entity-editor.md, issue-4199383d09ad, ctx-5eab745bb7b9.

## Validation

- Source inspection confirms GLB overrides serialize deleted, visible and collision fields. The existing geometry owner applies these overrides, and server spawn policy excludes disabled manifest entries.
- Approved build-request-d016b3dd5b5f failed before compilation. Disk preflight reported 1739 MB free against 2048 MB required. Postmortem .dev/build-timings/game-dll-20261227T052913094081Z-ed36c4.json.
- No new generation was published. Compilation, live collision, spawn exclusion, project reload and undo remain unverified. Resource evidence is in issue-1198a47be544. Existing loaded generations and unrelated processes were preserved.

## Changed lines

Zero-context diffs below quote changed lines. Hunk headers identify original and
new line numbers. Pre-existing changes in the shared source file are excluded.

### src/mapeditor/map-editor.cpp

```diff
@@ -3934,0 +3956,50 @@ void MapEditor::copySelection()
+// R-MAP-EDITOR-DELETE-03 / R-MAP-EDITOR-SPAWN-02: one manifest owner
+// for inherited spawn edits and deletion.
+template <typename SpawnId>
+static MapSpawnManifestEntry* ensureEditorSpawnEntry(
+    MapConfigRegistry& reg, const World* world, const SpawnPoint* spawn,
+    const std::string& id, const SpawnId& makeId)
+{
+    if (!reg.hasCompleteSpawnManifest()) {
+        std::vector<MapSpawnManifestEntry> merged =
+            reg.spawnManifestEntries();
+        if (world) {
+            for (size_t i = 0; i < world->spawnPoints.size(); ++i) {
+                const SpawnPoint& point = world->spawnPoints[i];
+                const std::string id = makeId(i);
+                const std::string sourceId = point.stableId.empty()
+                    ? id : point.stableId;
+                if (reg.findSpawnManifestEntry(sourceId, id))
+                    continue;
+                MapSpawnManifestEntry entry;
+                entry.id = id;
+                entry.sourceNodeId = sourceId;
+                entry.sourceNodeIndex = point.nodeIndex;
+                entry.source = "map_glb";
+                entry.enabled = true;
+                entry.position = point.position;
+                entry.yaw = glm::degrees(glm::eulerAngles(point.rotation).z);
+                entry.tag = point.tag;
+                merged.push_back(std::move(entry));
+            }
+        }
+        reg.spawnManifestMutable() = std::move(merged);
+        reg.currentMutable().spawnManifestComplete = true;
+    }
+    MapSpawnManifestEntry* entry =
+        reg.findSpawnManifestEntryMutable(spawn->stableId, id);
+    if (!entry) {
+        MapSpawnManifestEntry created;
+        created.id = id;
+        created.sourceNodeId = spawn->stableId.empty()
+            ? id : spawn->stableId;
+        created.sourceNodeIndex = spawn->nodeIndex;
+        created.position = spawn->position;
+        created.yaw = glm::degrees(glm::eulerAngles(spawn->rotation).z);
+        created.tag = spawn->tag;
+        reg.spawnManifestMutable().push_back(created);
+        entry = &reg.spawnManifestMutable().back();
+    }
+    return entry;
+}
+
@@ -3945 +4016,3 @@ void MapEditor::deleteSelection()
-    if (containsLiveActor(mSelection)) {
+    const size_t liveActors = std::count_if(mSelection.begin(), mSelection.end(),
+        [](const EditorObjectRef& ref) { return ref.kind == EditorObjectKind::Actor; });
+    if (liveActors && liveActors == mSelection.size()) {
@@ -3954 +4027 @@ void MapEditor::deleteSelection()
-    const std::string description = describeSelection();
+
@@ -3964,0 +4038,2 @@ void MapEditor::deleteSelection()
+        // Runtime actors are not authored objects and must survive deletion.
+        if (ref.kind == EditorObjectKind::Actor) continue;
@@ -4109,0 +4185,11 @@ void MapEditor::deleteSelection()
+        } else if (ref.kind == EditorObjectKind::SpawnPoint) {
+            const SpawnPoint* spawn = spawnPointFor(ref);
+            if (!spawn) continue;
+            MapConfigRegistry& reg = MapConfigRegistry::instance();
+            MapSpawnManifestEntry* entry = ensureEditorSpawnEntry(
+                reg, mimita::game::worldPtr(), spawn, ref.id,
+                [this](size_t i) { return spawnPointId(i); });
+            entry->enabled = false;
+            entry->orphaned = false;
+            reg.markChanged();
+            deleted.push_back({"spawnpoint", ref.id, "", 0, 0, 0});
@@ -4235 +4321,8 @@ void MapEditor::deleteSelection()
-    notify("deleted " + description);
+    notify("deleted " + std::to_string(deleted.size()) + " object(s)" +
+        (liveActors ? "; skipped " + std::to_string(liveActors) + " live actor(s)" : ""));
+    if (liveActors)
+        StructuredLogger::instance().writeEvent(
+            StructuredCategory::World, StructuredLevel::Important,
+            "map-editor.delete.skipped", mapId(), "live actors remain read-only", 0,
+            {{"map_id", mapId()}, {"skipped_live_actors", liveActors},
+             {"deleted_count", deleted.size()}}, __FILE__, __LINE__, __func__);
@@ -6084,41 +6177,3 @@ bool MapEditor::setSelectedEnabled(bool enabled)
-            if (!reg.hasCompleteSpawnManifest()) {
-                std::vector<MapSpawnManifestEntry> merged =
-                    reg.spawnManifestEntries();
-                const World* world = mimita::game::worldPtr();
-                if (world) {
-                    for (size_t i = 0; i < world->spawnPoints.size(); ++i) {
-                        const SpawnPoint& point = world->spawnPoints[i];
-                        const std::string id = spawnPointId(i);
-                        const std::string sourceId = point.stableId.empty()
-                            ? id : point.stableId;
-                        if (reg.findSpawnManifestEntry(sourceId, id))
-                            continue;
-                        MapSpawnManifestEntry entry;
-                        entry.id = id;
-                        entry.sourceNodeId = sourceId;
-                        entry.sourceNodeIndex = point.nodeIndex;
-                        entry.source = "map_glb";
-                        entry.enabled = true;
-                        entry.position = point.position;
-                        entry.yaw = glm::degrees(glm::eulerAngles(point.rotation).z);
-                        entry.tag = point.tag;
-                        merged.push_back(std::move(entry));
-                    }
-                }
-                reg.spawnManifestMutable() = std::move(merged);
-                reg.currentMutable().spawnManifestComplete = true;
-            }
-            MapSpawnManifestEntry* entry =
-                reg.findSpawnManifestEntryMutable(spawn->stableId, ref.id);
-            if (!entry) {
-                MapSpawnManifestEntry created;
-                created.id = ref.id;
-                created.sourceNodeId = spawn->stableId.empty()
-                    ? ref.id : spawn->stableId;
-                created.sourceNodeIndex = spawn->nodeIndex;
-                created.position = spawn->position;
-                created.yaw = glm::degrees(glm::eulerAngles(spawn->rotation).z);
-                created.tag = spawn->tag;
-                reg.spawnManifestMutable().push_back(created);
-                entry = &reg.spawnManifestMutable().back();
-            }
+            MapSpawnManifestEntry* entry = ensureEditorSpawnEntry(
+                reg, mimita::game::worldPtr(), spawn, ref.id,
+                [this](size_t i) { return spawnPointId(i); });
```

### docs/specs/entity-editor/entity-editor.md

```diff
diff --git a/docs/specs/entity-editor/entity-editor.md b/docs/specs/entity-editor/entity-editor.md
index 67b767183..87c6246bf 100644
--- a/docs/specs/entity-editor/entity-editor.md
+++ b/docs/specs/entity-editor/entity-editor.md
@@ -2417,0 +2418,17 @@ Existing `object_groups` own organizational folders. Folders may be empty, conta
+#### R-MAP-EDITOR-DELETE-03 — Effective deletion of inherited objects
+
+Delete applies to compatible authored objects in a mixed selection. Live actors
+remain untouched and are reported as skipped. A selection containing only live
+actors is rejected without creating an undo entry. Inherited GLB nodes receive
+a deleted, invisible, non-colliding override. Inherited spawn points receive a
+disabled entry in the complete per-world spawn manifest. Save and reload retain
+these changes; undo restores the previous effective geometry and spawn policy.
+The original GLB remains unchanged.
+
+Good evidence is a single delete transaction, an object-deleted event for each
+changed object, no actor mutation, and no collision or spawn selection for the
+deleted IDs after reload. A surviving collider or selected disabled spawn is a
+failure. Decision 2026-12-27, ctx-5eab745bb7b9, issue-4199383d09ad.
+Allow compatible deletion when a live actor is included because the editor
+can safely preserve the actor while applying the requested authored changes.
+
```

### docs/specs/world-projects/world-projects.md

```diff
diff --git a/docs/specs/world-projects/world-projects.md b/docs/specs/world-projects/world-projects.md
index 02d092eee..87f4154b0 100644
--- a/docs/specs/world-projects/world-projects.md
+++ b/docs/specs/world-projects/world-projects.md
@@ -707,0 +708,6 @@ collision owners both honor the override after save and reload.
+For a built-in GLB used by an open world project, these overrides belong to
+the project's working map and saved versions. Editing or deleting a node never
+rewrites the shared GLB or changes another project using it. Inherited spawn
+deletions are disabled project-local manifest entries. Decision 2026-12-27,
+issue-4199383d09ad, context ctx-5eab745bb7b9.
+
```

### docs/issues/bug/20261227-mixed-selection-prevents-effective-glb-deletion-issue-4199383d09ad.md

No prior text. Added the generated issue record.

```diff
@@ -0,0 +1,25 @@
+# issue-4199383d09ad: Mixed selection prevents effective GLB deletion
+
+## Human report (verbatim, immutable)
+
+> Can u amke it so  i can actuallt delete these  like in the game theyre goen game doesnt think  theyre there antmore and then idk 
+> if ur editing a .glb map that comes with the  game then its an override for that world project  project 
+
+
+## Attempt
+
+### 2026-12-27T05:29:08.539Z — codex-glb-delete
+
+Source: build (build-request-d016b3dd5b5f:requested)
+Hypothesis: Verify effective mixed GLB and spawn deletion
+Result: unknown
+Files: src/mapeditor/map-editor.cpp
+Build: build-request-d016b3dd5b5f generation=0
+Run: 
+Next: wait for build approval and publish
+
+## Agent suggestion
+
+### 2026-12-27T05:32:00.096Z — codex-glb-delete
+
+Implementation now skips live actors for mixed deletes, uses existing GLB tombstones and shared spawn manifest entry creation. Build request d016b3dd5b5f failed before compilation at disk preflight, 1739 MB free vs 2048 MB required. Postmortem .dev/build-timings/game-dll-20261227T052913094081Z-ed36c4.json. Resource evidence linked to issue-1198a47be544. Runtime collision, spawn and reload proof remain pending.
```

### docs/issues/README.md

Generated issue row at line 15.

```diff
+| issue-4199383d09ad | new | bug | normal | - | Live actor in a mixed selection blocks deletion of authored GLB and spawn overrides. | bug/20261227-mixed-selection-prevents-effective-glb-deletion-issue-4199383d09ad.md |
```
