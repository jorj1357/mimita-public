# issue-e037f2648308: Compare silent audio playback across published executables

## Human report (verbatim, immutable)

> something changed between  today and yetsreday that made it so  i cant hear audio its not settings


## Attempt

### 2026-12-21T20:47:22.618Z — audio-regression

Source: build (build-request-cd32babe70c7:requested)
Hypothesis: Audio playback diagnostics for issue-e037f2648308
Result: unknown
Files: src/audio/audio.cpp
Build: build-request-cd32babe70c7 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-21T20:48:03.221Z — audio-regression

Pinned runs 20261221_204215 and 20261221_204318 used DLL 1444 and audio enabled. Three UI probes completed in each; both reached audio.spatial.applied. Device output remains unverified. Added bounded playback and device result diagnostics; build request build-request-cd32babe70c7.

## Agent suggestion

### 2026-12-21T21:04:50.164Z — audio-regression

Matched-profile runs 20261221_205845 and 20261221_205923 pinned generation 1445. Both initialized SFX and started voices (result 0, effective volume 0.764609). Initial cache misses occurred in both. No output regression proven. Current .dev/current account profile has master 0.9763 and SFX 0.9789; separate music settings has musicEnabled=false, modified after original launch. Windows denied per-app session inspection; default multimedia endpoint 44%, unmuted. Physical output and live in-memory music state remain unverified. Build game-dll-20261221T204734444200Z-fd47c5 postmortem measured 19s object scan; inspect cache-index/stat overhead before future build performance work. Diagnostic generation 1445 published.

## Attempt

### 2026-12-22T17:34:11.046Z — audio-listen-fix

Source: build (build-request-7112fbc5a4b6:requested)
Hypothesis: R-AUDIO-LIFECYCLE-01 preserve listen client audio
Result: unknown
Files: src/host/abi/game-server-abi.h, src/network/server.cpp, src/game/server-policy-module.cpp
Build: build-request-7112fbc5a4b6 generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-22T17:37:15.666Z — audio-listen-fix

Source: build (build-request-328e310490f9:requested)
Hypothesis: R-AUDIO-LIFECYCLE-01 preserve listen audio with versioned startup role
Result: unknown
Files: src/host/abi/game-server-abi.h, src/network/server.cpp, src/game/server-policy-module.cpp
Build: build-request-328e310490f9 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-22T17:37:55.070Z — audio-listen-fix

Live run 20261222_160357 shows listen-server-start followed by audio engine unavailable. Shared serverPolicyStartup unconditionally disabled the client audio engine. Fix passes a versioned dedicated-process role and only disables audio for that role.

## Attempt

### 2026-12-22T17:46:36.728Z — audio-listen-fix

Source: build (build-request-122e470aaffe:requested)
Hypothesis: R-AUDIO-LIFECYCLE-01 preserve dedicated audio mode for legacy executable
Result: unknown
Files: src/game/server-policy-module.cpp
Build: build-request-122e470aaffe generation=0
Run: 
Next: wait for build approval and publish

## Attempt

### 2026-12-22T17:48:11.492Z — audio-listen-fix

Source: build (build-request-86934b10e5f0:requested)
Hypothesis: R-AUDIO-LIFECYCLE-01 explicit playback probe result
Result: unknown
Files: src/audio/audio.cpp, src/audio/audio-commands.cpp
Build: build-request-86934b10e5f0 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-22T17:51:30.070Z — audio-listen-fix

Generation 1492, run 20261222_174904: client audio.probe_result started=true before and after runtime.objects.cleared listen-server-start; dedicated server did not open a device. Journal checker passes. Headless effective volume was zero, so audible acceptance remains open. Legacy executable is supported by the role fallback.
