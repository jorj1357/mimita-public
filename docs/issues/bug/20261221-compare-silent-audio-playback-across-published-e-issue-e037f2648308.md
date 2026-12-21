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
