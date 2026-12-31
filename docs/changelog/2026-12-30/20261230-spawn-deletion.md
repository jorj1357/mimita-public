# Delete inherited spawns from creations

## Task

Allow creators to remove default spawns and deleted GLB objects from the Map Editor.
Session spawn-delete. Issue issue-515f95e451e1. Rule R-MAP-EDITOR-DELETE-03.

# Decision record

- Problem and observed evidence: Delete disabled inherited spawns, leaving rows in Explorer. Loading an empty manifest also cleared its complete flag.
- Rejected alternative: Keeping disabled rows was rejected because deleted objects remain visible and an empty manifest could restore raw spawns.
- Chosen option: Remove inherited entries from the complete map-local manifest, hide deleted GLB rows, and retain completeness for an explicitly empty array.
- Why this option: It preserves shared GLB assets and keeps Enabled available for temporary disabling. See the Decision log in docs/specs/entity-editor/entity-editor.md.
- Falsifiable check: Delete both inherited spawns, save and reload, and inspect the manifest and Explorer. A restored row or raw spawn fallback fails the check.

## Evidence

- Build: generation 1714, attempt game-dll-20261230T054250716946Z-2beac0, 111.347 s. Postmortem .dev/build-timings/game-dll-20261230T054250716946Z-2beac0.json. The map-editor translation unit took 81.892 s.
- Runtime: run 20261230_054712, client journal logs/2026-12-30/20261230_054712/client-01/events.jsonl. A fork of tdm-luau emitted map-editor.object.deleted for both spawn_glb_spawn_blue and spawn_glb_spawn_orange. Its saved map contained complete=true and entries=[]. map-editor.reload.result reported success at revision 16.
- Server spawn selection after reload and human visual acceptance were not verified. The server source uses the complete manifest and excludes raw GLB points.
- The isolated run was stopped. The original tdm-luau project was preserved. Proof projects were created under the local WorldProjects directory.

## Review

docs/skills/spec-behavior-review-v1.md identified the deletion and manifest reload disagreement. Runtime proof covers editor deletion and reload. The coordination issue remains open for server and human acceptance.

## Changed files

| File | Lines and change |
|---|---|
| `src/mapeditor/map-editor.cpp` | 1174–1175, 4227–4229, 4592–4598, 5574, 5615–5616. Delete entries and exclude deleted objects from Explorer and selection. |
| `src/gamemode/map-config.cpp` | 1368–1371. Preserve an explicitly empty complete manifest. |
| `docs/specs/entity-editor/entity-editor.md` | 2423–2428, 2438–2444. Record deletion semantics and decision. |
| `docs/issues/bug/20261230-inherited-spawns-remain-after-deletion-issue-515f95e451e1.md` | New generated issue, line 1 onward. No prior text. |
| `docs/changelog/2026-12-30/20261230-spawn-deletion.md` | New record, line 1 onward. No prior text. |

The unified diff below quotes the exact before and after lines. Hunk headers give old and new line numbers. This changelog and the generated issue record had no prior text.

```diff
diff --git a/docs/specs/entity-editor/entity-editor.md b/docs/specs/entity-editor/entity-editor.md
index 87c6246bf..d031581c2 100644
--- a/docs/specs/entity-editor/entity-editor.md
+++ b/docs/specs/entity-editor/entity-editor.md
@@ -2420,9 +2420,12 @@ Existing `object_groups` own organizational folders. Folders may be empty, conta
 Delete applies to compatible authored objects in a mixed selection. Live actors
 remain untouched and are reported as skipped. A selection containing only live
 actors is rejected without creating an undo entry. Inherited GLB nodes receive
-a deleted, invisible, non-colliding override. Inherited spawn points receive a
-disabled entry in the complete per-world spawn manifest. Save and reload retain
-these changes; undo restores the previous effective geometry and spawn policy.
+a deleted, invisible, non-colliding override and leave the Explorer. Deleting
+an inherited spawn removes its entry from the complete per-world spawn manifest
+and its Explorer row. An empty complete manifest stays complete on reload and
+never restores raw GLB spawns. Disabled points remain editable and visible in
+Explorer until deleted. Save and reload retain these changes; undo restores the
+previous effective geometry and spawn policy.
 The original GLB remains unchanged.
 
 Good evidence is a single delete transaction, an object-deleted event for each
@@ -2432,6 +2435,13 @@ failure. Decision 2026-12-27, ctx-5eab745bb7b9, issue-4199383d09ad.
 Allow compatible deletion when a live actor is included because the editor
 can safely preserve the actor while applying the requested authored changes.
 
+Decision 2026-12-30, ctx-ef57e4a29b98. Creators must be able to remove all
+default spawns from a creation. Use absence in the complete map-local manifest
+as deletion, preserving the shared GLB and ordinary Enabled toggles. Retaining
+disabled entries for deletion leaves unwanted rows and allows accidental reuse.
+The falsifier is a deleted row or spawn returning after save/reload, including
+after deletion of the final inherited point.
+
 #### R-MAP-EDITOR-UNDO-02 — One operation, one undo transaction
 Every editable operation applies to all compatible selected objects and produces exactly one undo entry: rename, transform, material, UV, collision, visibility, enabled state, deletion, physical parenting, folder membership and spawn edits. Validation runs before mutation; failed operations leave map data, selection and world unchanged. Undo/redo restores authored map data, folder membership, selection when valid, and rebuilds geometry/collision once. Good events: one `map-editor.undo.applied`/redo record with transaction label and revision; selection preserved by stable id. Bad events: N selected objects create N undo entries, partial mutation on rejection, or undo loses selection/geometry.
 
diff --git a/src/gamemode/map-config.cpp b/src/gamemode/map-config.cpp
index 82e0588d3..c6357db0f 100644
--- a/src/gamemode/map-config.cpp
+++ b/src/gamemode/map-config.cpp
@@ -1365,7 +1365,10 @@ bool MapConfigRegistry::loadFromStream(const std::string& mapId,
                     next.spawnManifest.push_back(std::move(entry));
                 }
             }
-            if (next.spawnManifest.empty())
+            // An explicitly empty complete manifest means all inherited
+            // spawns were removed. Only malformed manifests need fallback.
+            if (!manifest.contains("entries") || !manifest["entries"].is_array() ||
+                (next.spawnManifest.empty() && !manifest["entries"].empty()))
                 next.spawnManifestComplete = false;
         }
 
diff --git a/src/mapeditor/map-editor.cpp b/src/mapeditor/map-editor.cpp
index 1bc95427c..6ee9a2257 100644
--- a/src/mapeditor/map-editor.cpp
+++ b/src/mapeditor/map-editor.cpp
@@ -1171,6 +1171,8 @@ bool MapEditor::editorObjectRefAvailable(const EditorObjectRef& ref) const
     case EditorObjectKind::PayloadCartOrigin:
         return config.payload.hasCartOrigin;
     case EditorObjectKind::MapGLBObject:
+        if (const auto* override = registry.findGLBObjectOverride(ref.id))
+            if (override->deleted) return false;
         return mapObjectFor(ref) != nullptr;
     case EditorObjectKind::ChunkPart:
         return chunkPartFor(ref) != nullptr;
@@ -4222,8 +4224,9 @@ void MapEditor::deleteSelection()
             MapSpawnManifestEntry* entry = ensureEditorSpawnEntry(
                 reg, mimita::game::worldPtr(), spawn, ref.id,
                 [this](size_t i) { return spawnPointId(i); });
-            entry->enabled = false;
-            entry->orphaned = false;
+            auto& entries = reg.spawnManifestMutable();
+            const size_t index = static_cast<size_t>(entry - entries.data());
+            entries.erase(entries.begin() + index);
             reg.markChanged();
             deleted.push_back({"spawnpoint", ref.id, "", 0, 0, 0});
         } else if (ref.kind == EditorObjectKind::MapGLBObject) {
@@ -4586,8 +4589,13 @@ const SpawnPoint* MapEditor::spawnPointFor(const EditorObjectRef& ref,
     if (!world) return nullptr;
     for (size_t i = 0; i < world->spawnPoints.size(); ++i) {
         if (spawnPointId(i) != ref.id) continue;
+        const SpawnPoint& spawn = world->spawnPoints[i];
+        const auto& registry = MapConfigRegistry::instance();
+        if (registry.hasCompleteSpawnManifest() &&
+            !registry.findSpawnManifestEntry(spawn.stableId, ref.id))
+            return nullptr;
         if (outIndex) *outIndex = i;
-        return &world->spawnPoints[i];
+        return &spawn;
     }
     return nullptr;
 }
@@ -5563,6 +5571,7 @@ void MapEditor::buildEditorObjectsUncached(std::vector<EditorObjectRef>& out) co
             const MapGLBObjectOverride* override =
                 MapConfigRegistry::instance().findGLBObjectOverride(object.id);
             const bool deleted = override && override->deleted;
+            if (deleted) continue;
             const bool hidden = (override && !override->visible) || object.hidden;
             const std::string state = std::string(deleted ? " deleted" : "") +
                 (hidden ? " hidden" : "") + (deleted ? " disabled" : "");
@@ -5603,6 +5612,8 @@ void MapEditor::buildEditorObjectsUncached(std::vector<EditorObjectRef>& out) co
             const MapSpawnManifestEntry* manifestEntry =
                 MapConfigRegistry::instance().findSpawnManifestEntry(
                     spawn.stableId, id);
+            if (MapConfigRegistry::instance().hasCompleteSpawnManifest() &&
+                !manifestEntry) continue;
             const bool spawnEnabled = !manifestEntry ||
                 (manifestEntry->enabled && !manifestEntry->orphaned);
             const std::string haystack = id + " " + spawn.tag +

```
