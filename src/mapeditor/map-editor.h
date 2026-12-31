// 2026-10-23
/* purpose
* own the in-game map editor mode, selection, clipboard, and undo/redo history
* expose editor input, world overlay rendering, HUD rendering, and terminal commands
* this file DOES NOT own authored map data, world geometry, or gameplay simulation
*/
// 2026-11-28T21:45Z M1 build revision: force the animation editor shell into a
// fresh whole-game revision after generation 835 no-op'd without compiling it.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "gamemode/map-config.h"
#include "combat/attack-definition.h"
#include "gui/ui-system.h"
#include "gui/ui-text-input.h"

struct GLFWwindow;
class Camera;
class Player;
struct MapGLBObject;
struct SpawnPoint;
struct AnimClip;

enum class EditorObjectKind {
    Entity,
    Block,
    Vehicle,
    BombSite,
    PayloadRoutePoint,
    PayloadCartOrigin,
    MapGLBObject,
    ChunkPart,
    ChunkConnector,
    ChunkSpawn,
    Chunk,
    GenerationZone,
    GoalVolume,
    Attachment,
    Rope,
    Actor,
    // Slice 8 persisted authored actor placement (distinct from read-only live Actor).
    AuthoredActor,
    // Organizational folder (MapObjectGroup type=folder). Never a world object.
    Folder,
    // Inherited GLB/map-local spawn point exposed through the shared Explorer.
    SpawnPoint
};

enum class MapEditorTool {
    Select = 1,
    Move = 2,
    Scale = 3,
    Rotate = 4
};

struct EditorObjectRef {
    EditorObjectKind kind = EditorObjectKind::Entity;
    std::string id;
    // Transient Explorer presentation fields; selection identity stays kind+id.
    int indent = 0;

    bool operator==(const EditorObjectRef& other) const {
        return kind == other.kind && id == other.id;
    }
};

struct MapEditorWorldObjectView {
    char id[128] = {};
    char name[256] = {};
    int nodeIndex = -1;
    unsigned int vertexCount = 0;
    float basePosition[3] = {0.0f, 0.0f, 0.0f};
    float boundsMin[3] = {0.0f, 0.0f, 0.0f};
    float boundsMax[3] = {0.0f, 0.0f, 0.0f};
};

class MapEditor {
public:
    static MapEditor& instance();
    ~MapEditor();

    bool active() const { return mActive; }
    bool freezeWorld() const { return mFreezeWorld; }
    bool wantsCursorCaptured() const { return mLooking; }
    bool setActive(bool enabled);
    void toggle();
    void setFreezeWorld(bool freeze);

    void updateInput(GLFWwindow* window, float dt);
    void tick(float dt);
    bool handleChar(unsigned int codepoint);
    bool handleTextKey(int key, int mods, int action);
    bool wantsTextInput() const;
    float cameraSpeedMultiplier() const;
    void setCameraSpeedMultiplier(float multiplier);
    // R-MAP-EDITOR-VIEW-01: align the editor camera to a named view preset and
    // record map-editor.view.changed.
    bool setViewPreset(const std::string& preset);
    void handleScroll(double yOffset);
    void setSnapEnabled(bool enabled);
    void setSnapIncrement(float meters);
    void setGridVisible(bool visible);
    bool snapEnabled() const { return mGridSnap; }
    float snapIncrement() const { return mSnapGrid; }
    bool gridVisible() const { return mGridVisible; }
    // Main Map Editor transform tool. The animation editor keeps its own
    // mGizmoMode so its focused 1-4 controls cannot change the world tool.
    void setMapTool(int mode);
    int mapTool() const { return static_cast<int>(mMapTool); }
    const char* mapToolName() const;
    void setSurfaceSnapEnabled(bool enabled);
    void setVertexSnapEnabled(bool enabled);
    void setScaleSnapEnabled(bool enabled);
    void setAngleSnapEnabled(bool enabled);
    void setScaleSnapIncrement(float meters);
    void setAngleSnapDegrees(float degrees);
    bool surfaceSnapEnabled() const { return mSurfaceSnap; }
    bool vertexSnapEnabled() const { return mVertexSnap; }
    bool scaleSnapEnabled() const { return mScaleSnap; }
    bool angleSnapEnabled() const { return mAngleSnap; }
    float scaleSnapIncrement() const { return mScaleSnapGrid; }
    float angleSnapDegrees() const { return mAngleSnapDegrees; }
    std::string mapToolState() const;
    bool setMapMode(const std::string& mode);
    std::string mapMode() const;

    // Animation mode shell (M1). The panel lists the selected actor's clips,
    // drives play/loop/stop/scrub, and selects the editor gizmo key (1-4).
    bool setAnimationOpen(bool open);
    bool animationOpen() const { return mAnimationOpen; }

    // Per-map environment authoring panel (skybox, fog, rain, ambient,
    // day/night). Mutates the active map document; the runtime resolves it.
    bool setEnvironmentOpen(bool open);
    bool environmentOpen() const { return mEnvironmentOpen; }
    // Shared mutation surface used by the panel and terminal commands.
    // Returns false and sets error for an unknown field or value.
    bool environmentSetField(const std::string& field,
                             const std::vector<std::string>& values,
                             std::string& error);
    bool environmentReset(std::string& error);
    void renderEnvironmentPanel(GLFWwindow* window, const UIRect& rect);    // Target actor for the editor. Local player is the default; the avatar
    // editor's live preview player is the visible authoring target.
    bool setAnimationTargetPreview(bool preview);
    bool animationTargetIsPreview() const { return mAnimationTargetPreview; }
    void setEditorGizmoMode(int mode);
    int editorGizmoMode() const { return static_cast<int>(mGizmoMode); }

    // Stable animation command surface shared by the panel and terminal
    // commands so both paths emit editor.anim.play/stop/scrub.
    bool animationPlay(const std::string& clip, bool loop = true);
    bool animationStop();
    bool animationScrub(int tick);
    bool animationPause();
    bool animationResume();
    bool animationSetSpeed(float speed);
    bool animationStep(int ticks);
    bool animationToggleAutoKey();
    bool animationAutoKey() const;
    bool animationPaused() const;
    float animationTransportSpeed() const;
    const std::string& animationClip() const { return mAnimationClip; }

    // M2/M3 edit surface shared by the panel and terminal commands.
    bool animationSelectPart(const std::string& part);
    bool animationNextPart(int direction = 1);
    bool animationKeyPart();
    bool animationDenseKeys();
    bool animationNudge(const std::string& channel, const std::string& axisValue,
                        float delta);
    bool animationSave();
    bool animationReload();
    bool animationUndo();
    bool animationRedo();
    std::string animationPart() const;
    // R-ANIM-EDITOR-TIMELINE-01: named timeline markers and per-key selection.
    bool animationAddMarker(const std::string& name, int tick = -1);
    bool animationDeleteMarker(const std::string& name);
    bool animationRenameMarker(const std::string& oldName,
                               const std::string& newName);
    bool animationMoveMarker(const std::string& name, int tick);
    bool animationSelectKey(int tick);
    bool animationDeleteKey(int tick = -1);
    bool animationMoveKey(int fromTick, int toTick);
    bool animationSetKeyInterp(const std::string& interpName,
                               int tick = -1);
    // R-ANIM-EDITOR-CLIP-01: create a standalone authored clip for the
    // current animation target avatar and assign a clip to the selected
    // authored actor's NpcPreset animation field.
    bool animationNewClip(const std::string& clip, int durationTicks = 60,
                          bool loop = true);
    bool animationAssignClip(const std::string& clip = {});

    // Attack timeline draft (phases + active sphere tracks) owned by the
    // animation editor. Client-side authoring only; no damage runs here.
    bool attackEditorSelect(const std::string& id);
    const MimitaAttack::Definition& attackDraft() const { return mAttackDraft; }
    const std::string& attackId() const { return mAttackDraft.id; }
    bool attackEditorActive() const { return mAttackLoaded; }
    bool attackSetPhase(const std::string& phase, int ticks);
    bool attackAddSphere(const std::string& id);
    bool attackRemoveSphere(const std::string& id);
    bool attackSetSphereCenter(const std::string& id, const glm::vec3& center);
    bool attackSetSphereRadius(const std::string& id, float radius);
    bool attackSetSphereWindow(const std::string& id, int start, int end);
    bool attackSave();
    bool attackReload();
    std::string attackStatus() const { return mAttackStatus; }

    void focusSelection();
    void renderWorld(Camera& camera);
    void renderUI(GLFWwindow* window);
    bool handleKey(int key, int mods, int action);
    void handleEscape();

    void notify(const std::string& message);
    const std::string& statusMessage() const { return mStatus; }
    const std::string& lastAction() const { return mLastAction; }

    bool save(bool writeBackup = true);
    bool autosave();
    bool reload();
    bool playTest(bool publicHost = false);
    bool returnFromPlayTest(bool reactivateEditor = true);
    bool playtestActive() const { return mPlaytest.valid; }
    void flushCollisionNow();
    void rebuildGeometry();
    void rebuildAuthoredRenderGeometry();
    void undoEdit() { undo(); }
    void redoEdit() { redo(); }
    void copyEdit() { copySelection(); }
    void pasteEdit() { pasteClipboard(); }
    void cutEdit() { cutSelection(); }
    void duplicateEdit() { duplicateSelection(); }
    void deleteEdit() { deleteSelection(); }
    void selectAllEdit();

    std::string mapId() const;
    size_t selectionCount() const { return mSelection.size(); }
    const std::vector<EditorObjectRef>& selection() const { return mSelection; }
    bool dirty() const;

    // R-MAP-EDITOR-OBJECT-01: one canonical path resolver shared by GUI,
    // terminal and Luau. Paths are world[/folder:<id>...]/<kind>:<id>.
    std::string objectPath(const EditorObjectRef& ref) const;
    bool resolveObjectPath(const std::string& pathOrId, EditorObjectRef& out,
                           std::string& error) const;
    bool copyObjectPath(const EditorObjectRef& ref);
    bool inspectObject(const std::string& pathOrId, std::string& report) const;
    std::vector<EditorObjectRef> enumerateObjects() const {
        std::vector<EditorObjectRef> objects;
        collectEditorObjects(objects);
        return objects;
    }
    bool renameObject(const std::string& pathOrId, const std::string& name,
                      std::string& error);

    // Organizational folder operations. Folder membership never changes world
    // transforms or MapAttachment physical parenting.
    std::string createFolder(const std::string& name = "Folder",
                             const std::string& parentFolderId = {},
                             std::string* error = nullptr);
    bool moveObjectToFolder(const EditorObjectRef& ref,
                            const std::string& folderId, std::string& error);
    bool moveObjectToFolder(const std::string& pathOrId,
                            const std::string& folderId, std::string& error);
    bool moveFolder(const std::string& folderId,
                    const std::string& parentFolderId, std::string& error);
    bool deleteFolder(const std::string& folderId, std::string& error);
    std::string folderIdForMember(const EditorObjectRef& ref) const;
    // Slice 2 / issue-d73c3dfb4d78: shared selection query for overlay
    // presentation and durable project-explorer state kept on the resident
    // editor instance across generation swaps.
    bool isEditorObjectSelected(EditorObjectKind kind,
                                const std::string& id) const;
    bool explorerSectionOpen(const std::string& key) const;
    void setExplorerSectionOpen(const std::string& key, bool open);
    const std::string& explorerProjectId() const { return mExplorerProjectId; }
    void setExplorerProjectId(const std::string& id) {
        mExplorerProjectId = id;
    }
    void clearExplorerExpanded() { mExplorerExpanded.clear(); }

    // Host-side adapters used by the reloadable map-editor module. They do not
    // call back into module code.
    bool modulePrimarySelection(char* id, unsigned int idCapacity, int* kind,
                                glm::vec3& position) const;
    bool moduleApplyPrimaryPosition(const glm::vec3& position);
    void moduleClearSelection() { clearSelection(); }
    unsigned int moduleSelectionCount() const {
        return static_cast<unsigned int>(mSelection.size());
    }
    bool moduleSelectionAt(unsigned int index, int* kind, char* id,
                           unsigned int idCapacity) const;
    bool moduleSetSelection(const std::vector<EditorObjectRef>& refs);
    unsigned int moduleWorldObjectCount() const;
    bool moduleWorldObjectAt(unsigned int index,
                             MapEditorWorldObjectView& out) const;
    bool moduleMapBounds(glm::vec3& outMin, glm::vec3& outMax) const;

    // Commands that intentionally mutate authored map data through the editor,
    // so they share selection, history, and geometry rebuild behavior.
    std::string addEntity(const std::string& type, const std::string& id = {});
    std::string addBlock(const std::string& id = {},
                         const std::string& shape = "box");
    // R-EDITOR-AGENT-03: shared ID-based authored block creation for external
    // agent/command callers and the editor, with one undo entry per call.
    std::string createAuthoredBlock(const std::string& id,
                                    const std::string& shape,
                                    const glm::vec3& position,
                                    const glm::vec3& size,
                                    bool anchored, float density,
                                    const std::string& name,
                                    const glm::vec4& color,
                                    std::string& error);
    // R-EDITOR-AGENT-03: shared ID-based rope creation with validation and one
    // undo entry; persisted in the authored map document.
    std::string createAuthoredConstraint(const AuthoredConstraint& constraint,
                                         std::string& error);
    bool updateAuthoredConstraint(const AuthoredConstraint& constraint,
                                  std::string& error);
    bool deleteAuthoredConstraint(const std::string& id, std::string& error);
    std::string createAuthoredRope(const AuthoredConstraint& rope,
                                   std::string& error)
    {
        return createAuthoredConstraint(rope, error);
    }
    // R-MAP-EDITOR-SELECTION-01: group selected objects into a durable Model,
    // expand member clicks to the whole Model, and choose its PrimaryPart.
    std::string groupSelection(const std::string& type = "model",
                               const std::string& name = "");
    bool setPrimaryPart(const std::string& memberId);
    void selectModelById(const std::string& groupId);
    std::string addPlayerSpawn(const std::string& tag = "player_spawn");
    std::string addMonsterVolume(const std::string& monsterPool = "default");
    // Slice 8: place a persisted authored actor record referencing a map-local
    // NpcPreset (or empty for the default role) at the editor camera target.
    std::string addAuthoredActor(const std::string& presetId = {});
    // R-MAP-EDITOR-AUTHORED-ACTOR-01: spawn a full editable authoring model
    // (actor + six limbs + ActorObject) in front of the camera, reusing the
    // shared MapAttachment hierarchy and existing avatar/preset owners.
    std::string spawnActorModel(const std::string& avatar = {},
                                const std::string& presetId = {});
    // R-MAP-EDITOR-AUTHORED-ACTOR-01 primitive-part actor MVP: place one
    // complete editable actor hierarchy built from primitive ActorParts.
    std::string spawnPrimitiveActorModel(const std::string& requestedId = {});
    bool setSelectedActorChildField(const std::string& field,
                                    const std::string& value);
    std::string addActorChildForSelected(const std::string& type);
    bool selectActorModelChild(const std::string& selector);
    // R-MAP-EDITOR-AUTHORED-ACTOR-01: bind actual GLB mesh nodes to stable
    // ActorPart children (arbitrary count, nested) using the loaded preview
    // player's node/rest/mesh data. Returns number of created/upgraded parts.
    int bindActorModelParts(const std::string& actorId = {},
                            bool autoBind = false);
    bool isActorModelSelection() const;
    // Viewport pick probe shared with the normal cursor picker: casts a ray
    // from the editor camera to the target bound part's posed collider center
    // and verifies the picked Explorer identity matches that part ID.
    bool probeActorPartPick(const std::string& actorId = {},
                            const std::string& partSelector = {});
    // R-MAP-EDITOR-AUTHORED-ACTOR-01: edit the selected authored actor's reusable
    // preset/behavior/avatar reference or enabled state. Invalid references are
    // rejected; changes persist in the project map document with undo.
    bool setSelectedAuthoredActorField(const std::string& field,
                                       const std::string& value);
    bool cycleSelectedAuthoredActorField(const std::string& field);
    std::string addChunk(const std::string& id = {});
    std::string addChunkWithFootprint(const std::string& id,
                                      const glm::vec3& footprint);
    std::string addChunkPart(const std::string& kind = "box");
    bool addConnector(const std::string& side = "east");
    std::string addChunkSpawn(const std::string& allowedActors = "any");
    void previewConnections();
    std::string previewConnectionsReport() const;
    void openContextMenu(const EditorObjectRef& target);
    void openWorldContextMenu();
    std::string createAttachment();
    // R-MAP-EDITOR-OBJECT-01: shared typed child creation/parenting and rope
    // authoring used by GUI, commands, Luau and external agent requests.
    std::string createAuthoredChild(const std::string& parentKind,
                                    const std::string& parentId,
                                    const std::string& type,
                                    const std::string& requestedId,
                                    const glm::vec3& localPosition,
                                    const std::string& value,
                                    std::string& error);
    bool reparentAuthoredChild(const std::string& id,
                               const std::string& parentKind,
                               const std::string& parentId,
                               std::string& error);
    bool unparentAuthoredChild(const std::string& id, std::string& error);
    bool setAuthoredChildTransform(const std::string& id,
                                   const glm::vec3& localPosition,
                                   const glm::vec3& localRotation,
                                   const glm::vec3& localScale,
                                   std::string& error);
    bool setConstraintEndpoints(const std::string& id, const std::string& from,
                                const std::string& to, std::string& error);
    bool setRopeEndpoints(const std::string& id, const std::string& from,
                          const std::string& to, float length,
                          std::string& error);
    bool setSimulationPaused(bool paused);
    bool simulationPaused() const;
    bool setBlockMaterialProperty(const std::string& id, const std::string& field,
                                  float value, std::string& error);
    bool setAttachmentAnchored(bool anchored);
    bool removeAttachmentForSelection();
    bool setSelectedAttachmentProperties(float mass, float density,
                                         float strength);
    void beginRenameSelection();
    bool setSelectedName(const std::string& name);
    std::string addVehicle(const std::string& templateId = "car_sedan",
                           const std::string& id = {});
    bool spawnSelectedVehicle();
    bool editSelectedVehicleWheel(int wheelIndex, const std::string& field,
                                  const glm::vec3& hub);
    bool editSelectedVehicleWheel(int wheelIndex, const std::string& field,
                                  float value);
    std::string addBombSite(const std::string& id = {}, float radius = 4.0f);
    void setSelectedBombSiteRadius(float radius);
    // Vehicle Arena goal volume authoring (team/center/halfExtents/facing/enabled).
    std::string addGoalVolume(const std::string& team = "blue",
                              const std::string& id = {});
    bool setGoalField(const std::string& id, const std::string& field,
                      const std::vector<std::string>& values,
                      std::string& error);
    std::string addRoutePoint(const std::string& id = {});
    void addCartOrigin();
    bool previewChunk(const std::string& chunkId);
    bool setSelectedChunkPartMaterial(const std::string& material);
    bool setSelectedCollision(bool enabled);
    bool setSelectedAnchored(bool anchored);
    bool setSelectedEnabled(bool enabled);
    bool setSelectedVisible(bool visible);
    bool setSelectedSurfaceColor(const glm::vec4& color);
    // Shape authoring: profile/cylinder/cone/sphere/wedge primitives.
    bool setSelectedBlockShape(const std::string& shape);
    bool setSelectedBlockProfile(const std::vector<glm::vec2>& points);
    bool setSelectedBlockShapeParam(const std::string& name, float value);

    // R-MAP-EDITOR-BOOLEAN-01: preview/apply/cancel authored Boolean parts.
    // Preview replaces the two operands in the render tail only; the map
    // document, revision, undo history and collision mesh stay unchanged.
    bool booleanPreview(const std::string& operation,
                        const std::string& baseId,
                        const std::string& operandId,
                        std::string& error);
    bool booleanApply(std::string& appliedId, std::string& error);
    bool booleanCancel();
    bool booleanPreviewActive() const { return mBooleanPreviewValid; }
    bool setSelectedOpacity(float opacity);
    void openMaterialPicker();
    bool applyMaterialPicker(const std::string& value);
    bool setSelectedChunkPartUvScale(float u, float v);
    bool setSelectedSize(const glm::vec3& size);
    bool setSelectedRotation(const glm::vec3& rotation);
    bool setSelectedScale(const glm::vec3& scale);
    bool setSelectedChunkConnectorField(const std::string& field,
                                        const std::string& value);
    bool setGenerationZoneOrigin(const std::string& zoneId,
                                 const glm::vec3& origin);
    bool setGenerationZoneCellSize(const std::string& zoneId,
                                   const glm::vec3& cellSize);
    bool setGenerationZoneStreamRadius(const std::string& zoneId,
                                      const glm::ivec3& radius);
    bool setGenerationZoneRepeatAxes(const std::string& zoneId,
                                     const glm::ivec3& repeatAxes);
    bool setSelectedRouteCheckpoint(bool checkpoint);
    bool setSelectedRouteFinal(bool final);
    bool setSelectedRouteEnabled(bool enabled);
    bool setSelectedRouteRadius(float radius);
    bool setSelectedRouteTimeBonus(float seconds);
    bool setSelectedRouteWaitTicks(int ticks);
    bool moveSelectedRoute(int direction);
    std::string validatePayloadRoute() const;
    bool cartOriginToRouteStart();
    bool routeStartToCartOrigin();
    void nudgeSelection(const glm::vec3& delta);
    bool selectObject(const std::string& id);
    bool selectObjectChild(const std::string& id);
    bool selectKind(const std::string& kind);
    bool setSelectedPosition(const glm::vec3& position);

private:
    MapEditor() = default;

    struct ClipboardItem {
        EditorObjectKind kind = EditorObjectKind::Entity;
        std::string id;
        MapEntity entity;
        AuthoredBlock block;
        MapVehicleSpawn vehicle;
        PayloadRoutePoint route;
        ArenaGoalConfig goal;
        bool hasEntity = false;
        bool hasBlock = false;
        bool hasVehicle = false;
        bool hasRoute = false;
        bool hasGoal = false;
        glm::vec3 cartOrigin{0.0f};
        float cartYaw = 0.0f;
    };

    enum class DragMode {
        None,
        ObjectPlane,
        AxisX,
        AxisY,
        AxisZ,
        ScaleX,
        ScaleY,
        ScaleZ,
        Surface,
        ScaleNegX,
        ScaleNegY,
        ScaleNegZ,
        ScaleUniform,
        RotateX,
        RotateY,
        RotateZ
    };

    enum class GizmoMode {
        Select = 1,
        Move = 2,
        Scale = 3,
        Rotate = 4
    };

    // Resident-session layout marker (Slice 2). Bump this value whenever
    // MapEditor's data layout or a resident-owned nested state type changes so
    // a hot-swapped generation rejects an incompatible previous object instead
    // of misreading it.
    std::uint64_t mResidentSchema = 3;
    // Animation-editor controls remain on mGizmoMode. World manipulation uses
    // the independent shared tool state below.
    MapEditorTool mMapTool = MapEditorTool::Select;
    GizmoMode mGizmoMode = GizmoMode::Select;
    bool mAnimationOpen = false;
    bool mEnvironmentOpen = false;
    UITextInputState mEnvironmentSkyboxFolder;
    UIScrollState mEnvironmentScroll;
    double mLastEnvironmentUndoTime = 0.0;
    double mLastEnvironmentEventTime = 0.0;
    std::string mLastEnvironmentField;
    bool mEnvironmentFolderSynced = false;
    void beginEnvironmentEdit(const std::string& field);
    bool mAnimationPlaying = false;
    bool mAnimationLoop = true;
    bool mAnimationTargetPreview = false;
    std::string mAnimationClip;
    float mAnimationScrubTick = 0.0f;
    UIScrollState mAnimationScroll;
    UIScrollState mActorInspectorScroll;

    // Attack timeline draft for the animation editor. One document at a time;
    // client-side authoring only (no damage runs from this state).
    MimitaAttack::Definition mAttackDraft;
    bool mAttackLoaded = false;
    std::string mAttackStatus;

    // The editor target: local player by default, or the avatar editor's live
    // preview player (a visible actor) when preview targeting is enabled.
    Player* animationTargetPlayer() const;

    // AnimationEditState: clip override draft plus editor transport state.
    struct AnimationEditState;
    std::unique_ptr<AnimationEditState> mAnimationEdit;

    std::vector<std::string> animationClipIds() const;
    int animationClipDurationTicks(const std::string& clip) const;
    void playAnimationClip(const std::string& clip, bool loop);
    void stopAnimationClip();
    void scrubAnimationClip(int tick);
    void renderAnimationPanel(GLFWwindow* window, const UIRect& rect);

    const AnimClip* editingAnimationClip() const;
    std::vector<std::string> animationPartNames() const;
    std::string editingAnimationPart() const;
    int editingAnimationTick() const;
    void refreshAnimationDraft();
    void pushAnimationUndo();
    bool ensureAnimationKeyAtTick();
    void keyAnimationPart();
    void deleteAnimationKey();
    void nudgeAnimationChannel(int channel, int axis, float delta);
    void cycleAnimationInterp();
    void cycleAnimationPart();
    void undoAnimationEdit();
    void redoAnimationEdit();
    bool saveAnimationOverride();
    bool reloadAnimationOverride();
    bool beginAnimationGizmo();
    void updateAnimationGizmo();
    void endAnimationGizmo(bool commit);
    int animationGizmoAxisAtCursor() const;
    void renderAnimationEditSection(GLFWwindow* window, float x, float& y,
                                    float w);
    void renderProceduralSection(GLFWwindow* window, float x, float& y,
                                 float w);

    struct DragState {
        DragMode mode = DragMode::None;
        EditorObjectRef primary;
        glm::vec3 startPoint{0.0f};
        glm::vec3 startCenter{0.0f};
        glm::vec2 startMouse{0.0f};
        float startDistance = 0.0f;
        std::vector<EditorObjectRef> refs;
        std::vector<glm::vec3> originalPositions;
        std::vector<glm::vec3> originalSizes;
        std::vector<glm::vec3> originalRotations;
        std::vector<glm::quat> originalQuats;
        // Shared gizmo gesture state.
        glm::vec3 gizmoPivot{0.0f};
        glm::vec3 gizmoAxis{1.0f, 0.0f, 0.0f};
        glm::vec3 gizmoAxes[3]{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
        int gizmoHandle = -1;
        int axisSign = 1;
        bool hasAxisParam = false;
        float startAxisParam = 0.0f;
        bool uniformScale = false;
        bool symmetricScale = false;
        glm::vec2 rotateCenterScreen{0.0f};
        float rotateLastAngle = 0.0f;
        float rotateAccumulated = 0.0f;
        float lastRotationDegrees = 0.0f;
        glm::vec3 feedbackDelta{0.0f};
        bool feedbackLocal = false;
        float rotationScreenSign = 1.0f;
        bool hasSurfacePoint = false;
        glm::vec3 surfacePoint{0.0f};
        glm::vec3 surfaceNormal{0.0f, 0.0f, 1.0f};
        glm::vec3 surfaceGrabOffset{0.0f};
        bool hasSourceVertex = false;
        glm::vec3 sourceVertexOffset{0.0f};
        bool vertexTargetValid = false;
        glm::vec3 vertexTarget{0.0f};
        int previewUpdates = 0;
        MapObjectiveConfig pendingUndo;
        bool hasPendingUndo = false;
        bool moved = false;
    };

    struct ClickCandidate {
        bool active = false;
        EditorObjectRef ref;
        glm::vec2 pressScreen{0.0f};
        bool shift = false;
    };

    struct PlaytestSnapshot {
        bool valid = false;
        bool startedServer = false;
        std::string projectId;
        std::string workingPath;
        std::string baseMapPath;
        std::vector<EditorObjectRef> selection;
        glm::vec3 cameraPos{0.0f};
        glm::vec3 cameraFront{0.0f, 1.0f, 0.0f};
        glm::vec3 cameraUp{0.0f, 0.0f, 1.0f};
        float cameraYaw = -90.0f;
        float cameraPitch = 10.0f;
    };

    bool mActive = false;
    bool mFreezeWorld = true;
    bool mPrevFreecam = false;
    bool mPrevMouseLock = true;
    bool mLooking = false;
    bool mVertexSnap = true;
    bool mGridSnap = false;
    bool mSurfaceSnap = true;
    bool mScaleSnap = false;
    bool mAngleSnap = true;
    float mSnapGrid = 1.0f;
    float mScaleSnapGrid = 0.25f;
    float mAngleSnapDegrees = 15.0f;
    bool mGridVisible = false;
    int mHoverHandle = -1;
    bool mHoverHandleValid = false;
    bool mVertexTargetValid = false;
    glm::vec3 mVertexTarget{0.0f};
    bool mHasSourceVertex = false;
    glm::vec3 mSourceVertex{0.0f};
    std::string mCursorStateNameValue = "default";
    std::string mLastUiOwner;
    const char* mCursorStateName() const { return mCursorStateNameValue.c_str(); }
    double mMouseX = 0.0;
    double mMouseY = 0.0;
    bool mLeftPrev = false;
    bool mRightPrev = false;
    std::uint64_t mEscapeHandledFrame = 0;
    bool mHoverValid = false;
    EditorObjectRef mHover;
    int mHoverAxis = -1;
    std::string mStatus;
    std::string mLastAction;
    double mLastMessageTime = 0.0;

    std::vector<EditorObjectRef> mSelection;
    // Transient Boolean preview (never serialized, never part of undo until apply).
    bool mBooleanPreviewValid = false;
    std::string mBooleanPreviewOperation;
    std::string mBooleanPreviewBaseId;
    std::string mBooleanPreviewOperandId;
    AuthoredBlock mBooleanPreviewBlock;
    uint32_t mBooleanPreviewTriangles = 0;
    float mBooleanPreviewVolume = 0.0f;
    uint64_t mBooleanPreviewMeshHash = 0;
    double mBooleanPreviewElapsedMs = 0.0;
    std::vector<EditorObjectRef> mOutlinerObjects;
    // Revision-keyed Explorer row cache (issue-dc2a22c7ef0a performance slice).
    mutable std::vector<EditorObjectRef> mExplorerCache;
    mutable std::string mExplorerCacheFilter;
    mutable uint64_t mExplorerCacheRevision = 0;
    mutable uint64_t mExplorerCacheExpandVersion = 0;
    mutable size_t mExplorerCacheSpawnCount = 0;
    mutable uint64_t mExplorerCacheWorldStamp = 0;
    mutable bool mExplorerCacheValid = false;
    mutable uint64_t mExplorerExpandVersion = 0;
    mutable double mLastExplorerEnumerateLog = 0.0;
    mutable uint64_t mExplorerCacheHits = 0;
    mutable uint64_t mExplorerCacheMisses = 0;
    mutable double mExplorerEnumerateLogDurationSumMs = 0.0;
    mutable size_t mExplorerEnumerateLogMaxObjects = 0;
    // Outliner drag/drop state for folder organization.
    bool mOutlinerDragPending = false;
    bool mOutlinerDragging = false;
    EditorObjectRef mOutlinerDragRef;
    glm::vec2 mOutlinerDragStart{0.0f};
    std::string mOutlinerFilter;
    UIScrollState mOutlinerScroll;
    double mLastLayoutLogTime = 0.0;
    int mLastLayoutObjectCount = -1;
    UITextInputState mOutlinerSearch;
    bool mOutlinerSearchFocused = false;
    UITextInputState mPropertyName;
    UITextInputState mPropertyPosition[3];
    UITextInputState mPropertySize[3];
    UITextInputState mPropertyRotation[3];
    UITextInputState mPropertyScale[3];
    UITextInputState mPropertyMaterial;
    bool mMaterialPickerOpen = false;
    std::vector<std::string> mMaterialPickerLabels;
    std::vector<std::string> mMaterialPickerValues;
    int mMaterialPickerPage = 0;
    UITextInputState mPropertyUvScale[2];
    bool mPropertyOwnerValid = false;
    EditorObjectRef mPropertyOwner;
    bool mChunkPreviewValid = false;
    std::string mChunkPreviewChunkId;
    glm::vec3 mChunkPreviewOrigin{0.0f};
    uint64_t mChunkPreviewKey = 0;
    AuthoredChunk mChunkPreviewChunk;
    float mCameraSpeedMultiplier = -1.0f;
    bool mCollisionDirty = false;
    bool mGeometryDirty = false;
    double mLastEditTime = 0.0;
    double mLastAutosaveAttempt = 0.0;
    std::vector<ClipboardItem> mClipboard;
    std::vector<MapObjectiveConfig> mUndo;
    std::vector<MapObjectiveConfig> mRedo;
    std::vector<std::string> mUndoLabels;
    std::vector<std::string> mRedoLabels;
    std::vector<glm::vec3> mFramePositions;
    DragState mDrag;
    ClickCandidate mClick;
    bool mBoxSelecting = false;
    glm::vec2 mBoxStartScreen{0.0f};
    glm::vec2 mBoxEndScreen{0.0f};
    PlaytestSnapshot mPlaytest;
    bool mContextMenuOpen = false;
    bool mContextMenuRoot = false;
    glm::vec2 mContextMenuPos{0.0f};
    EditorObjectRef mContextMenuTarget;
    // Add Object submenu state: deferred hover timer counts client ticks.
    bool mAddObjectMenuOpen = false;
    int mAddObjectHoverTicks = 0;
    bool mAddObjectHoverActive = false;
    UITextInputState mAddObjectSearch;
    bool mAddObjectSearchFocused = false;
    std::string mAddObjectLastQuery;
    bool mAddObjectSuppressReopen = false;
    UIScrollState mAddObjectScroll;
    std::unordered_map<std::string, bool> mExpandedObjects;
    std::unordered_map<std::string, bool> mExpandedFolders;
    // Durable project-explorer state; transient script caches stay local to
    // the generation and repopulate on the next scan.
    std::string mExplorerProjectId;
    std::unordered_map<std::string, bool> mExplorerExpanded;
    bool mSimulationPaused = false;
    float mRopeDraftLength = 20.0f;
    std::string mRopeEndpointA;
    std::string mRopeEndpointB;
    glm::vec3 mSnapTarget{0.0f};
    bool mSnapTargetValid = false;
    int mOutlinerOffset = 0;
    EditorObjectRef mOutlinerAnchor;

    void collectEditorObjects(std::vector<EditorObjectRef>& out) const;
    void buildEditorObjectsUncached(std::vector<EditorObjectRef>& out) const;
    int outlinerRowAt(double screenX, double screenY) const;
    void reattachResidentPresentation();
    const MapObjectGroup* folderContaining(const EditorObjectRef& ref) const;
    bool folderContains(const MapObjectGroup& folder,
                        const EditorObjectRef& ref) const;
    bool folderWouldCycle(const std::string& folderId,
                          const std::string& newParentId) const;
    const SpawnPoint* spawnPointFor(const EditorObjectRef& ref,
                                    size_t* outIndex = nullptr) const;
    std::string spawnPointId(size_t index) const;
    bool applyNameToRef(const EditorObjectRef& ref, const std::string& name,
                        std::string& error);
    void pruneSelectionAfterHistory();
    void setFolderExpanded(const std::string& folderId, bool expanded);
    bool folderExpanded(const std::string& folderId) const;
    bool finishOutlinerDrag(const glm::vec2& cursor);
    void syncPropertyPositionFields();
    void commitActorFieldInput(const std::string& id);
    void applyPropertyPosition();
    void applyPropertySize();
    void applyPropertyRotation();
    void applyPropertyScale();
    void syncPropertyTransformFields();
    std::string objectName(const EditorObjectRef& ref) const;
    bool setObjectRotation(const EditorObjectRef& ref, const glm::vec3& rotation);
    bool setObjectScale(const EditorObjectRef& ref, const glm::vec3& scale);
    void updateBoxSelection();
    void finishBoxSelection();
    void syncChunkPropertyFields();
    void applyChunkMaterial();
    void applyChunkUvScale();

    void clearSelection();
    void selectOnly(const EditorObjectRef& ref);
    void toggleSelection(const EditorObjectRef& ref);
    bool isSelected(const EditorObjectRef& ref) const;
    bool editorObjectRefAvailable(const EditorObjectRef& ref) const;
    const MapEntity* entityFor(const EditorObjectRef& ref) const;
    const AuthoredBlock* blockFor(const EditorObjectRef& ref) const;
    const MapAttachment* attachmentFor(const EditorObjectRef& ref) const;
    const AuthoredConstraint* ropeFor(const EditorObjectRef& ref) const;
    const MapVehicleSpawn* vehicleFor(const EditorObjectRef& ref) const;
    const ArenaGoalConfig* goalFor(const EditorObjectRef& ref) const;
    const PayloadRoutePoint* routeFor(const EditorObjectRef& ref) const;
    MapGLBObject* mapObjectFor(const EditorObjectRef& ref) const;
    AuthoredChunk* chunkFor(const EditorObjectRef& ref) const;
    ChunkPart* chunkPartFor(const EditorObjectRef& ref) const;
    AuthoredChunkConnector* chunkConnectorFor(const EditorObjectRef& ref) const;
    ChunkSpawnPoint* chunkSpawnFor(const EditorObjectRef& ref) const;
    static bool splitChunkRef(const std::string& id, std::string& chunkId,
                              std::string& itemId);
    bool ensureChunkPreview(const std::string& chunkId);
    void refreshPreviewChunk();
    void installChunkPreview();
    void removeChunkPreview();

    glm::vec3 objectPosition(const EditorObjectRef& ref) const;
    glm::vec3 objectPositionLegacy(const EditorObjectRef& ref) const;
    void setObjectPosition(const EditorObjectRef& ref, const glm::vec3& position);
    glm::vec3 selectionCenter() const;
    bool selectionHasBlocksOrRoutes() const;
    bool selectionHasBlocks() const;
    bool selectionHasGLBObjects() const;
    void syncGLBOverridesFromWorld();
    void applyGLBOverridesToWorld();

    bool pickAtCursor(EditorObjectRef& out, float& outDistance) const;
    bool pickAtRay(glm::vec3 origin, glm::vec3 direction,
                   EditorObjectRef& out, float& outDistance) const;
    // R-MAP-EDITOR-SELECTION-01: every object under the cursor ordered by
    // distance, used by repeated-click cycling on overlapping objects.
    bool pickAllAtCursor(std::vector<EditorObjectRef>& outRefs,
                         std::vector<float>& outDistances) const;
    bool handleAtCursor(EditorObjectRef& out, int& axis) const;
    struct GizmoFrame {
        glm::vec3 pivot{0.0f};
        glm::vec3 axes[3]{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
        bool local = false;
    };
    GizmoFrame mapGizmoFrame() const;
    float mapGizmoLength(const glm::vec3& pivot) const;
    bool mapGizmoHandleAtCursor(int& handle) const;
    bool beginGizmoDrag(int handle, const glm::vec2& cursor, bool alternate);
    void updateGizmoDrag(const glm::vec2& cursor);
    bool rayEditorSurface(const glm::vec3& origin, const glm::vec3& direction,
                          glm::vec3& hitPoint, glm::vec3& hitNormal,
                          bool excludeSelected = true) const;
    glm::vec3 editorPlacementPosition(float fallbackDistance,
                                      const glm::vec3& halfExtent,
                                      bool* hitSurface = nullptr,
                                      glm::vec3* hitNormal = nullptr,
                                      glm::vec3* hitPoint = nullptr);

    static EditorObjectKind objectKindFromName(const std::string& kind);
    const MapObjectGroup* modelContaining(const EditorObjectRef& ref) const;
    std::vector<EditorObjectRef> modelMembers(const MapObjectGroup& group) const;
    void selectModelMembers(const MapObjectGroup& group, bool additive);
    bool findVertexSnap(const glm::vec3& sourceWorld,
                        const glm::vec2& cursorScreen,
                        glm::vec3& outTarget) const;
    void renderMapGizmo(Camera& camera, const GizmoFrame& frame, float length);
    void updateMapCursorState(GLFWwindow* window);
    bool rayFromCursor(glm::vec3& origin, glm::vec3& direction) const;
    bool rayAABB(glm::vec3 origin, glm::vec3 direction, const glm::vec3& mn,
                 const glm::vec3& mx, float& distance) const;
    bool raySphere(glm::vec3 origin, glm::vec3 direction, const glm::vec3& center,
                   float radius, float& distance) const;
    bool rayOBB(glm::vec3 origin, glm::vec3 direction, const glm::vec3& center,
                const glm::vec3& size, const glm::vec3& rotationEuler,
                float& distance) const;
    glm::vec3 applySnap(const glm::vec3& position);
    glm::vec3 nearestWorldVertex(const glm::vec3& nearPoint, float maxDistance) const;

    void beginDrag(const EditorObjectRef& primary, DragMode mode,
                   const glm::vec3& startPoint);
    void updateDrag();
    void endDrag(bool commit);
    void pushUndo(const std::string& label);
    void undo();
    void redo();

    void copySelection();
    void cutSelection();
    void pasteClipboard();
    void duplicateSelection();
    void deleteSelection();

    std::string describeRef(const EditorObjectRef& ref) const;
    std::string describeSelection() const;
    static std::string kindName(EditorObjectKind kind);
};
