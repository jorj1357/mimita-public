# RocketGPU release download attempt

- Task: Download and verify the RocketGPU full-state v3 archive
- Agent: `rocketgpu-reference-execution`
- Session ID: session-00eb73ffa46f
- Issue: `issue-e5a086b0a441`
- User context: `ctx-8550d983173d`
- Status: Download attempted; network resolution blocked it.

## Result

Ran the requested commands in `C:\mimita-v9`: created
`.dev\references\rocketgpu`, attempted
`gh release download v3 -R thecosmicskye/RocketGPU-fullstate-suite -D
.dev\references\rocketgpu`, then checked for the archive and its SHA-256.
The GitHub CLI returned `error connecting to api.github.com`; the expected
archive was not created, so no hash could be computed.

Tested the direct release-asset URL separately using `curl.exe --head
--location --max-time 30`. It failed with `curl: (6) Could not resolve host:
github.com`, HTTP 000, and zero transferred bytes. This indicates DNS/network
reachability is blocked in this execution environment beyond the CLI's API
lookup. The existing GitHub connector can read release metadata but does not
support binary downloads.

The pinned v3 asset remains 878,388,736 bytes, with expected SHA-256
`b9714966e50b8c5af31b943a9648e4548893bd367855f7c69e60a3db5dbbfd0e`. The
attempt and failure are appended to `issue-e5a086b0a441`. No archive, source
code, build, runtime, or replay result was produced.

## Decision record

- **Problem and evidence:** The requested local download failed through both
  GitHub CLI/API lookup and a direct release-asset request. The direct request
  could not resolve `github.com`; no archive file exists to inspect.
- **Options considered:**
  1. Retry the same command or start a longer transfer. Rejected because DNS
     resolution failed before any connection or bytes were transferred.
  2. Treat release metadata as if it were the recording data. Rejected because
     the reader returns UTF-8 metadata only and cannot provide the binary
     archive.
  3. Wait for the archive from a network-enabled machine or local attachment,
     then verify it against the published digest. Chosen because it preserves
     the actual dataset and enables the planned real-data inspection.
- **Falsifiable check:** Once the archive is present at
  `.dev/references/rocketgpu/fullstate-suite-v3.tar`, `Get-FileHash -Algorithm
  SHA256` must return the published digest before extraction or replay.

## Validation and limits

- `python devscripts/changelog.py --validate` and the per-session changelog
  count check passed.
- No recording was decoded and no simulation was run.
