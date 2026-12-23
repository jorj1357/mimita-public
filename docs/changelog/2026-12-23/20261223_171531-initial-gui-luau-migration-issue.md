# Initial GUI Luau migration issue

- Session: work-f823f89298d1
- Owner: gui-luau-intake
- Status: completed
- Issue: issue-abf78ac324d9
- Scope: issue intake and design discussion only.

# Decision record

## Change: Record a staged GUI migration issue

- Problem and observed evidence: The user wants all game-specific GUI live-editable in Luau, with Settings as the first proof. The existing GUI specification already describes Luau authoring.
- Options considered
  1. Immediate whole-GUI rewrite - rejected because it would make input and settings regressions difficult to isolate.
  2. Staged migration with Settings first - chosen.
- Why this option: It gives a concrete end-to-end proof and preserves the existing shared command and rendering owners.
- Falsifiable check: The future implementation can change Settings presentation live and invoke map editor toggle from a custom button and the terminal with equivalent results.
- Rollback: Revise the issue discussion if the proposed scope is rejected.

# Evidence

- Created issue-abf78ac324d9 with the user report and appended a staged proposal.
- Related issue issue-fbc3f97ac45e covers shared Luau GUI objects.
- No source or configuration changes, builds, or runtime verification were performed.
- Other working-tree changes predate or are outside this session.
