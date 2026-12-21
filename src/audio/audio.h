// C:\important\quiet\n\mimita-priv-v7\src\audio\audio.h
/**
 * purpose
 * audio header file 
 * so we can pla sounds and it sound good and cool
 */

#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <glm/glm.hpp>

struct World;

enum class AudioCategory { Movement, UI, Weapons, NPC, Impacts, Ambient };

struct AudioEvent {
    std::string name;
    AudioCategory category = AudioCategory::Impacts;
    bool world = false;
    glm::vec3 position{0.0f};
    float volume = 1.0f;
    float pitch = 1.0f;
    float maxDistance = 30.0f;
    unsigned int ownerId = 0;
    float startSeconds = 0.0f;
    float endSeconds = 0.0f;
    bool retrigger = false;
    // Optional recipe controls. A loop repeats [startSeconds,endSeconds]
    // instead of playing the rest of the source asset. maxVoices caps voices
    // sharing ownerId (0 = uncapped).
    bool loop = false;
    float loopCrossfadeSeconds = 0.0f;
    int maxVoices = 0;
};

// Read-only snapshot of an actually active miniaudio voice, for runtime
// verification that a recipe started with the expected asset/segment/rate.
struct ActiveAudioVoiceInfo {
    unsigned int ownerId = 0;
    std::string name;
    std::string resolvedPath;
    float cursorSeconds = 0.0f;
    float pitch = 1.0f;
    float volume = 1.0f;
    uint32_t sampleRate = 0;
    uint64_t startSample = 0;
    uint64_t endSample = 0;
    uint64_t cursorSample = 0;
    bool loop = false;
};

std::vector<ActiveAudioVoiceInfo> queryActiveAudioVoices(
    unsigned int ownerFilter = 0);

class AudioManager {
public:
    static AudioManager& instance();
    void update(float dt);
    void setListener(glm::vec3 pos, glm::vec3 forward);
    void play(const AudioEvent& event);
    void stopOwner(unsigned int ownerId);
    // Stops every active voice. Used by the loss aftermath before its scare
    // sounds start, without muting the master output.
    void stopAll();
    void setDebug(bool enabled);
    bool debug() const;
};

void audioUpdate(float dt);
void shutdownAudio();

void playFreezeBeginSound();
void playFreezeHoldSound();
void playFreezeEndSound();

// Global duck multiplier applied to all normal sound playback. Used by
// Darkbang to make other sounds quieter while the screen is affected.
void setGlobalDuck(float duck);
float getGlobalDuck();

void playSound(const std::string& name, float volume = 1.0f);
void playEventSound(const std::string& name, float volume = 1.0f);
void playSoundPitched(const std::string& name, float volume, float pitch);
void playWorldSound(const std::string& name, glm::vec3 pos, float volume = 1.0f,
                    float pitch = 1.0f, float maxDistance = 30.0f,
                    AudioCategory category = AudioCategory::Impacts);
unsigned int audioOwnerKey(unsigned int actorId, const std::string& channel);
void playWorldSoundOwned(const std::string& name, glm::vec3 pos, float volume,
                         float pitch, float maxDistance, unsigned int ownerId,
                         bool retrigger = true,
                         AudioCategory category = AudioCategory::Weapons);
void setAudioListener(glm::vec3 pos, glm::vec3 forward);
void setAudioSpatialWorld(const World* world);
void playAirJumpSound();
void playSoundAt(const std::string& name, glm::vec3 pos, float volume = 1.0f);
void playRandomFootstep(float sizeScale = 1.0f);
// R-MAP-EDITOR-AUDIO-01: one shared surface footstep owner for local players,
// remote players and NPCs. Resolves the actual supporting surface/material and
// plays the configured walk asset once, falling back to the generic walk set.
void playSurfaceFootstep(uint32_t actorId, const char* actorKind,
                         glm::vec3 footPosition, float sizeScale,
                         uint32_t supportEntityId);

// Get current audio listener world position/forward vector
glm::vec3 audioListenerPosition();
glm::vec3 audioListenerForward();

// Compute volume/pitch for impact audio based on distance and severity.
// severity: 0=graze, 1=direct center-mass hit
void computeImpactAudio(float baseVolume, float distance, float severity,
                        float& outVolume, float& outPitch);

void playMenuClick();
void playMenuHover();

// Resolve a sound name (e.g. "revolvershoot") to its filesystem path.
// Returns the path if the file exists, or empty string if not found.
std::string resolveSoundPath(const std::string& name);

// Decode an audio file to 16-bit PCM at target sample rate / channels.
// Returns false on failure. Default: 48000 Hz stereo.
bool decodeAudioToPCM(const std::string& path, std::vector<int16_t>& outPCM,
                      uint32_t& outSampleRate, uint32_t& outChannels,
                      uint32_t targetSampleRate = 48000, uint32_t targetChannels = 2);

// Preview music track for replay editor (uses miniaudio engine internally)
bool playReplayMusicPreview(const std::string& path, float volume = 1.0f);
void stopReplayMusicPreview();
void pauseReplayMusicPreview();
void resumeReplayMusicPreview();
bool seekReplayMusicPreview(float seconds);
bool isReplayMusicPreviewPlaying();
float getReplayMusicPreviewDuration();
void setReplayMusicPreviewSpeed(float speed);
void setReplayMusicPreviewVolume(float volume);
float getAudioFileDuration(const std::string& path);

// Server mode: when enabled, audio is completely disabled (no miniaudio init).
void setServerAudioMode(bool enabled);
