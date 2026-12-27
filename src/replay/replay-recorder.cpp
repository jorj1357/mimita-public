#include "entities/player-geometry.h"
#include "replay.h"
#include "replay-io.h"
#include "replay/replay-capture.h"
#include "perf/perf.h"
#include "perf/perf-spike.h"

#include <cstdio>
#include <algorithm>
#include <fstream>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <glm/gtx/matrix_decompose.hpp>
#include <glm/gtx/quaternion.hpp>

#include "entities/player.h"
#include "debug/debug-log.h"

using json = nlohmann::json;

void captureReplayEffect(const ReplayEffectEvent& event)
{
    if (gReplayCaptureEnabled && gActiveReplayRecorder &&
        gActiveReplayRecorder->isRecording())
        gActiveReplayRecorder->recordEffectEvent(event);
}

void captureReplaySound(const ReplaySoundEvent& event)
{
    if (gReplayCaptureEnabled && gActiveReplayRecorder &&
        gActiveReplayRecorder->isRecording())
        gActiveReplayRecorder->recordSoundEvent(event);
}

void captureReplayKillfeed(const ReplayKillfeedEvent& event)
{
    if (gReplayCaptureEnabled && gActiveReplayRecorder &&
        gActiveReplayRecorder->isRecording())
        gActiveReplayRecorder->recordKillfeedEvent(event);
}

BodyPartArray captureReplayBodyParts(const Player& player)
{
    Perf::ScopedTimer _t("ReplayCaptureBodyParts");
    BodyPartArray result;

    const glm::vec3& rootPos = player.pos;
    const float rootYaw = player.yaw;

    for (const PhysicalBodyPart& part : player.geometry().physicalBody.parts) {
        MIMITA_PERF_SCOPE("Replay::CaptureBodyParts::Transform");
        if (result.count >= ReplayActorState::MAX_BODY_PARTS)
            break;

        // Convert name to enum ID without heap allocation
        uint8_t pid = partIdFromName(part.name.c_str());
        if (pid == 0xFF) continue;

        // Direct extraction from world transform — no glm::decompose needed.
        const glm::mat4& wt = part.worldTransform;

        // Compute local translation relative to root
        glm::vec3 worldPos(wt[3][0], wt[3][1], wt[3][2]);
        glm::vec3 localPos = worldPos - rootPos;

        // Rotate local position back by -rootYaw to get body-local coords
        float negYaw = -glm::radians(rootYaw);
        float cosA = glm::cos(negYaw);
        float sinA = glm::sin(negYaw);
        glm::vec3 bodyLocal(
            localPos.x * cosA - localPos.y * sinA,
            localPos.x * sinA + localPos.y * cosA,
            localPos.z
        );

        // Extract rotation quaternion from world transform's upper-left 3x3
        glm::quat worldRot;
        {
            MIMITA_PERF_SCOPE("Replay::CaptureBodyParts::Quaternion");
            glm::mat3 rotMat(wt);
            worldRot = glm::quat_cast(rotMat);
        }

        uint8_t parentPartId = 0xFF;
        glm::mat4 parentWorld = glm::translate(glm::mat4(1.0f), rootPos) *
            glm::rotate(glm::mat4(1.0f), glm::radians(rootYaw), glm::vec3(0, 0, 1));
        int parentNode = part.nodeIndex >= 0 && part.nodeIndex < (int)player.geometry().perfectPoseSkeleton.nodes.size()
            ? player.geometry().perfectPoseSkeleton.nodes[part.nodeIndex].parent : -1;
        while (parentNode >= 0 && parentNode < (int)player.geometry().perfectPoseSkeleton.nodes.size()) {
            const char* parentName = player.geometry().perfectPoseSkeleton.nodes[parentNode].name.c_str();
            uint8_t candidate = partIdFromName(parentName);
            if (candidate != 0xFF) {
                parentPartId = candidate;
                for (const PhysicalBodyPart& parentPart : player.geometry().physicalBody.parts)
                    if (partIdFromName(parentPart.name.c_str()) == candidate)
                        parentWorld = parentPart.worldTransform;
                break;
            }
            parentNode = player.geometry().perfectPoseSkeleton.nodes[parentNode].parent;
        }

        glm::mat4 localTransform = glm::inverse(parentWorld) * wt;
        glm::vec3 localScale(1.0f), skew(0.0f), localPosition(0.0f);
        glm::vec4 perspective(0.0f);
        glm::quat localRot(1.0f, 0.0f, 0.0f, 0.0f);
        glm::decompose(localTransform, localScale, localRot, localPosition, skew, perspective);

        // Enforce consistent quaternion hemisphere to prevent visual flipping.
        // glm::quat_cast can return q or -q (both represent the same rotation).
        // Near the 90°-X rest pose + large-Z animation configuration, the
        // extraction can alternate hemispheres across frames, causing the left
        // leg (or any part with a 90° rest rotation) to flip in exported MP4s.
        // Fix: use the local +Y axis (hip-to-knee for legs) as a reference and
        // negate the quaternion if it would rotate +Y to the wrong hemisphere.
        localRot = glm::normalize(localRot);
        {
            glm::vec3 refDir = localRot * glm::vec3(0.0f, 1.0f, 0.0f);
            if (refDir.y < 0.0f)
                localRot = -localRot;
        }

        ReplayBodyPartState& state = result.parts[result.count];
        state.partId = pid;
        state.parentPartId = parentPartId;
        state.position = localPosition;
        state.rotation = localRot;
        state.scale = localScale;
        result.count++;

        // Left/right leg diagnostic: log quaternion comparison every 60 ticks
        if ((pid == 4 || pid == 5) && gActiveReplayRecorder) {
            uint32_t curTick = gActiveReplayRecorder->currentTick();
            if (curTick % 60 == 0) {
                const char* legName = (pid == 4) ? "leftLeg" : "rightLeg";
                Debug::log(Debug::Category::Replay,
                    "[LEG DIAG] capture tick=%u part=%s worldRot=(%.4f %.4f %.4f %.4f) localRot=(%.4f %.4f %.4f %.4f) bodyLocal=(%.3f %.3f %.3f)\n",
                    curTick, legName,
                    worldRot.w, worldRot.x, worldRot.y, worldRot.z,
                    localRot.w, localRot.x, localRot.y, localRot.z,
                    bodyLocal.x, bodyLocal.y, bodyLocal.z);
            }
        }
    }

    return result;
}

// ============================================================
// ReplayRecorder
// ============================================================

void ReplayRecorder::beginRecording(float randomSeed, const char* mapName) {
    Debug::warn(Debug::Category::Replay,
        "[RECORD] beginRecording called: prevTick=%u prevSceneFrameCount=%u prevFrames=%zu map='%s'\n",
        mTick, mSceneFrameCount, mFrames.size(), mapName ? mapName : "(null)");
    std::lock_guard<std::mutex> lock(mRingMutex);
    mFrames.clear();
    mAssets.clear();
    mSoundEvents.clear();
    mKillfeedEvents.clear();
    mPendingEffects.clear();
    mSceneFrameWriteIndex = 0;
    mSceneFrameCount = 0;
    // Clear all frame slots (preserves vector capacity for reuse)
    for (uint32_t i = 0; i < REPLAY_RING_CAPACITY; ++i) {
        mSceneFrames[i].actors.clear();
        mSceneFrames[i].effects.clear();
        mSceneFrames[i].tick = 0;
        mSceneFrames[i].time = 0.0f;
    }
    mIdentityTable.clear();
    mPreviousCompactState.clear();
    mNpcAvatarCache.clear();
    mWorld = {};
    mLighting = {};
    mTick = 0;
    mEventTick = 0;
    mRecording = true;
    setActiveReplayRecorder(this);

    mHeader = {};
    std::memcpy(mHeader.magic, "MIRPLAY", 8);
    mHeader.version = 1;
    mHeader.tickRate = 60;
    mHeader.randomSeed = randomSeed;
    mHeader.timestamp = (uint64_t)std::chrono::system_clock::now().time_since_epoch().count();
    if (mapName) {
        std::strncpy(mHeader.mapName, mapName, sizeof(mHeader.mapName) - 1);
    }
    std::strncpy(mHeader.playerName, "player", sizeof(mHeader.playerName) - 1);

    printf("[REPLAY] Recording started  map=%s seed=%.1f\n",
           mHeader.mapName, mHeader.randomSeed);
    ReplayCapture::onRecordingBegin(*this, randomSeed, mapName);
    Debug::log(Debug::Category::Replay,
        "[REPLAY][PERF] compact recording enabled — identity strings cached, store-if-dirty active");
}

// ── Delta detection ──
uint32_t ReplayRecorder::computeDirtyMask(uint32_t actorId, const ReplayActorTickState& current) const
{
    auto it = mPreviousCompactState.find(actorId);
    if (it == mPreviousCompactState.end())
        return ReplayDirtyAll; // first time seen, everything is new

    const ReplayActorTickState& prev = it->second;
    uint32_t dirty = ReplayDirtyNone;

    // Position: use squared distance epsilon (0.001mm threshold)
    float posDist2 = glm::length2(current.position - prev.position);
    if (posDist2 > 1e-10f) dirty |= ReplayDirtyPosition;

    // Rotation: compare as quaternions (exact match for determinism)
    if (current.rotation.x != prev.rotation.x || current.rotation.y != prev.rotation.y ||
        current.rotation.z != prev.rotation.z) dirty |= ReplayDirtyRotation;

    // Velocity
    float velDist2 = glm::length2(current.velocity - prev.velocity);
    if (velDist2 > 1e-10f) dirty |= ReplayDirtyVelocity;

    // Health/ammo (integer comparison)
    if (current.health != prev.health || current.maxHealth != prev.maxHealth)
        dirty |= ReplayDirtyHealth;

    // Weapon state
    if (current.currentAmmo != prev.currentAmmo || current.reserveAmmo != prev.reserveAmmo)
        dirty |= ReplayDirtyWeapon;

    // Body pose: compare each part's position and rotation
    if (current.bodyPartCount != prev.bodyPartCount) {
        dirty |= ReplayDirtyPose;
    } else {
        for (uint8_t i = 0; i < current.bodyPartCount; ++i) {
            if (current.bodyParts[i].parentPartId != prev.bodyParts[i].parentPartId ||
                glm::length2(current.bodyParts[i].position - prev.bodyParts[i].position) > 1e-10f ||
                current.bodyParts[i].rotation.x != prev.bodyParts[i].rotation.x ||
                current.bodyParts[i].rotation.y != prev.bodyParts[i].rotation.y ||
                current.bodyParts[i].rotation.z != prev.bodyParts[i].rotation.z ||
                current.bodyParts[i].rotation.w != prev.bodyParts[i].rotation.w) {
                dirty |= ReplayDirtyPose;
                break;
            }
        }
    }

    // Flags
    if (current.dead != prev.dead || current.grounded != prev.grounded ||
        current.shooting != prev.shooting || current.reloading != prev.reloading ||
        current.sizeScale != prev.sizeScale)
        dirty |= ReplayDirtyFlags;

    return dirty;
}

// ── NPC avatar cache ──
const std::string& ReplayRecorder::getCachedNpcAvatar(uint32_t npcId, uint16_t epoch) const
{
    static const std::string kEmpty;
    uint64_t key = (uint64_t(npcId) << 16) | uint64_t(epoch);
    auto it = mNpcAvatarCache.find(key);
    return it != mNpcAvatarCache.end() ? it->second : kEmpty;
}

void ReplayRecorder::cacheNpcAvatar(uint32_t npcId, uint16_t epoch, const std::string& name)
{
    uint64_t key = (uint64_t(npcId) << 16) | uint64_t(epoch);
    mNpcAvatarCache[key] = name;
}

void ReplayRecorder::recordFrame(const InputFrame& frame) {
    if (!mRecording) return;
    MIMITA_PERF_SCOPE("Replay::RecordFrame::Store");
    std::lock_guard<std::mutex> lock(mRingMutex);

    ReplayFrame rf;
    rf.tick = mTick++;
    mEventTick = rf.tick;
    rf.inputs = frame;
    if (mMaxTicks > 0 && mFrames.size() >= mMaxTicks)
        mFrames.erase(mFrames.begin());
    mFrames.push_back(rf);
    mHeader.tickCount = (uint32_t)mFrames.size();
    ReplayCapture::onRecordingFrame(*this, rf.tick, frame);
}

void ReplayRecorder::recordSceneFrame(ReplaySceneFrame inputFrame)
{
    if (!mRecording) return;
    MIMITA_PERF_SCOPE("Replay::StoreFrame::Commit");
    std::lock_guard<std::mutex> lock(mRingMutex);

    // Merge pending effects directly into the frame (no extra copy)
    {
        MIMITA_PERF_SCOPE("Replay::StoreFrame::MergeEffects");
        inputFrame.effects.insert(inputFrame.effects.end(), mPendingEffects.begin(), mPendingEffects.end());
    }
    mPendingEffects.clear();

    // Move into circular buffer slot (reuses existing vector capacity)
    ReplaySceneFrame& slot = mSceneFrames[mSceneFrameWriteIndex];
    slot = std::move(inputFrame);
    mSceneFrameWriteIndex = (mSceneFrameWriteIndex + 1) % REPLAY_RING_CAPACITY;
    if (mSceneFrameCount < REPLAY_RING_CAPACITY)
        mSceneFrameCount++;
    mEventTick = mTick;
    ReplayCapture::onRecordingSceneFrame(*this, slot);
}

void ReplayRecorder::registerAsset(
    const std::string& id,
    const std::string& type,
    const std::string& path,
    const std::vector<ReplayMaterialReference>& materials,
    const std::string& shaderName,
    const std::string& source)
{
    ReplayCapture::onRegisterAsset(*this, id, type, path, materials, shaderName, source);
    for (ReplayAsset& asset : mAssets)
    {
        if (asset.id == id) {
            if (asset.path.empty()) asset.path = path;
            if (asset.materials.empty()) asset.materials = materials;
            if (asset.shaderName.empty()) asset.shaderName = shaderName;
            if (asset.source.empty()) asset.source = source;
            return;
        }
    }

    ReplayAsset asset;
    asset.id = id;
    asset.type = type;
    asset.path = path;
    asset.materials = materials;
    asset.shaderName = shaderName;
    asset.source = source;

    mAssets.push_back(asset);
}

void ReplayRecorder::setWorldMetadata(const ReplayWorldMetadata& world)
{
    std::lock_guard<std::mutex> lock(mRingMutex);
    mWorld = world;
    ReplayCapture::onSetWorldMetadata(*this, world);
}

void ReplayRecorder::setLighting(const ReplayLightingState& lighting)
{
    std::lock_guard<std::mutex> lock(mRingMutex);
    mLighting = lighting;
    ReplayCapture::onSetLighting(*this, lighting);
}

bool ReplayRecorder::exportToJSON(const std::string& path) const {
    json j;
    const std::string validationPath = generateReplayValidationPath(path);

    j["header"]["version"] = mHeader.version;
    j["header"]["tickCount"] = mHeader.tickCount;
    j["header"]["tickRate"] = mHeader.tickRate;
    j["header"]["randomSeed"] = mHeader.randomSeed;
    j["header"]["mapName"] = std::string(mHeader.mapName);
    j["header"]["timestamp"] = mHeader.timestamp;
    j["header"]["playerName"] = std::string(mHeader.playerName);
    j["header"]["sceneFrameCount"] = mSceneFrameCount;
    j["metadata"]["format"] = "mimita-cinematic-replay";
    j["metadata"]["sceneCaptureVersion"] = 2;
    j["metadata"]["coordinateSystem"] = "Z_UP";
    j["metadata"]["distanceUnit"] = "meters";
    j["metadata"]["timelineFps"] = mHeader.tickRate;
    j["validation"]["schemaVersion"] = 1;
    j["validation"]["path"] =
        std::filesystem::path(validationPath).filename().string();
    j["validation"]["channels"] = json::array({"transforms"});
    j["validation"]["thresholds"] = {
        {"positionMeters", 0.05f},
        {"rotationDegrees", 5.0f}
    };
    json assetsJson = json::array();

    for (const auto& asset : mAssets)
    {
        json a;

        a["id"] = asset.id;
        a["type"] = asset.type;
        a["path"] = asset.path;
        a["shader"] = asset.shaderName;
        a["source"] = asset.source;
        a["materials"] = json::array();
        for (const ReplayMaterialReference& material : asset.materials)
            a["materials"].push_back(materialJson(material));

        assetsJson.push_back(a);
    }

    j["assets"] = assetsJson;
    j["world"]["mapAssetId"] = mWorld.mapAssetId;
    j["world"]["mapPath"] = mWorld.mapPath;
    j["world"]["materials"] = json::array();
    for (const ReplayMaterialReference& material : mWorld.materials)
        j["world"]["materials"].push_back(materialJson(material));

    j["lighting"]["directionalLight"] = vec3Json(mLighting.directionalLight);
    j["lighting"]["ambientStrength"] = mLighting.ambientStrength;
    j["lighting"]["diffuseStrength"] = mLighting.diffuseStrength;
    j["lighting"]["edgeDarkness"] = mLighting.edgeDarkness;
    j["lighting"]["edgeWidth"] = mLighting.edgeWidth;
    j["lighting"]["aoDarkness"] = mLighting.aoDarkness;
    j["lighting"]["aoContrast"] = mLighting.aoContrast;
    j["lighting"]["textureContrast"] = mLighting.textureContrast;
    j["lighting"]["textureBrightness"] = mLighting.textureBrightness;

    j["soundEvents"] = json::array();
    j["killfeedEvents"] = json::array();
    j["events"] = json::array();
    json eventCounts = json::object();
    for (const ReplaySoundEvent& sound : mSoundEvents) {
        json soundJson = {
            {"type", "sound"},
            {"tick", sound.tick},
            {"spawnTick", sound.tick},
            {"soundPath", sound.soundPath},
            {"world", sound.world},
            {"position", vec3Json(sound.position)},
            {"volume", sound.volume},
            {"pitch", sound.pitch},
            {"maxDistance", sound.maxDistance}
        };
        j["soundEvents"].push_back(soundJson);
        j["events"].push_back(soundJson);
        eventCounts["sound"] = eventCounts.value("sound", 0) + 1;
    }
    for (const ReplayKillfeedEvent& kf : mKillfeedEvents) {
        json kfJson = {
            {"type", "killfeed"},
            {"eventId", kf.eventId},
            {"tick", kf.tick},
            {"killerId", kf.killerId},
            {"killerName", kf.killerName},
            {"victimId", kf.victimId},
            {"victimName", kf.victimName},
            {"weaponName", kf.weaponName}
        };
        j["killfeedEvents"].push_back(kfJson);
        j["events"].push_back(kfJson);
        eventCounts["killfeed"] = eventCounts.value("killfeed", 0) + 1;
    }
    for (uint32_t si = 0; si < mSceneFrameCount; ++si) {
        const ReplaySceneFrame& sceneFrame = sceneFrameAt(si);
        for (const ReplayEffectEvent& effect : sceneFrame.effects) {
            json event = effectJson(effect);
            event["tick"] = effect.spawnTick;
            j["events"].push_back(event);
            eventCounts[effect.type] = eventCounts.value(effect.type, 0) + 1;
            Debug::log(Debug::Category::Replay,
                "[REPLAY EFFECT] serialized type=%s tick=%d pos=(%.2f %.2f %.2f) scale=(%.2f %.2f %.2f) alpha=%.2f\n",
                effect.type.c_str(), effect.spawnTick,
                effect.position.x, effect.position.y, effect.position.z,
                effect.scale.x, effect.scale.y, effect.scale.z,
                effect.alpha);
        }
    }
    std::sort(j["events"].begin(), j["events"].end(), [](const json& a, const json& b) {
        return a.value("tick", a.value("spawnTick", 0)) <
               b.value("tick", b.value("spawnTick", 0));
    });
    j["eventCounts"] = eventCounts;

    json framesJson = json::array();
    for (const auto& rf : mFrames) {
        json f;
        f["tick"] = rf.tick;
        f["moveX"] = rf.inputs.moveX;
        f["moveY"] = rf.inputs.moveY;
        f["jump"] = rf.inputs.jump;
        f["jumpPressed"] = rf.inputs.jumpPressed;
        f["dashPressed"] = rf.inputs.dashPressed;
        f["groundReturnPressed"] = rf.inputs.groundReturnPressed;
        f["freezeHeld"] = rf.inputs.freezeHeld;
        f["movementPressed"] = rf.inputs.movementPressed;
        f["reloadPressed"] = rf.inputs.reloadPressed;
        f["lookYaw"] = rf.inputs.lookYaw;
        f["lookPitch"] = rf.inputs.lookPitch;
        framesJson.push_back(f);
    }
    j["frames"] = framesJson;

    json sceneFramesJson = json::array();

    for (uint32_t si = 0; si < mSceneFrameCount; ++si) {
        const auto& sf = sceneFrameAt(si);
        json f;
        f["tick"] = sf.tick;
        f["time"] = sf.time;

        f["camera"]["position"] = {
            sf.camera.position.x,
            sf.camera.position.y,
            sf.camera.position.z
        };

        f["camera"]["rotation"] = {
            sf.camera.rotation.x,
            sf.camera.rotation.y,
            sf.camera.rotation.z
        };

        f["camera"]["fov"] = sf.camera.fov;

        json actorsJson = json::array();

        for (const auto& actor : sf.actors) {
            json a;

            a["id"] = actor.id;
            a["name"] = actor.name;
            a["type"] = actor.type;
            a["modelPath"] = actor.modelPath;
            a["weaponModelPath"] = actor.weaponModelPath;
            a["outfitPath"] = actor.outfitPath;

            a["position"] = {
                actor.position.x,
                actor.position.y,
                actor.position.z
            };

            a["rotation"] = {
                actor.rotation.x,
                actor.rotation.y,
                actor.rotation.z
            };

            a["velocity"] = {
                actor.velocity.x,
                actor.velocity.y,
                actor.velocity.z
            };

            a["health"] = actor.health;
            a["maxHealth"] = actor.maxHealth;
            a["currentAmmo"] = actor.currentAmmo;
            a["reserveAmmo"] = actor.reserveAmmo;
            a["dead"] = actor.dead;
            a["weaponName"] = actor.weaponName;
            a["shooting"] = actor.shooting;
            a["reloading"] = actor.reloading;
            a["grounded"] = actor.grounded;
            a["bodyParts"] = json::object();
            for (int i = 0; i < actor.bodyPartCount; ++i) {
                const ReplayBodyPartState& part = actor.bodyParts[i];
                const char* partName = (part.partId < (uint8_t)ReplayBodyPartId::Count)
                    ? kReplayBodyPartNames[part.partId] : "unknown";
                a["bodyParts"][partName] = {
                    {"position", vec3Json(part.position)},
                    {"parentPartId", part.parentPartId},
                    {"rotation", {part.rotation.w, part.rotation.x, part.rotation.y, part.rotation.z}},
                    {"scale", vec3Json(part.scale)}
                };
            }

            actorsJson.push_back(a);
        }

        f["actors"] = actorsJson;
        f["effects"] = json::array();
        for (const ReplayEffectEvent& effect : sf.effects)
            f["effects"].push_back(effectJson(effect));
        sceneFramesJson.push_back(f);
    }

    j["sceneFrames"] = sceneFramesJson;
    ReplayCapture::onExportJson(*this, j);

    std::error_code ec;
    const std::filesystem::path outputPath(path);
    if (outputPath.has_parent_path())
        std::filesystem::create_directories(outputPath.parent_path(), ec);
    if (ec) {
        printf("[REPLAY] Failed to create export directory for %s: %s\n",
               path.c_str(), ec.message().c_str());
        return false;
    }

    std::ofstream file(outputPath);
    if (!file.is_open()) {
        printf("[REPLAY] Failed to write %s\n", path.c_str());
        return false;
    }
    file << j.dump(2);
    file.close();
    if (!file) {
        printf("[REPLAY] Failed while writing %s\n", path.c_str());
        return false;
    }

    // Build temporary vector for validation (ring buffer → vector)
    std::vector<ReplaySceneFrame> tempSceneFrames(mSceneFrameCount);
    for (uint32_t i = 0; i < mSceneFrameCount; ++i)
        tempSceneFrames[i] = sceneFrameAt(i);
    const json validation =
        buildValidationJson(path, mHeader, tempSceneFrames);
    std::ofstream validationFile(validationPath);
    if (!validationFile.is_open()) {
        printf("[REPLAY VALIDATION] Failed to write %s\n",
               validationPath.c_str());
        return false;
    }
    validationFile << validation.dump(2);
    validationFile.close();
    if (!validationFile) {
        printf("[REPLAY VALIDATION] Failed while writing %s\n",
               validationPath.c_str());
        return false;
    }

    printf("[REPLAY] Exported %u input frames and %u scene frames to %s\n",
           mHeader.tickCount, mSceneFrameCount, path.c_str());
    printf("[REPLAY VALIDATION] Exported %u authoritative frames to %s\n",
           mSceneFrameCount, validationPath.c_str());
    return true;
}

bool ReplayRecorder::exportToBinary(const std::string& path) const {
    std::ofstream file(path, std::ios::binary);
    if (!file.is_open()) {
        printf("[REPLAY] Failed to write %s\n", path.c_str());
        return false;
    }

    ReplayHeader header = mHeader;
    header.tickCount = (uint32_t)mFrames.size();
    file.write((const char*)&header, sizeof(header));

    for (const auto& rf : mFrames) {
        file.write((const char*)&rf, sizeof(rf));
    }

    printf("[REPLAY] Exported %u frames (binary) to %s\n", header.tickCount, path.c_str());
    return true;
}
