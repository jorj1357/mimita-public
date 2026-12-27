# VPS storage viewer

- Session ID: session-50d8e66b099a
- Owner: codex-vps-storage-viewer
- Status: completed
- User context: ctx-a0ab8e5cba21

# Decision record

## R-VPS-STORAGE-VIEW-01

- Problem and evidence: The user wants to inspect VPS storage directly. A live
  scan found 2.6 GiB available and 3.7 GiB in /var/log.
- Options considered
  1. Add a website endpoint — rejected because it would expose sensitive host
     metadata and require a deployed service.
  2. Use local Python with existing SSH and Linux disk utilities — chosen.
- Why this option: It reuses the operator's existing access and adds no service
  or credentials.
- Falsifiable check: A read-only SSH report lists directory sizes and free space,
  and an invalid path or failed SSH connection produces an error.
- Rollback: Remove the new local viewer and its spec.
- Specification: docs/specs/website/vps-storage-viewer.md

# Exact changes

Both files are new. There was no prior text.

- website/vps-storage.py, lines 2–11, adds the usage docstring. Line 21 adds
  `# Owner spec: docs/specs/website/vps-storage-viewer.md (R-VPS-STORAGE-VIEW-01)`.
  Lines 23–65 add the read-only remote scan, lines 81–102 add SSH execution,
  and lines 104 onward add the display and navigation.
- docs/specs/website/vps-storage-viewer.md, lines 1–49, adds the viewer
  behavior and evidence contract. Line 1 adds `# VPS storage viewer`.

# Validation

Live SSH scans succeeded for /, /var, /var/log, /var/lib, /usr, /usr/lib,
and /root. At the time of inspection, / had 22.9 GiB total, 19.2 GiB used and
2.6 GiB available. /var/log contained 3.7 GiB, including 2.4 GiB of journal
files. Sizes are allocated blocks and change over time.

Python compilation, formatting, SSH failure and shell-quoting checks passed.
The virtual /proc path and an invalid SSH host were rejected. No remote files
were changed or services restarted.

# Specification review

docs/skills/spec-behavior-review-v1.md was applied. The viewer uses the existing
operations guidance for df, du and journal usage. Interactive navigation remains
available for the operator to try in a terminal.
