# Listen server audio lifecycle

- Task ID: audio-listen-fix
- Session ID: work-95797c039007
- Owner: audio-listen-fix
- Issue: issue-e037f2648308
- Status: runtime journal verified, audible acceptance pending

## Summary

Shared server startup disabled the audio engine when hosting locally. The
startup request now carries a versioned dedicated-process flag. Only dedicated
startup disables audio, and legacy requests never read the flag from padding.

## Decision record

- Problem and evidence. Run 20261222_160357 recorded listen-server-start followed
  by audio engine unavailable. Shared server policy called setServerAudioMode(true).
- Options. Reinitializing audio on each failure would interrupt playback and leave
  the incorrect role transition in place. Passing the process role fixes the owner.
- Chosen option. Pass an explicit versioned role to startup and preserve audio
  for listen servers.
- Why. A listen server shares the client audio device.
- Falsifiable check. A client must start voices before and after hosting with no
  engine-unavailable rejection caused by hosting. Dedicated startup must stay silent.
- Decision log. [Audio contract](../../architecture/live-development/hot-audio-contract.md),
  R-AUDIO-LIFECYCLE-01.

## Validation

Initial build attempt stopped at the disk gate. Four old rollback DLLs were
NTFS-compressed in place with matching SHA-256 hashes to restore build headroom.
Final request build-request-86934b10e5f0 published generation 1492. Its
postmortem is `.dev/build-timings/game-dll-20261222T174816729975Z-18bcfe.json`.
The isolated run `logs/2026-12-22/20261222_174904` recorded successful
`hitworld` probes before and after `listen-server-start`. The dedicated server
never reported an initialized audio device. The journal checker passed on this
run and rejected the older run without probe results. The isolated client had
zero effective volume, so physical audibility remains unverified.

The published DLL also supports the older resident executable by using its
command-line role for legacy startup requests. Rebuild the resident executable
to use the explicit role field on both paths.
