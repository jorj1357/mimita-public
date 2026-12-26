# Creation workspace structure

- Session: creation-structure
- Issue: issue-6a02b7b80842
- Context: ctx-91ddd09b3c25
- Status: Specification and initial issue only

## Decision record

The existing world-project spec describes map.json and scripts, while the user
wants readable per-object files and live external edits. A separate object
registry was rejected because it would duplicate existing identity ownership.
Using filenames as IDs was rejected because renames would break references.
The chosen design extends the existing project owner with readable files,
stable IDs and validated bidirectional updates. This supports the requested
file explorer workflow while preserving references. Falsify it by renaming
an object file and checking that its ID and references survive, then editing
its transform externally and observing the same live world and saved data.

Decision: docs/specs/world-projects/world-projects.md, File-backed creation
structure and live external editing.

## Evidence

Documentation and issue intake only. Implementation, build and runtime proof
remain open under issue-6a02b7b80842.
