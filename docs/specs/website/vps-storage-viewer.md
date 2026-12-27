# VPS storage viewer

## Purpose

Let the operator inspect the VPS disk from a local terminal using the existing
SSH connection. The viewer is read-only and owns no retention or cleanup policy.

## Evidence contract

R-VPS-STORAGE-VIEW-01 requires a disk total and available space, a sorted list
of immediate directory entries with sizes, and a journal usage summary when
available. A selected directory can be inspected next. Failed SSH or filesystem
queries must be visible. No command may modify remote files. A successful
snapshot must identify the inspected path and filesystem boundary.

## Existing owners

`docs/operations/website-operations.md` documents `df`, `du` and journald
inspection. `deploy/vps_storage_config.py` changes configuration and remains a
separate operator workflow. The viewer lives in `website/vps-storage.py`.

## Behavior

Use the configured SSH host, defaulting to `mimita-vps`. Show root disk usage
and immediate children sorted by allocated size. Stay on the selected
filesystem, do not follow symlinks, and allow navigation into directories.
Provide an option to inspect the parent or quit. Support a one-shot view for
scripts. Never read file contents, change permissions, delete files or restart
services. Report incomplete scans and timeouts.

## Ordering and failure

Connect before reporting. Bound remote scans, preserve partial results when
permissions prevent a complete scan, and leave SSH authentication to OpenSSH.
Skip virtual system directories such as /proc, /sys, /dev and /run. A disk
usage scan can take time on large directories.

## Budget and acceptance

One SSH connection per view, with a bounded scan timeout. Verify against
`df` and `du` on the VPS, including navigation and a failed connection.
A report that follows symlinks, silently hides errors, or writes remotely fails
the rule.

## History and decisions

2026-12-27, context ctx-a0ab8e5cba21. Provide a local read-only viewer because
the operator wants to inspect storage directly. Reuse OpenSSH and Linux disk
utilities without adding dependencies or granting new access.
