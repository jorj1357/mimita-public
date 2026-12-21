# MiMITA development workspace Site

## Decision record

The user requested an interactive development workspace. The local coordination
brain contains issue, task, proof, build and activity records, but process
discovery can report unverified liveness.

Considered a static page, which cannot persist shared edits, and direct remote
access to the checkout, which would require exposing local services. Chosen
option is a private Sites Worker with D1 storage and an optional read-only local
bridge. A local preview also reads the checkout directly.

The check is that a record can be saved and read back, a stale revision is
rejected, and a connected snapshot carries its capture time and process
ownership evidence. Workspace edits remain separate from repository records.

## Work completed

Created the workspace source in `C:\workspace\mimita-development-workspace`.
It includes issue hierarchy, filters, compare, record forms, build and agent
views, process discovery, and snapshot import and export.

## Evidence and limits

The Worker artifact and workspace save/conflict checks passed locally. The
initial snapshot contains 300 issues and 50 build requests. The Sites project
was registered, but publication is incomplete because the source Git host
could not be resolved from the execution environment. Browser verification
and hosted D1 provisioning remain unverified. No game build was requested.
