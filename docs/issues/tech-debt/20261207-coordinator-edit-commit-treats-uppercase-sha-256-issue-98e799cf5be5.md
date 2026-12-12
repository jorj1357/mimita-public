# issue-98e799cf5be5: Coordinator edit commit treats uppercase SHA-256 as a file conflict

## Human report (verbatim, immutable)

> Observation: agent-coord edit commit compares the supplied hash case-sensitively. PowerShell Get-FileHash emits uppercase SHA-256 values, so a correct hash can be reported as a concurrent file change.


## Agent suggestion

### 2026-12-11T05:14:59.029Z — rl-wall-camera-handling-triage

Occurrence 2026-12-11T05:13Z: edit commit of this session's changelog with the uppercase SHA-256 emitted by PowerShell Get-FileHash recorded a false file-change conflict (conflict-2d60826d5dcb). The file was not concurrently edited; recomputing the same digest in lowercase and recommitting succeeded. This reproduces the documented case-sensitive digest issue. Suggested fix remains normalize digest hex case before comparison; no conflicting file content was lost.
