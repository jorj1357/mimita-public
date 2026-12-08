# issue-98e799cf5be5: Coordinator edit commit treats uppercase SHA-256 as a file conflict

## Human report (verbatim, immutable)

> Observation: agent-coord edit commit compares the supplied hash case-sensitively. PowerShell Get-FileHash emits uppercase SHA-256 values, so a correct hash can be reported as a concurrent file change.

