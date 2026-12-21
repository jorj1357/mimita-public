# Investigate silent game audio

## Session
- Session work-9511f842cadc
- Owner audio-regression
- Issue issue-e037f2648308
- Status partial

## Findings
- Pinned runs 20261221_204215 and 20261221_204318 used game generation 1444
  with executable artifacts 2026-12-20T18:51:28.110605Z and
  2026-12-20T23:22:33.198663Z respectively. Both completed three UI sound
  probes and emitted spatial processing events. Speaker output remains unverified.
- Added bounded device initialization and sound-effects playback result events
  in src/audio/audio.cpp. The existing spatial event did not report the return
  value of ma_sound_start.
- With the same copied audio settings and generation 1445, runs
  20261221_205845 and 20261221_205923 compared the older and newer executables.
  Both initialized the effects engine and started voices with result 0.
  Sample effective volume was 0.764609. Both rejected initial uncached sounds;
  subsequent voices started successfully. Neither run established speaker output.
- The user's current executable profile has high master and effects volumes.
  Its separate music settings file has musicEnabled=false. Its modification
  time is 2026-12-21 15:49:29 EST, after the original client launch. The
  origin of that change and the live in-memory music state remain unverified.
- The default Windows multimedia output reported 44% and unmuted. Windows
  denied access to the per-application session query.

## Decision record
- Problem and evidence: Accepted sound requests and music track events do not
  establish audible output. The two pinned builds both processed the UI probe.
- Options considered: Changing volume defaults was rejected because the user
  reports a regression and the live profile was not verified. Replacing the
  audio backend was rejected because the failing stage is unknown.
- Chosen option: Record device initialization and voice results at the audio
  owner, with bounded samples and effective volume.
- Why: This separates initialization, cache, decoder and voice failures while
  preserving the existing playback policy. See the hot audio contract decision log.
- Falsifiable check: A pinned run emits device status and voice results for a
  UI probe; a failure must identify the stage and result code.
- Rollback: Remove the diagnostic helper and calls and the decision log entry.

## Validation
- Build request build-request-cd32babe70c7 published generation 1445 successfully.
- Postmortem .dev/build-timings/game-dll-20261221T204734444200Z-fd47c5.json
  recorded 87.421 seconds, including 19.0 seconds of object scanning.
  The suggested follow-up is to inspect cache-index and stat overhead.
- Diagnostics also ran in 20261221_205444 with the default test profile, which
  had zero master volume. That profile differs from the user's current profile.
- Both matched-profile runs emitted audio.device_status, audio.voice_started
  and initial audio.command_rejected events. Test stop retries reported stopped
  after initial Windows permission errors. Speaker output remains unverified.
