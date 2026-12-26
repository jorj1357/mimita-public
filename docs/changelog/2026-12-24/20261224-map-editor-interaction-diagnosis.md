# Map Editor interaction diagnosis

## Decision record

Problem: live feedback reports missing Explorer selection, invisible animation
edits and inconsistent parenting. Source shows separate selection and folder
drop paths. Run 20261224_213856 records part selection and move commits.

Options: a GUI-only fix would leave the underlying object operations inconsistent.
A universal untyped parent field would conflate physical constraints and
organizational folders. Recommend shared validated operations with per-kind
capabilities and explicit constraint endpoints. Falsify with a rotated-parent
round trip and an actual Explorer drag for each supported kind.

## Findings and handoff

- issue-a0f720e1c96d records animation pose mismatch and missing evidence.
- issue-d5ecfe5fe7ec received selection synchronization feedback.
- issue-1fde7fee00b1 received the parenting and proof matrix proposal.
- Map Editor drag/drop currently accepts folders or world-root organization.
  Rope records hold endpoint IDs and use a separate owner.
- No source code or build changed. The user's visual rotation, dropdown and
  decal reports remain unverified. The human-owned runtime was left running.
