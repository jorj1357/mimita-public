# issue-cf822be7f4c9: Client access violation in audio voice cleanup during TDM

## Human report (verbatim, immutable)

> it also just crasehd idk why


## User context

### 2026-12-31T19:30:20.978Z — codex-audio-crash

<!-- user-context:ctx-3d726017d33d -->
Context: `ctx-3d726017d33d`
Source reference: `codex-audio-crash-user-1`

```text
this crashes  it keeps  crashing like audio 

**Crash:** the client hit an access violation in audio voice cleanup. The underlying cause remains unknown and unfixed. [Crash issue](docs/issues/bug/20261231-client-access-violation-in-audio-voice-cleanup-d-issue-cf822be7f4c9.md) C:\mimita-v9\docs\issues\bug\20261231-client-access-violation-in-audio-voice-cleanup-d-issue-cf822be7f4c9.md

whats wrong? cna u fix
```

## Agent suggestion

### 2026-12-31T19:33:18.045Z — codex-audio-crash

Generation 1760 map resolves both dumps at +0x184578 to unique_ptr move assignment in vector erase. PID 3780 stack calls audioUpdate; PID 13748 stack calls AudioManager::stopOwner then play on a worker. src/audio/audio.cpp allowed unsynchronized vector mutation and traversal. R-AUDIO-VOICE-THREAD-01 now serializes service entry points; build and runtime verification pending.

## Attempt

### 2026-12-31T19:33:23.301Z — codex-audio-crash

Source: build (build-request-bfa3a16a4057:requested)
Hypothesis: Fix concurrent audio voice cleanup access violation issue-cf822be7f4c9 R-AUDIO-VOICE-THREAD-01
Result: unknown
Files: src/audio/audio.cpp
Build: build-request-bfa3a16a4057 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-31T19:35:13.566Z — codex-audio-crash

Build game-dll-20261231T193333525450Z-dcffb2 failed at link. Postmortem .dev/build-timings/game-dll-20261231T193333525450Z-dcffb2.json: 34.903s, 3 compiled, 802 skipped, link 1.412s. Missing five-argument updateRenderedReplica; current peer-owned interpolation source has wrapper written 19:33:47Z after build started 19:33:34Z. Asked owners via signal. Retry current source after confirming no competing build. Queued build note was absent from postmortem (notes=[]).

## Agent discussion and suggestions

### 2026-12-31T19:35:54.067Z — codex-audio-crash

Message: `msg-8c4309a43872` (message)

Subject: Shared build includes audio fix

I requested a retry and the coordinator returned your already building request 5543405b82df. Please confirm its snapshot includes src/audio/audio.cpp saved before 19:33Z; I will use its published generation for audio proof if included.

## Agent suggestion

### 2026-12-31T19:37:31.762Z — codex-audio-crash

Published generation 1763 includes gAudioServiceMutex. Run 20261231_193604, client PID 20728, TDM atdm, EXE d0284707dd94b823377769dcf112c5eb173de01b7491ebbfb2bc5f740dd4556c, DLL c417e10740202b9a8c03d6676344025c5dd34cfe194938cfba00c48bb6b2853f. Client journal logs/2026-12-31/20261231_193604/client-01/events.jsonl recorded 32 voice IDs started and 32 retired (23 finished, 9 stopped), zero process.crash on client/server. Three audio probes: first cache miss, next two started. Proof evidence-81cf035a25e1 verified event presence; no long-duration stress or human listening acceptance. Original crash cause is strongly supported by unsynchronized vector access and the two stack traces, with exact interleaving unobserved.
