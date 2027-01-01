# Audio voice lifetime crash

Session codex-audio-crash, issue-cf822be7f4c9, context ctx-3d726017d33d.

# Decision record

Two generation-1760 dumps faulted at the same vector erase instruction.
One caller was audioUpdate and the other was AudioManager::stopOwner.
The vector had no synchronization. The precise interleaving remains unknown.

A lock around erase alone was rejected because insertion and queries also
access the vector. A command queue was rejected because it changes synchronous
playback and query semantics. The chosen option serializes the existing
audio service entry points, including shutdown. The durable decision lives in
[the voice lifetime spec](../../specs/audio/voice-lifecycle.md).

The decision can be checked with the following criteria.

```yaml
Why this option: Keeps voice ownership and existing call timing intact
Falsifiable check: Concurrent client cleanup and server owner stops must retire voices without access violations
```

## Build and runtime evidence

The first attempt game-dll-20261231T193333525450Z-dcffb2 failed at link
on a peer's five-argument updateRenderedReplica caller. Its wrapper was
saved during the build. Postmortem
`.dev/build-timings/game-dll-20261231T193333525450Z-dcffb2.json` recorded
34.903 s total, 3 compiled, 802 skipped and 1.412 s link time.
The queued audio build note was absent from that postmortem.

Shared attempt game-dll-20261231T193517721750Z-2cf71d published generation
1763 in 26.349 s. The largest reported phase was changed-source preflight
at 17.539 s. The build reused the existing object cache and avoided header
changes. Its notes contain the peer changes. The DLL map contains
gAudioServiceMutex and gNextVoiceId.

Run 20261231_193604 used TDM on atdm with client PID 20728. The EXE SHA-256
was d0284707dd94b823377769dcf112c5eb173de01b7491ebbfb2bc5f740dd4556c
and the DLL SHA-256 was c417e10740202b9a8c03d6676344025c5dd34cfe194938cfba00c48bb6b2853f.
The client journal covered 33.969 s and contained 32 sampled voice IDs
with 23 finishes and 9 stops. Both journals had zero process.crash events.
Three audio probes yielded one initial cache miss and two successful starts.
The server and client were stopped through the test-run control.
Evidence evidence-81cf035a25e1 verified the three lifecycle event types.
The run was brief and did not establish long-duration stability or audible
acceptance.

Journals are in `logs/2026-12-31/20261231_193604/{client-01,server-01}/events.jsonl`.
Crash reports are in `.dev/crashes/20261231_191530/`.

## Changed paths

| Path | Change |
| --- | --- |
| `src/audio/audio.cpp` | Serialize voice lifetime |
| `docs/architecture/live-development/hot-audio-contract.md` | Link lifecycle spec |
| `docs/specs/audio/voice-lifecycle.md` | Define lifetime contract |

## Exact changes

The following diffs quote the original and replacement lines. The new spec
had no prior text. The issue discussion was appended through the coordinator,
including the build failure and runtime evidence above.

```diff
diff --git a/docs/architecture/live-development/hot-audio-contract.md b/docs/architecture/live-development/hot-audio-contract.md
index 53f05556f..ee1a45160 100644
--- a/docs/architecture/live-development/hot-audio-contract.md
+++ b/docs/architecture/live-development/hot-audio-contract.md
@@ -31,0 +32,2 @@ miniaudio handles are never invalidated.
+Voice lifetime synchronization is specified in [Audio voice lifetime](../../specs/audio/voice-lifecycle.md).
+
diff --git a/src/audio/audio.cpp b/src/audio/audio.cpp
index 825afa4ab..94b93ea0c 100644
--- a/src/audio/audio.cpp
+++ b/src/audio/audio.cpp
@@ -32,0 +33 @@
+#include <mutex>
@@ -45,0 +47,2 @@ namespace {
+// R-AUDIO-VOICE-THREAD-01: serialize client and listen-server audio access.
+std::recursive_mutex gAudioServiceMutex;
@@ -50,0 +54 @@ void setGlobalDuck(float duck)
+    std::lock_guard<std::recursive_mutex> audioLock(gAudioServiceMutex);
@@ -55,0 +60 @@ float getGlobalDuck()
+    std::lock_guard<std::recursive_mutex> audioLock(gAudioServiceMutex);
@@ -61 +65,0 @@ float getGlobalDuck()
-#include <mutex>
@@ -98,0 +103 @@ struct ActiveSound {
+    uint64_t voiceId = 0;
@@ -134,0 +140 @@ static std::vector<std::unique_ptr<ActiveSound>> gActiveSounds;
+static uint64_t gNextVoiceId = 0;
@@ -278 +284 @@ static const std::vector<uint8_t>& getCachedSoundData(const std::string& name)
-static void uninitVoice(ActiveSound& active)
+static void uninitVoice(ActiveSound& active, const char* reason)
@@ -280,0 +287,8 @@ static void uninitVoice(ActiveSound& active)
+        if (active.voiceId && active.voiceId <= 32) {
+            StructuredLogger::instance().writeEvent(
+                StructuredCategory::Audio, StructuredLevel::Important,
+                std::string(reason) == "finished" ? "audio.voice_finished" : "audio.voice_stopped",
+                active.name, reason, 0,
+                {{"voice_id", active.voiceId}, {"owner_id", active.ownerId}},
+                __FILE__, __LINE__, __FUNCTION__);
+        }
@@ -673,0 +688,4 @@ static void startSound(const std::string& name, float volume, float pitch,
+    if (!voiceStarted) {
+        uninitVoice(*active, "start failed");
+        return;
+    }
@@ -674,0 +693,8 @@ static void startSound(const std::string& name, float volume, float pitch,
+      active->voiceId = ++gNextVoiceId;
+      if (voiceStarted && active->voiceId <= 32) {
+          StructuredLogger::instance().writeEvent(
+              StructuredCategory::Audio, StructuredLevel::Important,
+              "audio.voice_started", active->name, "voice started", 0,
+              {{"voice_id", active->voiceId}, {"owner_id", active->ownerId}},
+              __FILE__, __LINE__, __FUNCTION__);
+      }
@@ -740,0 +767 @@ void audioUpdate(float dt)
+    std::lock_guard<std::recursive_mutex> audioLock(gAudioServiceMutex);
@@ -784 +811 @@ void audioUpdate(float dt)
-                    uninitVoice(*active);
+                    uninitVoice(*active, "finished");
@@ -813,2 +840,2 @@ void AudioManager::setListener(glm::vec3 pos, glm::vec3 forward) { setAudioListe
-void AudioManager::setDebug(bool enabled) { gSoundDebug = enabled; }
-bool AudioManager::debug() const { return gSoundDebug; }
+void AudioManager::setDebug(bool enabled) { std::lock_guard<std::recursive_mutex> lock(gAudioServiceMutex); gSoundDebug = enabled; }
+bool AudioManager::debug() const { std::lock_guard<std::recursive_mutex> lock(gAudioServiceMutex); return gSoundDebug; }
@@ -817,0 +845 @@ void AudioManager::play(const AudioEvent& event)
+    std::lock_guard<std::recursive_mutex> audioLock(gAudioServiceMutex);
@@ -860 +888 @@ void AudioManager::play(const AudioEvent& event)
-            uninitVoice(**oldest);
+            uninitVoice(**oldest, "replaced");
@@ -877,0 +906 @@ void AudioManager::stopOwner(unsigned int ownerId)
+    std::lock_guard<std::recursive_mutex> audioLock(gAudioServiceMutex);
@@ -883 +912 @@ void AudioManager::stopOwner(unsigned int ownerId)
-            uninitVoice(*active);
+            uninitVoice(*active, "owner stopped");
@@ -891,0 +921 @@ std::vector<ActiveAudioVoiceInfo> queryActiveAudioVoices(
+    std::lock_guard<std::recursive_mutex> audioLock(gAudioServiceMutex);
@@ -920,0 +951 @@ void AudioManager::stopAll()
+    std::lock_guard<std::recursive_mutex> audioLock(gAudioServiceMutex);
@@ -923 +954 @@ void AudioManager::stopAll()
-            uninitVoice(*active);
+            uninitVoice(*active, "all stopped");
@@ -972,0 +1004 @@ glm::vec3 audioListenerPosition()
+    std::lock_guard<std::recursive_mutex> audioLock(gAudioServiceMutex);
@@ -977,0 +1010 @@ glm::vec3 audioListenerForward()
+    std::lock_guard<std::recursive_mutex> audioLock(gAudioServiceMutex);
@@ -982,0 +1016 @@ void setAudioSpatialWorld(const World* world)
+    std::lock_guard<std::recursive_mutex> audioLock(gAudioServiceMutex);
@@ -1017,0 +1052 @@ void setAudioListener(glm::vec3 pos, glm::vec3 forward)
+    std::lock_guard<std::recursive_mutex> audioLock(gAudioServiceMutex);
@@ -1030,0 +1066 @@ void playAirJumpSound()
+    std::lock_guard<std::recursive_mutex> audioLock(gAudioServiceMutex);
@@ -1200,0 +1237 @@ bool playReplayMusicPreview(const std::string& path, float volume)
+    std::lock_guard<std::recursive_mutex> audioLock(gAudioServiceMutex);
@@ -1224,0 +1262 @@ void stopReplayMusicPreview()
+    std::lock_guard<std::recursive_mutex> audioLock(gAudioServiceMutex);
@@ -1236,0 +1275 @@ void pauseReplayMusicPreview()
+    std::lock_guard<std::recursive_mutex> audioLock(gAudioServiceMutex);
@@ -1242,0 +1282 @@ void resumeReplayMusicPreview()
+    std::lock_guard<std::recursive_mutex> audioLock(gAudioServiceMutex);
@@ -1248,0 +1289 @@ bool seekReplayMusicPreview(float seconds)
+    std::lock_guard<std::recursive_mutex> audioLock(gAudioServiceMutex);
@@ -1257,0 +1299 @@ bool isReplayMusicPreviewPlaying()
+    std::lock_guard<std::recursive_mutex> audioLock(gAudioServiceMutex);
@@ -1263,0 +1306 @@ float getReplayMusicPreviewDuration()
+    std::lock_guard<std::recursive_mutex> audioLock(gAudioServiceMutex);
@@ -1272,0 +1316 @@ void setReplayMusicPreviewSpeed(float speed)
+    std::lock_guard<std::recursive_mutex> audioLock(gAudioServiceMutex);
@@ -1279,0 +1324 @@ void setReplayMusicPreviewVolume(float volume)
+    std::lock_guard<std::recursive_mutex> audioLock(gAudioServiceMutex);
@@ -1298,0 +1344 @@ void shutdownAudio()
+    std::lock_guard<std::recursive_mutex> audioLock(gAudioServiceMutex);
@@ -1302,0 +1349 @@ void shutdownAudio()
+    stopReplayMusicPreview();
@@ -1304 +1351 @@ void shutdownAudio()
-        if (sound) uninitVoice(*sound);
+        if (sound) uninitVoice(*sound, "shutdown");
@@ -1314,0 +1362 @@ void setServerAudioMode(bool enabled)
+    std::lock_guard<std::recursive_mutex> audioLock(gAudioServiceMutex);
@@ -1316,0 +1365 @@ void setServerAudioMode(bool enabled)
+        stopReplayMusicPreview();
@@ -1319 +1368 @@ void setServerAudioMode(bool enabled)
-                uninitVoice(*s);
+                uninitVoice(*s, "server mode");
--- /dev/null
+++ b/docs/specs/audio/voice-lifecycle.md
@@ -0,0 +1,36 @@
+# Audio voice lifetime
+
+## R-AUDIO-VOICE-THREAD-01 — Serialize voice lifetime operations
+
+The audio service owns the active voice collection and miniaudio handles.
+Playback, owner stop, stop all, queries, listener updates, frame cleanup and
+device shutdown must observe a consistent service state. Operations arriving
+from the client and listen-server threads must never mutate or traverse the
+collection concurrently. Device shutdown must finish after in-flight service
+operations, and later playback must respect the disabled device state.
+
+Existing owner and reuse map
+- `src/audio/audio.cpp` owns the voice collection and device.
+- `AudioManager` and `audioUpdate` are the service entry points.
+
+Ordering and failure
+- Serialize service operations across their complete voice lifetime access.
+- Preserve stop-before-release and existing owner retrigger behavior.
+- A failed initialization must release any resources already initialized.
+
+Proof
+- Good `audio.voice_started` followed by `audio.voice_finished` or
+  `audio.voice_stopped` for exercised voices, with client and listen-server
+  activity overlapping.
+- Bad access violations, invalid voice access, or a voice used after shutdown
+  must be zero during the measured run. Missing lifecycle evidence leaves
+  runtime verification open.
+- Baseline issue-cf822be7f4c9 has two access violations at the same vector
+  erase instruction in generation 1760, with cleanup and owner-stop callers.
+
+## Decision log
+- 2026-12-31, issue-cf822be7f4c9, ctx-3d726017d33d — Serialize the existing
+  service boundary. A lock around erase alone would leave insertion and
+  traversal racing. Moving all calls to a command queue would change timing
+  and synchronous query semantics. Verify overlapping playback and cleanup
+  with pinned runtime journals and zero access violations.
```
