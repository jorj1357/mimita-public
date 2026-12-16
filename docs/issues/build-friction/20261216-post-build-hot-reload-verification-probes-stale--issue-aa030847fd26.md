# issue-aa030847fd26: Post-build hot-reload verification probes stale dead client PID and falsely marks good candidate failed; failed preflight attempts consume all pending build notes

## Human report (verbatim, immutable)

> Gen1314 build succeeded, post-build hot-reload verification failed because it targeted old shared client PID 29652 which had already exited gracefully at 02:59:45.600Z. ... Gen1314 build marked failed/ready restored to 1312; next attempts consumed all pending notes before failing preflight.

