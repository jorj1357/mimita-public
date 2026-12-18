# Export temp-frame disk investigation — 2026-12-17

## Observed failure

Run `20261217_224812` (generation 1371, unchanged `video_editor_slice_v1`) executed through step 307, then the final real export failed at frame 58/240 with:

- `creative.render.failed reason_code=temp-write-failed reason="failed writing raw frames"`
- `video_editor.export.failed`

At that time the volume had roughly 1.8 GB free; the failing work directory `replays/exports/_c09/video-export-95619616023` had 1.77 GB for 58 composed frames plus the provider raw file(s). The volume is now ~64 GB free, so the failure was disk capacity rather than renderer logic.

## Exporter disk behavior

- `src/creative/creative-video.cpp` creates `replays/exports/_c09/<jobId>/`.
- The real 3D replay provider pass (`runReplayProviderLayer`) writes raw RGB frames (`replay_<layer>.rgb`) to that work directory for every replay layer before CPU composition. At 1920x1080 RGB this is `width*height*3` bytes per rendered frame (1.49 GiB for 240 frames of one full-length layer; multiple replay layers add one raw file each).
- The composition pass either overwrites the single full-length provider raw file in place (`inPlaceRaw`) or writes a second `frames.rgb`. Without a single full-length provider layer this duplicates a complete raw-frame set.
- FFmpeg currently encodes from the raw file (`rawvideo` input), validates output, and only then removes the work directory.
- Before this wave, `finishJobFailure` did not clean the work directory on failure/cancel, so raw files survived; `pruneStaleExportWorkDirs` retention and RAII cleanup were added in this wave.

## Implemented in this wave

- RAII `ExportWorkDirGuard` removes the job work directory on every exit path (success, validation/encode failure, cancellation, exception).
- Automatic retention: `pruneStaleExportWorkDirs` removes `video-export-*` work dirs older than 24 hours before a new export.
- Disk preflight before provider passes and before composition uses `GetDiskFreeSpaceExW` and emits `creative.render.disk_preflight` with frame count, raw frame bytes, layer count, estimated bytes and available bytes.
- Insufficient space now fails early with explicit `insufficient-disk-space` and required/free/temp paths. `temp-write-failed` messages include the failing frame index, free space and temp directory.
- Streaming investigation: FFmpeg supports rawvideo stdin and could consume frames through a bounded pipe with backpressure; the blocker is the replay provider, which currently renders a batch to a file in a separate process and hands the parent a raw path. Eliminating all raw files requires converting both the provider handoff and FFmpeg invocation to a bounded pipe/child-stream protocol. Single-layer full-length exports already avoid a second composed raw file via in-place overwrite. This wave makes the existing disk-backed path safe and bounded by preflight/cleanup; full provider-to-encoder streaming remains a follow-up optimization (tracked in `issue-fba85362fc92`/export issue).
